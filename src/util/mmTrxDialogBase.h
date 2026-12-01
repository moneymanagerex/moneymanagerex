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
#include "util/mmCalcValidator.h"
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

    mmDatePicker*       w_date_picker;
    wxChoice*           w_status_choice;
    mmTextCtrl*         w_amount_text;

private:
    wxStaticBox*        w_parentBox;
    wxStaticText*       w_to_account_label;
    wxStaticText*       w_cat_label;
    wxBitmapButton*     w_split_btn;
    wxTextCtrl*         w_number_text;
    wxTextCtrl*         w_notes_text;
    mmTagTextCtrl*      w_tag_text;
    wxBitmapButton*     w_attachment_btn;
    mmColorButton*      w_color_btn;
    wxBitmapButton*     w_auto_btn;
    wxBitmapButton*     w_invert_btn;
    wxBitmapButton*     w_calc_btn;
    wxBitmapButton*     w_today;
    mmCalcPopup*        w_calc_popup;
    mmTextCtrl*         w_calc_text;
    wxButton*           w_freq_notes_btn;
    wxStaticText*       w_type_label;
    wxStaticText*       w_tag_label;
    wxStaticText*       w_color_label;
    wxStaticText*       w_notes_label;
    wxStaticText*       w_number_label;
    wxStaticText*       w_status_label;

    wxStaticText*       w_account_label;
    mmComboBoxAccount*  w_to_account_text;
    wxStaticText*       w_payee_label;
    mmComboBoxPayee*    w_payee_text;
    mmComboBoxCategory* w_cat_text;
    wxChoice*           w_type_choice;
    mmComboBoxAccount*  w_account_text;
    mmTextCtrl*         w_to_amount_text;
    wxCheckBox*         w_advanced_cb;

private:
    enum
    {
        SETTING_SHOW_AMOUNT_LAST,
        SETTING_SHOW_ACCOUNT,
        SETTING_SHOW_TYPE,
        SETTING_SHOW_TAGS,
        SETTING_SHOW_STATUS,
        SETTING_SHOW_NUMBER,
        SETTING_SHOW_NOTES,
        SETTING_SHOW_COLOR,
        SETTING_SHOW_ATTACHMENTS,
        SETTING_size
    };

    MODE                m_mode = MODE_ADD;
    wxWindow*           m_parent;
    wxStaticBoxSizer*   m_parentSizer;
    bool                m_addNewPayeeFlag = false;
    bool                m_checkPayee_b;
    bool                m_settings[SETTING_size];

// -- methods
public:
    bool is_new() { return (m_mode == MODE_ADD && m_baseData_p && m_baseData_p->m_id <= 0); }
    bool is_dup() { return (m_mode == MODE_ADD && m_baseData_p && m_baseData_p->m_id > 0); }
    bool is_edit() { return (m_mode == MODE_UPDATE); }
    bool is_enter() { return (m_mode == MODE_ENTER); }

    wxSizer* createControls(TrxBaseData* baseDataPtr);
    void dataToControls(MODE mode);
    void setControlState();
    void disableAll();
    bool ControlStateToData(bool isEdit = true);
    int  getMinSize();

    void saveSplitData(int64 trx_id = -1, bool isSched = false);
    void saveTagData(RefTypeN reftype, int64 id);
    void showSettings();

    // inline:
    const wxArrayInt64 getTags();
    void setTags(const wxArrayInt64& tagIds);
    void setTagText(const wxString& tagtxt);
    const std::vector<Split>* getSplits();
    wxDateTime getDate();
    void setDate(wxDateTime date);


private:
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
    void onSettingMenuChecked(  wxCommandEvent&    event);
    void onSettingMenuDefault(  wxCommandEvent&    event);
    void onSettingMenuCustom(   wxCommandEvent&    event);
    void onAmountSetFocus(      wxFocusEvent&      event);
    void onCategoryKey(         wxKeyEvent&        event);
    void onPayeeKey(            wxKeyEvent&        event);

    void setCategoryForPayee(const PayeeData* payee_n);
    bool validateData(bool isEdit = true);
    void setCategoryLabel();
    void setPayee();
    void setStaticTooltips();
    void setDynamicTooltips();
    void addAmountControls(wxFlexGridSizer* flex_sizer, bool tabFocusAll);
};

inline  const wxArrayInt64 mmTrxDialogBase::getTags() { return w_tag_text->GetTagIDs(); }
inline void mmTrxDialogBase::setTags(const wxArrayInt64& tagIds) { w_tag_text->SetTags(tagIds); }
inline void mmTrxDialogBase::setTagText( const wxString& tagtxt) { w_tag_text->SetText(tagtxt); }
inline const std::vector<Split>* mmTrxDialogBase::getSplits() { return &m_split_a; }
inline  wxDateTime mmTrxDialogBase::getDate() { return w_date_picker->GetValue(); }
inline  void mmTrxDialogBase::setDate(wxDateTime date) { w_date_picker->setValue(date); }

// --- Conversion support functions

template <std::size_t N>
wxArrayString boolArray2wxArrayString(const bool (&values)[N]);

template <std::size_t N>
bool wxArrayString2BoolArray(const wxArrayString& values, bool (&result)[N]);