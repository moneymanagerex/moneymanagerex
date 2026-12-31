/*******************************************************
 Copyright (C) 2006 Madhan Kanagavel
 Copyright (C) 2016 Stefano Giorgio
 Copyright (C) 2016 - 2022 Nikolay Akimov
 Copyright (C) 2021, 2022 Mark Whalley (mark@ipx.co.uk)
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

#include "SchedDialog.h"

#include "base/_defs.h"
#include <wx/calctrl.h>
#include <wx/valnum.h>

#include "base/_constants.h"
#include "base/mmDate.h"
#include "util/mmPath.h"
#include "util/mmImage.h"
#include "util/mmAttachment.h"
#include "util/mmTextCtrl.h"
#include "util/_util.h"
#include "util/_simple.h"

#include "model/PayeeModel.h"
#include "model/CurrencyHistoryModel.h"
#include "model/PrefModel.h"
#include "model/AttachmentModel.h"
#include "model/SettingModel.h"

#include "AttachmentDialog.h"
#include "SplitDialog.h"
#include "import_export/webapp.h"

wxIMPLEMENT_DYNAMIC_CLASS(SchedDialog, wxDialog);

wxBEGIN_EVENT_TABLE(SchedDialog, wxDialog)
    EVT_BUTTON(wxID_OK,                                         SchedDialog::onOk)
    EVT_BUTTON(wxID_CANCEL,                                     SchedDialog::onCancel)
    EVT_BUTTON(ID_BTN_CUSTOMFIELDS,                             SchedDialog::onMoreFields)
    EVT_BUTTON(ID_DIALOG_BD_SETTINGS,                           SchedDialog::onSettings)
    EVT_CHECKBOX(ID_DIALOG_BD_CHECKBOX_AUTO_EXECUTE_USERACK,    SchedDialog::onAutoExecutionUserAckChecked)
    EVT_CHECKBOX(ID_DIALOG_BD_CHECKBOX_AUTO_EXECUTE_SILENT,     SchedDialog::onAutoExecutionSilentChecked)
    EVT_CHOICE(ID_DIALOG_BD_COMBOBOX_REPEATS,                   SchedDialog::onRepeatTypeChanged)
    EVT_BUTTON(ID_DIALOG_TRANS_BUTTONTRANSNUMPREV,              SchedDialog::onsetPrevOrNextRepeatDate)
    EVT_BUTTON(mmTrxDialogBase::ID_DIALOG_TRANS_BUTTONTRANSNUM, SchedDialog::onsetPrevOrNextRepeatDate)
EVT_CLOSE(                                                      SchedDialog::onQuit)
wxEND_EVENT_TABLE()

// -- constructor

SchedDialog::SchedDialog(
    wxWindow* parent_win,
    mmTrxDialogBase::MODE mode,
    int64 sched_id_n,
    TrxType type
) :
    m_mode(mode)
{
    SetEvtHandlerEnabled(false);

    w_dialogBase = new mmTrxDialogBase(this);

    const SchedData* sched_n = nullptr;
    if (sched_id_n > 0)
        sched_n = SchedModel::instance().get_idN_data_n(sched_id_n);

    if (sched_n) {
        m_sched_d = *sched_n;

        for (const auto& qp_d : SchedModel::instance().find_id_qp_a(m_sched_d.m_id)) {
            wxArrayInt64 split_tag_id_a;
            for (const auto& gl_d : SchedSplitModel::instance().find_id_gl_a(qp_d.m_id))
                split_tag_id_a.push_back(gl_d.m_tag_id);
            w_dialogBase->GetSplitArray()->push_back({
                qp_d.m_category_id, qp_d.m_amount, qp_d.m_notes, split_tag_id_a
            });
        }

        for (const auto& gl_d : SchedModel::instance().find_id_gl_a(m_sched_d.m_id)) {
            m_tag_id_a.push_back(gl_d.m_tag_id);
        }

        // TODO: Avoid premature clone of attachments.
        // If duplicate, clone the attachments and set the temporary ref_id to 0.
        if (is_dup() && InfoModel::instance().getBool("ATTACHMENTSDUPLICATE", false)) {
            mmAttachment::clone_ref_all(
                SchedModel::s_ref_type, m_sched_d.m_id,
                SchedModel::s_ref_type, 0
            );
        }
    }
    else {
        m_mode = mmTrxDialogBase::MODE_ADD;
        m_sched_d.m_datetime = mmDateTime::now();
        m_sched_d.m_due_date = mmDate::today();
        m_sched_d.m_type = type;
    }

    w_fv_dialog = new FieldValueDialog(
        this,
        SchedModel::s_ref_type,
        m_sched_d.m_id,
        ID_CUSTOMFIELDS
    );

    this->SetFont(parent_win->GetFont());
    create(parent_win);
    mmThemeAutoColour(this);

    dataToControls();

    mmSetSize(this);

    // set the initial dialog size to expand the payee and category comboboxes to fit their text
    int custom_fields_width = w_fv_dialog->IsCustomPanelShown()
        ? w_fv_dialog->GetMinWidth()
        : 0;
    wxSize size = wxSize(
        GetMinWidth() + w_dialogBase->GetMinimumSize() + custom_fields_width,
        GetSize().GetHeight()
    );
    if (size.GetWidth() > GetSize().GetWidth())
        SetSize(size);
    if (custom_fields_width)
        SetMinSize(wxSize(
            GetMinWidth() + w_fv_dialog->GetMinWidth(),
            GetMinHeight()
        ));
    Centre();

    SetEvtHandlerEnabled(true);
}

SchedDialog::~SchedDialog()
{
    wxSize size = GetSize();
    if (w_fv_dialog->IsCustomPanelShown())
        size = wxSize(
            GetSize().GetWidth() - w_fv_dialog->GetMinWidth(),
            GetSize().GetHeight()
        );
    InfoModel::instance().saveSize("RECURRINGTRANS_DIALOG_SIZE", size);
    delete w_dialogBase;
}

bool SchedDialog::create(
    wxWindow* parent,
    wxWindowID id,
    const wxString& caption,
    const wxPoint& pos,
    const wxSize& size,
    long style,
    const wxString& name
) {
    style |= wxRESIZE_BORDER;
    SetExtraStyle(GetExtraStyle() | wxWS_EX_BLOCK_EVENTS);
    wxDialog::Create(parent, id, caption, pos, size, style, name);

    createControls();

    // generate date change events for set weekday name
    wxDateEvent dateEventPaid(w_dialogBase->GetDateCtrl(), w_dialogBase->GetDate(), wxEVT_DATE_CHANGED);
    GetEventHandler()->ProcessEvent(dateEventPaid);
    wxDateEvent dateEventDue(w_due_date, w_due_date->GetValue(), wxEVT_DATE_CHANGED);
    GetEventHandler()->ProcessEvent(dateEventDue);

    SetIcon(mmPath::getProgramIcon());

    return true;
}

void SchedDialog::createControls()
{
    wxBoxSizer* box_sizer = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* box_sizer1 = new wxBoxSizer(wxHORIZONTAL);
    wxBoxSizer* box_sizer2 = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* box_sizer3 = new wxBoxSizer(wxHORIZONTAL);

    box_sizer->Add(box_sizer1, g_flagsExpand);

    box_sizer1->Add(createScheduleDetails(this), g_flagsV);
    box_sizer1->Add(box_sizer2, wxSizerFlags(g_flagsExpand).Border(0));
    box_sizer1->Add(box_sizer3, wxSizerFlags(g_flagsV).Expand().Border(0));

    box_sizer2->Add(w_dialogBase->CreateControls(&m_sched_d), g_flagsExpand);

    // Custom fields -----------------------------------
    w_fv_dialog->FillCustomFields(box_sizer3);

    // Button area: ------------------------------------
    wxPanel* buttons_panel = new wxPanel(this, wxID_ANY);
    wxStdDialogButtonSizer* buttons_sizer = new wxStdDialogButtonSizer;
    buttons_panel->SetSizer(buttons_sizer);

    // Save Button
    buttons_sizer->Add(
        new wxButton(buttons_panel, wxID_OK, _t("&Save")),
        wxSizerFlags(g_flagsH).Border(wxBOTTOM | wxRIGHT, 10)
    );

    // Cancel/Close Button
    w_cancel_btn = new wxButton(buttons_panel, wxID_CANCEL, wxGetTranslation(g_CancelLabel));
    buttons_sizer->Add(w_cancel_btn, wxSizerFlags(g_flagsH).Border(wxBOTTOM | wxRIGHT, 10));

    // Hide button
    wxBitmapButton* button_hide = new wxBitmapButton(buttons_panel,
        ID_BTN_CUSTOMFIELDS,
        mmImage::bitmapBundle(mmImage::png::RIGHTARROW, mmImage::bitmapButtonSize)
    );
    button_hide->SetCanFocus(false);
    mmToolTip(button_hide, _t("Show/Hide custom fields window"));
    if (w_fv_dialog->GetCustomFieldsCount() == 0) {
        button_hide->Hide();
    }
    buttons_sizer->Add(button_hide, wxSizerFlags(g_flagsH).Border(wxBOTTOM | wxRIGHT, 10));

    // Settings button
    wxBitmapButton* button_settings = new wxBitmapButton(this,
        ID_DIALOG_BD_SETTINGS,
        mmImage::bitmapBundle(mmImage::png::OPTIONS, mmImage::bitmapButtonSize)
    );
    button_settings->SetCanFocus(false); // Exclude from Tab sequence
    mmToolTip(button_settings, _t("Configure this dialog"));

    wxBoxSizer* box_sizer4 = new wxBoxSizer(wxHORIZONTAL);
    box_sizer4->AddStretchSpacer(1);
    box_sizer4->Add(buttons_panel, 0, wxALIGN_CENTER_VERTICAL);
    box_sizer4->AddStretchSpacer(1);
    box_sizer4->Add(button_settings, 0 , wxALIGN_CENTER_VERTICAL);
    box_sizer4->AddSpacer(15);
    box_sizer->Add(box_sizer4, wxSizerFlags().Expand().Border(wxALL, 5));
    mmThemeAutoColour(buttons_panel, true);

    //---------------------------------------------------------
    if (w_fv_dialog->GetActiveCustomFieldsCount() > 0
            || SettingModel::instance().getBool("TRANSACTION_DLG_EXTEND_CUSTOM_FIELDS", false)) {
        wxCommandEvent evt(wxEVT_BUTTON, ID_BTN_CUSTOMFIELDS);
        onMoreFields(evt);
    }

    this->SetSizer(box_sizer);
    this->Fit();

    wxSize panel1Size = box_sizer1->GetMinSize();
    w_min_size = wxSize(panel1Size.GetWidth() + 20, panel1Size.GetHeight());
    SetMinSize(w_min_size);
    wxSize panel2Size = box_sizer2->GetMinSize();
    box_sizer3->SetMinSize(panel2Size);
    w_fv_dialog->SetMinSize(panel2Size);

    const wxAcceleratorEntry entries[] = {
        wxAcceleratorEntry(wxACCEL_CTRL, static_cast<int>('S'), wxID_SAVE),
        //wxAcceleratorEntry(wxACCEL_CTRL, static_cast<int>(hotkeyToday), ID_DIALOG_TRANS_TODAY),
    };
    wxAcceleratorTable tab(sizeof(entries) / sizeof(*entries), entries);
    SetAcceleratorTable(tab);
}

wxSizer* SchedDialog::createScheduleDetails(wxWindow* parent)
{
    wxStaticBoxSizer* parentSizer = new wxStaticBoxSizer(wxVERTICAL, parent, _t("Scheduled Transaction Details"));
    wxStaticBox* parentBox = parentSizer->GetStaticBox();

    wxFlexGridSizer* itemFlexGridSizer5 = new wxFlexGridSizer(0, 2, 0, 0);
    parentSizer->Add(itemFlexGridSizer5);

    // Date Due
    w_due_date = new mmDatePicker(parentBox, ID_DIALOG_BD_DUE_DATE);
    mmToolTip(w_due_date, _t("Specify the date when this bill or deposit is due"));
    itemFlexGridSizer5->Add(new wxStaticText(parentBox, wxID_STATIC, _t("Date Due")), g_flagsH);
    itemFlexGridSizer5->Add(w_due_date->mmGetLayout(false));

    // Repeats

    w_static_freq = new wxStaticText(parentBox, wxID_STATIC, _t("Repeats"));
    itemFlexGridSizer5->Add(w_static_freq, g_flagsH);
    itemFlexGridSizer5->AddSpacer(1);

    w_repeat_prev_btn = new wxBitmapButton(parentBox,
        ID_DIALOG_TRANS_BUTTONTRANSNUMPREV,
        mmImage::bitmapBundle(mmImage::png::LEFTARROW, mmImage::bitmapButtonSize)
    );
    mmToolTip(w_repeat_prev_btn,
        _t("Back to the last occurring date with the specified values")
    );

    w_freq_choice = new wxChoice(parentBox, ID_DIALOG_BD_COMBOBOX_REPEATS);
    for (int i = 0; i < RepeatFreq::size; ++i) {
        RepeatFreq freq = RepeatFreq(i);
        wxString freq_name = wxGetTranslation(freq.name());
        if (freq.has_x())
            freq_name.Replace("%s", "(n)");
        w_freq_choice->Append(freq_name);
    }
    w_freq_choice->SetSelection(RepeatFreq::e_1_month);

    wxBoxSizer* repeatBoxSizer = new wxBoxSizer(wxHORIZONTAL);
    w_repeat_next_btn = new wxBitmapButton(parentBox,
        mmTrxDialogBase::ID_DIALOG_TRANS_BUTTONTRANSNUM,
        mmImage::bitmapBundle(mmImage::png::RIGHTARROW, mmImage::bitmapButtonSize)
    );
    mmToolTip(w_repeat_next_btn,
        _t("Advance the next occurring date with the specified values")
    );
    repeatBoxSizer->Add(w_repeat_prev_btn, g_flagsH);
    repeatBoxSizer->Add(w_freq_choice, wxSizerFlags(g_flagsExpand));
    repeatBoxSizer->Add(w_repeat_next_btn, g_flagsH);

    parentSizer->Add(repeatBoxSizer);

    wxFlexGridSizer* itemFlexGridSizer52 = new wxFlexGridSizer(0, 2, 0, 0);
    parentSizer->Add(itemFlexGridSizer52);

    // Repeat Times
    w_static_repeat_num = new wxStaticText(parentBox, wxID_STATIC, _t("Payments Left"));
    itemFlexGridSizer52->Add(w_static_repeat_num, g_flagsH);

    wxBoxSizer* repeatTimesBoxSizer = new wxBoxSizer(wxHORIZONTAL);
    itemFlexGridSizer52->Add(repeatTimesBoxSizer);

    wxIntegerValidator<int> intValidator(nullptr, wxNUM_VAL_ZERO_AS_BLANK);
    intValidator.SetMin(0);
    w_repeat_num_text = new wxTextCtrl(parentBox,
        ID_DIALOG_BD_TEXTCTRL_NUM_TIMES,
        "",
        wxDefaultPosition, wxDefaultSize, 0, intValidator
    );
    repeatTimesBoxSizer->Add(w_repeat_num_text, g_flagsH);
    w_repeat_num_text->SetMaxLength(12);
    setRepeatDetails();

    // Auto Execution
    w_mode_suggested_cb = new wxCheckBox(parentBox,
        ID_DIALOG_BD_CHECKBOX_AUTO_EXECUTE_USERACK,
        _t("Request user to enter payment"),
        wxDefaultPosition, wxDefaultSize, wxCHK_2STATE
    );
    mmToolTip(w_mode_suggested_cb,
        _t("User requested to enter this transaction on the 'Date Paid'")
    );

    w_mode_automated_cb = new wxCheckBox(parentBox,
        ID_DIALOG_BD_CHECKBOX_AUTO_EXECUTE_SILENT,
        _t("Grant automatic execute"),
        wxDefaultPosition, wxDefaultSize, wxCHK_2STATE
    );
    mmToolTip(w_mode_automated_cb,
        _t("The requested payment will occur without user interaction")
    );

    parentSizer->Add(w_mode_suggested_cb, g_flagsExpand);
    parentSizer->Add(w_mode_automated_cb, g_flagsExpand);

    return parentSizer;
}

void SchedDialog::dataToControls()
{
    w_dialogBase->DataToControls(m_mode);

    if (!is_new()) {
        w_due_date->setValue(m_sched_d.m_due_date.dateTime());
        w_freq_choice->SetSelection(m_sched_d.m_repeat.m_freq.id());

        if (m_sched_d.m_repeat.m_freq.has_num() && m_sched_d.m_repeat.m_num > 0) {
            w_repeat_num_text->SetValue(wxString::Format("%i", m_sched_d.m_repeat.m_num));
        }
        else if (m_sched_d.m_repeat.m_freq.has_x() && m_sched_d.m_repeat.m_x > 0) {
            w_repeat_num_text->SetValue(wxString::Format("%i", m_sched_d.m_repeat.m_x));
        }

        if (m_sched_d.m_repeat.m_mode.id() == RepeatMode::e_automated) {
            m_mode_automated = true;
            w_mode_automated_cb->SetValue(true);
            w_mode_suggested_cb->Enable(false);
        }
        else if (m_sched_d.m_repeat.m_mode.id() == RepeatMode::e_suggested) {
            m_mode_suggested = true;
            w_mode_suggested_cb->SetValue(true);
            w_mode_automated_cb->Enable(false);
        }

        setRepeatDetails();
    }

    if (!w_dialogBase->GetSplits()->empty())
        m_sched_d.m_amount = TrxSplitModel::instance().get_total(*w_dialogBase->GetSplits());

    w_dialogBase->SetTags(m_tag_id_a);

    w_dialogBase->SetControlState();

    // set focus & Header
    if (!is_enter()) {
        if (is_new())
            setDialogHeader(_t("New Scheduled Transaction"));
        else if (is_dup())
            setDialogHeader(_t("Duplicate Scheduled Transaction"));
        else
            setDialogHeader(_t("Edit Scheduled Transaction"));
        w_due_date->SetFocus();
    }
    else {
        setDialogHeader(_t("Enter Scheduled Transaction"));

        w_due_date->Enable(false);
        w_freq_choice->Disable();
        w_mode_automated_cb->Disable();
        w_mode_suggested_cb->Disable();
        w_repeat_num_text->Disable();
        w_repeat_prev_btn->Disable();
        w_repeat_next_btn->Disable();

        auto ok_btn = static_cast<wxButton*>(FindWindowById(wxID_OK, this));
        if (ok_btn)
            ok_btn->SetFocus();
    }
}

// -- methods

void SchedDialog::setDialogHeader(const wxString& header)
{
    this->SetTitle(header);
}

void SchedDialog::setDialogParameters(int64 trx_id)
{
    const TrxData* trx_n = TrxModel::instance().get_idN_data_n(trx_id);
    TrxModel::DataExt trx_dx(*trx_n);

    m_mode = mmTrxDialogBase::MODE_ADD;

    m_sched_d.m_type            = trx_n->m_type;
    m_sched_d.m_account_id      = trx_n->m_account_id;
    m_sched_d.m_to_account_id_n = trx_n->m_to_account_id_n;
    m_sched_d.m_payee_id_n      = trx_n->m_payee_id_n;
    m_sched_d.m_category_id_n   = trx_dx.m_category_id_n;
    m_sched_d.m_amount          = trx_n->m_amount;
    m_sched_d.m_to_amount       = trx_n->m_to_amount;
    m_sched_d.m_number          = trx_dx.m_number;
    m_sched_d.m_notes           = trx_dx.m_notes;
    m_sched_d.m_color           = trx_dx.m_color;
    // m_sched_d.m_id           : default (-1)
    // m_sched_d.m_datetime     : already set by constructor
    // m_sched_d.m_status       : default
    // m_sched_d.m_followup_id  : default
    // m_sched_d.m_due_date     : already set by constructor
    // m_sched_d.m_repeat       : default

    m_is_transfer = m_sched_d.is_transfer();

    w_dialogBase->DataToControls(m_mode);   // m_sched_d is already set as base ptr!

    w_dialogBase->GetSplitArray()->clear();
    for (auto& tp_d : trx_dx.m_tp_a) {
        Split split_d;
        split_d.m_category_id = tp_d.m_category_id;
        split_d.m_amount      = tp_d.m_amount;
        split_d.m_notes       = tp_d.m_notes;
        // copy split tags:
        for (const TagLinkData& gl_d : TagLinkModel::instance().find_data_a(
            TagLinkCol::WHERE_REFID(OP_EQ, tp_d.m_id))
        ) {
            split_d.m_tag_id_a.push_back(gl_d.m_tag_id);
        }
        w_dialogBase->GetSplitArray()->push_back(split_d);
    }

    // copy tags
    if (!trx_dx.TAGNAMES.IsEmpty()) {
        w_dialogBase->SetTagText(trx_dx.TAGNAMES);
    }
    // TODO: copy custom fields

    w_dialogBase->SetControlState();
}

RepeatFreq SchedDialog::getRepeatFreq()
{
    int freq_id = w_freq_choice->GetSelection();
    return freq_id >= 0 ? RepeatFreq(freq_id) : RepeatFreq();
}

void SchedDialog::setRepeatDetails()
{
    w_static_freq->SetLabelText(_t("Repeats"));

    RepeatFreq repeat_freq = getRepeatFreq();
    if (repeat_freq.id() == RepeatFreq::e_in_x_days ||
        repeat_freq.id() == RepeatFreq::e_every_x_days
    ) {
        w_static_repeat_num->SetLabelText(_t("Period: Days"));
        const auto toolTipsStr = _t("Specify period in Days.");
        mmToolTip(w_repeat_num_text, toolTipsStr);
    }
    else if (repeat_freq.id() == RepeatFreq::e_in_x_months ||
        repeat_freq.id() == RepeatFreq::e_every_x_months
    ) {
        w_static_repeat_num->SetLabelText(_t("Period: Months"));
        const auto toolTipsStr = _t("Specify period in Months.");
        mmToolTip(w_repeat_num_text, toolTipsStr);
    }
    else if (repeat_freq.id() == RepeatFreq::e_once) {
        w_static_repeat_num->SetLabelText(_t("Payments Left"));
        const auto toolTipsStr = _t("Ignored (leave blank).");
        mmToolTip(w_repeat_num_text, toolTipsStr);
    }
    else {
        w_static_repeat_num->SetLabelText(_t("Payments Left"));
        const auto toolTipsStr = _t("Specify the number of payments to be made.\n"
            "Leave blank if the payments continue forever.");
        mmToolTip(w_repeat_num_text, toolTipsStr);
    }
}

// -- event handlers

void SchedDialog::onQuit(wxCloseEvent& WXUNUSED(event))
{
    // Remove temporary attachments
    if (m_mode == mmTrxDialogBase::MODE_ADD) {
        AttachmentModel::instance().purge_ref_all(
            SchedModel::s_ref_type, 0
        );
    }
    EndModal(wxID_CANCEL);
}

void SchedDialog::onCancel(wxCommandEvent& WXUNUSED(event))
{
#ifdef __WXMSW__
    wxWindow* w = FindFocus();
    if (w && w->GetId() != wxID_CANCEL && wxGetKeyState(WXK_ESCAPE))
        return w_cancel_btn->SetFocus();

    if (w && w->GetId() != wxID_CANCEL) {
        return;
    }
#endif

    // Remove temporary attachments
    if (m_mode == mmTrxDialogBase::MODE_ADD) {
        AttachmentModel::instance().purge_ref_all(
            SchedModel::s_ref_type, 0
        );
    }
    EndModal(wxID_CANCEL);
}

void SchedDialog::onOk(wxCommandEvent& WXUNUSED(event))
{
    if (!w_dialogBase->ControlStateToData(is_edit()))
        return;

    // Ideally 'paid date' should be on or before the 'due date'
    if (w_dialogBase->GetDate().GetDateOnly() > w_due_date->GetValue()) {
        if (wxMessageBox(
            _t("The payment date is after the due date. Is this intended?"),
            _t("Looks like a late payment"),
            wxYES_NO | wxNO_DEFAULT | wxICON_WARNING
        ) != wxYES)
            return;
    }

    if (!w_fv_dialog->ValidateCustomValues())
        return;

    const AccountData* account_n = AccountModel::instance().get_idN_data_n(
        m_sched_d.m_account_id
    );
    const AccountData* to_account_n = AccountModel::instance().get_idN_data_n(
        m_sched_d.m_to_account_id_n
    );

    // if we are adding a new record and the user did not touch advanced dialog
    // we are going to use the transfer amount by calculating conversion rate.
    // subsequent edits will not allow automatic update of the amount
    if (is_new() && (!m_advanced || m_sched_d.m_to_amount < 0)) {
        if (m_sched_d.m_to_account_id_n != -1) {
            const CurrencyData* from_currency_n = AccountModel::instance().get_data_currency_p(
                *account_n
            );
            const CurrencyData* to_currency_n = AccountModel::instance().get_data_currency_p(
                *to_account_n
            );

            double rateFrom = CurrencyHistoryModel::instance().get_id_date_rate(
                from_currency_n->m_id,
                m_sched_d.m_date()
            );
            double rateTo = CurrencyHistoryModel::instance().get_id_date_rate(
                to_currency_n->m_id,
                m_sched_d.m_date()
            );

            double convToBaseFrom = rateFrom * m_sched_d.m_amount;
            m_sched_d.m_to_amount = convToBaseFrom / rateTo;
        }
        else {
            m_sched_d.m_to_amount = m_sched_d.m_amount;
        }
    }

    const wxString& num_str = w_repeat_num_text->GetValue();
    long num = -1;
    if (!num_str.empty() && num_str.ToLong(&num)) {
        wxASSERT(num <= std::numeric_limits<int>::max());
    }
    m_sched_d.m_repeat = Repeat(
        RepeatMode(
            m_mode_automated ? RepeatMode::e_automated :
            m_mode_suggested ? RepeatMode::e_suggested :
                               RepeatMode::e_none
        ),
        getRepeatFreq(),
        num
    );

    m_sched_d.m_due_date = mmDate(w_due_date->GetValue());

    if (!is_enter()) {
        SchedData sched_d = m_sched_d;
        if (m_mode == mmTrxDialogBase::MODE_ADD)
            sched_d.m_id = -1;
        SchedModel::instance().save_data_n(sched_d);
        m_sched_id = sched_d.m_id;

        w_dialogBase->SaveSplitData(m_sched_id, true);

        // Save base transaction tags
         w_dialogBase->SaveTagData(SchedModel::s_ref_type, m_sched_id);

        // Custom Data
        w_fv_dialog->SaveCustomValues(SchedModel::s_ref_type, m_sched_id);

        // TODO: Avoid premature clone; clone instead of relocate here.
        if (m_mode == mmTrxDialogBase::MODE_ADD) {
            mmAttachment::relocate_ref_all(
                SchedModel::s_ref_type, 0,
                SchedModel::s_ref_type, m_sched_id
            );
        }

        m_mode = mmTrxDialogBase::MODE_UPDATE;
    }
    // Enter
    else {
        if (!SchedModel::instance().is_data_allowed(m_sched_d))
            return;

        TrxData new_trx_d = TrxData();
        new_trx_d.m_datetime        = m_sched_d.m_datetime;
        new_trx_d.m_type            = m_sched_d.m_type;
        new_trx_d.m_status          = m_sched_d.m_status;
        new_trx_d.m_account_id      = m_sched_d.m_account_id;
        new_trx_d.m_to_account_id_n = m_sched_d.m_to_account_id_n;
        new_trx_d.m_payee_id_n      = m_sched_d.m_payee_id_n;
        new_trx_d.m_category_id_n   = m_sched_d.m_category_id_n;
        new_trx_d.m_amount          = m_sched_d.m_amount;
        new_trx_d.m_to_amount       = m_sched_d.m_to_amount;
        new_trx_d.m_number          = m_sched_d.m_number;
        new_trx_d.m_notes           = m_sched_d.m_notes;
        new_trx_d.m_followup_id     = m_sched_d.m_followup_id;
        new_trx_d.m_color           = m_sched_d.m_color;
        TrxModel::instance().save_trx_n(new_trx_d);
        int64 new_trx_id = new_trx_d.m_id;


        w_dialogBase->SaveSplitData(new_trx_id);

        // Save base transaction tags
        w_dialogBase->SaveTagData(TrxModel::s_ref_type, new_trx_id);

        // Custom Data
        w_fv_dialog->SaveCustomValues(TrxModel::s_ref_type, new_trx_id);

        // CHECK: This removes the attachments from m_sched_d, i.e.,
        // only the first execution gets the attachments.
        mmAttachment::relocate_ref_all(
            SchedModel::s_ref_type, m_sched_d.m_id,
            TrxModel::s_ref_type, new_trx_id
        );

        SchedModel::instance().reschedule_id(m_sched_d.m_id);
    }

    EndModal(wxID_OK);
}

void SchedDialog::onAutoExecutionUserAckChecked(wxCommandEvent& WXUNUSED(event))
{
    m_mode_suggested = !m_mode_suggested;
    if (m_mode_suggested) {
        w_mode_automated_cb->SetValue(false);
        w_mode_automated_cb->Enable(false);
        m_mode_automated = false;
    }
    else {
        w_mode_automated_cb->Enable(true);
    }
}

void SchedDialog::onAutoExecutionSilentChecked(wxCommandEvent& WXUNUSED(event))
{
    m_mode_automated = !m_mode_automated;
    if (m_mode_automated) {
        w_mode_suggested_cb->SetValue(false);
        w_mode_suggested_cb->Enable(false);
        m_mode_suggested = false;
    }
    else {
        w_mode_suggested_cb->Enable(true);
    }
}

void SchedDialog::onRepeatTypeChanged(wxCommandEvent& WXUNUSED(event))
{
    setRepeatDetails();
}

void SchedDialog::onsetPrevOrNextRepeatDate(wxCommandEvent& event)
{
    Repeat repeat;
    repeat.m_freq = getRepeatFreq();
    repeat.m_x = 1;
    wxString num_str = w_repeat_num_text->GetValue();
    bool goPrev = (event.GetId() == ID_DIALOG_TRANS_BUTTONTRANSNUMPREV);
    //bool ok = true;

    if (repeat.m_freq.has_x()) {
        repeat.m_x = wxAtoi(num_str);
        if (!num_str.IsNumber() || !repeat.m_x) {
            mmErrorDialogs::ToolTip4Object(w_repeat_num_text,
                _t("Invalid value"),
                _t("Error")
            );
            return;
        }
    }

    mmDate date_paid = mmDate(w_dialogBase->GetDate());
    mmDate date_due  = mmDate(w_due_date->GetValue());
    w_dialogBase->SetDate(repeat.next_date(date_paid, goPrev).dateTime());
    w_due_date->setValue( repeat.next_date(date_due,  goPrev).dateTime());
}

void SchedDialog::onMoreFields(wxCommandEvent& WXUNUSED(event))
{
    wxBitmapButton* button = static_cast<wxBitmapButton*>(FindWindow(ID_BTN_CUSTOMFIELDS));
    if (button) {
        button->SetBitmap(mmImage::bitmapBundle(
            w_fv_dialog->IsCustomPanelShown()
                ? mmImage::png::RIGHTARROW
                : mmImage::png::LEFTARROW,
            mmImage::bitmapButtonSize
        ));
    }

    w_fv_dialog->ShowHideCustomPanel();

    if (w_fv_dialog->IsCustomPanelShown()) {
        SetMinSize(wxSize(
            w_min_size.GetWidth() + w_fv_dialog->GetMinWidth(),
            w_min_size.GetHeight()
        ));
        SetSize(wxSize(
            GetSize().GetWidth() + w_fv_dialog->GetMinWidth(),
            GetSize().GetHeight()
        ));
    }
    else {
        SetMinSize(w_min_size);
        SetSize(wxSize(
            GetSize().GetWidth() - w_fv_dialog->GetMinWidth(),
            GetSize().GetHeight()
        ));
    }
}

void SchedDialog::onSettings(wxCommandEvent& WXUNUSED(event))
{
    w_dialogBase->ShowSettings();
}
