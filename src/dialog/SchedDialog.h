/*******************************************************
 Copyright (C) 2006 Madhan Kanagavel
 Copyright (C) 2016 Stefano Giorgio
 Copyright (C) 2016 - 2022 Nikolay Akimov
 Copyright (C) 2022 Mark Whalley (mark@ipx.co.uk)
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

#pragma once

#include "base/_defs.h"
#include "util/mmTrxDialogBase.h"
#include "util/mmDatePicker.h"
#include "util/mmCalcPopup.h"
#include "util/mmColorButton.h"
#include "util/_simple.h"

#include "model/SchedModel.h"
#include "model/TrxModel.h"

#include "FieldValueDialog.h"

class wxStaticText;
class mmTextCtrl;
class wxCalendarCtrl;
class wxCalendarEvent;
class wxCheckBox;
class wxChoice;
class wxBitmapButton;

class SchedDialog : public wxDialog
{
    wxDECLARE_DYNAMIC_CLASS(SchedDialog);
    wxDECLARE_EVENT_TABLE();

// -- static

private:
    enum
    {
        ID_DIALOG_TRANS_BUTTONTRANSNUMPREV = mmTrxDialogBase::size,
        ID_DIALOG_BD_COMBOBOX_REPEATS,
        ID_DIALOG_BD_TEXTCTRL_NUM_TIMES,
        ID_DIALOG_BD_CHECKBOX_AUTO_EXECUTE_USERACK,
        ID_DIALOG_BD_CHECKBOX_AUTO_EXECUTE_SILENT,
        ID_DIALOG_BD_DUE_DATE,
        ID_BTN_CUSTOMFIELDS,
        ID_DIALOG_BD_SETTINGS,
        ID_CUSTOMFIELDS    // must be last in the list
    };

private:
    //const wxString s_payeeWithdrawalTip = _t("Specify where the transaction is going to");
    //const wxString s_amountNormalTip    = _t("Specify the amount for this transaction");
    //const wxString s_amountTransferTip  = _t("Specify the amount to be transferred");

// -- state

private:
    mmTrxDialogBase::MODE m_mode = mmTrxDialogBase::MODE_ADD;
    bool m_advanced = false;

    SchedData m_sched_d = SchedData();

    int64 m_sched_id;
    wxArrayInt64 m_tag_id_a;
    bool m_is_transfer = false;
    bool m_mode_suggested = false;
    bool m_mode_automated = false;

    mmTrxDialogBase*    w_dialogBase;
    wxSharedPtr<FieldValueDialog> w_fv_dialog;
    wxSize              w_min_size;
    wxTextCtrl*         w_repeat_num_text   = nullptr;
    wxButton*           w_cancel_btn        = nullptr;
    mmDatePicker*       w_due_date          = nullptr; // Stored in NEXTOCCURRENCEDATE
    wxChoice*           w_freq_choice       = nullptr;
    wxCheckBox*         w_mode_suggested_cb = nullptr;
    wxCheckBox*         w_mode_automated_cb = nullptr;
    wxStaticText*       w_static_freq       = nullptr;
    wxStaticText*       w_static_repeat_num = nullptr;
    wxBitmapButton*     w_repeat_prev_btn   = nullptr;
    wxBitmapButton*     w_repeat_next_btn   = nullptr;

public:
    bool is_new() { return (m_mode == mmTrxDialogBase::MODE_ADD && m_sched_d.m_id <= 0); }
    bool is_dup() { return (m_mode == mmTrxDialogBase::MODE_ADD && m_sched_d.m_id > 0); }
    bool is_edit() { return (m_mode == mmTrxDialogBase::MODE_UPDATE); }
    bool is_enter() { return (m_mode == mmTrxDialogBase::MODE_ENTER); }
    auto sched_id() -> int64 { return m_sched_id; }

// -- constructor

public:
    SchedDialog() {}
    SchedDialog(
        wxWindow* parent_win,
        mmTrxDialogBase::MODE mode,
        int64 sched_id_n,
        TrxType type = TrxType::e_withdrawal
    );
    ~SchedDialog();

private:
    bool create(
        wxWindow* parent,
        wxWindowID id = wxID_ANY,
        const wxString& caption = _t("New Scheduled Transaction"),
        const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxDefaultSize,
        long style = wxCAPTION | wxSYSTEM_MENU | wxCLOSE_BOX,
        const wxString& name = "Scheduled Transaction Dialog"
    );
    void createControls();
    wxSizer* createScheduleDetails(wxWindow* parent);
    void dataToControls();

// -- methods

public:
    void setDialogHeader(const wxString& header);
    void setDialogParameters(int64 trx_id);

private:
    auto getRepeatFreq() -> RepeatFreq;
    void setRepeatDetails();

// -- event handlers

private:
    void onQuit(                        wxCloseEvent&      event);
    void onOk(                          wxCommandEvent&    event);
    void onCancel(                      wxCommandEvent&    event);
    void onAutoExecutionUserAckChecked( wxCommandEvent&    event);
    void onAutoExecutionSilentChecked(  wxCommandEvent&    event);
    void onRepeatTypeChanged(           wxCommandEvent&    event);
    void onsetPrevOrNextRepeatDate(     wxCommandEvent&    event);
    void onMoreFields(                  wxCommandEvent&    event);
    void onSettings(                    wxCommandEvent&    event);
};
