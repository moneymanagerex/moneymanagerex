/*******************************************************
 Copyright (C) 2006 Madhan Kanagavel
 Copyright (C) 2025 Mark Whalley (mark@ipx.co.uk)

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
#include <vector>
#include <map>
#include <wx/dialog.h>
#include <wx/dataview.h>

#include "util/mmColorButton.h"
#include "util/_simple.h"
#include "model/TrxModel.h"

class wxSpinCtrl;
class wxSpinEvent;
class wxListBox;
class wxListCtrl;
class wxChoice;
class wxTextCtrl;
class wxStaticBox;
class wxCheckBox;

#define ID_MYDIALOG8 10040
#define SYMBOL_UNIVCSVDIALOG_STYLE wxCAPTION|wxRESIZE_BORDER|wxSYSTEM_MENU|wxCLOSE_BOX
#define SYMBOL_UNIVCSVDIALOG_IDNAME ID_MYDIALOG8
#define SYMBOL_UNIVCSVDIALOG_SIZE wxSize(400, 300)
#define SYMBOL_UNIVCSVDIALOG_POSITION wxDefaultPosition
#define ID_LISTBOX 10090
#define ID_PANEL10 10091
#define ID_PANEL_LOGS 10092
#define ID_UNIVCSVBUTTON_IMPORT 10094
#define ID_UNIVCSVBUTTON_EXPORT 10095
#define ID_LISTBOX_CANDICATE 10099
#define wxID_BROWSE 10100
#define wxID_RADIO_BOX 10101
#define wxID_STANDARD 10102
#define wxID_ACCOUNT 10103
#define ID_UD_DELIMIT 10104
#define ID_FILE_NAME 10105
#define ID_DATE_FORMAT 10106
#define ID_ENCODING 10107
#define ID_FIRST_ROW 10108
#define ID_LAST_ROW 10109
#define ID_UD_DECIMAL 10110
#define wxID_CHECKBOX_CLICK 10111
#define wxID_DATES_CHECKBOX_CLICK 10112
////@end control identifiers

/*!
 * Compatibility
 */

#ifndef wxCLOSE_BOX
#define wxCLOSE_BOX 0x1000
#endif
#ifndef wxFIXED_MINSIZE
#define wxFIXED_MINSIZE 0
#endif

class ITransactionsFile;

class mmUnivCSVDialog: public wxDialog
{
    wxDECLARE_DYNAMIC_CLASS(mmUnivCSVDialog);
    wxDECLARE_EVENT_TABLE();

public:
    enum EDialogType
    {
        DIALOG_TYPE_IMPORT_CSV,
        DIALOG_TYPE_EXPORT_CSV,
        DIALOG_TYPE_IMPORT_XML,
        DIALOG_TYPE_EXPORT_XML
    };

    /// Constructors
    mmUnivCSVDialog();
    mmUnivCSVDialog(wxWindow* parent, EDialogType dialogType, int64 account_id,
                    const wxString& file_path = wxEmptyString,
                    wxWindowID id = SYMBOL_UNIVCSVDIALOG_IDNAME,
                    const wxPoint& pos = SYMBOL_UNIVCSVDIALOG_POSITION,
                    const wxSize& size = SYMBOL_UNIVCSVDIALOG_SIZE,
                    long style = SYMBOL_UNIVCSVDIALOG_STYLE);

    bool isImportCompletedSuccessfully() const;
    int64 ImportedAccountID() const;
    bool IsImporter() const;
    bool IsXML() const;
    bool IsCSV() const;
    wxString GetSettingsPrfix() const;

private:
    wxButton* bImport_ = nullptr;

    enum EUnivCvs
    {
        UNIV_CSV_ID = 0,
        UNIV_CSV_DATE,
        UNIV_CSV_STATUS,
        UNIV_CSV_TYPE,
        UNIV_CSV_ACCOUNT,
        UNIV_CSV_PAYEE,
        UNIV_CSV_AMOUNT,
        UNIV_CSV_CURRENCY,
        UNIV_CSV_CATEGORY,
        UNIV_CSV_SUBCATEGORY,
        UNIV_CSV_TAGS,
        UNIV_CSV_TRANSNUM,
        UNIV_CSV_NOTES,
        UNIV_CSV_DONTCARE,
        UNIV_CSV_WITHDRAWAL,
        UNIV_CSV_DEPOSIT,
        UNIV_CSV_BALANCE,
        UNIV_CSV_LAST,
        UNIV_CSV_COMPANY_NAME,
        UNIV_CSV_SYMBOL,
        UNIV_CSV_SHARE_TOTAL,
        UNIV_CSV_CURRENT_PRICE,
        UNIV_CSV_AVG_SHARE_PRICE,
        UNIV_CSV_TOTAL_COST,
        UNIV_CSV_REAL_GAIN,
        UNIV_CSV_UNREAL_GAIN,
        UNIV_CSV_CURRENT_TOTAL_VALUE,
        UNIV_CSV_COMMISSION
    };

private:
    struct tran_holder
    {
        wxDateTime Date;
        wxString Type = TrxType(TrxType::e_withdrawal).key();
        wxString Status = TrxStatus(TrxStatus::e_unreconciled).key();
        int64 ToAccountID = -1;
        double ToAmount = 0.0;
        int64 PayeeID = -1;
        int64 CategoryID = -1;
        wxArrayInt64 tagIDs;
        double Amount = 0.0;
        wxString Number;
        wxString Notes;
        bool valid = true;
        wxString PayeeMatchNotes;
        wxString OriginalPayeeText;
        std::map<int64, wxString> customFieldData;
    };
private:
    EDialogType dialogType_ = EDialogType::DIALOG_TYPE_IMPORT_CSV;
    int64 m_account_id = -1;
    wxString m_file_path;
    wxString delimit_ = ",";
    wxString decimal_;

    wxListBox* csvFieldCandicate_ = nullptr;
    wxListBox* csvListBox_ = nullptr;

    wxButton* m_button_add_ = nullptr;
    wxButton* m_button_remove_ = nullptr;
    wxChoice* m_choice_account_ = nullptr;
    wxNotebook* m_preview_notebook = nullptr;
    wxListCtrl* m_list_ctrl_ = nullptr; //preview
    wxTextCtrl* m_text_ctrl_ = nullptr;
    wxChoice* m_choice_preset_name = nullptr;
    wxTextCtrl* log_field_ = nullptr;
    wxTextCtrl* m_textDelimiter = nullptr;
    wxCheckBox* m_haveDatesCheckBox = nullptr;
    mmDatePicker* m_date_picker_start = nullptr;
    mmDatePicker* m_date_picker_end = nullptr;
    wxCheckBox* m_exportStocksCheckBox = nullptr;
    wxSpinCtrl* m_spinIgnoreFirstRows_ = nullptr;
    wxSpinCtrl* m_spinIgnoreLastRows_ = nullptr;

    std::map <int, std::pair<wxString, int64> > CSVFieldName_; // index, name, id (for custom fields id)
    std::vector < std::pair <int, int>> csvFieldOrder_; // index, width
private:
    wxChoice* choiceDateFormat_ = nullptr;
    wxChoice* m_choiceEncoding = nullptr;
    wxString date_format_;
    mmColorButton* colorButton_ = nullptr;
    wxCheckBox* colorCheckBox_ = nullptr;
    wxCheckBox* m_checkbox_preset_default = nullptr;

    wxChoice* m_choiceAmountFieldSign = nullptr;
    mmChoiceAmountMask* m_choiceDecimalSeparator = nullptr;
    enum amountFieldSignValues { PositiveIsDeposit, PositiveIsWithdrawal, DefindByType };
    wxCheckBox* m_checkBoxExportTitles = nullptr;

    int64 accountID_ = -1;
    bool importSuccessful_ = false;
    bool m_userDefinedDateMask = false;
    int m_object_in_focus = wxID_ANY;
    bool m_reverce_sign = false;
    wxString depositType_;
    std::map <wxString, std::tuple<int64, wxString, wxString>, caseInsensitiveComparator> m_CSVpayeeNames;
    wxArrayString m_payee_names;
    std::map <wxString, int64, caseInsensitiveComparator> m_CSVcategoryNames;
    std::map<std::pair <int64, wxString>, std::map<int, std::pair<wxString, wxRegEx>> > payeeMatchPatterns_;
    bool payeeRegExInitialized_ = false;
    wxCheckBox* payeeMatchCheckBox_ = nullptr;
    wxCheckBox* payeeMatchAddNotes_ = nullptr;
    wxCheckBox* payeeMatchUseUnknown_ = nullptr;
    wxCheckBox* payeeCopyToNotes_ = nullptr;
    wxDataViewListCtrl* payeeListBox_ = nullptr;
    wxDataViewListCtrl* categoryListBox_ = nullptr;
    std::map<wxString, wxString> m_preset_id;
    std::map<int64, wxString> m_acct_default_preset;

    /// Creation
    bool Create(wxWindow* parent,
                const wxString& caption,
                wxWindowID id = SYMBOL_UNIVCSVDIALOG_IDNAME,
                const wxPoint& pos = SYMBOL_UNIVCSVDIALOG_POSITION,
                const wxSize& size = SYMBOL_UNIVCSVDIALOG_SIZE,
                long style = SYMBOL_UNIVCSVDIALOG_STYLE);
private:
    /// Creates the controls and sizers
    void CreateControls();
    void OnAdd(wxCommandEvent& event);
    bool validateData(tran_holder & holder, wxString& message);
    void OnImport(wxCommandEvent& event);
    void OnExport(wxCommandEvent& event);
    void OnRemove(wxCommandEvent& event);
    bool isIndexPresent(int index) const;
    const wxString getCSVFieldName(int index) const;
    void parseToken(int index, const wxString& token, tran_holder& holder);
    void OnSettingsSave(wxCommandEvent& event);
    void OnMoveUp(wxCommandEvent& event);
    void OnMoveDown(wxCommandEvent& event);
    void OnStandard(wxCommandEvent& event);
    void OnButtonClearClick(wxCommandEvent& event);
    void OnFileBrowse(wxCommandEvent& event);
    void OnListBox(wxCommandEvent& event);
    void OnColumnResize(wxListEvent& event);
    void OnDelimiterChange(wxCommandEvent&);
    void OnHaveStocksChange(wxCommandEvent& event);
    void OnHaveDatesChange(wxCommandEvent& event);
    void OnStartDateChange(wxDateEvent& event);
    void OnEndDateChange(wxDateEvent& event);
    void OnDecimalChange(wxCommandEvent& event);
    void OnButtonClear(wxCommandEvent& event);
    void OnFileNameEntered(wxCommandEvent& event);
    void OnFileNameChanged(wxCommandEvent& event);
    void OnChoiceChanged(wxCommandEvent& event);
    void changeFocus(wxChildFocusEvent& event);
    void OnSpinCtrlIgnoreRows(wxSpinEvent& event);
    void OnCheckboxClick(wxCommandEvent& event);
    void OnMenuSelected(wxCommandEvent&);
    void OnShowPayeeDialog(wxMouseEvent&);
    void OnShowCategDialog(wxMouseEvent&);
    void saveAccountPresets();
    bool validateCustomFieldData(int64 fieldId, wxString& value, wxString& log_message);
private:
    void OnLoad();
    void UpdateListItemBackground();
    void update_preview();
    void initDelimiter();
    void initDateMask();
    void refreshTabs(int tabs);
    void updatePayeeOptions();
    bool useUnknownForUnmatchedPayees() const;
    void compilePayeeRegEx();
    std::tuple<int64, wxString, wxString> resolvePayee(const wxString& payee_name);
    void validatePayees();
    void validateCategories();

    bool ShowToolTips();
    void OnSettingsSelected(wxCommandEvent&);
    const wxString GetStoredSettings(int id) const;
    void SetSettings(const wxString &data);
    ITransactionsFile *CreateFileHandler();
};

inline bool mmUnivCSVDialog::isImportCompletedSuccessfully() const
{
    return importSuccessful_;
}
inline int64 mmUnivCSVDialog::ImportedAccountID() const
{
    return accountID_;
}

inline bool mmUnivCSVDialog::IsImporter() const
{
    return dialogType_ == DIALOG_TYPE_IMPORT_CSV || dialogType_ == DIALOG_TYPE_IMPORT_XML;
}
inline bool mmUnivCSVDialog::IsXML() const
{
    return dialogType_ == DIALOG_TYPE_IMPORT_XML || dialogType_ == DIALOG_TYPE_EXPORT_XML;
}
inline bool mmUnivCSVDialog::IsCSV() const
{
    return !IsXML();
}
inline wxString mmUnivCSVDialog::GetSettingsPrfix() const
{
    return IsXML() ? "XML_SETTINGS_%d" : "CSV_SETTINGS_%d";
}

