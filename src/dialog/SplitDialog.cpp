/*******************************************************
Copyright (C) 2006-2012 Madhan Kanagavel
Copyright (C) 2013 - 2016, 2020 - 2022 Nikolay Akimov
Copyright (C) 2022,2025 Mark Whalley (mark@ipx.co.uk)
Copyright (C) 2026 Klaus Wich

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

#include "base/_constants.h"
#include "util/mmPath.h"
#include "util/mmImage.h"
#include "util/_util.h"

#include "model/AccountModel.h"
#include "model/CategoryModel.h"

#include "SplitDialog.h"

#include <wx/statline.h>

// mmEditSplitOther
// ------------------------------------------------------------------------------------------

wxIMPLEMENT_DYNAMIC_CLASS(mmEditSplitOther, wxDialog);

wxBEGIN_EVENT_TABLE(mmEditSplitOther, wxDialog)
    EVT_BUTTON(wxID_CANCEL, mmEditSplitOther::OnCancel)
    EVT_BUTTON(wxID_OK,     mmEditSplitOther::OnOk)
wxEND_EVENT_TABLE()

mmEditSplitOther::mmEditSplitOther()
{
}

mmEditSplitOther::mmEditSplitOther(
    wxWindow *parent,
    const CurrencyData* currency,
    Split* split,
    const wxString &name
) :
    m_split(split),
    m_currency_n(currency)
{
    long style = wxCAPTION | wxCLOSE_BOX | wxRESIZE_BORDER;
    if (!wxDialog::Create(parent, wxID_ANY, _t("Edit Split Detail")
        , wxDefaultPosition, wxDefaultSize, style, name))
        return;

    CreateControls();
    mmThemeAutoColour(this);
    mmSetSize(this);
    Centre();
    SetIcon(mmPath::getProgramIcon());

    fillControls();
}

mmEditSplitOther::~mmEditSplitOther()
{
    InfoModel::instance().saveSize("EDITSPLITOTHER_DIALOG_SIZE", GetSize());
}

void mmEditSplitOther::CreateControls()
{
    wxBoxSizer* bSizer1 = new wxBoxSizer(wxVERTICAL);
    this->SetSizer(bSizer1);

    wxFlexGridSizer* fgSizer1 = new wxFlexGridSizer(0, 2, 0, 0);
    fgSizer1->AddGrowableCol(1, 0);
    fgSizer1->AddGrowableRow(2);
    bSizer1->Add(fgSizer1, g_flagsExpand);

    // Split Category
    fgSizer1->Add(new wxStaticText(this, wxID_STATIC, _t("Category")), g_flagsH);
    wxString catName = CategoryModel::instance().get_id_fullname(m_split->m_category_id);
    wxTextCtrl* category = new wxTextCtrl(this, wxID_ANY, catName);
    category->Disable();
    fgSizer1->Add(category, g_flagsExpand);

    // Split Amount
    fgSizer1->Add(new wxStaticText(this, wxID_STATIC, _t("Amount")), g_flagsH);
    wxString amountStr = CurrencyModel::instance().toCurrency(m_split->m_amount, m_currency_n);
    wxTextCtrl* amount = new wxTextCtrl(this, wxID_ANY, amountStr);
    amount->Disable();
    fgSizer1->Add(amount, g_flagsExpand);

    // Notes
    fgSizer1->Add(new wxStaticText(this, wxID_STATIC, _t("Notes")), g_flagsV);
    w_notes = new wxTextCtrl(this, wxID_ANY, ""
        , wxDefaultPosition, wxSize(-1, -1), wxTE_MULTILINE);
    fgSizer1->Add(w_notes, g_flagsExpand);
    mmToolTip(w_notes, _t("Enter notes to describe this split transaction"));

    // Buttons
    wxBoxSizer* bSizer3 = new wxBoxSizer(wxHORIZONTAL);
    bSizer1->Add(bSizer3, wxSizerFlags(g_flagsV).Center());
    wxButton* itemButtonOK = new wxButton(this, wxID_OK, _t("&Save"));
    wxButton* itemButtonCancel = new wxButton(this, wxID_CANCEL, wxGetTranslation(g_CancelLabel));
    bSizer3->Add(itemButtonOK, g_flagsH);
    bSizer3->Add(itemButtonCancel, g_flagsH);

    Fit();
    wxSize sz = this->GetSize();
    SetSizeHints(sz.GetWidth(), sz.GetHeight(), -1, -1);
}

void mmEditSplitOther::fillControls()
{
    w_notes->SetValue(m_split->m_notes);
}

void mmEditSplitOther::OnOk(wxCommandEvent& /*event*/)
{
    m_split->m_notes = w_notes->GetValue();
    EndModal(wxID_OK);
}

void mmEditSplitOther::OnCancel(wxCommandEvent& /*event*/)
{
    EndModal(wxID_OK);
}

// ------------------------------------------------------------------------------------------
// SplitDialog

#define STATIC_SPLIT_NUM 6

wxBEGIN_EVENT_TABLE(SplitDialog, wxDialog)
EVT_CHILD_FOCUS(SplitDialog::OnFocusChange)
EVT_BUTTON(wxID_OK, SplitDialog::OnOk)
EVT_BUTTON(wxID_CANCEL, SplitDialog::OnCancel)
EVT_CLOSE(SplitDialog::OnClose)
EVT_BUTTON(mmID_SPLIT, SplitDialog::OnAddRow)
EVT_BUTTON(mmID_REMOVE, SplitDialog::OnRemoveRow)
EVT_LIST_INSERT_ITEM(wxID_ANY, SplitDialog::OnNewTagCreated)
wxEND_EVENT_TABLE()

// Used to determine if we need to refresh the tag text ctrl after
// accelerator hints are shown which only occurs once.
static bool altRefreshDone;

SplitDialog::SplitDialog( )
{
}

SplitDialog::~SplitDialog()
{
    InfoModel::instance().saveSize("SPLITTRANSACTION_DIALOG_SIZE", GetSize());
}

SplitDialog::SplitDialog(wxWindow* parent
    , std::vector<Split>& split
    , int64 accountID
    , bool is_view_only
)
    : m_orig_splits(split)
    , m_row_num(static_cast<int>(split.size()) - 1)
    , m_is_view_only(is_view_only)
{
    const AccountData* account_n = AccountModel::instance().get_idN_data_n(accountID);
    m_currency_n = account_n
        ? AccountModel::instance().get_data_currency_p(*account_n)
        : CurrencyModel::instance().get_base_data_n();
    m_splits = m_orig_splits;
    this->SetFont(parent->GetFont());
    Create(parent);
}

bool SplitDialog::Create(wxWindow* parent
    , wxWindowID id
    , const wxString& caption
    , const wxPoint& pos
    , const wxSize& size
    , long style
    , const wxString& name
    )
{
    altRefreshDone = false; // reset the ALT refresh indicator on new dialog creation
    SetExtraStyle(GetExtraStyle()|wxWS_EX_BLOCK_EVENTS);
    wxDialog::Create( parent, id, caption, pos, size, style, name);
    CreateControls();
    mmThemeAutoColour(this);
    FillControls();
    m_snapshot = getDataSnapshot();
    mmSetSize(this);
    Centre();
    SetIcon(mmPath::getProgramIcon());

    return true;
}

void SplitDialog::CreateControls()
{
    SetEvtHandlerEnabled(false);
    wxBoxSizer *mainSizer = new wxBoxSizer(wxVERTICAL);
    this->SetSizer(mainSizer);

    slider_ = new wxScrolledWindow(this, wxNewId(), wxDefaultPosition, wxDefaultSize, wxVSCROLL);
    mainSizer->Add(slider_, wxSizerFlags().Align(wxALIGN_LEFT | wxEXPAND).Border(wxALL, 1).Proportion(1));

    wxBoxSizer* dialogMainSizerV = new wxBoxSizer(wxVERTICAL);
    slider_->SetSizer(dialogMainSizerV);

    flexGridSizer_ = new wxFlexGridSizer(0, 4, 0, 0);
    flexGridSizer_->AddGrowableCol(0, 0);
    dialogMainSizerV->Add(flexGridSizer_, g_flagsExpand);

    wxStaticText* categoryText = new wxStaticText(slider_, wxID_STATIC, _t("Category"));
    categoryText->SetFont(this->GetFont().Bold());
    wxStaticText* amountText = new wxStaticText(slider_, wxID_STATIC, _t("Amount"));
    amountText->SetFont(this->GetFont().Bold());
    wxStaticText* tagText = new wxStaticText(slider_, wxID_STATIC, _t("Tags"));
    flexGridSizer_->Add(categoryText, g_flagsExpand);
    flexGridSizer_->Add(amountText, g_flagsH);
    flexGridSizer_->Add(tagText, g_flagsH);
    flexGridSizer_->AddSpacer(1);

    wxSize scrollSize;
    for (int row = 0; row < std::max(static_cast<int>(m_splits.size()), STATIC_SPLIT_NUM); row++) {
        createNewRow(row <= static_cast<int>(m_splits.size()) && !m_is_view_only);
        if (row == (STATIC_SPLIT_NUM - 1)) {
            slider_->Fit();
            scrollSize = slider_->GetSize();
        }
    }
    slider_->Fit();
    slider_->SetMinSize(scrollSize);
    slider_->SetScrollRate(6, 6);

    wxBoxSizer* bottomSizer = new wxBoxSizer(wxHORIZONTAL);
    if (!m_is_view_only) {
        wxBoxSizer* plusAmountSizer = new wxBoxSizer(wxHORIZONTAL);
        bottomSizer->Add(plusAmountSizer, wxSizerFlags().Align(wxALIGN_LEFT).Border(wxALL, 5));

        wxButton* bAdd = new wxButton(this, mmID_SPLIT, _t("&Add Split"));
        plusAmountSizer->AddSpacer(mmImage::bitmapButtonSize + 10);
        plusAmountSizer->Add(bAdd);

        wxButton* bRemove = new wxButton(this, mmID_REMOVE, _t("&Remove Split"));
        plusAmountSizer->AddSpacer(5);
        plusAmountSizer->Add(bRemove);
    }

    wxBoxSizer* totalAmountSizer = new wxBoxSizer(wxHORIZONTAL);

    wxStaticText* transAmountText = new wxStaticText(this, wxID_STATIC, _t("Total:"));
    transAmount_ = new wxStaticText(this, wxID_STATIC, wxEmptyString);
    totalAmountSizer->Add(transAmountText, wxSizerFlags());
    totalAmountSizer->Add(transAmount_, wxSizerFlags().Border(wxLEFT, 5));
    bottomSizer->AddStretchSpacer();
    bottomSizer->Add(totalAmountSizer, wxSizerFlags().Border(wxALL, 5));
    mainSizer->Add(bottomSizer, wxSizerFlags().Align(wxALIGN_LEFT | wxEXPAND).Border(wxALL, 5).Proportion(0));

    // OK Cancel buttons
    wxPanel* buttons_panel = new wxPanel(this, wxID_ANY);
    mainSizer->Add(buttons_panel, wxSizerFlags(g_flagsV).Center().Border(wxALL, 5));
    wxStdDialogButtonSizer*  buttons_sizer = new wxStdDialogButtonSizer;
    buttons_panel->SetSizer(buttons_sizer);

    wxSizerFlags flagsV = wxSizerFlags(g_flagsV).Border(wxLEFT | wxRIGHT | wxBOTTOM, 5).Center();
    wxBoxSizer* mainButtonSizer = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* topRowButtonSizer = new wxBoxSizer(wxHORIZONTAL);
    wxBoxSizer* bottomRowButtonSizer = new wxBoxSizer(wxHORIZONTAL);
    mainButtonSizer->Add(topRowButtonSizer, flagsV);
    mainButtonSizer->Add(bottomRowButtonSizer, flagsV);
    buttons_sizer->Add(mainButtonSizer);

    if (!m_is_view_only) {
        wxButton* itemButtonOK_ = new wxButton(buttons_panel, wxID_OK, _t("&Save"));
        bottomRowButtonSizer->Add(itemButtonOK_, g_flagsH);
    }

    wxButton* itemButtonCancel = new wxButton(buttons_panel, wxID_CANCEL, m_is_view_only ? _t("&Close") : wxGetTranslation(g_CancelLabel));
    bottomRowButtonSizer->Add(itemButtonCancel, g_flagsH);

    SetEvtHandlerEnabled(true);

    Fit();
    this->SetMinSize(wxSize(550, buttons_panel->GetSize().GetHeight() + scrollSize.GetHeight()));
}

void SplitDialog::FillControls()
{
    DoWindowsFreezeThaw(this);
    for (int row = 0; row < static_cast<int>(m_splits_widgets.size()); row++) {
        if (row < static_cast<int>(m_splits.size())) {
            FillRow(row);
        }
        else {
            ClearRow(row);
        }
    }
    if (!m_is_view_only) {
        // Make sure autocomplete is active on the rows already filled
        // (the focus event can arrive before the dialog is shown)
        for (int row = 0; row < static_cast<int>(m_splits.size()); row++)
            m_splits_widgets.at(row).category->mmInitAutocomplete(true);
        activateNewRow();
    }
    UpdateSplitTotal();

    DoWindowsFreezeThaw(this);
}

void SplitDialog::FillRow(int row)
{
    m_splits_widgets.at(row).category->ChangeValue(
        CategoryModel::instance().get_id_fullname(m_splits.at(row).m_category_id)
    );
    if (m_splits.at(row).m_category_id == -1)
        m_splits_widgets.at(row).amount->SetValue("");
    else
        m_splits_widgets.at(row).amount->SetValue(m_splits.at(row).m_amount);
    m_splits_widgets.at(row).tags->SetTags(m_splits.at(row).m_tag_id_a);
    UpdateExtraInfo(row);

    m_splits_widgets.at(row).category->Enable(!m_is_view_only);
    m_splits_widgets.at(row).amount->Enable(!m_is_view_only);
    m_splits_widgets.at(row).tags->Enable(!m_is_view_only);
    m_splits_widgets.at(row).other->Enable(!m_is_view_only);
}

void SplitDialog::ClearRow(int row)
{
    m_splits_widgets.at(row).category->ChangeValue("");
    m_splits_widgets.at(row).amount->SetValue("");
    m_splits_widgets.at(row).other->SetBitmap(mmImage::bitmapBundle(mmImage::png::UNRECONCILED,mmImage::bitmapButtonSize));
    m_splits_widgets.at(row).category->Enable(false);
    m_splits_widgets.at(row).amount->Enable(false);
    m_splits_widgets.at(row).tags->Enable(false);
    m_splits_widgets.at(row).other->Enable(false);
}

void SplitDialog::createNewRow(const bool enabled)
{
    int row = m_splits_widgets.size();
    int64 catID = (row < static_cast<int>(m_splits.size())) ? m_splits.at(row).m_category_id : -1;

    // Fill the list for every active row (also the first one when no category is set yet),
    // otherwise the autocomplete of that row stays empty.
    mmComboBoxCategory* ncbc = new mmComboBoxCategory(slider_, mmID_MAX + row, wxDefaultSize, catID, true, enabled || catID != -1);
    ncbc->Bind(wxEVT_CHAR_HOOK, &SplitDialog::OnCharHookCategory, this);
    ncbc->SetMinSize(wxSize(250,-1));

    mmTextCtrl* nval = new mmTextCtrl(slider_, mmID_MAX + row, "", wxDefaultPosition, wxDefaultSize, wxALIGN_RIGHT | wxTE_PROCESS_ENTER, m_currency_n);
    nval->SetPrevTabCtrl(ncbc);
    nval->Bind(wxEVT_COMMAND_TEXT_ENTER, &SplitDialog::OnTextEntered, this, mmID_MAX + row);
    nval->SetMinSize(wxSize(100,-1));

    mmTagTextCtrl* ntag = new mmTagTextCtrl(slider_, mmID_MAX + row);

    wxPanel* btnPanel = new wxPanel(slider_);
    wxBoxSizer* btnSizer = new wxBoxSizer(wxHORIZONTAL);
    wxButton* nother = new wxButton(btnPanel, mmID_MAX + row, _t("Notes"));
    nother->SetBitmap(mmImage::bitmapBundle(mmImage::png::UNRECONCILED,mmImage::bitmapButtonSize));
    nother->Bind(wxEVT_BUTTON, &SplitDialog::OnOtherButton, this);
    btnSizer->Add(nother);
    btnPanel->SetSizer(btnSizer);

    flexGridSizer_->Add(ncbc, g_flagsExpand);
    flexGridSizer_->Add(nval, g_flagsH);
    flexGridSizer_->Add(ntag, g_flagsExpand);
    flexGridSizer_->Add(btnPanel, g_flagsH);

    SplitWidget sw = {ncbc, nval, ntag, nother};
    m_splits_widgets.push_back(sw);

    if (enabled && row + 1 >= static_cast<int>(m_splits.size())) {
        slider_->FitInside();
        wxScrollWinEvent evt(wxEVT_SCROLLWIN_BOTTOM);
        slider_->GetEventHandler()->AddPendingEvent(evt);
    }
}

void SplitDialog::activateNewRow()
{
    m_splits.push_back({ -1, 0, "", {} });
    if (m_splits.size() -1 >= m_splits_widgets.size())
        createNewRow(true);
    m_splits_widgets.at(m_splits.size()-1).category->mmDoReInitialize();

    FillRow(static_cast<int>(m_splits.size()) -1);
    focusFirstEmptyCat();
}

void SplitDialog::focusFirstEmptyCat()
{
    for(std::vector<SplitWidget>::size_type i = 0; i < m_splits_widgets.size(); i++) {
        if (m_splits_widgets[i].category->GetValue().IsEmpty()) {
            m_splits_widgets.at(i).category->SetFocus();
            break;
        }
    }
}

void SplitDialog::OnOk( wxCommandEvent& /*event*/ )
{
    for (int id=0; id<static_cast<int>(m_splits.size()); id++)
        if (!mmDoCheckRow(id))
            return;

    //Check total amount - should be positive
    double totalAmount = 0;
    for (const auto& split_d : m_splits)
        totalAmount += split_d.m_amount;
    totalAmount = std::round(totalAmount * m_currency_n->m_scale.GetValue()) / m_currency_n->m_scale.GetValue();
    if (totalAmount < 0) {
        return mmErrorDialogs::MessageError(this, _t("Invalid Total Amount"), _t("Error"));
    }

    m_splits.erase(
        std::remove_if(
            m_splits.begin(), m_splits.end(),
            [](Split const& s) { return s.m_category_id == -1; }
        ),
        m_splits.end()
    );

    m_orig_splits = m_splits;
    EndModal(wxID_OK);
}

// Text representation of the data currently in the dialog, used to detect changes
wxString SplitDialog::getDataSnapshot() const
{
    wxString s;
    for (int row = 0; row < static_cast<int>(m_splits.size()) && row < static_cast<int>(m_splits_widgets.size()); row++) {
        const auto& w = m_splits_widgets.at(row);
        const wxArrayInt64 tag_id_a = w.tags->GetTagIDs();
        // ignore empty rows: adding or removing them is not a change of the data
        if (w.category->GetValue().IsEmpty() && w.amount->GetValue().IsEmpty() &&
            tag_id_a.empty() && m_splits.at(row).m_notes.IsEmpty())
            continue;
        s << w.category->GetValue() << "\t" << w.amount->GetValue() << "\t";
        for (const auto& tag_id : tag_id_a)
            s << tag_id << ",";
        s << "\t" << m_splits.at(row).m_notes << "\n";
    }
    return s;
}

// Ask before throwing away changes; returns true if the dialog may be closed
bool SplitDialog::confirmDiscard()
{
    if (m_is_view_only || getDataSnapshot() == m_snapshot)
        return true;

    return wxMessageBox(
        _t("Are you sure you want to close the window? All data will not be saved."),
        _t("Split Transaction"),
        wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION,
        this
    ) == wxYES;
}

void SplitDialog::OnCancel(wxCommandEvent& /*event*/)
{
    if (confirmDiscard())
        EndModal(wxID_CANCEL);
}

void SplitDialog::OnClose(wxCloseEvent& event)
{
    if (event.CanVeto() && !confirmDiscard()) {
        event.Veto();
        return;
    }
    EndModal(wxID_CANCEL);
}

void SplitDialog::OnAddRow(wxCommandEvent& event)
{
    activateNewRow();
    event.Skip();
}

void SplitDialog::OnRemoveRow(wxCommandEvent&)
{
    if (m_splits.size() < 2)    // Should keep one split
        return;

    // m_row_num can point past the last split (e.g. focus was on a row that has
    // already been removed): erasing there is undefined behaviour and crashes.
    const int split_count = static_cast<int>(m_splits.size());
    if (m_row_num < 0 || m_row_num >= split_count)
        m_row_num = split_count - 1;

    m_splits.erase(m_splits.begin() + m_row_num);
    // Move rows after deleted row:
    int lastid = static_cast<int>(m_splits.size());
    for (int id = m_row_num; id < static_cast<int>(m_splits.size()); id++) {
        if (m_splits_widgets.at(id).category->IsEnabled()) {
            m_splits_widgets.at(id).category->SetValue(m_splits_widgets.at(id+1).category->GetValue());
            m_splits_widgets.at(id).amount->SetValue(m_splits_widgets.at(id+1).amount->GetValue());
            m_splits_widgets.at(id).tags->SetTags(m_splits_widgets.at(id+1).tags->GetTagIDs());
            UpdateExtraInfo(id);
        }
        else {
            lastid = id;
            UpdateExtraInfo(id);
            break;
        }
    }
    ClearRow(lastid);
    UpdateSplitTotal();

    // keep the current row valid and give the focus back to it
    if (m_row_num >= static_cast<int>(m_splits.size()))
        m_row_num = static_cast<int>(m_splits.size()) - 1;
    m_splits_widgets.at(m_row_num).category->SetFocus();
}

void SplitDialog::OnFocusChange(wxChildFocusEvent& event)
{
    wxWindow* w = this->FindFocus();
    if (w && (w->GetId() >= mmID_MAX))
        m_row_num = w->GetId() - mmID_MAX;

    UpdateSplitTotal();
    event.Skip();
}

void SplitDialog::OnTextEntered(wxCommandEvent& event)
{
    int row = event.GetId() - mmID_MAX;
    if (m_splits_widgets.at(row).category->GetValue().empty() && m_splits_widgets.at(row).amount->GetValue().empty())
        return;

    if (mmDoCheckRow(row)) {
        activateNewRow();
        UpdateSplitTotal();
    }
    event.Skip();
}

void SplitDialog::OnNewTagCreated(wxListEvent& event)
{
    // Get the ID of the tag control that had a new tag added
    int id = event.GetId();

    // Loop through all split rows and reinitialize all other tag controls to pick up the new tag
    for (auto row : m_splits_widgets)
    {
        if (row.tags->GetId() != id)
            row.tags->Reinitialize();
    }
}

void SplitDialog::OnOtherButton(wxCommandEvent& event)
{
    int row = event.GetId() - mmID_MAX;
    mmDoCheckRow(row, false);  // get values w/o error reporting
    mmEditSplitOther dlg(this, m_currency_n, &m_splits.at(row));
    dlg.ShowModal();
    UpdateExtraInfo(row);
    event.Skip();
}

void SplitDialog::OnCharHookCategory(wxKeyEvent& event)
{
    // on Tab jump to next/prev Control:
    if (event.GetKeyCode() == WXK_TAB && !event.AltDown()) {
        wxWindow* w = static_cast<wxWindow*>(event.GetEventObject());
        wxWindow* nextCtrl = event.ShiftDown() ? w->GetPrevSibling() : w->GetNextSibling();
        if (nextCtrl) {
            nextCtrl->SetFocus();
            // SetFocus() does not select the text like the native Tab navigation:
            // select it so that the value (e.g. 0.00) can be overwritten directly
            if (wxTextCtrl* text = dynamic_cast<wxTextCtrl*>(nextCtrl))
                text->SelectAll();
            return;
        }
    }

    // The first time the ALT key is pressed accelerator hints are drawn, but custom painting on the tags button
    // is not applied. We need to refresh the tag ctrls to redraw the drop buttons with the correct images.
    if (event.AltDown() && !altRefreshDone) {
        for (int row = 0; row < static_cast<int>(m_splits_widgets.size()); row++)
            m_splits_widgets.at(row).tags->Refresh();
        altRefreshDone = true;
    }

    event.Skip();
}

void SplitDialog::UpdateSplitTotal()
{
    double total = 0;
    for (int i=0; i<static_cast<int>(m_splits.size()); i++) {
        double amount = 0.0;
        if (m_splits_widgets.at(i).amount->GetDouble(amount))
            total += amount;
    }

    wxString total_text = CurrencyModel::instance().toCurrency(total, m_currency_n);
    transAmount_->SetLabelText(total_text);
    Layout();
}

void SplitDialog::UpdateExtraInfo(int row)
{
    if (m_splits.at(row).m_notes.IsEmpty())
        m_splits_widgets.at(row).other->SetBitmap(mmImage::bitmapBundle(mmImage::png::UNRECONCILED,mmImage::bitmapButtonSize));
    else
        m_splits_widgets.at(row).other->SetBitmap(mmImage::bitmapBundle(mmImage::png::RECONCILED,mmImage::bitmapButtonSize));

    m_splits_widgets.at(row).other->SetToolTip(m_splits.at(row).m_notes);
}

bool SplitDialog::mmDoCheckRow(int row, bool reportError)
{
    if (!m_splits_widgets.at(row).tags->IsValid() && reportError) {
        mmErrorDialogs::ToolTip4Object(m_splits_widgets.at(row).tags, _t("Invalid value"), _t("Tags"), wxICON_ERROR);
        return false;
    }

    if (reportError &&
        m_splits_widgets.at(row).category->GetValue().empty() &&
        m_splits_widgets.at(row).amount->GetValue().empty() &&
        m_splits_widgets.at(row).tags->GetTagIDs().empty() &&
        m_splits.at(row).m_notes.IsEmpty())
        return true;

    double amount = 0.0;

    // Validate category and amount
    if (reportError && !m_splits_widgets.at(row).category->mmIsValid()) {
        mmErrorDialogs::InvalidCategory(m_splits_widgets.at(row).category);
        return false;
    }

    bool rc = m_splits_widgets.at(row).amount->Calculate();
    if (reportError && !rc) {
        mmErrorDialogs::ToolTip4Object(m_splits_widgets.at(row).amount,
                            _t("Please enter a valid monetary amount"), _t("Invalid Value"));
        return false;
    }

    m_splits_widgets.at(row).amount->GetDouble(amount);

    m_splits.at(row).m_category_id = m_splits_widgets.at(row).category->mmGetCategoryId();
    m_splits.at(row).m_amount      = amount;
    m_splits.at(row).m_tag_id_a    = m_splits_widgets.at(row).tags->GetTagIDs();
    return true;
}
