/*******************************************************
 Copyright (C) 2014 Gabriele-V
 Copyright (C) 2015, 2016, 2020, 2022 Nikolay Akimov
 Copyright (C) 2022, 2023 Mark Whalley (mark@ipx.co.uk)
 Copyright (C) 2025, 2026 Klaus Wich

 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation; either version 2 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 ********************************************************/

#include "mmComboBox.h"

#include <wx/popupwin.h>
#include <wx/vlbox.h>
#include <wx/dc.h>
#include <wx/settings.h>

#include "base/_constants.h"
#include "_util.h"
#include "model/CurrencyModel.h"
#include "model/AccountModel.h"
#include "model/CategoryModel.h"
#include "model/PayeeModel.h"
#include "model/PrefModel.h"

#include "manager/CategoryManager.h"
#include "manager/PayeeManager.h"

// List shown by the "contains" search. It is a generic (not native) control, so
// that the mouse events reach mmComboBox on every platform, and it never takes
// the focus: the keyboard focus stays in the text field of the combobox.
class mmContainsList : public wxVListBox
{
public:
    explicit mmContainsList(wxWindow* parent)
        : wxVListBox(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE)
    {
        SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOX));
    }

    void Set(const wxArrayString& items)
    {
        m_items = items;
        SetItemCount(m_items.GetCount());
        Refresh();
    }
    const wxString& GetString(size_t n) const { return m_items[n]; }
    int GetCount() const { return static_cast<int>(m_items.GetCount()); }
    int HitTest(const wxPoint& pt) const { return VirtualHitTest(pt.y); }

    bool AcceptsFocus() const override { return false; }
    bool AcceptsFocusFromKeyboard() const override { return false; }

protected:
    // the list never has the focus: always draw the selection as focused
    void OnDrawBackground(wxDC& dc, const wxRect& rect, size_t n) const override
    {
        if (IsSelected(n)) {
            dc.SetBrush(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT)));
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.DrawRectangle(rect);
        }
    }
    void OnDrawItem(wxDC& dc, const wxRect& rect, size_t n) const override
    {
        dc.SetFont(GetFont());
        dc.SetTextForeground(IsSelected(n)
            ? wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHTTEXT)
            : wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOXTEXT));
        dc.DrawText(m_items[n], rect.x + FromDIP(3),
            rect.y + (rect.height - dc.GetCharHeight()) / 2);
    }
    wxCoord OnMeasureItem(size_t) const override
    {
        return GetCharHeight() + FromDIP(4);
    }

private:
    wxArrayString m_items;
};

mmComboBox::mmComboBox(
    wxWindow* parent_win,
    wxWindowID win_id,
    wxSize size,
    long style
) :
    wxComboBox(parent_win, win_id, "", wxDefaultPosition, size, 0, nullptr, style),
    m_is_initialized(false)
{
    Bind(wxEVT_CHAR_HOOK,           &mmComboBox::onCharHook, this);
    Bind(wxEVT_SET_FOCUS,           &mmComboBox::onSetFocus, this);
    Bind(wxEVT_KILL_FOCUS,          &mmComboBox::onKillFocus, this);
    Bind(wxEVT_COMBOBOX_DROPDOWN,   &mmComboBox::onDropDown, this);
    Bind(wxEVT_TEXT,                &mmComboBox::onTextUpdated, this);
    Bind(wxEVT_KEY_DOWN,            &mmComboBox::onKeyDown, this);
    mmThemeAutoColour(this);
}

bool mmComboBox::mmIsValid() const
{
    return (m_name_id_m.count(GetValue()) == 1);
}

int64 mmComboBox::mmGetId() const
{
    auto text = GetValue();
    if (m_name_id_m.count(text) == 1)
        return m_name_id_m.at(text);
    else
        return -1;
}

void mmComboBox::mmSetId(int64 id)
{
    auto result = std::find_if(m_name_id_m.begin(), m_name_id_m.end(),
        [id](const std::pair<wxString, int64>& name_id) {
            return name_id.second == id;
        }
    );

    if (result != m_name_id_m.end())
        ChangeValue(result->first);
}

const wxString mmComboBox::mmGetPattern() const
{
    auto value = GetValue();
    if (m_name_id_m.find(value) == m_name_id_m.end())
        return value;

    wxString buffer;
    for (const wxString& c : value) {
        if (wxString(R"(.^$*+?()[{\|)").Contains(c)) {
            // editor match "}"
            buffer += R"(\)";
        }
        buffer += c;
    }
    return buffer;
}

void mmComboBox::mmDoReInitialize()
{
    Clear();
    init();
    m_is_initialized = false;
    wxFocusEvent evt(wxEVT_SET_FOCUS);
    onSetFocus(evt);
}

// Public: (re)initialize the autocomplete list without waiting for a focus event.
// Used e.g. by SplitDialog for rows that are filled before the dialog is shown.
void mmComboBox::mmInitAutocomplete(bool force)
{
    if (force)
        m_is_initialized = false;
    initAutocomplete();
}

void mmComboBox::onSetFocus(wxFocusEvent& event)
{
    initAutocomplete();
    event.Skip();
}

void mmComboBox::onKillFocus(wxFocusEvent& event)
{
    SetInsertionPointEnd();
    if (isContainsPopupShown()) {
        // if the list got the focus (e.g. click on its scrollbar) give it back,
        // otherwise the user left the field: close the list
        CallAfter([this]() {
            if (!isContainsPopupShown())
                return;
            wxWindow* focus = wxWindow::FindFocus();
            const bool mouse_on_list = m_contains_popup->GetScreenRect().Contains(wxGetMousePosition());
            if ((focus && (focus == m_contains_list || focus == m_contains_popup))
                || (!focus && mouse_on_list))
                SetFocus();
            else if (focus != this)
                hideContainsPopup();
        });
    }
    event.Skip();
}

void mmComboBox::onDropDown(wxCommandEvent& event)
{
    hideContainsPopup();
    initAutocomplete();
    event.Skip();
}

void mmComboBox::initAutocomplete()
{
    if (!m_is_initialized) {
        wxArrayString auto_complete;
        for (const auto& item : m_name_id_m) {
            auto_complete.Add(item.first);
        }
        auto_complete.Sort(CaseInsensitiveLocaleCmp);

       // In "contains" mode the list is filtered while typing (see filterContains),
       // so the native "starts with" autocomplete must be disabled.
       if (m_search_contains)
           this->AutoComplete(wxArrayString());
       else
           this->AutoComplete(auto_complete);
       if (!auto_complete.empty()) {
           wxString selection = GetValue();
           Set(auto_complete);
           ChangeValue(selection);
           if (!selection.IsEmpty() && FindString(selection, false) != wxNOT_FOUND)
               SetStringSelection(selection);
       }
       if (auto_complete.GetCount() == 1) {
           Select(0);
       }
       m_is_initialized = true;
   }
}

void mmComboBox::onTextUpdated(wxCommandEvent& event)
{
    this->SetEvtHandlerEnabled(false);
    const auto& typedText = event.GetString();
#if defined (__WXMAC__)
    // Filtering the combobox as the user types because on Mac autocomplete function doesn't work
    // PLEASE DO NOT REMOVE!!
    if ((m_is_initialized) && (typedText.IsEmpty() || (this->GetSelection() == -1))) {
        this->Clear();

        for (auto& entry : m_name_id_m) {
            if (entry.first.Lower().Matches(typedText.Lower().Prepend("*").Append("*")))
                this->Append(entry.first);
            }

        this->ChangeValue(typedText);
        this->SetInsertionPointEnd();
        if (!typedText.IsEmpty())
            this->Popup();
        else
            this->Dismiss();
    }
#else
    if (m_search_contains) {
        if (!m_is_initialized)
            initAutocomplete();
        filterContains(typedText);
    }
#endif
    for (const auto& item : m_name_id_m) {
        if ((item.first.CmpNoCase(typedText) == 0) && (item.first.Cmp(typedText) != 0)) {
            ChangeValue(item.first);
            SetInsertionPointEnd();
            wxCommandEvent evt(wxEVT_COMBOBOX, this->GetId());
            AddPendingEvent(evt);
            break;
        }
    }
    this->SetEvtHandlerEnabled(true);
    event.Skip();
}

// "contains" search: show the entries containing typedText (case insensitive)
// in a popup below the control. The popup never takes the keyboard focus.
void mmComboBox::filterContains(const wxString& typedText)
{
    // empty text or entry already complete: nothing to suggest
    if (typedText.IsEmpty() || m_name_id_m.count(typedText) == 1) {
        hideContainsPopup();
        return;
    }

    const wxString needle = typedText.Lower();
    wxArrayString filtered;
    for (const auto& item : m_name_id_m) {
        if (item.first.Lower().Contains(needle))
            filtered.Add(item.first);
    }
    filtered.Sort(CaseInsensitiveLocaleCmp);

    if (filtered.IsEmpty())
        hideContainsPopup();
    else
        showContainsPopup(filtered);
}

void mmComboBox::showContainsPopup(const wxArrayString& items)
{
    if (!m_contains_popup) {
        m_contains_popup = new wxPopupWindow(this, wxBORDER_SIMPLE);
        m_contains_list = new mmContainsList(m_contains_popup);
        // handle the mouse ourselves, before the list does, so that the list
        // never gets the focus
        m_contains_list->Bind(wxEVT_LEFT_DOWN, &mmComboBox::onContainsListMouse, this);
        m_contains_list->Bind(wxEVT_LEFT_DCLICK, &mmComboBox::onContainsListMouse, this);
    }

    m_contains_list->Set(items);
    m_contains_list->SetSelection(m_contains_preselect ? 0 : wxNOT_FOUND);

    const int max_rows = 10;
    const int rows = std::min(static_cast<int>(items.GetCount()), max_rows);
    const int row_height = m_contains_list->GetCharHeight() + FromDIP(4);  // as mmContainsList::OnMeasureItem
    const wxSize size(GetSize().GetWidth(), rows * row_height + FromDIP(4));

    m_contains_list->SetSize(size);
    m_contains_popup->SetClientSize(size);
    m_contains_popup->Position(GetScreenPosition(), wxSize(0, GetSize().GetHeight()));
    if (!m_contains_popup->IsShown())
        m_contains_popup->Show();
}

void mmComboBox::hideContainsPopup()
{
    if (m_contains_popup && m_contains_popup->IsShown())
        m_contains_popup->Hide();
}

bool mmComboBox::isContainsPopupShown() const
{
    return m_contains_popup && m_contains_popup->IsShown();
}

bool mmComboBox::acceptContainsSelection()
{
    int sel = m_contains_list->GetSelection();
    if (sel == wxNOT_FOUND) {
        if (!m_contains_preselect) {
            // nothing chosen in the list: keep the typed text (e.g. a new payee)
            hideContainsPopup();
            return false;
        }
        sel = 0;
    }
    const wxString name = m_contains_list->GetString(sel);
    hideContainsPopup();
    SetValue(name);     // SetValue (not ChangeValue): notify EVT_TEXT listeners, e.g. payee -> category
    SetInsertionPointEnd();
    wxCommandEvent evt(wxEVT_COMBOBOX, this->GetId());
    AddPendingEvent(evt);
    return true;
}

void mmComboBox::onContainsListMouse(wxMouseEvent& event)
{
    const int item = m_contains_list->HitTest(event.GetPosition());
    if (item != wxNOT_FOUND) {
        m_contains_list->SetSelection(item);
        acceptContainsSelection();
    }
    // no event.Skip(): the list must not take the focus
}


void mmComboBox::onCharHook(wxKeyEvent& event)
{
    const int key = event.GetKeyCode();

    // keys handled by the "contains" popup; the focus stays in the text field
    if (isContainsPopupShown()) {
        const int count = m_contains_list->GetCount();
        const int sel = m_contains_list->GetSelection();
        switch (key) {
            case WXK_DOWN:
            case WXK_NUMPAD_DOWN:
                m_contains_list->SetSelection(std::min(sel + 1, count - 1));
                return;
            case WXK_UP:
            case WXK_NUMPAD_UP:
                m_contains_list->SetSelection(std::max(sel - 1, 0));
                return;
            case WXK_PAGEDOWN:
                m_contains_list->SetSelection(std::min(sel + 10, count - 1));
                return;
            case WXK_PAGEUP:
                m_contains_list->SetSelection(std::max(sel - 10, 0));
                return;
            case WXK_ESCAPE:
                hideContainsPopup();
                return;     // do not close the dialog
            case WXK_RETURN:
            case WXK_NUMPAD_ENTER:
                if (!event.ShiftDown() && !event.AltDown()) {
                    if (acceptContainsSelection())
                        return;
                }
                break;
            case WXK_TAB:
                hideContainsPopup();
                break;
        }
    }

    if (key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
        auto text = GetValue();
        for (const auto& [name, id] : m_name_id_m) {
            if (name.CmpNoCase(text) == 0) {
                ChangeValue(name);
                Dismiss();
                break;
            }
        }
    }
    event.Skip();
}

void mmComboBox::onKeyDown(wxKeyEvent&  event)
{
    switch (event.GetKeyCode()) {
        case WXK_RETURN:
            if (event.ShiftDown() || GetValue().IsEmpty()) {
                Popup();
            }
            break;
    }
    event.Skip();
}

//----------------------------------------------------------------
mmComboBoxCustom::mmComboBoxCustom(
    wxWindow* parent_win,
    wxArrayString& name_a,
    wxWindowID win_id,
    wxSize size
) :
    mmComboBox(parent_win, win_id, size)
{
    // note: m_name_id_m is a map from name to index (not to data id)
    int i = 0;
    for (const wxString& name : name_a) {
        m_name_id_m[name] = i++;
    }
}

//----------------------------------------------------------------
mmComboBoxCurrency::mmComboBoxCurrency(
    wxWindow* parent_win,
    wxWindowID id,
    wxSize size
) :
    mmComboBox(parent_win, id, size)
{
    init();
    wxArrayString name_a;
    for (const auto& name_id : m_name_id_m) {
        name_a.Add(name_id.first);
    }
    Set(name_a);
}

void mmComboBoxCurrency::init()
{
    m_name_id_m = CurrencyModel::instance().find_all_name_id_m();
}

//----------------------------------------------------------------
// account_id: always include this account (even if it is closed)
// only_open: exclude closed accounts (other than account_id)
mmComboBoxAccount::mmComboBoxAccount(
    wxWindow* parent_win,
    wxWindowID win_id,
    wxSize size,
    int64 account_id,
    bool only_open
) :
    mmComboBox(parent_win, win_id, size),
    m_account_id(account_id),
    m_only_open(only_open)
{
    init();
    wxArrayString name_a;
    for (const auto& name_id : m_name_id_m) {
        name_a.Add(name_id.first);
    }
    Set(name_a);
}

void mmComboBoxAccount::init()
{
    m_name_id_m = AccountModel::instance().find_all_name_id_m(m_only_open);
    if (m_account_id > -1) {
        const wxString account_name = AccountModel::instance().get_id_name(m_account_id);
        m_name_id_m[account_name] = m_account_id;
    }
}

//----------------------------------------------------------------
// cat_id: always include this category (even if it is inactive)
// only_active: exclude inactive categories (other than cat_id)
mmComboBoxCategory::mmComboBoxCategory(
    wxWindow* parent_win,
    wxWindowID win_id,
    wxSize size,
    int64 cat_id,
    bool only_active,
    bool fillComboBox
) :
    mmComboBox(parent_win, win_id, size, wxTE_PROCESS_ENTER),
    m_cat_id(cat_id),
    m_only_active(only_active)
{
    m_search_contains = PrefModel::instance().getCategorySearchContains();
    Bind(wxEVT_KEY_DOWN, &mmComboBoxCategory::onCatKeyDown, this);

    if (!fillComboBox)
        return;

    init();
    wxArrayString name_a;
    for (const auto& name_id : m_name_id_m) {
        name_a.Add(name_id.first);
    }
    Set(name_a);
}

void mmComboBoxCategory::init()
{
    m_name_id_m.clear();
    m_fullname_id_m = CategoryModel::instance().find_all_id_mFullname(m_only_active);
    if (m_cat_id > -1) {
        m_fullname_id_m.insert(std::make_pair(
            CategoryModel::instance().get_id_fullname(m_cat_id),
            m_cat_id
        ));
    }

    // note: m_name_id_m is a map from fullname to index (not to cat_id)
    int i = 0;
    for (const auto& fullname_id : m_fullname_id_m) {
        m_name_id_m[fullname_id.first] = i++;
    }
}

int64 mmComboBoxCategory::mmGetCategoryId() const
{
    const wxString text = GetValue();
    if (m_fullname_id_m.count(text) == 1)
        return m_fullname_id_m.at(text);
    else
        return -1;
}

void mmComboBoxCategory::onCatKeyDown(wxKeyEvent& event)
{
    if (event.GetKeyCode() == WXK_RETURN) {
        if (event.AltDown()) {
            openCategoryDialog();
            return;
        }
    }
    else if (event.GetUnicodeKey() == ':') {
        auto text = GetValue();
        const auto delimiter = InfoModel::instance().getString("CATEG_DELIMITER", ":");
        ChangeValue(text.Trim() + delimiter);
        SetInsertionPointEnd();
        return;  // !important: no further processing
    }
    event.Skip();
}

void mmComboBoxCategory::openCategoryDialog()
{
    CategoryManager dlg(this->m_parent, true, mmGetCategoryId(), GetValue());
    dlg.ShowModal();
    if (dlg.getRefreshRequested())
        mmDoReInitialize();
    if (dlg.getCategId() > -1)
        ChangeValue(CategoryModel::instance().get_id_fullname(dlg.getCategId()));
    SelectAll();
}


//----------------------------------------------------------------
// payee_id: always include this payee (even if it is inactive)
// only_active: exclude inactive payees (other than payee_id)
mmComboBoxPayee::mmComboBoxPayee(
    wxWindow* parent_win,
    wxWindowID win_id,
    wxSize size,
    int64 payee_id,
    bool only_active
) :
    mmComboBox(parent_win, win_id, size),
    m_payee_id(payee_id),
    m_only_active(only_active)
{
    m_search_contains = PrefModel::instance().getPayeeSearchContains();
    // a new payee name can be typed: Enter takes a match only if chosen with the arrow keys
    m_contains_preselect = false;
    Bind(wxEVT_KEY_DOWN, &mmComboBoxPayee::onPayKeyDown, this);
    init();
    wxArrayString name_a;
    for (const auto& name_id : m_name_id_m) {
        name_a.Add(name_id.first);
    }
    Set(name_a);
}

//----------------------------------------------------------------
void mmComboBoxPayee::init()
{
    m_name_id_m = PayeeModel::instance().find_all_name_id_m(m_only_active);
    if (m_payee_id > -1) {
        const wxString payee_name = PayeeModel::instance().get_id_name(m_payee_id);
        m_name_id_m[payee_name] = m_payee_id;
    }
}

void mmComboBoxPayee::onPayKeyDown(wxKeyEvent& event)
{
    if (event.GetKeyCode() == WXK_RETURN && event.AltDown()) {
        mmPayeeDialog dlg(this->m_parent, true, "mmPayeeDialog", GetValue());
        dlg.ShowModal();
        if (dlg.getRefreshRequested())
            mmDoReInitialize();
        const PayeeData* payee_n = PayeeModel::instance().get_idN_data_n(dlg.getPayeeId());
        if (payee_n) {
            SetValue(payee_n->m_name);  // Triggers EVT_TEXT, which allows to update the category
            SetInsertionPointEnd();
        }
    }

    event.Skip();
}

//----------------------------------------------------------------
mmComboBoxUsedPayee::mmComboBoxUsedPayee(
    wxWindow* parent_win,
    wxWindowID win_id,
    wxSize size
) :
    mmComboBox(parent_win, win_id, size)
{
    init();
    wxArrayString name_a;
    for (const auto& name_id : m_name_id_m) {
        name_a.Add(name_id.first);
    }
    Set(name_a);
}

void mmComboBoxUsedPayee::init()
{
    std::set<int64> payee_id_m = PayeeModel::instance().find_used_id_m();
    m_name_id_m.clear();
    for (int64 payee_id : payee_id_m) {
        const wxString payee_name = PayeeModel::instance().get_id_name(payee_id);
        m_name_id_m[payee_name] = payee_id;
    }
}
