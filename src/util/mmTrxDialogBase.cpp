/************************************************************************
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
 **************************************************************************/

#include "mmTrxDialogBase.h"

#include "base/_constants.h"
#include "util/_primitive.h"
#include "util/mmImage.h"
#include "model/SettingModel.h"

#include "dialog/AttachmentDialog.h"
#include "dialog/SplitDialog.h"

#include "manager/CategoryManager.h"

#include "import_export/webapp.h"


wxIMPLEMENT_DYNAMIC_CLASS(mmTrxDialogBase, wxDialog);


enum
{
    ID_CHECK_SHOW_ACCOUNT = wxID_HIGHEST + 1,
    ID_CHECK_SHOW_TYPE,
    ID_CHECK_SHOW_TYPE_EXTENDED,
    ID_CHECK_SHOW_TAGS,
    ID_CHECK_SHOW_STATUS,
    ID_CHECK_SHOW_NUMBER,
    ID_CHECK_SHOW_NOTES,
    ID_CHECK_SHOW_FREQ_NOTES,
    ID_CHECK_SHOW_COLOR,
    ID_CHECK_SHOW_ATTACHMENTS,
    ID_CHECK_AMOUNT_LAST,
    ID_EXTEND_CUSTOM_FIELDS,
    ID_QUICK_TABS,
    ID_DEFAULT
};

// -- constructor
mmTrxDialogBase::mmTrxDialogBase( )
{
}

mmTrxDialogBase::mmTrxDialogBase(wxDialog* parent):
    wxDialog(),
    m_parent(parent)
{
    wxArrayString as = SettingModel::instance().getArrayString("TRANSACTION_DLG_SETTINGS");
    if (!wxArrayString2BoolArray(as, m_settings)) {
        setSettingDefault();
    }
}

mmTrxDialogBase::~mmTrxDialogBase()
{
    wxArrayString as = boolArray2wxArrayString(m_settings);
    SettingModel::instance().saveArrayString("TRANSACTION_DLG_SETTINGS", as);
}

 // -- public methods

wxSizer* mmTrxDialogBase::CreateControls(TrxBaseData* baseDataPtr)
{
    w_parentBox = new wxStaticBox(m_parent, wxID_ANY, _t("Transaction Details"));
    m_parentSizer = new wxStaticBoxSizer(w_parentBox, wxVERTICAL);

    m_baseData_p = baseDataPtr;

    wxFlexGridSizer* flex_sizer = new wxFlexGridSizer(0, 3, 0, 0);
    flex_sizer->AddGrowableCol(1, 0);
    m_parentSizer->Add(flex_sizer, wxSizerFlags(g_flagsV).Expand());

    wxFont bold = this->GetFont().Bold();


    // Date -------------------------------------------
    wxStaticText* name_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Date"));
    flex_sizer->Add(name_label, g_flagsH);
    name_label->SetFont(bold);

    w_date_picker = new mmDatePicker(w_parentBox, ID_DIALOG_TRANS_BUTTONDATE);
    flex_sizer->Add(w_date_picker->mmGetLayout());

    w_today = new wxBitmapButton(
        w_parentBox,
        ID_DIALOG_TRANS_TODAY,
        mmImage::bitmapBundle(mmImage::png::ACC_CLOCK, mmImage::bitmapButtonSize)
    );
    w_today->Bind(wxEVT_BUTTON, &mmTrxDialogBase::onToday, this);

    flex_sizer->Add(w_today, g_flagsH);


    // Type --------------------------------------------
    w_type_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Type"));
    w_type_label->SetFont(bold);
    w_type_choice = new wxChoice(w_parentBox, ID_DIALOG_TRANS_TYPE);
    w_type_choice->Bind(wxEVT_CHOICE, &mmTrxDialogBase::onTransTypeChanged, this);

    std::size_t account_c = AccountModel::instance().find_count();
    for (int i = 0; i < TrxType::size; ++i) {
        if (i == TrxType::e_transfer && account_c < 2)
            break;
        wxString type_name = TrxType(i).name();
        w_type_choice->Append(
            wxGetTranslation(type_name),
            new wxStringClientData(type_name)
        );
    }

    w_advanced_cb = new wxCheckBox(w_parentBox,
        ID_DIALOG_TRANS_ADVANCED_CHECKBOX,
        _t("&Advanced"),
        wxDefaultPosition, wxDefaultSize, wxCHK_2STATE
    );
    w_advanced_cb->Bind(wxEVT_CHECKBOX, &mmTrxDialogBase::onTransTypeChanged, this);

    wxBoxSizer* typeSizer = new wxBoxSizer(wxHORIZONTAL);
    typeSizer->Add(w_type_choice, wxSizerFlags().Align(wxALIGN_LEFT | wxEXPAND).Border(wxALL, 5).Proportion(5));
    typeSizer->AddStretchSpacer(1);
    typeSizer->Add(w_advanced_cb, g_flagsH);

    flex_sizer->Add(w_type_label, g_flagsH);
    flex_sizer->Add(typeSizer, wxSizerFlags(g_flagsExpand).Border(0));
    flex_sizer->AddSpacer(1);


    // Amount Fields (1st option) -----------------------------------
    if (!m_settings[SETTING_SHOW_AMOUNT_LAST]) {
        addAmountControls(flex_sizer);
    }


    // Account ---------------------------------------------
    w_account_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Account"));
    w_account_label->SetFont(bold);

    w_account_text = new mmComboBoxAccount(w_parentBox, mmID_ACCOUNTNAME,
        wxDefaultSize,
        m_baseData_p->m_account_id
    );
    w_account_text->Bind(wxEVT_COMBOBOX, &mmTrxDialogBase::onAccountUpdated, this);
    w_account_text->SetMinSize(w_account_text->GetSize());

    w_invert_btn = new wxBitmapButton(
        w_parentBox,
        wxID_ANY,
        mmImage::bitmapBundle(mmImage::png::UPDATE, mmImage::bitmapButtonSize)
    );
    w_invert_btn->Bind(wxEVT_BUTTON, &mmTrxDialogBase::onSwitch, this);

    flex_sizer->Add(w_account_label, g_flagsH);
    flex_sizer->Add(w_account_text, g_flagsExpand);
    flex_sizer->Add(w_invert_btn, g_flagsH);


    // To Account ------------------------------------------------
    w_to_account_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("To"));
    w_to_account_label->SetFont(bold);
    flex_sizer->Add(w_to_account_label, g_flagsH);
    w_to_account_text = new mmComboBoxAccount(w_parentBox, mmID_TOACCOUNTNAME,
        wxDefaultSize,
        m_baseData_p->m_to_account_id_n
    );
    w_to_account_text->Bind(wxEVT_COMBOBOX, &mmTrxDialogBase::onToAccountUpdated, this);
    w_to_account_text->SetMinSize(w_to_account_text->GetSize());
    flex_sizer->Add(w_to_account_text, g_flagsExpand);
    flex_sizer->AddSpacer(1);


    // Payee ---------------------------------------------
    w_payee_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Payee"));
    w_payee_label->SetFont(bold);

    w_payee_text = new mmComboBoxPayee(w_parentBox, ID_DIALOG_PAYEE,
        wxDefaultSize,
        m_baseData_p->m_payee_id_n,
        true
    );
    w_payee_text->Bind(wxEVT_TEXT, &mmTrxDialogBase::onPayeeTextChanged, this);
    w_payee_text->SetMinSize(w_payee_text->GetSize());

    flex_sizer->Add(w_payee_label, g_flagsH);
    flex_sizer->Add(w_payee_text, g_flagsExpand);
    flex_sizer->AddSpacer(1);


    // Category -------------------------------------------------
    w_cat_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Category"));
    w_cat_label->SetFont(bold);
    w_cat_text = new mmComboBoxCategory(
        w_parentBox,
        mmID_CATEGORY,
        wxDefaultSize,
        m_baseData_p->m_category_id_n,
        true
    );
    w_cat_text->SetMinSize(w_cat_text->GetSize());

    w_split_btn = new wxBitmapButton(
        w_parentBox,
        mmID_CATEGORY_SPLIT,
        mmImage::bitmapBundle(mmImage::png::NEW_TRX, mmImage::bitmapButtonSize)
    );
    w_split_btn->Bind(wxEVT_BUTTON, &mmTrxDialogBase::onSplitCategories, this);

    flex_sizer->Add(w_cat_label, g_flagsH);
    flex_sizer->Add(w_cat_text, g_flagsExpand);
    flex_sizer->Add(w_split_btn, g_flagsH);


    // Amount Fields (2nd option) -----------------------------------
    if (m_settings[SETTING_SHOW_AMOUNT_LAST]) {
        addAmountControls(flex_sizer);
    }


    // Tags  ---------------------------------------------
    w_tag_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Tags"));
    w_tag_text = new mmTagTextCtrl(w_parentBox, ID_DIALOG_TRANS_TAGS, false);
    w_tag_text->SetCanFocus(false);  // prevents mmTagTextCtrl from interfering with dialog tab mechanism

    flex_sizer->Add(w_tag_label, g_flagsH);
    flex_sizer->Add(w_tag_text, g_flagsExpand);
    flex_sizer->AddSpacer(1);


    // Status --------------------------------------------
    w_status_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Status"));
    w_status_choice = new wxChoice(w_parentBox, ID_DIALOG_TRANS_STATUS);

    for (int i = 0; i < TrxStatus::size; ++i) {
        wxString status_name = TrxStatus(i).name();
        w_status_choice->Append(
            wxGetTranslation(status_name),
            new wxStringClientData(status_name)
        );
    }

    flex_sizer->Add(w_status_label, g_flagsH);
    flex_sizer->Add(w_status_choice, g_flagsExpand);
    flex_sizer->AddSpacer(1);


    // Number ---------------------------------------------
    w_number_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Number"));
    w_number_text = new wxTextCtrl(w_parentBox, ID_DIALOG_TRANS_TEXTNUMBER);

    w_auto_btn = new wxBitmapButton(
        w_parentBox,
        ID_DIALOG_TRANS_BUTTONTRANSNUM,
        mmImage::bitmapBundle(mmImage::png::TRXNUM, mmImage::bitmapButtonSize)
    );
    w_auto_btn->Bind(wxEVT_BUTTON, &mmTrxDialogBase::onAutoTransNum, this);

    flex_sizer->Add(w_number_label, g_flagsH);
    flex_sizer->Add(w_number_text, g_flagsExpand);
    flex_sizer->Add(w_auto_btn, g_flagsH);


    // Frequently Used Notes ---------------------------------------------
    w_freq_notes_btn = new wxButton(
        w_parentBox,
        wxID_ANY,
        "",
        wxDefaultPosition,
        w_auto_btn->GetSize()
    );
    w_freq_notes_btn->Bind(wxEVT_BUTTON, &mmTrxDialogBase::onFrequentUsedNotes, this);


    // Colors ---------------------------------------------
    w_color_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Color"));
    w_color_btn = new mmColorButton(w_parentBox, wxID_ANY, w_auto_btn->GetSize());


    // Attachments ---------------------------------------------
    w_attachment_btn = new wxBitmapButton(w_parentBox, wxID_ANY,
        mmImage::bitmapBundle(mmImage::png::CLIP, mmImage::bitmapButtonSize)
    );
    w_attachment_btn->Bind(wxEVT_BUTTON, &mmTrxDialogBase::onAttachments, this);


    // Now display the Frequently Used Notes, Colour, Attachment buttons
    w_notes_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Notes"));
    wxBoxSizer* notes_sizer = new wxBoxSizer(wxHORIZONTAL);
    notes_sizer->Add(w_notes_label, g_flagsH);
    notes_sizer->Add(w_freq_notes_btn, g_flagsH);

    flex_sizer->Add(notes_sizer);

    wxBoxSizer* RightAlign_sizer = new wxBoxSizer(wxHORIZONTAL);
    flex_sizer->Add(RightAlign_sizer, wxSizerFlags(g_flagsH).Align(wxALIGN_RIGHT));
    RightAlign_sizer->Add(w_color_label, g_flagsH);
    RightAlign_sizer->Add(w_color_btn, wxSizerFlags());
    flex_sizer->Add(w_attachment_btn, g_flagsH);


    // Notes ---------------------------------------------
    w_notes_text = new wxTextCtrl(w_parentBox,
        ID_DIALOG_TRANS_TEXTNOTES,
        "",
        wxDefaultPosition, wxSize(-1, w_date_picker->GetSize().GetHeight() * 5),
        wxTE_MULTILINE
    );
    m_parentSizer->Add(
        w_notes_text,
        wxSizerFlags(g_flagsExpand).Border(wxLEFT | wxRIGHT | wxBOTTOM, 10)
    );

    // Global:
    m_parent->Bind(wxEVT_CHAR_HOOK, &mmTrxDialogBase::onCharHook, this);  // for  tab control

    setStaticTooltips();

    return m_parentSizer;
}

void mmTrxDialogBase::DataToControls(MODE mode, wxDateTime sdate)
{
    m_mode = mode;

    // Date
    if (sdate.IsValid()) {
        w_date_picker->setValue(sdate);
    }
    else {
        wxDateTime trx_date = m_baseData_p->m_datetime.dateTime(PrefModel::instance().getUseTransDateTime());
        w_date_picker->setValue(trx_date);
    }

    // Status
    bool useOriginalState = (
        is_new() || is_edit() ||
        SettingModel::instance().getBool(INIDB_USE_ORG_STATE_DUPLICATE_PASTE, false)
    );
    TrxStatus status = useOriginalState ? m_baseData_p->m_status : PrefModel::instance().getTrxStatus();
    w_status_choice->SetSelection(status.id());

    // Color
    w_color_btn->SetColor(m_baseData_p->m_color.GetValue());

    // Notes & Transaction Number
    w_number_text->SetValue(m_baseData_p->m_number);
    w_notes_text->SetValue(m_baseData_p->m_notes);

    // Type
    w_type_choice->SetSelection(m_baseData_p->m_type.id());

    // Account
    const AccountData* acc_n = AccountModel::instance().get_idN_data_n(m_baseData_p->m_account_id);
    if (acc_n) {
        w_account_text->ChangeValue(acc_n->m_name);
        w_amount_text->SetCurrency(CurrencyModel::instance().get_idN_data_n(acc_n->m_currency_id));
    }
    else
        m_forceAccount = true;
    const AccountData* to_acc_n = AccountModel::instance().get_idN_data_n(m_baseData_p->m_to_account_id_n);
    if (to_acc_n) {
        w_to_account_text->ChangeValue(to_acc_n->m_name);
        w_to_amount_text->SetCurrency(CurrencyModel::instance().get_idN_data_n(to_acc_n->m_currency_id));
    }

    // Advanced
    bool advanced = m_baseData_p->is_transfer() &&
        m_baseData_p->m_amount != m_baseData_p->m_to_amount;
    w_advanced_cb->SetValue(advanced);

    // Amount
    //if (!is_new())
    if (m_baseData_p->m_amount != 0)
        w_amount_text->SetValue(m_baseData_p->m_amount);

    // To-Amount
    if (advanced)
        w_to_amount_text->SetValue(m_baseData_p->m_to_amount);
    else
        w_to_amount_text->ChangeValue("");

    // Payee
    setPayee();

    w_to_account_text->mmSetId(m_baseData_p->m_to_account_id_n);

    // Frequent Notes
    TrxModel::instance().getFrequentUsedNotes(m_freq_notes_a, m_baseData_p->m_account_id);
    w_freq_notes_btn->Enable(!m_freq_notes_a.empty());

    // Category
    setCategoryLabel();
}

// Deterministic initial focus for a new transaction (see Options > Transactions)
void mmTrxDialogBase::SetInitialFocus()
{
    auto usable = [](wxWindow* w) { return w && w->IsShown() && w->IsEnabled(); };

    wxWindow* target = nullptr;
    switch (PrefModel::instance().getTransInitialFocus()) {
        case PrefModel::FOCUS_AMOUNT:
            target = w_amount_text;
            break;
        case PrefModel::FOCUS_PAYEE:
            // a transfer has no payee field: fall back to the first field
            if (!m_baseData_p->is_transfer())
                target = w_payee_text;
            break;
        default:
            break;
    }

    if (!usable(target))
        target = m_focus_seq_a.empty() ? nullptr : m_focus_seq_a.front().window;
    if (usable(target))
        target->SetFocus();
}

void mmTrxDialogBase::ReInitNew()
{
    m_split_a.clear();  // reset splits of the previously saved transaction
    w_amount_text->ChangeValue("");
    w_payee_text->ChangeValue("");
}

void mmTrxDialogBase::SetControlState(bool accountChanged)
{
    // Title:
    w_parentBox->SetLabel(m_settings[SETTING_SHOW_TYPE] ? _t("Transaction Details") : m_baseData_p->m_type.name());

    // Type:
    w_type_label->Show(m_settings[SETTING_SHOW_TYPE] || (m_baseData_p->is_transfer() && m_settings[SETTING_SHOW_EXTENDED_TYPE]));
    w_type_choice->Show(m_settings[SETTING_SHOW_TYPE]);

    if (accountChanged)
        w_advanced_cb->SetValue(w_amount_text->GetCurrencyID() != w_to_amount_text->GetCurrencyID());
    w_advanced_cb->Show(m_baseData_p->is_transfer() && m_settings[SETTING_SHOW_EXTENDED_TYPE]);

    // Account:
    switch (m_baseData_p->m_type.id())
    {
        case TrxType::e_transfer: {
            w_account_label->SetLabelText(_t("From"));
            w_payee_label->SetLabelText(_t("To"));
            break;
        };
        case TrxType::e_deposit: {
            w_account_label->SetLabelText(_t("Account"));
            w_payee_label->SetLabelText(_t("From"));
            break;
        };
        default: {
            w_account_label->SetLabelText(_t("Account"));
            w_payee_label->SetLabelText(_t("Payee"));
        }
    }

    w_account_label->Show(m_settings[SETTING_SHOW_ACCOUNT] || m_forceAccount);
    w_account_text->Show(m_settings[SETTING_SHOW_ACCOUNT] || m_forceAccount);

    w_to_account_label->Show(m_baseData_p->is_transfer());
    w_to_amount_text->Show(m_baseData_p->is_transfer() && w_advanced_cb->IsChecked());
    w_to_account_text->Show(m_baseData_p->is_transfer());
    w_invert_btn->Show(m_baseData_p->is_transfer() && (m_settings[SETTING_SHOW_ACCOUNT] || m_forceAccount));

    // Payee:
    w_payee_label->Show(!m_baseData_p->is_transfer());
    w_payee_text->Show(!m_baseData_p->is_transfer());

    // Tags:
    w_tag_label->Show(m_settings[SETTING_SHOW_TAGS]);
    w_tag_text->Show(m_settings[SETTING_SHOW_TAGS]);

    // Status:
    w_status_label->Show(m_settings[SETTING_SHOW_STATUS]);
    w_status_choice->Show(m_settings[SETTING_SHOW_STATUS]);

    // Number:
    w_number_label->Show(m_settings[SETTING_SHOW_NUMBER]);
    w_number_text->Show(m_settings[SETTING_SHOW_NUMBER]);
    w_auto_btn->Show(m_settings[SETTING_SHOW_NUMBER]);

    // Notes:
    w_notes_label->Show(m_settings[SETTING_SHOW_NOTES]);
    w_freq_notes_btn->Show(m_settings[SETTING_SHOW_NOTES] && m_settings[SETTING_SHOW_FREQ_NOTES]);
    w_notes_text->Show(m_settings[SETTING_SHOW_NOTES]);

    // Color:
    w_color_label->Show(m_settings[SETTING_SHOW_COLOR]);
    w_color_btn->Show(m_settings[SETTING_SHOW_COLOR]);

    // Attachment:
    w_attachment_btn->Show(m_settings[SETTING_SHOW_ATTACHMENTS]);

    m_parentSizer->Layout();

    bool has_split = !m_split_a.empty();
    w_amount_text->Enable(!has_split);
    w_calc_btn->Enable(!has_split);
    w_cat_text->Enable(!has_split);
    w_split_btn->Enable(!m_baseData_p->is_transfer());

    createFocusSequence();

    setDynamicTooltips();

    //DumpWindowTree(m_parent);
}

void mmTrxDialogBase::DisableAll()
{
    w_date_picker->Enable(false);
    w_today->Enable(false);
    w_type_choice->Enable(false);
    w_account_text->Enable(false);
    w_status_choice->Enable(false);
    w_amount_text->Enable(false);
    w_calc_btn->Enable(false);
    w_to_account_text->Enable(false);
    w_to_amount_text->Enable(false);
    w_advanced_cb->Enable(false);
    w_payee_text->Enable(false);
    w_cat_text->Enable(false);
    w_tag_text->Enable(false);
    w_split_btn->Enable(false);
    w_auto_btn->Enable(false);
    w_number_text->Enable(false);
    w_notes_text->Enable(false);
    w_color_btn->Enable(false);
    w_attachment_btn->Enable(false);
    w_freq_notes_btn->Enable(false);
}

//! Updates the data structure with the current data from the controls
bool mmTrxDialogBase::ControlStateToData(bool isEdit)
{
    if (!validateData(isEdit)) {
        return false;
    }

    m_baseData_p->m_category_id_n = w_cat_text->mmGetCategoryId();

    const PayeeData* payee_n;
    if (m_addNewPayeeFlag) {
        PayeeData new_payee_d = PayeeData();
        new_payee_d.m_name = w_payee_text->GetValue();
        wxMessageDialog msgDlgCat(this,
            wxString::Format(_t("Should the selected category \n\n'%s'\n\n be used as standard category for payee '%s' ?"), w_cat_text->GetValue(), w_payee_text->GetValue()),
            _t("Set standard category"),
            wxYES_NO | wxICON_QUESTION
        );
        if (msgDlgCat.ShowModal() == wxID_YES) {
            new_payee_d.m_category_id_n = m_baseData_p->m_category_id_n;
        }
        PayeeModel::instance().add_data_n(new_payee_d);
        mmWebApp::uploadPayee();

        payee_n = PayeeModel::instance().get_idN_data_n(new_payee_d.m_id);

        m_addNewPayeeFlag = false;
    }
    else {
        payee_n = PayeeModel::instance().get_name_data_n(w_payee_text->GetValue());
    }

    m_baseData_p->m_account_id = w_account_text->mmGetId();
    m_baseData_p->m_notes = w_notes_text->GetValue();
    m_baseData_p->m_number = w_number_text->GetValue();
    m_baseData_p->m_datetime = mmDateTime(w_date_picker->GetValue());

    wxStringClientData* status_obj = static_cast<wxStringClientData*>(
        w_status_choice->GetClientObject(w_status_choice->GetSelection())
    );
    if (status_obj) {
        m_baseData_p->m_status = TrxStatus(status_obj->GetData());
    }

    int color_id = w_color_btn->GetColorId();
    m_baseData_p->m_color = color_id > 0 && color_id < 8 ? color_id : -1;

    if (!w_advanced_cb->IsEnabled() && w_advanced_cb->IsChecked())
        m_baseData_p->m_to_amount = m_baseData_p->m_amount;

    if (m_baseData_p->is_transfer()) {
        m_baseData_p->m_payee_id_n = -1;
        if (!w_advanced_cb->IsChecked())
            m_baseData_p->m_to_amount = m_baseData_p->m_amount;
    }
    else  {
        m_baseData_p->m_to_amount = m_baseData_p->m_amount;
        m_baseData_p->m_payee_id_n = payee_n->m_id;

        if (PrefModel::instance().getTransCategoryNone() == PrefModel::LASTUSED &&
            CategoryModel::instance().get_id_active(m_baseData_p->m_category_id_n)
        ) {
            PayeeData payee_d = *payee_n;
            payee_d.m_category_id_n = m_baseData_p->m_category_id_n;
            PayeeModel::instance().save_data_n(payee_d);
            mmWebApp::uploadPayee();
        }
    }

    return true;
}

int  mmTrxDialogBase::GetMinSize()
{
    int minWidth = std::max(
        w_payee_text->GetSizeFromText(w_payee_text->GetValue()).GetWidth() -
            2 * w_payee_text->GetMinWidth(),
        w_cat_text->GetSizeFromText(w_cat_text->GetValue()).GetWidth() -
            2 * w_cat_text->GetMinWidth()
    );
    return  minWidth > 0 ? minWidth : 0;
}

void mmTrxDialogBase::SaveSplitData(int64 trx_id, bool isSched)
{
    SchedSplitModel::DataA new_qp_a;
    TrxSplitModel::DataA new_tp_a;

    if (isSched) {
        for (const auto& split_d : m_split_a) {
            SchedSplitData new_qp_d = SchedSplitData();
            new_qp_d.m_category_id = split_d.m_category_id;
            new_qp_d.m_amount      = split_d.m_amount;
            new_qp_d.m_notes       = split_d.m_notes;
            new_qp_a.push_back(new_qp_d);
        }
        SchedSplitModel::instance().update(trx_id, new_qp_a);
    }
    else {
        for (auto& split_d : m_split_a) {
            TrxSplitData new_tp_d = TrxSplitData();
            new_tp_d.m_trx_id      = trx_id;
            new_tp_d.m_category_id = split_d.m_category_id;
            new_tp_d.m_amount      = split_d.m_amount;
            new_tp_d.m_notes       = split_d.m_notes;
            new_tp_a.push_back(new_tp_d);
        }
        TrxSplitModel::instance().update_trx(trx_id, new_tp_a);
    }

    // Save split tags
    RefTypeN reftype = isSched ? SchedSplitModel::s_ref_type : TrxSplitModel::s_ref_type;
    for (size_t i = 0; i < m_split_a.size(); i++) {
        TagLinkModel::DataA new_tp_gl_a;
        for (const auto& tag_id : m_split_a.at(i).m_tag_id_a) {
            TagLinkData new_gl_d = TagLinkData();
            new_gl_d.m_tag_id   = tag_id;
            new_gl_d.m_ref_type = reftype;
            new_gl_d.m_ref_id   = isSched ? new_qp_a.at(i).m_id : new_tp_a.at(i).m_id;
            new_tp_gl_a.push_back(new_gl_d);
        }
        TagLinkModel::instance().update(
            reftype,
            isSched ? new_qp_a.at(i).m_id : new_tp_a.at(i).m_id,
            new_tp_gl_a
        );
    }
}

void mmTrxDialogBase::SaveTagData(RefTypeN reftype, int64 id)
{
    // Save base transaction tags
    TagLinkModel::DataA new_gl_a;
    for (const auto& tag_id : w_tag_text->GetTagIDs()) {
        TagLinkData new_gl_d = TagLinkData();
        new_gl_d.m_tag_id   = tag_id;
        new_gl_d.m_ref_type = SchedModel::s_ref_type;
        new_gl_d.m_ref_id   = ID_DIALOG_TRANS_ADVANCED_CHECKBOX;
        new_gl_a.push_back(new_gl_d);
    }
    TagLinkModel::instance().update(
        reftype,
        id,
        new_gl_a
    );
}

void mmTrxDialogBase::ShowSettings()
{
    wxMenu* menu = new wxMenu;

    auto addCheckedItem = [&](int id, const wxString txt, bool state) {
        wxMenuItem* item = menu->AppendCheckItem(id, txt);
        item->Check(state);
    };

    menu->AppendSeparator();
    addCheckedItem(ID_CHECK_SHOW_TYPE,          _tu("Show type selection"),             m_settings[SETTING_SHOW_TYPE]);
    addCheckedItem(ID_CHECK_SHOW_TYPE_EXTENDED, _tu("Show extended type checkbox"),     m_settings[SETTING_SHOW_EXTENDED_TYPE]);
    addCheckedItem(ID_CHECK_SHOW_ACCOUNT,       _tu("Show own account"),                m_settings[SETTING_SHOW_ACCOUNT]);
    addCheckedItem(ID_CHECK_SHOW_TAGS,          _tu("Show tag selection"),              m_settings[SETTING_SHOW_TAGS]);
    addCheckedItem(ID_CHECK_SHOW_STATUS,        _tu("Show status selection"),           m_settings[SETTING_SHOW_STATUS]);
    addCheckedItem(ID_CHECK_SHOW_NUMBER,        _tu("Show number selection"),           m_settings[SETTING_SHOW_NUMBER]);
    addCheckedItem(ID_CHECK_SHOW_NOTES,         _tu("Show notes"),                      m_settings[SETTING_SHOW_NOTES]);
    addCheckedItem(ID_CHECK_SHOW_FREQ_NOTES,    _tu("Show frequently used notes"),      m_settings[SETTING_SHOW_FREQ_NOTES]);
    addCheckedItem(ID_CHECK_SHOW_COLOR,         _tu("Show color selection"),            m_settings[SETTING_SHOW_COLOR]);
    addCheckedItem(ID_CHECK_SHOW_ATTACHMENTS,   _tu("Show attachment selection"),       m_settings[SETTING_SHOW_ATTACHMENTS]);
    menu->AppendSeparator();
    addCheckedItem(ID_CHECK_AMOUNT_LAST,        _tu("&Show amount last"),               m_settings[SETTING_SHOW_AMOUNT_LAST]);
    addCheckedItem(ID_EXTEND_CUSTOM_FIELDS,     _tu("Always extend custom fields"),     SettingModel::instance().getBool("TRANSACTION_DLG_EXTEND_CUSTOM_FIELDS", false));
    menu->AppendSeparator();
    menu->Append(ID_DEFAULT, _tu("Set to default"));

    menu->Bind(wxEVT_MENU, &mmTrxDialogBase::onSettingMenuChecked,  this, ID_CHECK_SHOW_ACCOUNT, ID_CHECK_SHOW_ATTACHMENTS);
    menu->Bind(wxEVT_MENU, &mmTrxDialogBase::onSettingMenuChecked,  this, ID_CHECK_AMOUNT_LAST);
    menu->Bind(wxEVT_MENU, &mmTrxDialogBase::onSettingMenuCustom,   this, ID_EXTEND_CUSTOM_FIELDS);
    menu->Bind(wxEVT_MENU, &mmTrxDialogBase::onSettingMenuDefault,  this, ID_DEFAULT);

    m_parent->PopupMenu(menu);
    delete menu;
}

// ------------------------------------------------------------
// Event functions

void mmTrxDialogBase::onCalculator(wxCommandEvent& WXUNUSED(event))
{
    w_calc_popup->setTarget(w_calc_text);
    w_calc_popup->Popup();
}

void mmTrxDialogBase::onSwitch(wxCommandEvent& WXUNUSED(event))
{
    wxString temp = w_to_account_text->GetValue();
    w_to_account_text->ChangeValue(w_account_text->GetValue());
    w_account_text->ChangeValue(temp);
}

void mmTrxDialogBase::onToday(wxCommandEvent& WXUNUSED(event))
{
    w_date_picker->setValue(wxDateTime::Today());
}

void mmTrxDialogBase::onAutoTransNum(wxCommandEvent& WXUNUSED(event))
{
    mmDate date = m_baseData_p->m_date();
    date.subDateSpan(wxDateSpan::Months(12));
    double next_number = 0, temp_num;
    for (const auto& trx_d : TrxModel::instance().find_data_a(
        TrxModel::WHERE_DATE(OP_GE, date),
        TrxCol::WHERE_ACCOUNTID(OP_EQ, m_baseData_p->m_account_id),
        TrxCol::WHERE_TRANSACTIONNUMBER(OP_NEN, "")
    )) {
        if (!trx_d.m_number.IsNumber())
            continue;
        if (trx_d.m_number.ToDouble(&temp_num) && temp_num > next_number)
            next_number = temp_num;
    }

    next_number++;
    w_number_text->SetValue(wxString::FromDouble(next_number, 0));
}

void mmTrxDialogBase::onFrequentUsedNotes(wxCommandEvent& WXUNUSED(event))
{
    if (m_freq_notes_a.empty())
        return;

    wxMenu* menu = new wxMenu;
    int id = wxID_HIGHEST;

    for (const auto& entry : m_freq_notes_a) {
        wxString label = entry.Mid(0, 36) + (entry.size() > 36 ? "..." : "");
        label.Replace("\n", " ");
        menu->Append(++id, label);
    }
    menu->Bind(wxEVT_COMMAND_MENU_SELECTED, &mmTrxDialogBase::onNoteSelected, this);
    w_freq_notes_btn->PopupMenu(menu);
    delete menu;
}

void mmTrxDialogBase::onNoteSelected(wxCommandEvent& event)
{
    int i = event.GetId() - wxID_HIGHEST;
    if (i > 0 && static_cast<size_t>(i) <= m_freq_notes_a.size()) {
        if (!w_notes_text->GetValue().EndsWith("\n") && !w_notes_text->GetValue().empty())
            w_notes_text->AppendText("\n");
        w_notes_text->AppendText(m_freq_notes_a[i - 1]);
    }
}

void mmTrxDialogBase::onAttachments(wxCommandEvent& WXUNUSED(event))
{
    AttachmentDialog dlg(m_parent, TrxModel::s_ref_type, m_baseData_p->m_id);
    dlg.ShowModal();
}

void mmTrxDialogBase::onTransTypeChanged(wxCommandEvent& WXUNUSED(event))
{
    m_baseData_p->m_type = TrxType(w_type_choice->GetSelection());
    SetControlState();
}

void mmTrxDialogBase::onSplitCategories(wxCommandEvent& WXUNUSED(event))
{
    bool noPrevSplit = m_split_a.empty();
    if (noPrevSplit) {
        Split split_d;
        split_d.m_amount = m_baseData_p->m_amount;
        if (w_cat_text->mmIsValid())
            split_d.m_category_id = w_cat_text->mmGetCategoryId();
        m_split_a.push_back(split_d);
    }

    SplitDialog dlg(m_parent, m_split_a, m_baseData_p->m_account_id);
    if (dlg.ShowModal() == wxID_OK) {
        m_split_a = dlg.mmGetResult();

        if (m_split_a.size() == 1) {
            m_baseData_p->m_category_id_n = m_split_a[0].m_category_id;
            m_baseData_p->m_amount = m_split_a[0].m_amount;
            m_split_a.clear();
        }
        else {
            m_baseData_p->m_amount = TrxSplitModel::instance().get_total(m_split_a);
            m_baseData_p->m_category_id_n = -1;
            if (w_type_choice->GetSelection() == TrxType::e_transfer &&
                m_baseData_p->m_amount < 0
            ) {
                m_baseData_p->m_amount = -m_baseData_p->m_amount;
            }
        }
        w_amount_text->SetValue(m_baseData_p->m_amount);

        setCategoryLabel();
        moveFocus(w_split_btn->GetId());
        SetControlState();
    }
    else {
        if (noPrevSplit)
            m_split_a.clear();
        moveFocus(w_split_btn->GetId(), true);
    }

    w_tag_text->Reinitialize();

    createFocusSequence();
}

void mmTrxDialogBase::onPayeeTextChanged(wxCommandEvent& event)
{
    m_checkPayee_b = true;
    m_addNewPayeeFlag = false;
    const PayeeData* payee_n = PayeeModel::instance().get_name_data_n(w_payee_text->GetValue());
    if (payee_n) {
        setCategoryForPayee(payee_n);
    }
    event.Skip();
}

void mmTrxDialogBase::onAccountUpdated(wxCommandEvent& WXUNUSED(event))
{
   setAccountTextData(w_account_text, w_amount_text, m_baseData_p->m_account_id);
   SetControlState(true);
}

void mmTrxDialogBase::onToAccountUpdated(wxCommandEvent& WXUNUSED(event))
{
    setAccountTextData(w_to_account_text, w_to_amount_text, m_baseData_p->m_to_account_id_n);
    SetControlState(true);
}

void mmTrxDialogBase::setAccountTextData(mmComboBoxAccount* accountCtrl, mmTextCtrl* amountCtrl, int64& accountid)
{
    auto setCurrency = [](int64 accId, auto* amountText) {
        const CurrencyData* currency = nullptr;

        if (const auto* account = AccountModel::instance().get_idN_data_n(accId)) {
            currency = CurrencyModel::instance().get_idN_data_n(
                account->m_currency_id
            );
        }
        amountText->SetCurrency(currency);
    };
    int64 account_id = accountCtrl->mmGetId();
    const AccountData* account_n = AccountModel::instance().get_idN_data_n(
        account_id
    );
    if (!account_n)
        return;

    setCurrency(account_id, amountCtrl);
    if (amountCtrl->Calculate()) {
        amountCtrl->GetDouble(m_baseData_p->m_amount);
    }

    accountid = account_id;
}

void mmTrxDialogBase::onAmountSetFocus(wxFocusEvent& event)
{
    w_calc_text = static_cast<mmTextCtrl*>(event.GetEventObject());
    event.Skip();
}

void mmTrxDialogBase::onSettingMenuChecked(wxCommandEvent& event)
{
    m_settings[event.GetId() - wxID_HIGHEST - 1] = event.IsChecked();
    if (event.GetId() == ID_CHECK_SHOW_TYPE) {
        SettingModel::instance().saveBool("TRANSACTION_DLG_SHOW_TYPE", event.IsChecked());
    }
    else if (event.GetId() == ID_CHECK_AMOUNT_LAST)
        showReOpenHint();

    SetControlState();
}

void mmTrxDialogBase::onSettingMenuDefault(wxCommandEvent& WXUNUSED(event))
{
    setSettingDefault();
    SetControlState();
}

void mmTrxDialogBase::onSettingMenuCustom(wxCommandEvent& event)
{
    SettingModel::instance().saveBool("TRANSACTION_DLG_EXTEND_CUSTOM_FIELDS", event.IsChecked());
    showReOpenHint();
}

void mmTrxDialogBase::onCharHook(wxKeyEvent& event)
{
    if (event.GetKeyCode() == WXK_TAB && !event.AltDown()) {
        if (moveFocus(event.GetId(), event.ShiftDown()))
            return;
    }
    event.Skip();
}

// ------------------------------------------------------------
// Private methods
void mmTrxDialogBase::addAmountControls(wxFlexGridSizer* flex_sizer)
{
    w_amount_text = new mmTextCtrl(
        w_parentBox,
        mmID_TEXTAMOUNT,
        "",
        wxDefaultPosition, wxDefaultSize,
        wxALIGN_RIGHT | wxTE_PROCESS_ENTER
    );
    w_amount_text->SetMinSize(w_amount_text->GetSize());
    w_amount_text->Bind(wxEVT_SET_FOCUS, &mmTrxDialogBase::onAmountSetFocus, this);

    w_to_amount_text = new mmTextCtrl(w_parentBox,
        mmID_TOTEXTAMOUNT,
        "",
        wxDefaultPosition, wxDefaultSize,
        wxALIGN_RIGHT | wxTE_PROCESS_ENTER
    );
    w_to_amount_text->SetMinSize(w_to_amount_text->GetSize());
    w_to_amount_text->Bind(wxEVT_SET_FOCUS, &mmTrxDialogBase::onAmountSetFocus, this);


    wxBoxSizer* amountSizer = new wxBoxSizer(wxHORIZONTAL);
    amountSizer->Add(w_amount_text, g_flagsExpand);
    amountSizer->Add(w_to_amount_text, g_flagsExpand);

    wxStaticText* amount_label = new wxStaticText(w_parentBox, wxID_STATIC, _t("Amount"));
    amount_label->SetFont(this->GetFont().Bold());

    w_calc_btn = new wxBitmapButton(
        w_parentBox,
        wxID_ANY,
        mmImage::bitmapBundle(mmImage::png::CALCULATOR, mmImage::bitmapButtonSize)
    );
    w_calc_btn->Bind(wxEVT_BUTTON, &mmTrxDialogBase::onCalculator, this);

    w_calc_text = w_amount_text;
    w_calc_popup = new mmCalcPopup(w_calc_btn, w_calc_text);

    flex_sizer->Add(amount_label, g_flagsH);
    flex_sizer->Add(amountSizer, wxSizerFlags(g_flagsExpand).Border(0));
    flex_sizer->Add(w_calc_btn, g_flagsH);
}

void mmTrxDialogBase::setPayee()
{
    if (!m_baseData_p->is_transfer()) {
        int64 account_id = w_account_text->mmGetId();
        const PayeeData* payee_n = nullptr;
        if (is_new() &&
            PrefModel::instance().getTransPayeeNone() == PrefModel::LASTUSED &&
            account_id != -1
        ) {
            for (const TrxData& trx_d : TrxModel::instance().find_data_a(
                TrxModel::WHERE_TYPE(OP_NE, TrxType(TrxType::e_transfer)),
                TrxCol::WHERE_ACCOUNTID(OP_EQ, account_id),
                TableClause::ORDERBY(TrxCol::NAME_TRANSID, true),
                TableClause::LIMIT(1)
            )) {
                payee_n = PayeeModel::instance().get_idN_data_n(trx_d.m_payee_id_n);
                if (payee_n)
                    w_payee_text->ChangeValue(payee_n->m_name);
                break;
            }
        }
        else if (is_new() &&
            PrefModel::instance().getTransPayeeNone() == PrefModel::UNUSED
        ) {
            payee_n = PayeeModel::instance().get_name_data_n(_t("Unknown"));
            if (!payee_n) {
                PayeeData new_payee_d = PayeeData();
                new_payee_d.m_name = _t("Unknown");
                PayeeModel::instance().add_data_n(new_payee_d);
                w_payee_text->mmDoReInitialize();
            }

            w_payee_text->ChangeValue(_t("Unknown"));
        }
        else {
            payee_n = PayeeModel::instance().get_idN_data_n(
                m_baseData_p->m_payee_id_n
            );
            if (payee_n)
                w_payee_text->ChangeValue(payee_n->m_name);
        }

        setCategoryForPayee(payee_n);
    }
}

void mmTrxDialogBase::setCategoryForPayee(const PayeeData* payee_n)
{
    // Only for new transactions.
    // If this is a Split Transaction, do not show category.
    if (!m_split_a.empty())
        return;

    if (!is_new()) {
        // The payee may have been deleted; keep the category of the transaction.
        if (!payee_n)
            return;

        const CategoryData* cat_n = CategoryModel::instance().get_idN_data_n(
             m_baseData_p->m_category_id_n
        );
        if (cat_n)
            w_cat_text->ChangeValue(CategoryModel::instance().get_id_fullname(
                payee_n->m_category_id_n
            ));
        else
            w_cat_text->ChangeValue("");
        return;
    }

    // If user does not want to use categories.
    if (PrefModel::instance().getTransCategoryNone() == PrefModel::UNUSED) {
        const CategoryData* cat_n = CategoryModel::instance().get_key_data_n(
            _t("Unknown"), int64(-1)
        );
        if (!cat_n) {
            CategoryData new_cat_d = CategoryData();
            new_cat_d.m_name = _t("Unknown");
            CategoryModel::instance().add_data_n(new_cat_d);
            cat_n = CategoryModel::instance().get_idN_data_n(new_cat_d.m_id);
            w_cat_text->mmDoReInitialize();
        }

        m_baseData_p->m_category_id_n = cat_n->m_id;
        w_cat_text->ChangeValue(cat_n->m_name);
        return;
    }

    if (!payee_n) {
        payee_n = PayeeModel::instance().get_name_data_n(w_payee_text->GetValue());
        if (!payee_n)
            return;
    }

    // Autofill last category used for payee.
    if ((PrefModel::instance().getTransCategoryNone() == PrefModel::LASTUSED ||
            PrefModel::instance().getTransCategoryNone() == PrefModel::DEFAULT
        ) &&
        CategoryModel::instance().get_id_active(payee_n->m_category_id_n)
    ) {
        // if payee has memory of last category used then display last category for payee
        const CategoryData* cat_n = CategoryModel::instance().get_idN_data_n(
            payee_n->m_category_id_n
        );
        if (cat_n) {
            m_baseData_p->m_category_id_n = payee_n->m_category_id_n;
            w_cat_text->ChangeValue(CategoryModel::instance().get_id_fullname(
                payee_n->m_category_id_n
            ));
        }
        else {
            m_baseData_p->m_category_id_n = -1;
            w_cat_text->ChangeValue("");
        }
    }
}

void mmTrxDialogBase::setCategoryLabel()
{
    w_split_btn->UnsetToolTip();
    if (!m_split_a.empty()) {
        w_cat_text->ChangeValue(_t("Split Transaction"));
        w_amount_text->SetValue(TrxSplitModel::instance().get_total(m_split_a));
        m_baseData_p->m_category_id_n = -1;
    }
    else if (is_new() && m_baseData_p->is_transfer() &&
        PrefModel::instance().getTransCategoryTransferNone() == PrefModel::LASTUSED
    ) {
        for (const TrxData& trx_d : TrxModel::instance().find_data_a(
            TrxModel::WHERE_DATE(OP_LE, mmDate::today()),
            TrxModel::WHERE_TYPE(OP_EQ, TrxType(TrxType::e_transfer)),
            TableClause::ORDERBY(TrxCol::NAME_TRANSID, true),
            TableClause::LIMIT(1)
        )) {
            int64 cat_id = trx_d.m_category_id_n;
            const wxString cat_fullname = CategoryModel::instance().get_id_fullname(
                cat_id
            );
            w_cat_text->ChangeValue(cat_fullname);
            break;
        }
    }
    else {
        const wxString cat_fullname = CategoryModel::instance().get_id_fullname(
            m_baseData_p->m_category_id_n
        );
        w_cat_text->ChangeValue(cat_fullname);
    }
}

bool mmTrxDialogBase::validateData(bool isEdit)
{
    if (!m_settings[SETTING_SHOW_AMOUNT_LAST])
        if (!w_amount_text->checkValue(m_baseData_p->m_amount))
            return false;

    if (!w_account_text->mmIsValid()) {
        mmErrorDialogs::InvalidAccount(
            w_account_text,
            false,
            mmErrorDialogs::MESSAGE_DROPDOWN_BOX
        );
        return false;
    }

    const AccountData* account_n = AccountModel::instance().get_idN_data_n(w_account_text->mmGetId());
    if (m_baseData_p->m_date() < account_n->m_open_date) {
        mmErrorDialogs::ToolTip4Object(
            w_account_text,
            _t("The opening date for the account is later than the date of this transaction"),
            _t("Invalid Date")
        );
        return false;
    }

    // verify payee
    if (!m_baseData_p->is_transfer()) {
        wxString payee_name = w_payee_text->GetValue();
        if (payee_name.IsEmpty()) {
            mmErrorDialogs::InvalidPayee(w_payee_text);
            return false;
        }
        if (m_checkPayee_b) {
            // Get payee string from populated list to address issues with
            // case compare differences between autocomplete and payee list
            int payee_loc = w_payee_text->FindString(payee_name);
            if (payee_loc != wxNOT_FOUND)
                payee_name = w_payee_text->GetString(payee_loc);

            const PayeeData* payee_n = PayeeModel::instance().get_name_data_n(payee_name);
            if (!payee_n) {
                wxMessageDialog msgDlg(this,
                    wxString::Format(_t("Payee name has not been used before. Is the name correct?\n%s"), payee_name),
                    _t("Confirm payee name"),
                    wxYES_NO | wxYES_DEFAULT | wxICON_WARNING
                );
                if (msgDlg.ShowModal() == wxID_YES) {
                    m_addNewPayeeFlag = true;
                    m_checkPayee_b = false;
                }
                else
                    return false;
            }
        }
    }
    // transfer
    else {
        const AccountData* to_account_n = AccountModel::instance().get_name_data_n(w_to_account_text->GetValue());
        if (!to_account_n || to_account_n->m_id == w_account_text->mmGetId()) {
            w_to_account_text->SetFocus();
            mmErrorDialogs::InvalidAccount(w_to_account_text, true);
            return false;
        }
        m_baseData_p->m_to_account_id_n = to_account_n->m_id;

        if (m_baseData_p->m_date() < to_account_n->m_open_date) {
            mmErrorDialogs::ToolTip4Object(w_to_account_text,
                _t("The opening date for the account is later than the date of this transaction"),
                _t("Invalid Date")
            );
            return false;
        }

        if (w_advanced_cb->IsEnabled() && w_advanced_cb->IsChecked()) {
            if (!w_to_amount_text->checkValue(m_baseData_p->m_to_amount))
                return false;
        }
    }

    // -verify categorie
    if (m_split_a.empty()) {
        if (!w_cat_text->mmIsValid()) {
            w_cat_text->SetFocus();
            mmErrorDialogs::ToolTip4Object(w_cat_text,
                _t("Invalid value"),
                _t("Category"),
                wxICON_ERROR
            );
            return false;
        }
    }

    // Check Amount is here, if displayed last
    if (m_settings[SETTING_SHOW_AMOUNT_LAST])
        if (!w_amount_text->checkValue(m_baseData_p->m_amount)) {
            w_amount_text->SetFocus();
            return false;
        }

    // Check if transaction is to proceed.
    if (account_n->is_locked_for(mmDate(w_date_picker->GetValue()))) {
        if (wxMessageBox(wxString::Format(
            _t("Lock transaction to date: %s") + "\n\n" + _t("Do you want to continue?"),
            mmGetDateTimeForDisplay(account_n->m_stmt_date_n.isoDateN())),
            _t("MMEX Transaction Check"),
            wxYES_NO | wxICON_WARNING
        ) == wxNO) {
            return false;
        }
    }

    // Validate account limits
    if (!isEdit &&
        !m_baseData_p->is_void() &&
        !m_baseData_p->is_deposit() &&
        (account_n->m_min_balance != 0 || account_n->m_credit_limit != 0)
    ) {
        const double balance = AccountModel::instance().get_data_balance(*account_n);
        const double new_balance = balance - m_baseData_p->m_amount;

        bool abort_transaction =
            (account_n->m_min_balance != 0 && new_balance < account_n->m_min_balance) ||
            (account_n->m_credit_limit != 0 && new_balance < -(account_n->m_credit_limit));

        if (abort_transaction && wxMessageBox(
            _t("The transaction will exceed the account limit.") + "\n\n" +
                _t("Do you want to continue?"),
            _t("MMEX Transaction Check"),
            wxYES_NO | wxICON_WARNING
        ) == wxNO) {
            return false;
        }
    }

    //if (!w_advanced_cb->IsEnabled() && w_advanced_cb->IsChecked())
    //    m_baseData_p->m_to_amount = m_baseData_p->m_amount;

    if (m_baseData_p->is_transfer() && !w_advanced_cb->IsChecked() && (
        AccountModel::instance().get_id_currency_p(w_account_text->mmGetId()) !=
        AccountModel::instance().get_id_currency_p(m_baseData_p->m_to_account_id_n)
    )) {
        wxMessageDialog msgDlg(this,
            _t("The two accounts have different currencies, but no advanced transaction is defined. Is this correct?"),
            _t("Currencies are different"),
            wxYES_NO | wxNO_DEFAULT | wxICON_WARNING
        );
        if (msgDlg.ShowModal() == wxID_NO)
            return false;
    }

    if (!w_tag_text->IsValid()) {
        w_tag_text->SetFocus();
        mmErrorDialogs::ToolTip4Object(w_tag_text,
            _t("Invalid value"),
            _t("Tags"),
            wxICON_ERROR
        );
        return false;
    }

    return true;
}

void mmTrxDialogBase::setStaticTooltips()
{
    mmToolTip(w_date_picker, _t("Specify the date of the transaction"));
    const wxString tooltiptext = _t("Set date to today (Ctrl+t)");
    mmToolTip(w_today, tooltiptext);
    m_hotkeyToday = ExtractHotkeyChar(tooltiptext, 'h');
    mmToolTip(w_type_choice, _t("Specify the type of transactions to be created."));
    mmToolTip(w_advanced_cb, _t("Allows the setting of different amounts in the FROM and TO accounts."));
    mmToolTip(w_to_amount_text, _t("Specify the transfer amount in the To Account"));
    mmToolTip(w_calc_btn, _t("Open Calculator"));
    mmToolTip(w_invert_btn, _t("Exchange to and from accounts"));
    mmToolTip(w_status_choice, _t("Specify the status for the transaction"));
    mmToolTip(w_number_text, _t("Specify any associated check number or transaction number"));
    mmToolTip(w_auto_btn, _t("Populate Transaction #"));
    mmToolTip(w_freq_notes_btn, _t("Select one of the frequently used notes"));
    mmToolTip(w_color_btn, _t("User Colors"));
    mmToolTip(w_attachment_btn, _t("Manage transaction attachments"));
    mmToolTip(w_notes_text, _t("Specify any text notes you want to add to this transaction."));
    mmToolTip(w_tag_text, _t("Assign one or more tags to this transaction."));
    mmToolTip(w_cat_text, _t("Select a category for this transaction."));
}

void mmTrxDialogBase::setDynamicTooltips()
{
    w_amount_text->UnsetToolTip();
    w_account_text->UnsetToolTip();
    w_to_amount_text->UnsetToolTip();
    w_payee_text->UnsetToolTip();
    w_split_btn->UnsetToolTip();

    if (w_type_choice->GetSelection() == TrxType::e_transfer) {
        mmToolTip(w_amount_text, _t("Specify the transfer amount in the From Account."));
        mmToolTip(w_account_text, _t("Specify account the money is taken from"));
        mmToolTip(w_to_account_text, _t("Specify account the money is moved to"));
        if (w_advanced_cb->IsChecked())
            mmToolTip(w_to_amount_text, _t("Specify the transfer amount in the To Account"));
    }
    else {
        mmToolTip(w_amount_text, _t("Specify the amount for this transaction"));
        mmToolTip(w_account_text, _t("Specify account for the transaction"));
        if (!(w_type_choice->GetSelection() == TrxType::e_deposit))
            mmToolTip(w_payee_text, _t("Specify to whom the transaction is going to"));
        else
            mmToolTip(w_payee_text, _t("Specify where the transaction is coming from"));
    }

    if (!this->m_split_a.empty()) {
        const CurrencyData* currency = CurrencyModel::instance().get_base_data_n();
        const AccountData* account = AccountModel::instance().get_idN_data_n(m_baseData_p->m_account_id);
        if (account) {
            currency = AccountModel::instance().get_data_currency_p(*account);
        }
        w_split_btn->SetToolTip(TrxSplitModel::instance().get_tooltip(m_split_a, currency));
    }
    else
        mmToolTip(w_split_btn, _t("Use split Categories"));
}

void mmTrxDialogBase::showReOpenHint()
{
    wxMessageDialog msgDlg(m_parent, _t("Restart dialog to use the new setting"), _t("Hint"), wxOK );
    msgDlg.ShowModal();
}

void mmTrxDialogBase::setSettingDefault()
{
    std::fill(std::begin(m_settings), std::end(m_settings), true);
    m_settings[SETTING_SHOW_AMOUNT_LAST] = false;
    SettingModel::instance().saveBool("TRANSACTION_DLG_EXTEND_CUSTOM_FIELDS", false);
    SettingModel::instance().saveBool("TRANSACTION_DLG_SHOW_TYPE", true);
}

void mmTrxDialogBase::createFocusSequence()
{
    m_focus_seq_a.clear();
    // Date
    m_focus_seq_a.push_back({ w_date_picker, w_date_picker->GetId() });
    m_focus_seq_a.push_back({ w_today, w_today->GetId() });

    // Type
    if (m_settings[SETTING_SHOW_TYPE])
        m_focus_seq_a.push_back({ w_type_choice, w_type_choice->GetId() });

    if (m_baseData_p->is_transfer() && m_settings[SETTING_SHOW_EXTENDED_TYPE])
        m_focus_seq_a.push_back({ w_advanced_cb, w_advanced_cb->GetId() });

    if (!m_settings[SETTING_SHOW_AMOUNT_LAST]) {
        // Amount
        if (w_amount_text->IsEnabled())
            m_focus_seq_a.push_back({ w_amount_text, w_amount_text->GetId() });
        if (m_baseData_p->is_transfer() && w_advanced_cb->IsChecked())
            m_focus_seq_a.push_back({ w_to_amount_text, w_to_amount_text->GetId() });
    }

    // Account
    if (m_settings[SETTING_SHOW_ACCOUNT] || m_forceAccount)
        m_focus_seq_a.push_back({ w_account_text, w_account_text->GetId() });

    if (m_baseData_p->is_transfer())
        m_focus_seq_a.push_back({ w_to_account_text, w_to_account_text->GetId() });
    else
        m_focus_seq_a.push_back({ w_payee_text, w_payee_text->GetId() });
    // Split
    if (w_cat_text->IsEnabled())
        m_focus_seq_a.push_back({ w_cat_text, w_cat_text->GetId() });
    if (w_split_btn->IsEnabled())
        m_focus_seq_a.push_back({ w_split_btn, w_split_btn->GetId() });

    if (m_settings[SETTING_SHOW_AMOUNT_LAST]) {
        // Amount
        if (w_amount_text->IsEnabled())
            m_focus_seq_a.push_back({w_amount_text, w_amount_text->GetId()});
        if (m_baseData_p->is_transfer() && w_advanced_cb->IsChecked())
            m_focus_seq_a.push_back({ w_to_amount_text, w_to_amount_text->GetId() });
    }
    // Tags
    if (m_settings[SETTING_SHOW_TAGS])
        m_focus_seq_a.push_back({ w_tag_text, w_tag_text->GetId() });

    if (m_settings[SETTING_SHOW_STATUS])
        m_focus_seq_a.push_back({ w_status_choice, w_status_choice->GetId() });

    if (m_settings[SETTING_SHOW_NUMBER]) {
        m_focus_seq_a.push_back({ w_number_text, w_number_text->GetId() });
        m_focus_seq_a.push_back({ w_auto_btn, w_auto_btn->GetId() });
    }

    if (m_settings[SETTING_SHOW_NOTES])
        if (w_freq_notes_btn->IsEnabled() && m_settings[SETTING_SHOW_FREQ_NOTES])
            m_focus_seq_a.push_back({ w_freq_notes_btn, w_freq_notes_btn->GetId() });

    if (m_settings[SETTING_SHOW_COLOR])
        m_focus_seq_a.push_back({ w_color_btn, w_color_btn->GetId() });
    if (m_settings[SETTING_SHOW_ATTACHMENTS])
        m_focus_seq_a.push_back({ w_attachment_btn, w_attachment_btn->GetId() });
    if (m_settings[SETTING_SHOW_NOTES])
        m_focus_seq_a.push_back({ w_notes_text, w_notes_text->GetId() });

    // Debug:
    /*wxString result;
    for (size_t i = 0; i < m_focus_seq_a.size(); ++i){
        if (i > 0)
            result += ", ";
        result += wxString::Format("%d", m_focus_seq_a[i].id);
    }
    wxLogDebug("Focusvector: %s", result);*/
}

wxWindow* mmTrxDialogBase::getNextOrPrevCtrlFromFocusSeq(int id, bool prev)
{
    wxWindow* n_ctrl = nullptr;
    auto it = std::find_if( m_focus_seq_a.begin(),
                            m_focus_seq_a.end(),
                            [id](const WindowInfo& w) { return w.id == id; });
    if (it != m_focus_seq_a.end()) {
        if (prev) {
            if (it != m_focus_seq_a.begin())
                n_ctrl = (--it)->window;
        }
        else {
            if (++it != m_focus_seq_a.end())
                n_ctrl = (it)->window;
        }
    }
    return n_ctrl;
}

bool mmTrxDialogBase::moveFocus(int id, bool prev)
{
    wxWindow* nextCtrl = getNextOrPrevCtrlFromFocusSeq(id, prev);
    if (nextCtrl) {
        nextCtrl->SetFocus();
        return true;
    }
    return false;
}


// --- Conversion support functions

// ---------------------------------------------------------
// bool C-Style-Array -> wxArrayString
// ---------------------------------------------------------
template <std::size_t N>
wxArrayString boolArray2wxArrayString(const bool (&values)[N])
{
    wxArrayString result;
    result.Alloc(N);

    for (std::size_t i = 0; i < N; ++i) {
        result.Add(values[i] ? "true" : "false");
    }

    return result;
}

// ---------------------------------------------------------
// wxArrayString -> bool C-Style-Array
// ---------------------------------------------------------
template <std::size_t N>
bool wxArrayString2BoolArray(const wxArrayString& values, bool (&result)[N])
{
    if (values.size() != N)
        return false;

    for (std::size_t i = 0; i < N; ++i) {
        result[i] = values[i].CmpNoCase("true") == 0;
    }

    return true;
}
