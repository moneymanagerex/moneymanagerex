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

#include "base/_constants.h"
#include "_util.h"
#include "model/CurrencyModel.h"
#include "model/AccountModel.h"
#include "model/CategoryModel.h"
#include "model/PayeeModel.h"
#include "model/PrefModel.h"

#include "manager/CategoryManager.h"
#include "manager/PayeeManager.h"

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

void mmComboBox::onSetFocus(wxFocusEvent& event)
{
    initAutocomplete();
    event.Skip();
}

void mmComboBox::onKillFocus(wxFocusEvent& event)
{
    SetInsertionPointEnd();
    event.Skip();
}

void mmComboBox::onDropDown(wxCommandEvent& event)
{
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

// Filter the drop down list: show only the entries containing typedText (case insensitive)
void mmComboBox::filterContains(const wxString& typedText)
{
    // Entry selected from the list (mouse or arrow keys): keep list as it is
    if (m_name_id_m.count(typedText) == 1) {
        return;
    }

    const wxString needle = typedText.Lower();
    wxArrayString filtered;
    for (const auto& item : m_name_id_m) {
        if (needle.IsEmpty() || item.first.Lower().Contains(needle))
            filtered.Add(item.first);
    }
    filtered.Sort(CaseInsensitiveLocaleCmp);

    Dismiss();                  // close the list so it can be reopened with the right height
    Set(filtered);              // Set() also clears the text: restore it below
    ChangeValue(typedText);
    SetInsertionPointEnd();

    if (!typedText.IsEmpty() && !filtered.IsEmpty()) {
        Popup();
        // opening the list may replace the text with a "starts with" match: restore it
        ChangeValue(typedText);
        SetInsertionPointEnd();
    }
}

// "contains" mode: on Enter take the first entry of the filtered list
bool mmComboBox::selectFirstFiltered()
{
    const wxString text = GetValue();
    if (text.IsEmpty() || GetCount() == 0)
        return false;
    int sel = GetSelection();
    if (sel == wxNOT_FOUND || sel >= static_cast<int>(GetCount()))
        sel = 0;
    const wxString name = GetString(sel);
    if (m_name_id_m.count(name) != 1)
        return false;
    Dismiss();
    ChangeValue(name);
    SetInsertionPointEnd();
    wxCommandEvent evt(wxEVT_COMBOBOX, this->GetId());
    AddPendingEvent(evt);
    return true;
}

void mmComboBox::onCharHook(wxKeyEvent& event)
{
    const int key = event.GetKeyCode();
    if (key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
        auto text = GetValue();
        bool found = false;
        for (const auto& [name, id] : m_name_id_m) {
            if (name.CmpNoCase(text) == 0) {
                ChangeValue(name);
                Dismiss();
                found = true;
                break;
            }
        }

        if (!found && m_search_contains && !event.ShiftDown() && !event.AltDown()) {
            if (selectFirstFiltered())
                return;  // consumed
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
