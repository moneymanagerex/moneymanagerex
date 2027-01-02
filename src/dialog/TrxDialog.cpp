/*******************************************************
 Copyright (C) 2006 Madhan Kanagavel
 Copyright (C) 2011-2022 Nikolay Akimov
 Copyright (C) 2011-2017 Stefano Giorgio [stef145g]
 Copyright (C) 2021-2026 Mark Whalley (mark@ipx.co.uk)
 Copyright (C) 2025-2026 Klaus Wich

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

#include "TrxDialog.h"

#include "base/_defs.h"
#include <wx/numformatter.h>
#include <wx/timectrl.h>
#include <wx/collpane.h>
#include <wx/display.h>

#include "base/_constants.h"

#include "util/mmPath.h"
#include "util/mmImage.h"
#include "util/mmAttachment.h"
#include "util/mmTextCtrl.h"
#include "util/_util.h"
#include "util/_simple.h"

#include "model/AccountModel.h"
#include "model/AttachmentModel.h"
#include "model/CategoryModel.h"
#include "model/CurrencyHistoryModel.h"
#include "model/FieldValueModel.h"
#include "model/PrefModel.h"
#include "model/SettingModel.h"
#include "model/TagModel.h"

#include "pref/ViewPref.h"

#include "import_export/webapp.h"

wxIMPLEMENT_DYNAMIC_CLASS(TrxDialog, wxDialog);

wxBEGIN_EVENT_TABLE(TrxDialog, wxDialog)
    EVT_BUTTON(ID_DIALOG_TRANS_CUSTOMFIELDS,        TrxDialog::onMoreFields)
    EVT_BUTTON(ID_DIALOG_TRANS_SETTINGS,            TrxDialog::onSettings)
    EVT_BUTTON(wxID_OK,                             TrxDialog::onOk)
    EVT_BUTTON(ID_BTN_OK_NEW,                       TrxDialog::onOk)
    EVT_BUTTON(wxID_CANCEL,                         TrxDialog::onCancel)
    EVT_CLOSE(                                      TrxDialog::onQuit)
    EVT_MENU(wxID_SAVE,                             TrxDialog::onOk)
    EVT_MENU(ID_BTN_OK_NEW,                         TrxDialog::onOk)
wxEND_EVENT_TABLE()

// -- static

wxDateTime TrxDialog::s_previousDate;

// -- constructor

TrxDialog::TrxDialog(
    wxWindow* parent_win,
    JournalKey journal_key,
    bool duplicate,
    int64 account_id,
    TrxType type
) {
    SetEvtHandlerEnabled(false);

    w_dialogBase = new mmTrxDialogBase(this);

    if (journal_key.is_initialized() &&
        Journal::setJournalData(m_journal_d, journal_key)
    ) {
        // a bill can only be duplicated
        m_mode =
            m_journal_d.key().is_scheduled() ? mmTrxDialogBase::MODE_ENTER :
            duplicate                        ? mmTrxDialogBase::MODE_ADD   :
                                               mmTrxDialogBase::MODE_UPDATE;

        for (const auto& tp_d : Journal::split(m_journal_d)) {
            wxArrayInt64 tag_id_a;
            for (const TagLinkData& gl_d : TagLinkModel::instance().find_data_a(
                TagLinkCol::WHERE_REFID(OP_EQ, tp_d.m_id))
            )
                tag_id_a.push_back(gl_d.m_tag_id);
            w_dialogBase->GetSplitArray()->push_back({
                tp_d.m_category_id, tp_d.m_amount, tp_d.m_notes, tag_id_a
            });
        }

        if (!is_edit() &&
            !SettingModel::instance().getBool(INIDB_USE_ORG_DATE_DUPLICATE, false)
        ) {
            // Use the empty transaction logic to generate the new date to be used
            TrxData emptyTrx;
            TrxModel::instance().setEmptyData(emptyTrx, account_id);
            m_journal_d.m_datetime = emptyTrx.m_datetime;
        }

        // TODO: Avoid premature clone of attachments.
        // If duplicate then we may need to copy the attachments
        if (!is_edit() && InfoModel::instance().getBool("ATTACHMENTSDUPLICATE", false)) {
            mmAttachment::clone_ref_all(
                m_journal_d.key().ref_type(), m_journal_d.key().ref_id(),
                TrxModel::s_ref_type, 0
            );
        }
    }
    else {
        m_mode = mmTrxDialogBase::MODE_ADD;
        TrxModel::instance().setEmptyData(m_journal_d, account_id);
        m_journal_d.m_type = type;
    }

    w_fv_dialog = new FieldValueDialog(
        this,
        m_journal_d.key().ref_type(),
        m_journal_d.key().ref_id(),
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

    // New transaction: set the initial focus (after the dialog is shown)
    if (is_new())
        CallAfter([this]() { w_dialogBase->SetInitialFocus(); });
}

TrxDialog::~TrxDialog()
{
    wxSize size = GetSize();
    if (w_fv_dialog->IsCustomPanelShown())
        size = wxSize(
            GetSize().GetWidth() - w_fv_dialog->GetMinWidth(),
            GetSize().GetHeight()
        );
    InfoModel::instance().saveSize("TRANSACTION_DIALOG_SIZE", size);
    delete w_dialogBase;
}

bool TrxDialog::create(
    wxWindow* parent_win,
    wxWindowID win_id,
    const wxString& caption,
    const wxPoint& pos,
    const wxSize& size,
    long style,
    const wxString& name
) {
    style |= wxRESIZE_BORDER;
    SetExtraStyle(GetExtraStyle()|wxWS_EX_BLOCK_EVENTS);
    wxDialog::Create(parent_win, win_id, caption, pos, size, style, name);

    SetEvtHandlerEnabled(false);

    createControls();

    wxString header =
        is_new()                  ? _t("New Transaction") :
        is_dup()                  ? _t("Duplicate Transaction") :
        is_enter()                ? _t("Enter Transaction") :
        !m_journal_d.is_deleted() ? _t("Edit Transaction") :
                                    _t("View Transaction");
    this->SetTitle(header);

    SetIcon(mmPath::getProgramIcon());


#ifdef __WXGTK__ // Workaround for bug http://trac.wxwidgets.org/ticket/11630
   w_dialogBase->GetDateCtrl()->Connect(
        mmTrxDialogBase::ID_DIALOG_TRANS_BUTTONDATE, wxEVT_KILL_FOCUS,
        wxFocusEventHandler(TrxDialog::onDpcKillFocus),
        nullptr, this
    );
#endif

    SetEvtHandlerEnabled(true);
    return true;
}

void TrxDialog::createControls()
{
    wxBoxSizer* box_sizer = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* box_sizer1 = new wxBoxSizer(wxHORIZONTAL);
    wxBoxSizer* box_sizer2 = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* box_sizer3 = new wxBoxSizer(wxHORIZONTAL);

    box_sizer->Add(box_sizer1, g_flagsExpand);
    box_sizer1->Add(box_sizer2, wxSizerFlags(g_flagsExpand).Border(0));
    box_sizer1->Add(box_sizer3, wxSizerFlags(g_flagsV).Expand().Border(0));

    box_sizer2->Add(w_dialogBase->CreateControls(&m_journal_d), g_flagsExpand);

    // Custom fields -----------------------------------
    w_fv_dialog->FillCustomFields(box_sizer3);

    // Button area: ------------------------------------
    wxPanel* buttons_panel = new wxPanel(this, wxID_ANY);
    wxStdDialogButtonSizer* buttons_sizer = new wxStdDialogButtonSizer;
    buttons_panel->SetSizer(buttons_sizer);

    if (!m_journal_d.is_deleted()) {
        // Save Button
        w_save_btn = new wxButton(buttons_panel, wxID_OK, _t("&Save"));
        buttons_sizer->Add(w_save_btn, wxSizerFlags(g_flagsH).Align(wxALIGN_CENTER_VERTICAL).Border(wxRIGHT, 10));

        // Save & New Button
        if (!is_edit()) {
            buttons_sizer->Add(
                new wxButton(buttons_panel, ID_BTN_OK_NEW, _t("Save and &New")),
                wxSizerFlags(g_flagsH).Align(wxALIGN_CENTER_VERTICAL).Border(wxRIGHT, 10)
            );
        }
    }

    // Cancel/Close Button
    w_cancel_btn = new wxButton(buttons_panel, wxID_CANCEL, m_journal_d.is_deleted() ? _t("&Close") : wxGetTranslation(g_CancelLabel));
    buttons_sizer->Add(w_cancel_btn, wxSizerFlags(g_flagsH).Align(wxALIGN_CENTER_VERTICAL).Border(wxRIGHT, 10));

    // Hide button
    wxBitmapButton* button_hide = new wxBitmapButton(buttons_panel,
        ID_DIALOG_TRANS_CUSTOMFIELDS,
        mmImage::bitmapBundle(mmImage::png::RIGHTARROW, mmImage::bitmapButtonSize)
    );
    button_hide->SetCanFocus(false);
    mmToolTip(button_hide, _t("Show/Hide custom fields window"));
    if (w_fv_dialog->GetCustomFieldsCount() == 0) {
        button_hide->Hide();
    }
    buttons_sizer->Add(button_hide, wxSizerFlags(g_flagsH).Align(wxALIGN_CENTER_VERTICAL).Border(wxRIGHT, 10));

    if (is_edit())
        w_cancel_btn->SetFocus();

    // Settings button
    wxBitmapButton* button_settings = new wxBitmapButton(this,
        ID_DIALOG_TRANS_SETTINGS,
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

    // ---------------------------------------------------------
    if (w_fv_dialog->GetActiveCustomFieldsCount() > 0
        || SettingModel::instance().getBool("TRANSACTION_DLG_EXTEND_CUSTOM_FIELDS", false)) {
        wxCommandEvent evt(wxEVT_BUTTON, ID_DIALOG_TRANS_CUSTOMFIELDS);
        onMoreFields(evt);
    }
    this->SetSizer(box_sizer);
    this->Fit();

    wxSize panelSize = box_sizer2->GetMinSize();
    w_min_size = wxSize(panelSize.GetWidth() + 20, panelSize.GetHeight());
    SetMinSize(w_min_size);
    box_sizer3->SetMinSize(panelSize);
    w_fv_dialog->SetMinSize(panelSize);

    const wxAcceleratorEntry entries[] = {
        wxAcceleratorEntry(wxACCEL_CTRL, static_cast<int>('S'), wxID_SAVE),
        wxAcceleratorEntry(wxACCEL_CTRL, static_cast<int>('N'), ID_BTN_OK_NEW),
        //wxAcceleratorEntry(wxACCEL_CTRL, static_cast<int>(w_dialogBase->GetHotKeyToday()), mmTrxDialogBase::ID_DIALOG_TRANS_TODAY),
    };
    wxAcceleratorTable tab(sizeof(entries) / sizeof(*entries), entries);
    SetAcceleratorTable(tab);
}

void TrxDialog::dataToControls()
{
    w_dialogBase->DataToControls(m_mode, s_previousDate);

    // Tags:
    wxArrayInt64 tag_id_a;
    for (const auto& gl_d : TagLinkModel::instance().find_data_a(
        TagLinkCol::WHERE_REFTYPE(OP_EQ, m_journal_d.key().ref_type().key_n()),
        TagLinkCol::WHERE_REFID(OP_EQ, m_journal_d.key().ref_id())
    )) {
        tag_id_a.push_back(gl_d.m_tag_id);
    }
    w_dialogBase->SetTags(tag_id_a);

    w_dialogBase->SetControlState();

    if (m_journal_d.is_deleted()) {
        w_dialogBase->DisableAll();
    }
}

// -- event handlers
void TrxDialog::reInit(bool duplicate)
{
    if (GetReturnCode() != 0) {
        SetReturnCode(0);  // necessary for wxWidgets >= 3.3.4 to show dialog again
        if (!duplicate) {
            TrxType type = m_journal_d.m_type;
            TrxModel::instance().setEmptyData(m_journal_d, m_journal_d.m_account_id);
            m_journal_d.m_type = type;

            w_dialogBase->ReInitNew();

            dataToControls();
            CallAfter([this]() { w_dialogBase->SetInitialFocus(); });
        }
    }
}

void TrxDialog::onOk(wxCommandEvent& event)
{
    if (!w_dialogBase->ControlStateToData(is_edit()))
        return;

    if (!w_fv_dialog->ValidateCustomValues())
        return;

    TrxData* trx_n;
    TrxData trx_d;
    if (is_edit()) {
        trx_n = TrxModel::instance().unsafe_get_idN_data_n(m_journal_d.m_id);
    }
    else {
        trx_d = TrxData();
        trx_n = &trx_d;
    }
    TrxModel::copy_from_trx(trx_n, m_journal_d);
    TrxModel::instance().unsafe_save_trx_n(trx_n);

    w_dialogBase->SaveSplitData(trx_n->m_id);

    if (!is_edit()) {
        mmAttachment::relocate_ref_all(
            TrxModel::s_ref_type, 0,
            TrxModel::s_ref_type, trx_n->m_id
        );
    }

    w_fv_dialog->SaveCustomValues(TrxModel::s_ref_type, trx_n->m_id);

    // Save base transaction tags
    w_dialogBase->SaveTagData(TrxModel::s_ref_type.key_n(), trx_n->m_id);

    if (event.GetId() == ID_BTN_OK_NEW) {
        // store date for next invocation
        TrxDialog::s_previousDate = w_dialogBase->GetDate();
    }
    else {
        TrxDialog::s_previousDate = wxDateTime();
    }

    m_journal_d.m_id        = trx_n->m_id;
    m_journal_d.m_sched_id  = -1;
    m_journal_d.m_repeat_id = -1;

    EndModal((
        (event.GetId() == ID_BTN_OK_NEW || wxGetKeyState(WXK_SHIFT))
    ) ? wxID_NEW : wxID_OK);
}

void TrxDialog::onMoreFields(wxCommandEvent& WXUNUSED(event))
{
    wxBitmapButton* button = static_cast<wxBitmapButton*>(FindWindow(ID_DIALOG_TRANS_CUSTOMFIELDS));
    if (button)
        button->SetBitmap(mmImage::bitmapBundle(
            w_fv_dialog->IsCustomPanelShown()
                ? mmImage::png::RIGHTARROW
                : mmImage::png::LEFTARROW,
            mmImage::bitmapButtonSize
        ));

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

void TrxDialog::onSettings(wxCommandEvent& WXUNUSED(event))
{
    w_dialogBase->ShowSettings();
}

void TrxDialog::onCancel(wxCommandEvent& WXUNUSED(event))
{
#ifndef __WXMAC__
    if (!w_cancel_btn->HasFocus() && wxGetKeyState(WXK_ESCAPE))
        return w_cancel_btn->SetFocus();
#endif

    if (!is_edit()) {
        AttachmentModel::instance().purge_ref_all(TrxModel::s_ref_type, 0);
    }
    // invalidate!
    TrxDialog::s_previousDate = wxDateTime();
    EndModal(wxID_CANCEL);
}

void TrxDialog::onQuit(wxCloseEvent& WXUNUSED(event))
{
    if (!is_edit()) {
        AttachmentModel::instance().purge_ref_all(TrxModel::s_ref_type, 0);
    }
    // invalidate!
    TrxDialog::s_previousDate = wxDateTime();
    EndModal(wxID_CANCEL);
}

#ifdef __WXGTK__ // Workaround for bug http://trac.wxwidgets.org/ticket/11630
void TrxDialog::onDpcKillFocus(wxFocusEvent& event)
{
    if (wxGetKeyState(WXK_TAB) && wxGetKeyState(WXK_SHIFT))
        w_cancel_btn->SetFocus();
    else if (wxGetKeyState(WXK_TAB))
       w_dialogBase->SetFocusOnStatusChoice();
    else if (wxGetKeyState(WXK_UP)) {
        wxCommandEvent evt(wxEVT_SPIN, wxID_ANY);
        evt.SetInt(1);
        this->GetEventHandler()->AddPendingEvent(evt);
    }
    else if (wxGetKeyState(WXK_DOWN)) {
        wxCommandEvent evt(wxEVT_SPIN, wxID_ANY);
        evt.SetInt(-1);
        this->GetEventHandler()->AddPendingEvent(evt);
    }
    else
        event.Skip();
}
#endif
