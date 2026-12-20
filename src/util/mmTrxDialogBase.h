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

 // Defines the basic transaction dialog component

#pragma once

#include "base/_defs.h"

#include "data/TrxData.h"
#include "data/SchedData.h"

#include "util/_util.h"
#include "util/mmDatePicker.h"
#include "util/mmCalcPopup.h"
#include "util/mmColorButton.h"
#include "util/_simple.h"

#include "model/Journal.h"
#include "model/PayeeModel.h"


class mmTrxDialogBase: public wxDialog
{
    wxDECLARE_DYNAMIC_CLASS(mmTrxDialogBase);

public:
    mmTrxDialogBase();
    mmTrxDialogBase(wxDialog* parent);
    virtual ~mmTrxDialogBase();

public:
    enum MODE
    {
        MODE_ADD = 0,  // new
        MODE_UPDATE,   // edit
        MODE_ENTER,
    };

    enum
    {
        ID_DIALOG_TRANS_TYPE  = wxID_HIGHEST + 897,
        ID_DIALOG_TRANS_BUTTONDATE,
        ID_DIALOG_TRANS_ADVANCED_CHECKBOX,
        ID_DIALOG_TRANS_TODAY,
        mmID_TEXTAMOUNT,
        mmID_TOACCOUNT_LABEL,
        mmID_TOTEXTAMOUNT,
        ID_DIALOG_TRANS_CATEGLABEL2,
        mmID_CATEGORY_SPLIT,
        ID_DIALOG_TRANS_STATUS,
        ID_DIALOG_TRANS_TEXTNUMBER,
        ID_DIALOG_TRANS_TEXTNOTES,
        ID_DIALOG_TRANS_BUTTONTRANSNUM,
        ID_DIALOG_TRANS_BUTTON_FREQENTNOTES,
        mmID_ACCOUNTNAME,
        mmID_TOACCOUNTNAME,
        ID_DIALOG_PAYEE,
        ID_DIALOG_TRANS_TAGS,
        size    // MUST be the latest
    };

    // methods
    wxSizer* CreateControls(TrxBaseData* baseDataPtr);
    void DataToControls(MODE mode, wxDateTime sdate = wxDateTime());
    void ReInitNew();
    void SetControlState(bool accountChanged = false);
    void DisableAll();
    bool ControlStateToData(bool isEdit = true);
    int  GetMinSize();

    void SaveSplitData(int64 trx_id = -1, bool isSched = false);
    void SaveTagData(RefTypeN reftype, int64 id);
    void ShowSettings();

    // - inline:
    inline const wxArrayInt64 GetTags() { return w_tag_text->GetTagIDs(); }
    inline void SetTags(const wxArrayInt64& tagIds) { w_tag_text->SetTags(tagIds); }
    inline void SetTagText( const wxString& tagtxt) { w_tag_text->SetText(tagtxt); }
    inline const std::vector<Split>* GetSplits() { return &m_split_a; }
    inline mmDatePicker* GetDateCtrl() { return w_date_picker; }
    inline wxDateTime GetDate() { return w_date_picker->GetValue(); }
    inline void SetDate(wxDateTime date) { w_date_picker->setValue(date); }
    inline void SetFocusOnStatusChoice() { w_status_choice->SetFocus(); }
    void SetInitialFocus();
    inline std::vector<Split>* GetSplitArray() { return &m_split_a; }
    inline wxChar GetHotKeyToday() { return m_hotkeyToday; }


private:
    enum
    {
        SETTING_SHOW_ACCOUNT,
        SETTING_SHOW_TYPE,
        SETTING_SHOW_EXTENDED_TYPE,
        SETTING_SHOW_TAGS,
        SETTING_SHOW_STATUS,
        SETTING_SHOW_NUMBER,
        SETTING_SHOW_NOTES,
        SETTING_SHOW_FREQ_NOTES,
        SETTING_SHOW_COLOR,
        SETTING_SHOW_ATTACHMENTS,
        SETTING_SHOW_AMOUNT_LAST,
        SETTING_size
    };

    wxWindow*               m_parent;
    wxStaticBox*            w_parentBox;
    wxStaticBoxSizer*       m_parentSizer;

    wxBitmapButton*         w_attachment_btn;
    wxBitmapButton*         w_split_btn;
    wxBitmapButton*         w_auto_btn;
    wxBitmapButton*         w_invert_btn;
    wxBitmapButton*         w_calc_btn;
    wxBitmapButton*         w_today;
    wxButton*               w_freq_notes_btn;

    wxStaticText*           w_type_label;
    wxStaticText*           w_tag_label;
    wxStaticText*           w_color_label;
    wxStaticText*           w_notes_label;
    wxStaticText*           w_number_label;
    wxStaticText*           w_status_label;
    wxStaticText*           w_account_label;
    wxStaticText*           w_payee_label;
    wxStaticText*           w_to_account_label;
    wxStaticText*           w_cat_label;

    wxCheckBox*             w_advanced_cb;

    wxChoice*               w_status_choice;
    wxChoice*               w_type_choice;

    wxTextCtrl*             w_number_text;
    wxTextCtrl*             w_notes_text;

    mmColorButton*          w_color_btn;
    mmCalcPopup*            w_calc_popup;
    mmDatePicker*           w_date_picker;
    mmTagTextCtrl*          w_tag_text;

    mmComboBoxPayee*        w_payee_text;
    mmComboBoxCategory*     w_cat_text;

    mmComboBoxAccount*      w_account_text;
    mmComboBoxAccount*      w_to_account_text;

    mmTextCtrl*             w_amount_text;
    mmTextCtrl*             w_to_amount_text;
    mmTextCtrl*             w_calc_text;

    MODE                    m_mode = MODE_ADD;

    bool                    m_addNewPayeeFlag = false;
    bool                    m_checkPayee_b;
    bool                    m_settings[SETTING_size];
    bool                    m_forceAccount = false;

    std::vector<wxString>   m_freq_notes_a;
    TrxBaseData*            m_baseData_p;
    std::vector<Split>      m_split_a;

    struct WindowInfo{
        wxWindow* window;
        int id;
    };
    std::vector<WindowInfo> m_focus_seq_a;

    int                     m_selectedCtrlId = -1;
    wxChar                  m_hotkeyToday = ';';


    // -- methods
    bool is_new() { return (m_mode == MODE_ADD && m_baseData_p && m_baseData_p->m_id <= 0); }
    bool is_dup() { return (m_mode == MODE_ADD && m_baseData_p && m_baseData_p->m_id > 0); }
    bool is_edit() { return (m_mode == MODE_UPDATE); }
    bool is_enter() { return (m_mode == MODE_ENTER); }

    void onCalculator(          wxCommandEvent&    event);
    void onSwitch(              wxCommandEvent&    event);
    void onToday(               wxCommandEvent&    event);
    void onAutoTransNum(        wxCommandEvent&    event);
    void onFrequentUsedNotes(   wxCommandEvent&    event);
    void onNoteSelected(        wxCommandEvent&    event);
    void onAttachments(         wxCommandEvent&    event);
    void onTransTypeChanged(    wxCommandEvent&    event);
    void onSplitCategories(     wxCommandEvent&    event);
    void onPayeeTextChanged(    wxCommandEvent&    event);
    void onAccountUpdated(      wxCommandEvent&    event);
    void onToAccountUpdated(    wxCommandEvent&    event);
    void onSettingMenuChecked(  wxCommandEvent&    event);
    void onSettingMenuDefault(  wxCommandEvent&    event);
    void onSettingMenuCustom(   wxCommandEvent&    event);
    void onAmountSetFocus(      wxFocusEvent&      event);
    void onCharHook(            wxKeyEvent&        event);

    void setCategoryForPayee(const PayeeData* payee_n);
    void setAccountTextData(mmComboBoxAccount* accountCtrl, mmTextCtrl* amountCtrl, int64& accountid);
    bool validateData(bool isEdit = true);
    void setCategoryLabel();
    void setPayee();
    void setStaticTooltips();
    void setDynamicTooltips();
    void addAmountControls(wxFlexGridSizer* flex_sizer);
    void showReOpenHint();
    void setSettingDefault();
    void createFocusSequence();
    wxWindow* getNextOrPrevCtrlFromFocusSeq(int id, bool prev);
    bool moveFocus(int id, bool prev = false);
};

// --- Conversion support functions

template <std::size_t N>
wxArrayString boolArray2wxArrayString(const bool (&values)[N]);

template <std::size_t N>
bool wxArrayString2BoolArray(const wxArrayString& values, bool (&result)[N]);
