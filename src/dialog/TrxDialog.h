/*******************************************************
 Copyright (C) 2006 Madhan Kanagavel
 Copyright (C) 2011-2017 Nikolay Akimov
 Copyright (C) 2011-2017 Stefano Giorgio [stef145g]
 Copyright (C) 2022 Mark Whalley (mark@ipx.co.uk)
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

#pragma once

#include "base/_defs.h"
#include "util/mmTrxDialogBase.h"
#include "util/mmDatePicker.h"
#include "util/mmCalcPopup.h"
#include "util/mmColorButton.h"
#include "util/_simple.h"

#include "model/TrxModel.h"
#include "model/PayeeModel.h"
#include "model/FieldValueModel.h"
#include "model/TrxSplitModel.h"
#include "model/Journal.h"

#include "FieldValueDialog.h"

class mmTextCtrl;
class wxString;
class FieldValueDialog;

class TrxDialog : public wxDialog
{
    wxDECLARE_DYNAMIC_CLASS(TrxDialog);
    wxDECLARE_EVENT_TABLE();

// -- static

private:
    enum
    {
        // Transaction Dialog
        ID_BTN_OK_NEW = mmTrxDialogBase::size,
        ID_DIALOG_TRANS_CUSTOMFIELDS,
        ID_CUSTOMFIELDS      // must be last in the list
    };

    // Store used date between two invocations for save & new
    static wxDateTime s_previousDate;

// -- state

private:
    mmTrxDialogBase::MODE m_mode = mmTrxDialogBase::MODE_ADD;
    mmTrxDialogBase* w_dialogBase;

    Journal::Data m_journal_d;
    bool m_altRefreshDone     = false;
   /* bool m_skip_amount_init   = false;
    bool m_skip_payee_init    = false;
    bool m_skip_notes_init    = false;
    bool m_skip_category_init = false;
    bool m_skip_tag_init      = false;
    bool m_skip_tooltips_init = false;*/

    wxSize w_min_size;
    wxSharedPtr<FieldValueDialog> w_fv_dialog;

    wxButton*           w_cancel_btn       = nullptr;


//        MODE_NEW  => is_new()
//        MODE_DUP  => is_dup() || is_enter()
//        MODE_EDIT => is_edit()

public:
    bool is_new() { return (m_mode == mmTrxDialogBase::MODE_ADD && m_journal_d.m_id <= 0); }
    bool is_dup() { return (m_mode == mmTrxDialogBase::MODE_ADD && m_journal_d.m_id > 0); }
    bool is_edit() { return (m_mode == mmTrxDialogBase::MODE_UPDATE); }
    bool is_enter() { return (m_mode == mmTrxDialogBase::MODE_ENTER); }
    auto trx_id() const -> int64 { return m_journal_d.m_id; }
    auto trx_account_id() const -> int64 { return m_journal_d.m_account_id; }
    auto trx_to_account_id() const -> int64 { return m_journal_d.m_to_account_id_n; }

// -- constructor

public:
    TrxDialog() {}
    virtual ~TrxDialog();

    TrxDialog(
        wxWindow* parent_win,
        JournalKey journal_key,
        bool duplicate = false,
        int64 account_id = -1,
        TrxType type = TrxType(TrxType::e_withdrawal)
    );

private:
    bool create(
        wxWindow* parent_win,
        wxWindowID win_id = wxID_ANY,
        const wxString& caption = _t("Transactions Dialog"),
        const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxDefaultSize,
        long style = wxCAPTION | wxSYSTEM_MENU | wxCLOSE_BOX,
        const wxString& name = "Transactions Dialog"
    );
    void createControls();
    void dataToControls();

public:
    void reInit(bool duplicate);

// -- event handlers
private:
    void onOk(                wxCommandEvent&    event);
    void onMoreFields(        wxCommandEvent&    event);
    void onCancel(            wxCommandEvent&    event);
    void onQuit(              wxCloseEvent&      event);

#ifdef __WXGTK__ // Workaround for bug http://trac.wxwidgets.org/ticket/11630
    void onDpcKillFocus(      wxFocusEvent&      event);
#endif
};
