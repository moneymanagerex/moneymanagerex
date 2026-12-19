/*******************************************************
 Copyright (C) 2006 Madhan Kanagavel
 Copyright (c) 2013,2014 Guan Lisheng (guanlisheng@gmail.com)
 Copyright (C) 2015, 2019, 2021 Nikolay Akimov
 Copyright (C) 2015 Yosef
 Copyright (C) 2022, 2025 Mark Whalley (mark@ipx.co.uk)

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

#include "base/_defs.h"
#include <algorithm>
#include <cctype>
#include <string>
#include <memory>
#include <regex>
#include <wx/xml/xml.h>
#include <wx/spinctrl.h>
#include <wx/display.h>

#include "base/_constants.h"
#include "base/mmPlatform.h"
#include "base/mmListBoxItem.h"
#include "util/mmPath.h"
#include "util/mmImage.h"
#include "util/mmDatePicker.h"
#include "util/mmDateParser.h"
#include "util/mmSepParser.h"
#include "util/_util.h"
#include "util/_simple.h"

#include "model/CategoryModel.h"
#include "model/FieldValueModel.h"
#include "model/InfoModel.h"
#include "model/PayeeModel.h"
#include "model/PrefModel.h"
#include "model/SettingModel.h"
#include "model/StockModel.h"
#include "model/TagModel.h"

#include "manager/CategoryManager.h"
#include "manager/PayeeManager.h"
#include "univcsvdialog.h"
#include "parsers.h"
#include "webapp.h"

enum tab_id {
    DATA_TAB = 1,
    PAYEE_TAB = 2,
    CAT_TAB = 4,
};

wxIMPLEMENT_DYNAMIC_CLASS(mmUnivCSVDialog, wxDialog);

wxBEGIN_EVENT_TABLE(mmUnivCSVDialog, wxDialog)
    EVT_BUTTON(ID_UNIVCSVBUTTON_IMPORT,     mmUnivCSVDialog::OnImport)
    EVT_BUTTON(ID_UNIVCSVBUTTON_EXPORT,     mmUnivCSVDialog::OnExport)
    EVT_BUTTON(wxID_REMOVE,                 mmUnivCSVDialog::OnRemove)
    EVT_BUTTON(wxID_ADD,                    mmUnivCSVDialog::OnAdd)
    EVT_BUTTON(wxID_SAVEAS,                 mmUnivCSVDialog::OnSettingsSave)
    EVT_BUTTON(wxID_UP,                     mmUnivCSVDialog::OnMoveUp)
    EVT_BUTTON(wxID_DOWN,                   mmUnivCSVDialog::OnMoveDown)
    EVT_BUTTON(wxID_CLEAR,                  mmUnivCSVDialog::OnButtonClearClick)
    EVT_BUTTON(wxID_STANDARD,               mmUnivCSVDialog::OnStandard)
    EVT_BUTTON(wxID_BROWSE,                 mmUnivCSVDialog::OnFileBrowse)
    EVT_LISTBOX_DCLICK(wxID_ANY,            mmUnivCSVDialog::OnListBox)
    EVT_CHOICE(wxID_ANY,                    mmUnivCSVDialog::OnChoiceChanged)
    EVT_CHECKBOX(wxID_ANY,                  mmUnivCSVDialog::OnCheckboxClick)
    EVT_CHECKBOX(wxID_DATES_CHECKBOX_CLICK, mmUnivCSVDialog::OnHaveDatesChange)
    EVT_MENU(wxID_HIGHEST,                  mmUnivCSVDialog::OnMenuSelected)
    EVT_LIST_COL_END_DRAG(wxID_ANY,         mmUnivCSVDialog::OnColumnResize)
wxEND_EVENT_TABLE()

mmUnivCSVDialog::mmUnivCSVDialog()
{
}

mmUnivCSVDialog::mmUnivCSVDialog(
    wxWindow* parent,
    EDialogType dialogType,
    int64 account_id,
    const wxString& file_path,
    wxWindowID id,
    const wxPoint& pos,
    const wxSize& size,
    long style
) :
    dialogType_(dialogType),
    m_account_id(account_id),
    m_file_path(file_path),
    decimal_(CurrencyModel::instance().get_base_data_n()->m_decimal_point),
    depositType_(TrxType(TrxType::e_deposit).key())
{
    CSVFieldName_[UNIV_CSV_ID].first                    = _n("ID");
    CSVFieldName_[UNIV_CSV_DATE].first                  = _n("Date");
    CSVFieldName_[UNIV_CSV_STATUS].first                = _n("Status");
    CSVFieldName_[UNIV_CSV_TYPE].first                  = _n("Type");
    CSVFieldName_[UNIV_CSV_ACCOUNT].first               = _n("Account");
    CSVFieldName_[UNIV_CSV_PAYEE].first                 = _n("Payee");
    CSVFieldName_[UNIV_CSV_AMOUNT].first                = _n("Amount");
    CSVFieldName_[UNIV_CSV_CURRENCY].first              = _n("Currency");
    CSVFieldName_[UNIV_CSV_CATEGORY].first              = _n("Category");
    CSVFieldName_[UNIV_CSV_SUBCATEGORY].first           = _n("SubCategory");
    CSVFieldName_[UNIV_CSV_TAGS].first                  = _n("Tags");
    CSVFieldName_[UNIV_CSV_TRANSNUM].first              = _n("Number");
    CSVFieldName_[UNIV_CSV_NOTES].first                 = _n("Notes");
    CSVFieldName_[UNIV_CSV_DONTCARE].first              = _n("Don't Care");
    CSVFieldName_[UNIV_CSV_WITHDRAWAL].first            = _n("Withdrawal");
    CSVFieldName_[UNIV_CSV_DEPOSIT].first               = _n("Deposit");
    CSVFieldName_[UNIV_CSV_BALANCE].first               = _n("Balance");
    CSVFieldName_[UNIV_CSV_NOTES].first                 = _n("Notes");
    CSVFieldName_[UNIV_CSV_COMPANY_NAME].first          = _n("Company Name");
    CSVFieldName_[UNIV_CSV_SYMBOL].first                = _n("Symbol");
    CSVFieldName_[UNIV_CSV_SHARE_TOTAL].first           = _n("Share Total");
    CSVFieldName_[UNIV_CSV_CURRENT_PRICE].first         = _n("Current Price");
    CSVFieldName_[UNIV_CSV_AVG_SHARE_PRICE].first       = _n("Avg Share Price");
    CSVFieldName_[UNIV_CSV_TOTAL_COST].first            = _n("Total Cost");
    CSVFieldName_[UNIV_CSV_REAL_GAIN].first             = _n("Realized Gain/Loss");
    CSVFieldName_[UNIV_CSV_UNREAL_GAIN].first           = _n("Unrealized Gain/Loss");
    CSVFieldName_[UNIV_CSV_CURRENT_TOTAL_VALUE].first   = _n("Current Total Value");
    CSVFieldName_[UNIV_CSV_COMMISSION].first            = _n("Commission");

    wxString header;
    switch (dialogType_)
    {
    case DIALOG_TYPE_IMPORT_CSV:
        header = _t("Import from CSV file");
        break;
    case DIALOG_TYPE_EXPORT_CSV:
        header = _t("Export as CSV file");
        break;
    case DIALOG_TYPE_IMPORT_XML:
        header = _t("Import from XML file");
        break;
    case DIALOG_TYPE_EXPORT_XML:
        header = _t("Export as XML file");
        break;
    default:
        break;
    }

    Create(parent, header, id, pos, size, style);
    this->Connect(wxID_ANY, wxEVT_CHILD_FOCUS,
        wxChildFocusEventHandler(mmUnivCSVDialog::changeFocus),
        nullptr, this
    );
}

bool mmUnivCSVDialog::Create(
    wxWindow* parent,
    const wxString& caption,
    wxWindowID id,
    const wxPoint& pos,
    const wxSize& size,
    long style
) {
    SetExtraStyle(GetExtraStyle() | wxWS_EX_BLOCK_EVENTS);
    wxDialog::Create(parent, id, caption, pos, size, style);

    CreateControls();
    wxSize sz = GetSize();
    wxSharedPtr<wxDisplay> display(new wxDisplay(GetParent()));
    wxSize screenSize = display.get()->GetGeometry().GetSize();
    SetSize(wxSize(
        std::min(sz.GetX(), screenSize.GetX()),
        std::min(sz.GetY(), screenSize.GetY())
    ));
    SetMinSize(GetSize());
    SetIcon(mmPath::getProgramIcon());
    Centre();
    mmThemeAutoColour(this);
   return true;
}

void mmUnivCSVDialog::CreateControls()
{
    wxSizerFlags flagsExpand;
    flagsExpand.Align(wxALIGN_LEFT | wxALIGN_TOP).Border(wxLEFT | wxRIGHT | wxTOP, 5);

    // Define the staticBox font and set it as wxFONTWEIGHT_BOLD
    wxFont staticBoxFontSetting = this->GetFont();

    wxScrolledWindow* scrolledWindow = new wxScrolledWindow(this, wxID_ANY);
    wxBoxSizer* itemBoxSizer0 = new wxBoxSizer(wxVERTICAL);
    scrolledWindow->SetSizer(itemBoxSizer0);
    wxBoxSizer* itemBoxSizer1 = new wxBoxSizer(wxHORIZONTAL);
    itemBoxSizer0->Add(itemBoxSizer1, 0, wxGROW | wxALL, 0);
    wxBoxSizer* itemBoxSizer2 = new wxBoxSizer(wxVERTICAL);
    itemBoxSizer1->Add(itemBoxSizer2, 8, wxGROW | wxALL, 5);
    wxBoxSizer* itemBoxSizer11 = new wxBoxSizer(wxVERTICAL);
    itemBoxSizer1->Add(itemBoxSizer11, 5, wxGROW | wxALL, 5);

    //File to import, file path and browse button
    wxPanel* itemPanel6 = new wxPanel(scrolledWindow,
        wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL
    );
    itemBoxSizer2->Add(itemPanel6, 0, wxEXPAND | wxALL, 1);

    wxBoxSizer* itemBoxSizer7 = new wxBoxSizer(wxHORIZONTAL);
    itemPanel6->SetSizer(itemBoxSizer7);

    wxStaticText* itemStaticText5 = new wxStaticText(itemPanel6, wxID_ANY, _t("File Name:"));
    itemBoxSizer7->Add(itemStaticText5, g_flagsH);
    itemStaticText5->SetFont(staticBoxFontSetting);

    m_text_ctrl_ = new wxTextCtrl(itemPanel6
        , ID_FILE_NAME, m_file_path, wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
    m_text_ctrl_->SetMinSize(wxSize(300, -1));
    itemBoxSizer7->Add(m_text_ctrl_, 1, wxALL | wxGROW, 5);
    m_text_ctrl_->Connect(ID_FILE_NAME,
        wxEVT_COMMAND_TEXT_UPDATED,
        wxCommandEventHandler(mmUnivCSVDialog::OnFileNameChanged),
        nullptr, this
    );
    m_text_ctrl_->Connect(ID_FILE_NAME,
        wxEVT_COMMAND_TEXT_ENTER,
        wxCommandEventHandler(mmUnivCSVDialog::OnFileNameEntered),
        nullptr, this
    );

    const wxString file_button_label = _tu("&Browse…");
    wxButton* button_browse = new wxButton(itemPanel6, wxID_BROWSE, file_button_label);
    itemBoxSizer7->Add(button_browse, g_flagsH);

    // Account to import/export
    wxFlexGridSizer* preset_flex_sizer = new wxFlexGridSizer(0,3,0,0);

    wxStaticText* itemStaticText6 = new wxStaticText(scrolledWindow, wxID_ANY,
        _t("Account: "),
        wxDefaultPosition, itemStaticText5->GetSize()
    );
    preset_flex_sizer->Add(itemStaticText6, g_flagsH);
    itemStaticText6->SetFont(staticBoxFontSetting);

    m_choice_account_ = new wxChoice(scrolledWindow,
        wxID_ACCOUNT, wxDefaultPosition, wxDefaultSize,
        AccountModel::instance().find_all_name_a(),
        0
    );
    m_choice_account_->SetMinSize(wxSize(210, -1));
    preset_flex_sizer->Add(m_choice_account_, g_flagsExpand);
    preset_flex_sizer->AddSpacer(0);

    // Predefined settings
    wxStaticText* preset_label = new wxStaticText(scrolledWindow, wxID_ANY,
        _t("Preset:"),
        wxDefaultPosition, itemStaticText5->GetSize()
    );
    preset_flex_sizer->Add(preset_label, g_flagsH);

    Document account_default_presets;
    if (!account_default_presets.Parse(InfoModel::instance().getString(
        (IsCSV() ? "CSV_ACCOUNT_PRESETS" : "XML_ACCOUNT_PRESETS"), "{}"
    ).utf8_str()).HasParseError()) {
        for (const auto& member : account_default_presets.GetObject()) {
            m_acct_default_preset[std::stoll(member.name.GetString())] = member.value.GetString();
        }
    }

    wxArrayString preset_choices;
    wxString prefix = GetSettingsPrfix();
    prefix.Replace("%d", "");
    wxString init_preset_name;
    for (const auto& setting_d : SettingModel::instance().find_data_a(
        SettingCol::WHERE_SETTINGNAME(OP_GE, prefix + "0"),
        SettingCol::WHERE_SETTINGNAME(OP_LT, prefix + "A")
    )) {
        Document json_doc;
        if (json_doc.Parse(setting_d.m_value.utf8_str()).HasParseError()) {
            continue;
        }

        Value& template_name = GetValueByPointerWithDefault(json_doc, "/SETTING_NAME", "");
        const wxString setting_name = template_name.IsString()
            ? wxString::FromUTF8(template_name.GetString())
            : "??";
        preset_choices.Add(setting_name);
        m_preset_id[setting_name] = setting_d.m_name;
        if (!m_acct_default_preset[m_account_id].IsEmpty() &&
            m_acct_default_preset[m_account_id] == setting_d.m_name
        )
            init_preset_name = setting_name;
    }

    m_choice_preset_name = new wxChoice(scrolledWindow, wxID_APPLY,
        wxDefaultPosition, wxDefaultSize, preset_choices, wxCB_SORT
    );
    m_choice_preset_name->SetMinSize(wxSize(210, -1));
    m_choice_preset_name->Connect(wxID_APPLY, wxEVT_COMMAND_CHOICE_SELECTED,
        wxCommandEventHandler(mmUnivCSVDialog::OnSettingsSelected),
        nullptr, this
    );

    wxBoxSizer* preset_box_sizer = new wxBoxSizer(wxHORIZONTAL);
    preset_box_sizer->Add(m_choice_preset_name, g_flagsH);


    if (!init_preset_name.IsEmpty())
        m_choice_preset_name->SetStringSelection(init_preset_name);

    wxBitmapButton* itemButton_Save = new wxBitmapButton(scrolledWindow, wxID_SAVEAS,
        mmImage::bitmapBundle(mmImage::png::SAVE, mmImage::bitmapButtonSize)
    );
    preset_box_sizer->Add(itemButton_Save, g_flagsH);

    wxBitmapButton* itemButtonClear = new wxBitmapButton(scrolledWindow, wxID_CLEAR,
        mmImage::bitmapBundle(mmImage::png::CLEAR, mmImage::bitmapButtonSize)
    );
    preset_box_sizer->Add(itemButtonClear, g_flagsH);

    preset_flex_sizer->Add(preset_box_sizer, wxSizerFlags(g_flagsExpand).Border(0).Proportion(0));
    m_checkbox_preset_default = new wxCheckBox(scrolledWindow, wxID_DEFAULT,
        wxString::Format(_t("Load this Preset when Account is:\n%s"), wxEmptyString)
    );
    m_checkbox_preset_default->Enable(m_account_id > -1 && !init_preset_name.IsEmpty());
    preset_flex_sizer->Add(m_checkbox_preset_default, g_flagsH);
    itemBoxSizer2->Add(preset_flex_sizer, wxSizerFlags(g_flagsExpand).Border(wxALL, 0).Proportion(0));

    //
    wxStaticText* itemStaticText3 = new wxStaticText(scrolledWindow, wxID_STATIC,
        _t("Specify the order of fields in the file")
    );
    itemBoxSizer2->Add(itemStaticText3, g_flagsV);
    itemStaticText3->SetFont(staticBoxFontSetting);

    wxBoxSizer* itemBoxSizer3 = new wxBoxSizer(wxHORIZONTAL);
    itemBoxSizer2->Add(itemBoxSizer3, 1, wxGROW | wxALL, 5);

    //CSV fields candicate
    csvFieldCandicate_ = new wxListBox(scrolledWindow, ID_LISTBOX_CANDICATE
        , wxDefaultPosition, wxDefaultSize, 0, nullptr, wxLB_SINGLE | wxLB_NEEDED_SB);
    itemBoxSizer3->Add(csvFieldCandicate_, 1, wxGROW | wxALL, 1);
    for (const auto& it : CSVFieldName_)
        csvFieldCandicate_->Append(wxGetTranslation(it.second.first), new mmListBoxItem(it.first, it.second.first));

    // Custom Fields
    int customField = 1;
    for (const FieldData& field_d : FieldModel::instance().find_data_a(
        FieldCol::WHERE_REFTYPE(OP_EQ, TrxModel::s_ref_type.key_n()),
        TableClause::ORDERBY(FieldCol::NAME_DESCRIPTION)
    )) {
        // Start of custom fields numbering
        // Can't use an enum for the field index since there can be infinite custom fields
        // Instead we offset the last enum by a custom field offset and store the custom field id
        int csvField = UNIV_CSV_LAST + customField;
        CSVFieldName_[csvField].first = field_d.m_description;
        CSVFieldName_[csvField].second = field_d.m_id.GetValue();
        csvFieldCandicate_->Append(
            field_d.m_description,
            new mmListBoxItem(csvField, field_d.m_description)
        );
        customField++;
    }

    //Add Remove Area
    wxPanel* itemPanel_AddRemove = new wxPanel(scrolledWindow, ID_PANEL10,
        wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);
    itemBoxSizer3->Add(itemPanel_AddRemove, g_flagsH);

    wxBoxSizer* itemBoxSizer_AddRemove = new wxBoxSizer(wxVERTICAL);
    itemPanel_AddRemove->SetSizer(itemBoxSizer_AddRemove);

    //Add button
    m_button_add_ = new wxButton(itemPanel_AddRemove, wxID_ADD, _t("&Add "));
    itemBoxSizer_AddRemove->Add(m_button_add_, g_flagsV);

    //Remove button
    m_button_remove_ = new wxButton(itemPanel_AddRemove, wxID_REMOVE, _t("&Remove "));
    itemBoxSizer_AddRemove->Add(m_button_remove_, g_flagsV);

    //Standard MMEX CSV
    wxButton* itemButton_standard = new wxButton(itemPanel_AddRemove, wxID_STANDARD, _t("&MMEX format"));
    itemBoxSizer_AddRemove->Add(itemButton_standard, g_flagsV);

    //ListBox of attribute order
    csvListBox_ = new wxListBox(scrolledWindow, ID_LISTBOX
        , wxDefaultPosition, wxDefaultSize, 0, nullptr, wxLB_SINGLE | wxLB_NEEDED_SB);
    itemBoxSizer3->Add(csvListBox_, 1, wxGROW | wxALL, 1);

    //Arranger Area
    wxPanel* itemPanel_Arranger = new wxPanel(scrolledWindow, ID_PANEL10
        , wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);
    itemBoxSizer3->Add(itemPanel_Arranger, 0, wxALL, 1);

    wxBoxSizer* itemBoxSizer_Arranger = new wxBoxSizer(wxVERTICAL);
    itemPanel_Arranger->SetSizer(itemBoxSizer_Arranger);

    //Move Up button
    wxButton* itemButton_MoveUp = new wxButton(itemPanel_Arranger, wxID_UP, _t("&Up"));
    itemBoxSizer_Arranger->Add(itemButton_MoveUp, g_flagsV);

    //Move down button
    wxButton* itemButton_MoveDown = new wxButton(itemPanel_Arranger, wxID_DOWN, _t("&Down"));
    itemBoxSizer_Arranger->Add(itemButton_MoveDown, g_flagsV);

    wxStaticLine* m_staticline1 = new wxStaticLine(scrolledWindow
        , wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLI_HORIZONTAL);
    itemBoxSizer2->Add(m_staticline1, flagsExpand);

    // Date Format
    wxPanel* itemPanel7 = new wxPanel(scrolledWindow, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);
    itemBoxSizer2->Add(itemPanel7, 0, wxEXPAND | wxALL, 1);

    wxFlexGridSizer* flex_sizer = new wxFlexGridSizer(0, 4, 0, 0);
    itemPanel7->SetSizer(flex_sizer);

    wxStaticLine* m_staticline2 = new wxStaticLine(scrolledWindow
        , wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLI_HORIZONTAL);
    itemBoxSizer2->Add(m_staticline2, flagsExpand);

    wxStaticText* itemStaticText66 = new wxStaticText(itemPanel7, wxID_STATIC, _t("Date Format: "));
    flex_sizer->Add(itemStaticText66, g_flagsH);
    itemStaticText66->SetFont(staticBoxFontSetting);

    date_format_ = PrefModel::instance().getDateFormat();
    choiceDateFormat_ = new wxChoice(itemPanel7, ID_DATE_FORMAT);
    flex_sizer->Add(choiceDateFormat_, g_flagsH);
    initDateMask();

    flex_sizer->AddSpacer(0);
    flex_sizer->AddSpacer(0);

    // CSV Delimiter
    if (IsCSV()) {
        wxStaticText* itemStaticText77 = new wxStaticText(itemPanel7, wxID_STATIC, _t("CSV Delimiter:"));
        itemStaticText77->SetFont(staticBoxFontSetting);
        flex_sizer->Add(itemStaticText77, g_flagsH);

        m_textDelimiter = new wxTextCtrl(itemPanel7, ID_UD_DELIMIT);
        m_textDelimiter->SetMaxLength(1);
        m_textDelimiter->Connect(ID_UD_DELIMIT
            , wxEVT_COMMAND_TEXT_UPDATED, wxCommandEventHandler(mmUnivCSVDialog::OnDelimiterChange), nullptr, this);
        initDelimiter();
        flex_sizer->Add(m_textDelimiter, g_flagsH);
    }

    if (!IsImporter()) {

        wxPanel* itemPanel71 = new wxPanel(itemPanel7, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);

        wxFlexGridSizer* flex_sizer71 = new wxFlexGridSizer(0,1, 0, 0);
        itemPanel71->SetSizer(flex_sizer71);

        // Option to export stocks
        m_exportStocksCheckBox = new wxCheckBox(itemPanel71, wxID_ANY, _t("Only Export Stocks"));
        flex_sizer71->Add(m_exportStocksCheckBox, g_flagsH);
        m_exportStocksCheckBox->Bind(wxEVT_CHECKBOX, &mmUnivCSVDialog::OnHaveStocksChange, this);


        // Option to export stocks/transaction only between two dates
        m_haveDatesCheckBox = new wxCheckBox(itemPanel71, wxID_ANY, _t("Only Export Transactions Between 2 Dates"));
        flex_sizer71->Add(m_haveDatesCheckBox, g_flagsH);
        m_haveDatesCheckBox->Bind(wxEVT_CHECKBOX, &mmUnivCSVDialog::OnHaveDatesChange, this);

        wxPanel* itemPanel72 = new wxPanel(itemPanel71, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);

        wxGridSizer* grid_sizer72 = new wxGridSizer(2,0, 0, 0);
        itemPanel72->SetSizer(grid_sizer72);
        // 2 Date Pickers, one for the date from which the exported transactions will begin and one for the date in which the exported transactions will end
        wxStaticText* itemStaticText7771 = new wxStaticText(itemPanel72, wxID_STATIC, _t("Start Date:"));
        itemStaticText7771->SetFont(staticBoxFontSetting);
        grid_sizer72->Add(itemStaticText7771, g_flagsH);

        m_date_picker_start = new mmDatePicker(itemPanel72, wxID_STATIC,wxDefaultDateTime
    , wxDefaultPosition, wxDefaultSize, wxDP_DROPDOWN | wxDP_SHOWCENTURY);
        mmToolTip(m_date_picker_start, _t("Specify the report start date"));
        wxDateTime specificDate(1, wxDateTime::Jan, 1970);
        m_date_picker_start->setValue(specificDate);
        grid_sizer72->Add(m_date_picker_start, g_flagsH);
        m_date_picker_start->Bind(wxEVT_DATE_CHANGED, &mmUnivCSVDialog::OnStartDateChange, this);
        // In the beginning the date pickers are disabled since the checkbox is not checked
        m_date_picker_start->Enable(false);

        wxStaticText* itemStaticText7772 = new wxStaticText(itemPanel72, wxID_STATIC, _t("End Date:"));
        itemStaticText7772->SetFont(staticBoxFontSetting);
        grid_sizer72->Add(itemStaticText7772, g_flagsH);

        m_date_picker_end = new mmDatePicker(itemPanel72, wxID_STATIC,wxDefaultDateTime
    , wxDefaultPosition, wxDefaultSize, wxDP_DROPDOWN | wxDP_SHOWCENTURY);
        mmToolTip(m_date_picker_end, _t("Specify the report end date"));
        m_date_picker_end->setValue(wxDateTime::Today());
        grid_sizer72->Add(m_date_picker_end, g_flagsH);
        m_date_picker_end->Bind(wxEVT_DATE_CHANGED, &mmUnivCSVDialog::OnEndDateChange, this);
        m_date_picker_end->Enable(false);

        flex_sizer71->Add(itemPanel72, 0, wxEXPAND | wxALL, 1);
        flex_sizer->Add(itemPanel71, 0, wxEXPAND | wxALL, 1);

    }

    // 2 different versions of the encoding text and button so that it looks good on both the importing menu and the exporting menu
    if (!IsImporter()) {
        wxPanel* itemPanel73 = new wxPanel(itemPanel7, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);
        wxFlexGridSizer* flex_sizer73 = new wxFlexGridSizer(1,0, 0, 0);
        itemPanel73->SetSizer(flex_sizer73);

        wxStaticText* itemStaticText88 = new wxStaticText(itemPanel73, wxID_STATIC, _t("Encoding:"));
        itemStaticText88->SetFont(staticBoxFontSetting);
        flex_sizer73->Add(itemStaticText88, g_flagsH);

        m_choiceEncoding = new wxChoice(itemPanel73, ID_ENCODING);
        for (const auto &i : g_encoding)
            m_choiceEncoding->Append(wxGetTranslation(i.second.second), new wxStringClientData(i.second.second));
        m_choiceEncoding->SetSelection(0);
        flex_sizer73->Add(m_choiceEncoding, g_flagsH);
        flex_sizer->Add(itemPanel73, 0, wxEXPAND | wxALL, 1);
    }
    else {
        wxStaticText* itemStaticText88 = new wxStaticText(itemPanel7, wxID_STATIC, _t("Encoding:"));
        itemStaticText88->SetFont(staticBoxFontSetting);
        flex_sizer->Add(itemStaticText88, g_flagsH);

        m_choiceEncoding = new wxChoice(itemPanel7, ID_ENCODING);
        for (const auto &i : g_encoding)
            m_choiceEncoding->Append(wxGetTranslation(i.second.second), new wxStringClientData(i.second.second));
        m_choiceEncoding->SetSelection(0);

        flex_sizer->Add(m_choiceEncoding, g_flagsH);
    }

    // Option to add column titles to exported files.
    if (!IsImporter()) {
        m_checkBoxExportTitles = new wxCheckBox(itemPanel7, wxID_ANY, _t("Export column titles"));
        flex_sizer->Add(m_checkBoxExportTitles, g_flagsH);
    }

    // Determine meaning of "amount" field's sign- deposit or withdrawal.
    // When importing, there format is given and can be either. Exporting is best to be consistent and so this option is not given.
    if (IsImporter()) {
        // Text title.
        wxStaticText* itemStaticTextAmount = new wxStaticText(itemPanel7, wxID_ANY, _t("Amount:"));
        flex_sizer->Add(itemStaticTextAmount, g_flagsH);
        itemStaticTextAmount->SetFont(staticBoxFontSetting);

        // Choice selection.
        m_choiceAmountFieldSign = new wxChoice(itemPanel7, wxID_REPLACE);
        m_choiceAmountFieldSign->Append(_t("Positive values are deposits"));
        m_choiceAmountFieldSign->Append(_t("Positive values are withdrawals"));
        m_choiceAmountFieldSign->SetSelection(PositiveIsDeposit);
        flex_sizer->Add(m_choiceAmountFieldSign, g_flagsH);

        wxStaticText* itemStaticTextDigits = new wxStaticText(itemPanel7, wxID_ANY, _t("Decimal Char:"));
        flex_sizer->Add(itemStaticTextDigits, g_flagsH);
        m_choiceDecimalSeparator = new mmChoiceAmountMask(itemPanel7, ID_UD_DECIMAL);
        flex_sizer->Add(m_choiceDecimalSeparator, g_flagsH);
        m_choiceDecimalSeparator->Connect(ID_UD_DECIMAL, wxEVT_COMMAND_CHOICE_SELECTED
            , wxCommandEventHandler(mmUnivCSVDialog::OnDecimalChange), nullptr, this);


        wxBoxSizer* itemBoxSizer111 = new wxBoxSizer(wxHORIZONTAL);
        itemBoxSizer2->Add(itemBoxSizer111);

        // Select rows to import (not relevant for export)
        // Container.
        wxStaticBox* rowSelectionStaticBox = new wxStaticBox(scrolledWindow, wxID_ANY, _t("Rows to ignore"));
        rowSelectionStaticBox->SetFont(staticBoxFontSetting);
        wxStaticBoxSizer* rowSelectionStaticBoxSizer = new wxStaticBoxSizer(rowSelectionStaticBox, wxHORIZONTAL);
        itemBoxSizer111->Add(rowSelectionStaticBoxSizer, 0, wxALL | wxEXPAND, 5);

        // "Ignore first" title, spin and event handler.
        wxStaticText* itemStaticText7 = new wxStaticText(rowSelectionStaticBoxSizer->GetStaticBox()
            , wxID_ANY, _t("From start: "));
        rowSelectionStaticBoxSizer->Add(itemStaticText7, g_flagsH);
        m_spinIgnoreFirstRows_ = new wxSpinCtrl(rowSelectionStaticBoxSizer->GetStaticBox(), ID_FIRST_ROW
            , wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS);
        m_spinIgnoreFirstRows_->SetMinSize(wxSize(50, -1));
        rowSelectionStaticBoxSizer->Add(m_spinIgnoreFirstRows_, g_flagsH);
        m_spinIgnoreFirstRows_->Connect(wxEVT_COMMAND_SPINCTRL_UPDATED
            , wxSpinEventHandler(mmUnivCSVDialog::OnSpinCtrlIgnoreRows), nullptr, this);

        rowSelectionStaticBoxSizer->AddSpacer(30);

        // Colour
        colorCheckBox_ = new wxCheckBox(scrolledWindow, mmID_COLOR, _t("Color")
            , wxDefaultPosition, wxDefaultSize, wxCHK_2STATE);
        itemBoxSizer111->Add(colorCheckBox_, wxSizerFlags(g_flagsH).Border(wxLEFT | wxTOP | wxBOTTOM, 5));
        colorButton_ = new mmColorButton(scrolledWindow, wxID_HIGHEST, wxSize(itemButton_Save->GetSize().GetY(), itemButton_Save->GetSize().GetY()));
        itemBoxSizer111->Add(colorButton_, wxSizerFlags(g_flagsH).Border(wxRIGHT | wxTOP | wxBOTTOM, 5));
        colorButton_->Enable(false);

        // Payee Match
        wxBoxSizer* payeeMatchSizer = new wxBoxSizer(wxVERTICAL);
        payeeMatchCheckBox_ = new wxCheckBox(scrolledWindow, mmID_PAYEE, _t("Pattern match Payees")
            , wxDefaultPosition, wxDefaultSize, wxCHK_2STATE);
        payeeMatchSizer->Add(payeeMatchCheckBox_, g_flagsV);
        payeeMatchCheckBox_->Disable();
        payeeRegExInitialized_ = false;

        payeeMatchAddNotes_ = new wxCheckBox(scrolledWindow, wxID_ANY, _t("Add match details to Notes")
            , wxDefaultPosition, wxDefaultSize, wxCHK_2STATE);
        payeeMatchSizer->Add(payeeMatchAddNotes_, g_flagsV);
        payeeMatchAddNotes_->Disable();

        payeeMatchUseUnknown_ = new wxCheckBox(scrolledWindow, wxID_ANY, _t("Use Unknown for unmatched Payees")
            , wxDefaultPosition, wxDefaultSize, wxCHK_2STATE);
        payeeMatchUseUnknown_->SetToolTip(_t("Use Unknown instead of creating a new Payee if neither a pattern nor an existing name matches."));
        payeeMatchSizer->Add(payeeMatchUseUnknown_, g_flagsV);
        payeeMatchUseUnknown_->Disable();

        payeeCopyToNotes_ = new wxCheckBox(scrolledWindow, wxID_ANY, _t("Copy original Payee text to Notes")
            , wxDefaultPosition, wxDefaultSize, wxCHK_2STATE);
        payeeCopyToNotes_->SetToolTip(_t("Preserve the original text from the imported Payee field in the transaction Notes, even when a Payee is matched."));
        payeeMatchSizer->Add(payeeCopyToNotes_, g_flagsV);
        payeeCopyToNotes_->Disable();

        itemBoxSizer111->Add(payeeMatchSizer, wxSizerFlags(g_flagsH).Border(wxLEFT, 10));

        // "Ignore last" title, spin and event handler.
        wxStaticText* itemStaticText8 = new wxStaticText(rowSelectionStaticBoxSizer->GetStaticBox()
            , wxID_ANY, _t("From end: "));
        rowSelectionStaticBoxSizer->Add(itemStaticText8, g_flagsH);
        m_spinIgnoreLastRows_ = new wxSpinCtrl(rowSelectionStaticBoxSizer->GetStaticBox()
            , ID_LAST_ROW, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 0, 0, 0);
        m_spinIgnoreLastRows_->SetMinSize(wxSize(50, -1));
        rowSelectionStaticBoxSizer->Add(m_spinIgnoreLastRows_, g_flagsH);
        m_spinIgnoreLastRows_->Connect(wxEVT_COMMAND_SPINCTRL_UPDATED
            , wxSpinEventHandler(mmUnivCSVDialog::OnSpinCtrlIgnoreRows), nullptr, this);
    }

    // Preview
    wxStaticBoxSizer* m_staticbox = new wxStaticBoxSizer(new wxStaticBox(scrolledWindow
        , wxID_STATIC, _t("Preview")), wxVERTICAL);

    m_preview_notebook = new wxNotebook(scrolledWindow
        , wxID_PREVIEW, wxDefaultPosition, wxDefaultSize, wxNB_MULTILINE);
    m_staticbox->Add(m_preview_notebook, g_flagsExpand);

    wxPanel* data_tab = new wxPanel(m_preview_notebook, wxID_ANY);
    m_preview_notebook->AddPage(data_tab, _t("Data"));
    wxBoxSizer* data_sizer = new wxBoxSizer(wxVERTICAL);
    data_tab->SetSizer(data_sizer);

    m_list_ctrl_ = new wxListCtrl(data_tab, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT);
    data_sizer->Add(m_list_ctrl_, g_flagsExpand);
    itemBoxSizer0->Add(m_staticbox, 2, wxALL | wxEXPAND, 5);

    if (IsImporter()) {
        //Payees
        wxPanel* payee_tab = new wxPanel(m_preview_notebook, wxID_ANY);
        m_preview_notebook->AddPage(payee_tab, _t("Payee"));
        wxBoxSizer* payee_sizer = new wxBoxSizer(wxHORIZONTAL);
        payee_tab->SetSizer(payee_sizer);

        payeeListBox_ = new wxDataViewListCtrl(payee_tab, wxID_FILE1);
        payeeListBox_->AppendTextColumn(_t("Name"), wxDATAVIEW_CELL_INERT, 250, wxALIGN_LEFT);
        payeeListBox_->AppendTextColumn(_t("Status"), wxDATAVIEW_CELL_INERT, 150, wxALIGN_LEFT);
        payee_sizer->Add(payeeListBox_, g_flagsExpand);

        //Category
        wxPanel* categ_tab = new wxPanel(m_preview_notebook, wxID_ANY);
        m_preview_notebook->AddPage(categ_tab, _t("Category"));
        wxBoxSizer* category_sizer = new wxBoxSizer(wxHORIZONTAL);
        categ_tab->SetSizer(category_sizer);
        categoryListBox_ = new wxDataViewListCtrl(categ_tab, wxID_FILE2);
        categoryListBox_->AppendTextColumn(_t("Name"), wxDATAVIEW_CELL_INERT, 250, wxALIGN_LEFT);
        categoryListBox_->AppendTextColumn(_t("Status"), wxDATAVIEW_CELL_INERT, 150, wxALIGN_LEFT);
        category_sizer->Add(categoryListBox_, g_flagsExpand);

        payeeListBox_->GetMainWindow()->Bind(wxEVT_LEFT_DCLICK, &mmUnivCSVDialog::OnShowPayeeDialog, this);
        categoryListBox_->GetMainWindow()->Bind(wxEVT_LEFT_DCLICK, &mmUnivCSVDialog::OnShowCategDialog, this);
    }
    //Import File button
    wxPanel* itemPanel5 = new wxPanel(scrolledWindow, ID_PANEL10
        , wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);
    itemBoxSizer0->Add(itemPanel5, 0, wxALIGN_CENTER | wxALL, 1);

    wxBoxSizer* itemBoxSizer6 = new wxBoxSizer(wxHORIZONTAL);
    itemPanel5->SetSizer(itemBoxSizer6);

    if (IsImporter()) {
        bImport_ = new wxButton(itemPanel5, ID_UNIVCSVBUTTON_IMPORT, _t("&Import"));
    } else {
        bImport_ = new wxButton(itemPanel5, ID_UNIVCSVBUTTON_EXPORT, _t("&Export"));
    }
    itemBoxSizer6->Add(bImport_, 0, wxALIGN_CENTER | wxALL, 5);

    wxButton* itemCloseButton = new wxButton(itemPanel5, wxID_CANCEL, wxGetTranslation(g_CloseLabel));
    itemBoxSizer6->Add(itemCloseButton, 0, wxALIGN_CENTER | wxALL, 5);
    itemCloseButton->SetFocus();

    //Log viewer
    wxBoxSizer* itemBoxSizer22 = new wxBoxSizer(wxVERTICAL);

    itemBoxSizer11->Add(itemBoxSizer22, 1, wxGROW | wxALL, 0);

    log_field_ = new wxTextCtrl(scrolledWindow
        , wxID_STATIC, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxHSCROLL | wxTE_READONLY);
    itemBoxSizer22->Add(log_field_, 1, wxGROW | wxALL, 5);

    wxButton* itemClearButton = new wxButton(scrolledWindow, wxID_CLEAR, _t("Clear"));
    itemBoxSizer22->Add(itemClearButton, 0, wxALIGN_CENTER | wxALL, 5);
    itemClearButton->Connect(wxID_CLEAR, wxEVT_COMMAND_BUTTON_CLICKED
        , wxCommandEventHandler(mmUnivCSVDialog::OnButtonClear), nullptr, this);

    const wxString file_tooltip = IsImporter()
        ? (IsXML() ? _t("Choose XML data file to import") : _t("Choose CSV data file to import"))
        : (IsXML() ? _t("Choose XML data file to export") : _t("Choose CSV data file to export"));
    mmToolTip(button_browse, file_tooltip);

    mmToolTip(m_choice_preset_name, _t("Preset name"));
    mmToolTip(itemButton_Save, _t("Save current settings as a Preset"));
    mmToolTip(itemButtonClear, _t("Delete Preset"));
    mmToolTip(itemButton_standard, _t("MMEX standard format"));
    mmToolTip(itemButton_MoveUp, _t("Move Up"));
    mmToolTip(itemButton_MoveDown, _t("Move Down"));
    if (IsCSV()) mmToolTip(m_textDelimiter, _t("Specify the delimiter to use when importing/exporting CSV files"));
    if (IsImporter()) mmToolTip(bImport_, _t("Import File"));
    if (!IsImporter()) mmToolTip(bImport_, _t("Export File"));

    m_text_ctrl_->SetFocus();

    SetSettings(GetStoredSettings(m_choice_preset_name->GetSelection()));

    if (m_choice_account_->GetSelection() >= 0) {
        wxString acct_name = m_choice_account_->GetStringSelection();
        m_checkbox_preset_default->SetLabelText(wxString::Format(_t("Load this Preset when Account is:\n%s"), acct_name));
        *log_field_ << _t("Currency:") << " " <<
            wxGetTranslation(AccountModel::instance().get_data_currency_p(
                *(AccountModel::instance().get_name_data_n(acct_name))
            )->m_name) << "\n";
        if (!init_preset_name.IsEmpty())
            *log_field_ << wxString::Format(_t("Preset '%1$s' loaded because Account '%2$s' selected"), init_preset_name, acct_name) << "\n";
    }

    scrolledWindow->SetScrollRate(10, 10);
    wxBoxSizer* dialogSizer = new wxBoxSizer(wxVERTICAL);
    dialogSizer->Add(scrolledWindow, 1, wxEXPAND);
    this->SetSizer(dialogSizer);
    itemBoxSizer0->Fit(this);
}

void mmUnivCSVDialog::initDateMask()
{
    for (const auto& i : g_date_formats_map()) {
        choiceDateFormat_->Append(i.second, new wxStringClientData(i.first));
        if (date_format_ == i.first) {
            choiceDateFormat_->SetStringSelection(i.second);
        }
    }
}

void mmUnivCSVDialog::initDelimiter()
{
    if (delimit_.empty()) {
        delimit_ = InfoModel::instance().getString("DELIMITER", mmex::DEFDELIMTER);
    }
    m_textDelimiter->ChangeValue(delimit_ == "\t" ? "\\t" : delimit_);

}

void mmUnivCSVDialog::OnShowPayeeDialog(wxMouseEvent&)
{
    wxString payeeName;
    if (payeeListBox_->GetSelectedRow() >= 0) {
        wxVariant value;
        payeeListBox_->GetValue(value, payeeListBox_->GetSelectedRow(), 0);
        payeeName = (std::get<0>(m_CSVpayeeNames[value.GetString()]) != -1) ?
            std::get<1>(m_CSVpayeeNames[value.GetString()]) :
            value.GetString();
    }
    mmPayeeDialog dlg(this, false, "mmPayeeDialog", payeeName);
    dlg.ShowModal();
    if (dlg.getRefreshRequested()) {
        payeeRegExInitialized_ = false;
        refreshTabs(PAYEE_TAB);
    }
}

void mmUnivCSVDialog::OnShowCategDialog(wxMouseEvent&)
{
    int64 id = -1;
    if (categoryListBox_->GetSelectedRow() >= 0) {
        wxVariant value;
        categoryListBox_->GetValue(value, categoryListBox_->GetSelectedRow(), 0);
        wxString selectedCategname = value.GetString();
        id = m_CSVcategoryNames[selectedCategname];
        if (id == -1) {
            for (const auto& cat_fullname_id : CategoryModel::instance().find_all_id_mFullname()) {
                if (cat_fullname_id.first.CmpNoCase(selectedCategname) <= 0)
                    id = cat_fullname_id.second;
                else break;
            }
        }
    }
    CategoryManager dlg(this, false, id);
    dlg.ShowModal();
    if (dlg.getRefreshRequested()) {
        refreshTabs(CAT_TAB);
    }
}

void mmUnivCSVDialog::OnColumnResize(wxListEvent& event)
{
    const unsigned int col = event.GetColumn();
    if (col == 0 || col > csvFieldOrder_.size()) return;
    csvFieldOrder_.at(col - 1).second = m_list_ctrl_->GetColumnWidth(col);
}

void mmUnivCSVDialog::OnSettingsSelected(wxCommandEvent&)
{
    SetSettings(GetStoredSettings(m_choice_preset_name->GetSelection()));
}

const wxString mmUnivCSVDialog::GetStoredSettings(int id) const
{
    if (id < 0) return wxEmptyString;
    const wxString& setting_id = m_preset_id.at(m_choice_preset_name->GetString(id));
    const wxString& settings_string = SettingModel::instance().getString(setting_id, "");
    wxLogDebug("%s \n %s", setting_id, settings_string);
    return settings_string;
}

void mmUnivCSVDialog::SetSettings(const wxString &json_data)
{
    if (json_data.empty()) {
        m_choice_preset_name->SetSelection(-1);
        if (m_account_id > 0) {
            const AccountData* account = AccountModel::instance().get_idN_data_n(m_account_id);
            if (account)
                m_choice_account_->SetStringSelection(account->m_name);
        }
        if (IsImporter()) {
            payeeMatchUseUnknown_->SetValue(false);
            payeeCopyToNotes_->SetValue(false);
            updatePayeeOptions();
        }
        if (m_file_path != wxEmptyString)
            update_preview();
        return;
    }

    Document json_doc;
    if (json_doc.Parse(json_data.utf8_str()).HasParseError()) {
        json_doc.Parse("{}");
    }

    //Setting name
    Value& template_name = GetValueByPointerWithDefault(json_doc, "/SETTING_NAME", "");
    const wxString setting_name = template_name.IsString()
        ? wxString::FromUTF8(template_name.GetString())
        : "??";
    m_choice_preset_name->SetStringSelection(setting_name);

    //Date Mask
    Value& date_mask = GetValueByPointerWithDefault(json_doc, "/DATE_MASK", "");
    const wxString df = wxString::FromUTF8(date_mask.IsString() ? date_mask.GetString() : "");
    if (!df.empty()) {
        const auto m = g_date_formats_map();

        auto it = std::find_if(m.begin(), m.end(),
            [&df](const std::pair<wxString, wxString>& element) { return element.first == df; });

        if (it != m.end()) {
            const wxString mask = it->second;
            choiceDateFormat_->SetStringSelection(mask);
            date_format_ = df;
            m_userDefinedDateMask = true;
        }
        else {
            wxLogDebug("Unrecognized DATE_MASK %s", df);
        }
    }
    else
        m_userDefinedDateMask = false;

    // Account
    wxString an;
    if (m_account_id > -1) {
        const AccountData* account = AccountModel::instance().get_idN_data_n(m_account_id);
        if (account)
            an = account->m_name;
        else
            m_account_id = -1;
    }

    if (!an.empty()) {
        int itemIndex = m_choice_account_->FindString(an);
        if (wxNOT_FOUND == itemIndex)
            mmErrorDialogs::MessageError(m_choice_account_,
                wxString::Format(_t("Default account '%s' for this template does not exist.\n"
                    "Please select a new account."), an),
                _t("Account does not exist")
            );
        else {
            m_choice_account_->Select(itemIndex);
            m_checkbox_preset_default->SetValue(
                m_preset_id[setting_name] == m_acct_default_preset[m_account_id]
            );
            m_checkbox_preset_default->Enable();
        }
    }
    else {
        m_choice_account_->Select(-1);
        m_checkbox_preset_default->Disable();
    }

    // Delimiter
    if (IsCSV()) {
        Value& v_delimiter = GetValueByPointerWithDefault(json_doc, "/DELIMITER", "");
        const wxString& de = wxString::FromUTF8(v_delimiter.IsString() ? v_delimiter.GetString() : "");
        const wxString& def_delimiter = InfoModel::instance().getString("DELIMITER", mmex::DEFDELIMTER);
        delimit_ = (de.empty() ? def_delimiter : de);
        initDelimiter();
    }

    // Decimal Char
    if (IsImporter()) {
        Value& v_decimal = GetValueByPointerWithDefault(json_doc, "/DECIMAL", "");
        const wxString d = wxString::FromUTF8(v_decimal.IsString() ? v_decimal.GetString() : "");
        if (!d.empty()) {
            decimal_ = d;
            m_choiceDecimalSeparator->SetDecimalChar(decimal_);
        }
    }

    // Encoding
    Value& v_encoding = GetValueByPointerWithDefault(json_doc, "/ENCODING", "");
    const wxString e = wxString::FromUTF8(v_encoding.IsString() ? v_encoding.GetString() : "");
    m_choiceEncoding->SetStringSelection(wxGetTranslation(e));

    // CSV fields
    csvFieldOrder_.clear();
    if (json_doc.HasMember("FIELDS") && json_doc["FIELDS"].IsArray()) {
        Value a = json_doc["FIELDS"].GetArray();
        if (a.IsArray()) {
            for (auto& v : a.GetArray()) {
                const auto value = wxString::FromUTF8(v.IsString() ? v.GetString() : "");

                for (const auto& entry : CSVFieldName_) {
                    if (entry.second.first == value || wxGetTranslation(entry.second.first) == value) {
                        int key = entry.first;
                        csvFieldOrder_.push_back(std::make_pair(key,-1));
                        break;
                    }
                    else if (value.StartsWith("UDF: ")) {
                        // remove the "UDF: "
                        int64 fieldId = std::atoll(value.Mid(5).c_str());
                        // need to check for validity since the custom field may have been deleted
                        if (fieldId == entry.second.second) {
                            csvFieldOrder_.push_back(std::make_pair(entry.first, -1));
                        break;
                        }
                    }
                }
            }
        }
    }

    if (json_doc.HasMember("FIELD_WIDTHS") && json_doc["FIELD_WIDTHS"].IsArray()) {
        Value a = json_doc["FIELD_WIDTHS"].GetArray();
        if (a.IsArray()) {
            unsigned int col = 0;
            for (auto& v : a.GetArray()) {
                const auto value = v.GetInt();
                // in case a custom field was deleted there will be too many widths, so check count
                if (col < csvFieldOrder_.size())
                    csvFieldOrder_.at(col++).second = value;
            }
        }
    }

    if (IsImporter()) {
        // Amount sign.
        if (json_doc.HasMember("AMOUNT_SIGN") && json_doc["AMOUNT_SIGN"].IsInt()) {
            int val = json_doc["AMOUNT_SIGN"].GetInt();
            m_choiceAmountFieldSign->Select(val);
            if (val == DefindByType) {
                if (json_doc.HasMember("TYPE_DEPOSIT") && json_doc["TYPE_DEPOSIT"].IsString()) {
                    depositType_ = wxString::FromUTF8(json_doc["TYPE_DEPOSIT"].GetString());
                }
            }
        }
        else {
            if (m_choiceAmountFieldSign->GetCount() > DefindByType) {
                m_choiceAmountFieldSign->Delete(DefindByType);
                m_choiceAmountFieldSign->Select(PositiveIsDeposit);
            }
        }

        // Row selection settings.
        if (json_doc.HasMember("IGNORE_FIRST_ROWS") && json_doc["IGNORE_FIRST_ROWS"].IsInt()) {
            int val = json_doc["IGNORE_FIRST_ROWS"].GetInt();
            m_spinIgnoreFirstRows_->SetRange(m_spinIgnoreFirstRows_->GetMin()
                , std::max(val, m_spinIgnoreFirstRows_->GetMax())); // Called before file is loaded so max might still be 0.
            m_spinIgnoreFirstRows_->SetValue(val);
        }

        if (json_doc.HasMember("IGNORE_LAST_ROWS") && json_doc["IGNORE_LAST_ROWS"].IsInt()) {

            int val = json_doc["IGNORE_LAST_ROWS"].GetInt();
            m_spinIgnoreLastRows_->SetRange(
                m_spinIgnoreLastRows_->GetMin(),
                std::max(val, m_spinIgnoreLastRows_->GetMax())
            ); // Called before file is loaded so max might still be 0.
            m_spinIgnoreLastRows_->SetValue(val);
        }

        if (json_doc.HasMember("PAYEE_PATTERN_MATCH"))
            payeeMatchCheckBox_->SetValue(json_doc["PAYEE_PATTERN_MATCH"].GetBool());
        else
            payeeMatchCheckBox_->SetValue(false);

        if (json_doc.HasMember("PAYEE_PATTERN_MATCH_ADD_NOTES"))
            payeeMatchAddNotes_->SetValue(json_doc["PAYEE_PATTERN_MATCH_ADD_NOTES"].GetBool());
        else
            payeeMatchAddNotes_->SetValue(false);

        payeeMatchUseUnknown_->SetValue(
            json_doc.HasMember("PAYEE_PATTERN_MATCH_USE_UNKNOWN") &&
            json_doc["PAYEE_PATTERN_MATCH_USE_UNKNOWN"].IsBool() &&
            json_doc["PAYEE_PATTERN_MATCH_USE_UNKNOWN"].GetBool()
        );

        payeeCopyToNotes_->SetValue(
            json_doc.HasMember("PAYEE_COPY_TO_NOTES") &&
            json_doc["PAYEE_COPY_TO_NOTES"].IsBool() &&
            json_doc["PAYEE_COPY_TO_NOTES"].GetBool()
        );

        if (json_doc.HasMember("APPLY_COLOR")) {
            colorCheckBox_->SetValue(json_doc["APPLY_COLOR"].GetBool());
            colorButton_->Enable(colorCheckBox_->IsChecked());
        }
        else {
            colorCheckBox_->SetValue(false);
            colorButton_->Disable();
        }

        if (json_doc.HasMember("COLOR_SELECTION"))
            colorButton_->SetColor(json_doc["COLOR_SELECTION"].GetInt());
        else
            colorButton_->SetColor(-1);
    }
    else {
        if (json_doc.HasMember("EXPORT_TITLES") && json_doc["EXPORT_TITLES"].IsBool()) {
            m_checkBoxExportTitles->SetValue(json_doc["EXPORT_TITLES"].GetBool());
        }
    }

    OnLoad();
    this->update_preview();
    Fit();
}

//Selection dialog for fields to be added to listbox
void mmUnivCSVDialog::OnAdd(wxCommandEvent& WXUNUSED(event))
{
    int index = csvFieldCandicate_->GetSelection();
    if (index != wxNOT_FOUND) {
        mmListBoxItem* item = static_cast<mmListBoxItem*> (csvFieldCandicate_->GetClientObject(index));

        int target_position = csvListBox_->GetSelection();
        if (target_position == wxNOT_FOUND) {
            target_position = csvListBox_->GetCount();
        }
        else {
            target_position++;
        }

        mmListBoxItem* i = new mmListBoxItem(item->getIndex(), item->getName());
        csvListBox_->Insert(wxGetTranslation(item->getName()), target_position, i);
        csvListBox_->SetSelection(target_position);

        auto itPos = csvFieldOrder_.begin() + target_position;
        csvFieldOrder_.insert(itPos, std::make_pair(item->getIndex().GetValue(), -1));

        if (item->getIndex() != UNIV_CSV_DONTCARE &&
            (item->getIndex() != UNIV_CSV_NOTES || !IsImporter())
        ) {
            csvFieldCandicate_->Delete(index);
            if (static_cast<size_t>(index) < csvFieldCandicate_->GetCount()) {
                csvFieldCandicate_->SetSelection(index, true);
            }
            else {
                csvFieldCandicate_->SetSelection(csvFieldCandicate_->GetCount() - 1, true);
            }
        }

        if (IsImporter()) {
            if (i->getIndex() == UNIV_CSV_TYPE) {
                m_choiceAmountFieldSign->Append(wxString::Format(_t("Positive if type has '%s'"), depositType_));
                m_choiceAmountFieldSign->Select(DefindByType);
                wxCommandEvent evt(wxEVT_CHOICE, wxID_ANY);
                evt.SetId(wxID_REPLACE);
                GetEventHandler()->AddPendingEvent(evt);
            }
            updatePayeeOptions();
        }

        this->update_preview();
    }
}

//Removes an item from the field list box
void mmUnivCSVDialog::OnRemove(wxCommandEvent& WXUNUSED(event))
{
    int index = csvListBox_->GetSelection();
    if (index != wxNOT_FOUND) {
        mmListBoxItem *item = static_cast<mmListBoxItem*>(csvListBox_->GetClientObject(index));
        int item_index = item->getIndex().GetValue();
        wxString item_name = item->getName();

        if (item_index != UNIV_CSV_DONTCARE &&
            (item->getIndex() != UNIV_CSV_NOTES || !IsImporter())
        ) {
            unsigned int pos;
            for (pos = 0; pos < csvFieldCandicate_->GetCount() - 1; pos++) {
                mmListBoxItem *item2 = static_cast<mmListBoxItem*>(csvFieldCandicate_->GetClientObject(pos));
                if (item_index < item2->getIndex()) {
                    break;
                }
            }
            csvFieldCandicate_->Insert(wxGetTranslation(item_name), pos, new mmListBoxItem(item_index, item_name));
        }

        if (IsImporter()) {
            if (item_index == UNIV_CSV_TYPE) {
                m_choiceAmountFieldSign->Delete(DefindByType);
                m_choiceAmountFieldSign->SetSelection(PositiveIsDeposit);
            }
        }

        csvListBox_->Delete(index);
        csvFieldOrder_.erase(csvFieldOrder_.begin() + index);
        if (IsImporter())
            updatePayeeOptions();

        if (static_cast<size_t>(index) < csvListBox_->GetCount()) {
            csvListBox_->SetSelection(index, true);
        }
        else {
            csvListBox_->SetSelection(csvListBox_->GetCount() - 1, true);
        }

        this->update_preview();
    }
}

const wxString mmUnivCSVDialog::getCSVFieldName(int index) const
{
    std::map <int, std::pair<wxString, int64> >::const_iterator it = CSVFieldName_.find(index);
    if (it != CSVFieldName_.end()) {
        return (it->second.first);
    }

    return wxTRANSLATE("Unknown");
}

void mmUnivCSVDialog::OnLoad()
{
    csvListBox_->Clear();
    if (IsImporter() &&
        m_choiceAmountFieldSign->GetCount() > DefindByType
    )
        m_choiceAmountFieldSign->Delete(DefindByType);
    for (const auto& entry : csvFieldOrder_) {
        const wxString& item_name = CSVFieldName_[entry.first].first;
        csvListBox_->Append(
            wxGetTranslation(item_name),
            new mmListBoxItem(entry.first, item_name)
        );
        if (IsImporter()) {
            if (entry.first == UNIV_CSV_TYPE) {
                unsigned int i = m_choiceAmountFieldSign->GetCount();
                if (i <= DefindByType) {
                    m_choiceAmountFieldSign->AppendString(
                        wxString::Format(_t("Positive if type has '%s'"), depositType_)
                    );
                }
                m_choiceAmountFieldSign->SetSelection(DefindByType);
            }
        }
    }
    if (IsImporter())
        updatePayeeOptions();
    // update csvFieldCandicate_
    csvFieldCandicate_->Clear();
    for (const auto& entry : CSVFieldName_) {
        std::vector<std::pair<int, int>>::const_iterator loc = find_if(
            csvFieldOrder_.begin(), csvFieldOrder_.end(),
            [&entry](const std::pair<int, int> &element) {
                return element.first == entry.first;
            }
        );
        if (loc == csvFieldOrder_.end() || entry.first == UNIV_CSV_DONTCARE ||
            entry.first == UNIV_CSV_NOTES
        ) {
            csvFieldCandicate_->Append(
                wxGetTranslation(entry.second.first),
                new mmListBoxItem(entry.first, entry.second.first)
            );
        }
    }
}

//Saves the field order to a template file
void mmUnivCSVDialog::OnSettingsSave(wxCommandEvent& WXUNUSED(event))
{
    const wxString label = m_choice_preset_name->GetStringSelection();

    wxString user_label = wxGetTextFromUser(_t("Preset Name"), _t("Save Preset"), label);

    if (user_label.empty())
        return;

    user_label.Trim(false).Trim();

    wxString setting_id = m_preset_id[user_label];
    wxArrayString label_names;

    for (unsigned int i = 0; i < m_choice_preset_name->GetCount(); i++) {
        label_names.Add(m_choice_preset_name->GetString(i));
    }

    if (label_names.Index(user_label) == wxNOT_FOUND) {
        m_choice_preset_name->Append(user_label);
        // find first available setting id to add a new setting
        int i = 0;
        for (; i < std::max({ static_cast<int>(m_choice_preset_name->GetCount()), 10 }); i++) {
            setting_id = wxString::Format(GetSettingsPrfix(), i);
            if (!SettingModel::instance().contains(setting_id))
                break;
        }
        m_preset_id[user_label] = setting_id;
    }
    else if (label != user_label) {
        if (wxMessageBox(
            _t("The entered name is already in use"),
            _t("Warning"),
            wxOK | wxICON_WARNING
        ) == wxOK) {
        }
    }

    m_choice_preset_name->SetStringSelection(user_label);

    m_checkbox_preset_default->SetValue(m_preset_id[user_label] == m_acct_default_preset[m_account_id]);
    m_checkbox_preset_default->Enable(m_choice_account_->GetSelection() > -1);

    StringBuffer json_buffer;
    PrettyWriter<StringBuffer> json_writer(json_buffer);
    json_writer.StartObject();

    const auto s_name = user_label;
    if (!s_name.empty()) {
        json_writer.Key("SETTING_NAME");
        json_writer.String(s_name.utf8_str());
    }

    const auto an = m_choice_account_->GetStringSelection();
    if (!an.empty()) {
        json_writer.Key("ACCOUNT_NAME");
        json_writer.String(an.utf8_str());
    }
    if (!date_format_.empty()) {
        json_writer.Key("DATE_MASK");
        json_writer.String(date_format_.utf8_str());
    }
    if (!delimit_.empty()) {
        json_writer.Key("DELIMITER");
        json_writer.String(delimit_.utf8_str());
    }

    wxString decimal = (decimal_.empty() ? m_choiceDecimalSeparator->GetStringSelection() : decimal_);
    json_writer.Key("DECIMAL");
    json_writer.String(decimal.utf8_str());


    const auto encoding = g_encoding.at(m_choiceEncoding->GetSelection()).second;
    if (!encoding.empty()) {
        json_writer.Key("ENCODING");
        json_writer.String(encoding.utf8_str());
    }

    if (IsImporter()) {
        // Amount sign
        const auto s = m_choiceAmountFieldSign->GetCurrentSelection();
        json_writer.Key("AMOUNT_SIGN");
        json_writer.Int(s);
        if (s == DefindByType) {
            json_writer.Key("TYPE_DEPOSIT");
            json_writer.String(depositType_.utf8_str());
        }

        // Rows to ignore
        const auto ifr = m_spinIgnoreFirstRows_->GetValue();
        json_writer.Key("IGNORE_FIRST_ROWS");
        json_writer.Int(ifr);

        const auto ilr = m_spinIgnoreLastRows_->GetValue();
        json_writer.Key("IGNORE_LAST_ROWS");
        json_writer.Int(ilr);

        // Payee matching
        json_writer.Key("PAYEE_PATTERN_MATCH");
        json_writer.Bool(payeeMatchCheckBox_->IsChecked());

        json_writer.Key("PAYEE_PATTERN_MATCH_ADD_NOTES");
        json_writer.Bool(payeeMatchAddNotes_->IsChecked());

        json_writer.Key("PAYEE_PATTERN_MATCH_USE_UNKNOWN");
        json_writer.Bool(payeeMatchUseUnknown_->IsChecked());

        json_writer.Key("PAYEE_COPY_TO_NOTES");
        json_writer.Bool(payeeCopyToNotes_->IsChecked());

        json_writer.Key("APPLY_COLOR");
        json_writer.Bool(colorCheckBox_->IsChecked());

        json_writer.Key("COLOR_SELECTION");
        json_writer.Int(colorButton_->GetColorId());
    }
    else {
        const auto et = m_checkBoxExportTitles->IsChecked();
        json_writer.Key("EXPORT_TITLES");
        json_writer.Bool(et);
    }

    json_writer.Key("FIELDS");
    json_writer.StartArray();
    for (std::vector<std::pair<int, int>>::const_iterator it = csvFieldOrder_.begin();
        it != csvFieldOrder_.end(); ++it
    ) {
        int i = (*it).first;
        // This is a custom field
        if (i > UNIV_CSV_LAST) {
            //"UDF: <FIELDID>"
            json_writer.String(("UDF: " + CSVFieldName_[i].second.ToString()).c_str());
        }
        else
            json_writer.String(CSVFieldName_[i].first.utf8_str());
    }
    json_writer.EndArray();

    json_writer.Key("FIELD_WIDTHS");
    json_writer.StartArray();
    for (int i = 1; i < m_list_ctrl_->GetColumnCount(); i++) {
        json_writer.Int(m_list_ctrl_->GetColumnWidth(i));
    }
    json_writer.EndArray();
    json_writer.EndObject();

    const wxString json_data = wxString::FromUTF8(json_buffer.GetString());

    SettingModel::instance().saveString(setting_id, json_data);
}

void mmUnivCSVDialog::saveAccountPresets()
{
    StringBuffer json_buffer;
    PrettyWriter<StringBuffer> json_writer(json_buffer);

    json_writer.StartObject();
    for (const auto& preset : m_acct_default_preset) {
        if (preset.second.IsEmpty()) continue;
        json_writer.Key(wxString::Format("%lld", preset.first).utf8_str());
        json_writer.String(preset.second.utf8_str());
    }
    json_writer.EndObject();

    InfoModel::instance().saveString(
        (IsCSV() ? "CSV_ACCOUNT_PRESETS" : "XML_ACCOUNT_PRESETS"),
        wxString::FromUTF8(json_buffer.GetString())
    );
}

bool mmUnivCSVDialog::validateData(tran_holder & holder, wxString& message)
{
    bool is_valid = true;
    if (!holder.valid) {
        is_valid = false;
        if (!holder.Date.IsValid())
            message << " " << _t("Invalid Date.");
        if (!holder.Amount)
            message << " " << _t("Invalid Amount.");
        if (holder.Type.Trim().IsEmpty())
            message << " " << _t("Type (withdrawal/deposit) unknown.");
    }

    // If we are importing any custom field data test for validity
    if (!holder.customFieldData.empty())
        for (auto& cfdata : holder.customFieldData)
            is_valid &= validateCustomFieldData(cfdata.first, cfdata.second, message);

    const PayeeData* payee_n = PayeeModel::instance().get_idN_data_n(holder.PayeeID);
    if (!payee_n) {
        const PayeeData* unknown_n = PayeeModel::instance().get_name_data_n(_t("Unknown"));
        if (!unknown_n) {
            PayeeData new_payee_d = PayeeData();
            new_payee_d.m_name = _t("Unknown");
            PayeeModel::instance().add_data_n(new_payee_d);
            holder.PayeeID = new_payee_d.m_id;
            const wxString& sMsg = wxString::Format(_t("Added payee: %s"), new_payee_d.m_name);
            log_field_->AppendText(wxString() << sMsg << "\n");
        }
        else {
            holder.PayeeID = unknown_n->m_id;
        }
    }
    else {
        if (holder.CategoryID < 0) {
            holder.CategoryID = payee_n->m_category_id_n;
        }
    }

    //The category name is missing in SCV file and not assigned for the payee
    if (holder.CategoryID == -1) {
        const CategoryData* cat_n = CategoryModel::instance().get_key_data_n(
            _t("Unknown"), int64(-1)
        );
        if (cat_n) {
            holder.CategoryID = cat_n->m_id;
        }
        else {
            CategoryData new_cat_d = CategoryData();
            new_cat_d.m_name = _t("Unknown");
            CategoryModel::instance().add_data_n(new_cat_d);
            holder.CategoryID = new_cat_d.m_id;
        }
    }

    return is_valid;
}

void mmUnivCSVDialog::OnImport(wxCommandEvent& WXUNUSED(event))
{
    // date and amount are required
    bool datefield = isIndexPresent(UNIV_CSV_DATE);
    bool amountfields = isIndexPresent(UNIV_CSV_AMOUNT) || (
        isIndexPresent(UNIV_CSV_WITHDRAWAL) && isIndexPresent(UNIV_CSV_DEPOSIT)
    );
    if (!datefield || !amountfields)
        return mmErrorDialogs::ToolTip4Object(csvListBox_,
            _t("Incorrect fields specified for import!") +
                (!datefield ? "\n" + _t("Date field is required.") : "") +
                (!amountfields ? "\n" + _t("Amount field or both Withdrawal and Deposit fields are required.") : ""),
            _t("Import"),
            wxICON_WARNING
        );

    bool is_canceled = false;
    long nImportedLines = 0;

    const wxString acctName = m_choice_account_->GetStringSelection();
    const AccountData* account_n = AccountModel::instance().get_name_data_n(acctName);
    if (!account_n)
        return mmErrorDialogs::InvalidAccount(m_choice_account_);
    accountID_ = account_n->m_id;

    const wxString fileName = m_text_ctrl_->GetValue();
    if (fileName.IsEmpty())
        return mmErrorDialogs::InvalidFile(m_text_ctrl_);

    // Open and parse file
    wxSharedPtr<ITransactionsFile> pParser(CreateFileHandler());
    if (!pParser)
        return; // is this possible?
    if (!pParser->Load(fileName, m_list_ctrl_->GetColumnCount()))
        return;

    wxFileName logFile = mmPath::getLogDir(true);
    logFile.SetFullName(fileName);
    logFile.SetExt("txt");

    wxFileOutputStream outputLog(logFile.GetFullPath());
    wxTextOutputStream log(outputLog);

    /* date, payeename, amount(+/-), Number, status, category : subcategory, notes */
    const long totalLines = pParser->GetLinesCount();
    long firstRow = m_spinIgnoreFirstRows_->GetValue();
    long lastRow = totalLines - m_spinIgnoreLastRows_->GetValue();
    const long linesToImport = lastRow - firstRow;
    long countEmptyLines = 0;
    int color_id = colorCheckBox_->IsChecked() ? colorButton_->GetColorId() : -1;
    if (colorCheckBox_->IsChecked() && (color_id < 0 || color_id > 7) )
        return mmErrorDialogs::ToolTip4Object(colorButton_,
            _t("Color"),
            _t("Invalid value"),
            wxICON_ERROR
        );

    TrxModel::instance().db_begin();
    TrxModel::instance().db_savepoint("IMP");
    FieldValueModel::instance().db_savepoint("IMP");

    wxProgressDialog progressDlg(
        _t("Universal CSV Import"),
        wxEmptyString,
        linesToImport,
        nullptr,
        wxPD_AUTO_HIDE | wxPD_APP_MODAL | wxPD_SMOOTH | wxPD_CAN_ABORT |
            wxPD_ELAPSED_TIME | wxPD_REMAINING_TIME
    );
    progressDlg.Fit();

    m_reverce_sign = m_choiceAmountFieldSign->GetCurrentSelection() == PositiveIsWithdrawal;
    // A place to store all rejected rows to display after import
    wxString rejectedRows;
    for (long nLines = firstRow; nLines < lastRow; nLines++) {
        const wxString& progressMsg = wxString::Format(_t("Transactions imported to account %s: %ld"),
            "'" + acctName + "'",
            nImportedLines
        );
        if (!progressDlg.Update(nLines - firstRow, progressMsg)) {
            is_canceled = true;
            break; // abort processing
        }

        unsigned int numTokens = pParser->GetItemsCount(nLines);
        unsigned int blankTokenCount = 0;
        tran_holder holder;
        wxString rowString;
        if (numTokens != 0) {
            for (size_t i = 0; i < csvFieldOrder_.size() && i < numTokens; ++i) {
                wxString token = pParser->GetItem(nLines, i).Trim(false /*from left*/);
                // Store the CSV row to display in case the row is rejected
                rowString << inQuotes(token,",") << ((i < numTokens - 1) ? "," : "");
                if (!token.IsEmpty())
                    parseToken(csvFieldOrder_[i].first, token, holder);
                else blankTokenCount++; // keep track of blank fields
            }
        }
        // if the line had no field separators or all fields were blank (",,,,,")
        if (numTokens == 0 || blankTokenCount == numTokens) {
            wxString msg = wxString::Format(_t("Line %ld: Empty"), nLines + 1);
            log << msg << endl;
            *log_field_ << msg << "\n";
            countEmptyLines++;
            continue;
        }

        wxString message;
        // validate data and store any error messages
        if (!validateData(holder, message)) {
            wxString msg = wxString::Format(_t("Line %ld: Error:"), nLines + 1);
            msg << " " << message;
            log << msg << endl;
            *log_field_ << msg << "\n";
            // row was rejected so save it to rejectedRows
            rejectedRows << rowString << "\n";
            continue;
        }

        wxDateTime trx_datetime = holder.Date;
        const AccountData* account2 = AccountModel::instance().get_idN_data_n(accountID_);
        const AccountData* toAccount = AccountModel::instance().get_idN_data_n(holder.ToAccountID);
        if ((mmDate(trx_datetime) < account2->m_open_date) ||
            (toAccount && (mmDate(trx_datetime) < toAccount->m_open_date))
        ) {
            wxString msg = wxString::Format(_t("Line %ld: %s"),
                nLines + 1,
                _t("The opening date for the account is later than the date of this transaction")
            );
            log << msg << endl;
            *log_field_ << msg << "\n";
            // row was rejected so save it to rejectedRows
            rejectedRows << rowString << "\n";
            continue;
        }

        TrxData new_trx_d = TrxData();
        new_trx_d.m_datetime        = mmDateTime(trx_datetime);
        new_trx_d.m_type            = TrxType(holder.Type);
        new_trx_d.m_status          = TrxStatus(holder.Status);
        new_trx_d.m_account_id      = accountID_;
        new_trx_d.m_to_account_id_n = holder.ToAccountID;
        new_trx_d.m_payee_id_n      = holder.PayeeID;
        new_trx_d.m_category_id_n   = holder.CategoryID;
        new_trx_d.m_amount          = holder.Amount;
        new_trx_d.m_to_amount       = holder.ToAmount;
        new_trx_d.m_number          = holder.Number;
        new_trx_d.m_notes           = holder.Notes;

        // Append only after all mapped Notes fields have been processed.
        if (!holder.OriginalPayeeText.IsEmpty()) {
            const wxString notes = wxString("\n") + new_trx_d.m_notes + "\n";
            const wxString original = wxString("\n") + holder.OriginalPayeeText + "\n";
            if (notes.find(original) == wxString::npos)
                new_trx_d.m_notes.Append(
                    (new_trx_d.m_notes.IsEmpty() ? "" : "\n") + holder.OriginalPayeeText
                );
        }

        if (payeeMatchAddNotes_->IsChecked() && !holder.PayeeMatchNotes.IsEmpty())
            new_trx_d.m_notes.Append(
                (new_trx_d.m_notes.IsEmpty() ? "" : "\n" ) + holder.PayeeMatchNotes
            );
        new_trx_d.m_color = color_id;

        TrxModel::instance().save_trx_n(new_trx_d);

        // save custom field data
        if (!holder.customFieldData.empty()) {
            for (const auto& field : holder.customFieldData) {
                FieldValueData new_fv_d = FieldValueData();
                new_fv_d.m_field_id = field.first;
                new_fv_d.m_ref_type = TrxModel::s_ref_type;
                new_fv_d.m_ref_id   = new_trx_d.m_id;
                new_fv_d.m_content  = field.second;
                FieldValueModel::instance().add_data_n(new_fv_d);
            }
        }

        // save tags
        if (!holder.tagIDs.empty()) {
            for (const auto& tag_id : holder.tagIDs) {
                TagLinkData new_gl_d = TagLinkData();
                new_gl_d.m_tag_id   = tag_id;
                new_gl_d.m_ref_type = TrxModel::s_ref_type;
                new_gl_d.m_ref_id   = new_trx_d.m_id;
                TagLinkModel::instance().add_data_n(new_gl_d);
            }
        }

        nImportedLines++;
        wxString msg = wxString::Format(_t("Line %ld: OK, imported."), nLines + 1);
        log << msg << endl;
        *log_field_ << msg << "\n";
    }

    // If any rows were rejected, display CSV rows in the log field and log file
    // so that users can easily copy/paste errored records for reimport
    if (!rejectedRows.IsEmpty()) {
        *log_field_ << "\n" << _t("Rejected rows:") << "\n" << rejectedRows;
        log << "\nRejected rows:\n" << rejectedRows;
    }
    progressDlg.Update(linesToImport);

    wxString msg = wxString::Format(_t("Total lines: %ld"), totalLines);
    msg << "\n";
    msg << wxString::Format(_t("Lines selected to import: %ld"), linesToImport);
    msg << "\n\n";
    msg << wxString::Format(_t("Empty lines: %ld"), countEmptyLines);
    msg << "\n";
    msg << wxString::Format(_t("Imported: %ld"), nImportedLines);
    msg << "\n";
    msg << wxString::Format(_t("Errored: %ld")
        , linesToImport - countEmptyLines - nImportedLines);
    msg << "\n\n";
    msg << wxString::Format(_t("Log file written to: %s"), logFile.GetFullPath());

    if (!is_canceled && wxMessageBox(
        msg + (nImportedLines > 0 ? "\n\n" + _t("Please confirm saving") : "")
        , _t("Import")
        , wxOK | (nImportedLines > 0 ? wxCANCEL : 0)
        | (nImportedLines == 0 ? wxICON_ERROR :
            nImportedLines < linesToImport - countEmptyLines - m_spinIgnoreFirstRows_->GetValue() - m_spinIgnoreLastRows_->GetValue()
            ? wxICON_EXCLAMATION
            : wxICON_INFORMATION
            )
    ) == wxCANCEL)
        is_canceled = true;

    msg << "\n\n";

    TrxModel::instance().db_release_savepoint("IMP");
    FieldValueModel::instance().db_release_savepoint("IMP");

    if (!is_canceled && nImportedLines > 0)
    {
        // we need to save them to the database.
        TrxModel::instance().db_commit();
        mmWebApp::uploadAccount();
        mmWebApp::uploadPayee();
        mmWebApp::uploadCategory();
        importSuccessful_ = true;
        // TODO: user cannot see following messages because dialog
        // will be closed (?)
        // msg << _t("Imported transactions have been flagged so you can review them.") << "\n";
        // msg << wxString::Format(_t("Transactions saved to database in account: %s"), acctName);
    }
    else
    {
        // discard the database changes.
        TrxModel::instance().db_rollback("");
        if (is_canceled) msg << _t("Imported transactions discarded by user!");
        else msg << _t("No imported transactions!");
        msg << "\n\n";
    }

    *log_field_ << "\n" << msg;

    outputLog.Close();

    /*if (!canceledbyuser && nImportedLines > 0)
        Close(); // bugfix #3877 */
    bImport_->Disable();

    refreshTabs(PAYEE_TAB | CAT_TAB);
}

void mmUnivCSVDialog::OnExport(wxCommandEvent& WXUNUSED(event))
{
    // date and amount are required if the user is exporting transactions
    if (m_exportStocksCheckBox->GetValue() == false && (
        !isIndexPresent(UNIV_CSV_DATE) || (
            !isIndexPresent(UNIV_CSV_AMOUNT) && (
                !isIndexPresent(UNIV_CSV_WITHDRAWAL) || !isIndexPresent(UNIV_CSV_DEPOSIT)
            )
        )
    )) {
        return mmErrorDialogs::MessageWarning(this,
            _t("Incorrect fields specified for export! Requires at least Date and Amount."),
            _t("Export")
        );
    }

    const wxString& fileName = m_text_ctrl_->GetValue();
    if (fileName.IsEmpty())
        return mmErrorDialogs::InvalidFile(m_text_ctrl_);

    wxFileName out_file(fileName);
    if (out_file.Exists()) {
        if (wxMessageBox(
            _t("Overwrite existing file?"),
            _t("File exists"),
            wxYES_NO | wxICON_WARNING
        ) != wxYES)
            return;

        if (!wxRemoveFile(fileName)) {
            return mmErrorDialogs::MessageWarning(this,
                _t("An error occurred while deleting the existing file. File may be locked by another program."),
                _t("Destination file error"));
        }
    }

    const wxString& acctName = m_choice_account_->GetStringSelection();
    const AccountData* from_account = AccountModel::instance().get_name_data_n(acctName);

    if (!from_account)
        return mmErrorDialogs::ToolTip4Object(
            m_choice_account_,
            _t("Invalid Account"),
            _t("Error")
        );

    const auto trxId_tpA_m = TrxSplitModel::instance().find_all_mTrxId();
    const auto trxId_glA_m = TagLinkModel::instance().find_refType_mRefId(
        TrxModel::s_ref_type
    );
    int64 fromAccountID = from_account->m_id;

    long numRecords = 0;
    const CurrencyData* currency = AccountModel::instance().get_data_currency_p(*from_account);

    wxSharedPtr<ITransactionsFile> pTxFile(CreateFileHandler());

    // Write titles to file.
    if (m_checkBoxExportTitles->IsChecked()) {
        pTxFile->AddNewLine();
        for (std::vector<std::pair<int, int>>::const_iterator sit = csvFieldOrder_.begin();
            sit != csvFieldOrder_.end();
            ++sit
        ) {
            pTxFile->AddNewItem(wxGetTranslation(CSVFieldName_[(*sit).first].first));
        }
    }

    double account_balance = from_account->m_open_balance;

    //If the user wants to export transactions
    if (m_exportStocksCheckBox->GetValue() == false) {
        // Write transactions to file.
        for (TrxData& trx_d : TrxModel::instance().find_data_a(
            TableClause::BEGIN_OR(),
                TrxCol::WHERE_ACCOUNTID(OP_EQ, fromAccountID),
                TrxCol::WHERE_TOACCOUNTID(OP_EQ, fromAccountID),
            TableClause::END(),
            TableClause::ORDERBY(TrxCol::NAME_TRANSDATE),
            TableClause::ORDERBY(TrxCol::NAME_TRANSID)
        )) {
            if (!trx_d.is_valid())
                continue;

            TrxModel::DataExt trx_dx(trx_d, trxId_tpA_m, trxId_glA_m);
            bool has_split = trx_dx.has_split();
            double value = trx_d.account_flow(fromAccountID);
            account_balance += value;

            if (!has_split) {
                TrxSplitData tp_d = TrxSplitData();
                tp_d.m_trx_id      = trx_dx.m_id;
                tp_d.m_category_id = trx_dx.m_category_id_n;
                tp_d.m_amount      = value;
                trx_dx.m_tp_a.push_back(tp_d);
            }

            for (const auto& tp_d : trx_dx.m_tp_a) {
                // Export the transaction only if the transaction is between
                // the selected dates or if the user select to export all
                // the transactions regardless of their date
                if (trx_d.m_datetime.dateTime().IsBetween(
                    m_date_picker_start->GetValue(),
                    m_date_picker_end->GetValue()
                ) || !m_haveDatesCheckBox->IsChecked()) {
                    pTxFile->AddNewLine();

                    const CategoryData* category = CategoryModel::instance().get_idN_data_n(
                        tp_d.m_category_id
                    );

                    double amt = tp_d.m_amount;
                    if (trx_d.is_withdrawal() && has_split) {
                        amt = -amt;
                    }
                    const wxString amount = CurrencyModel::instance().toStringNoFormatting(amt, currency);
                    const wxString amount_abs = CurrencyModel::instance().toStringNoFormatting(fabs(amt), currency);

                    for (const auto& it : csvFieldOrder_) {
                        wxString entry = "";
                        ITransactionsFile::ItemType itemType = ITransactionsFile::TYPE_STRING;
                        switch (it.first)
                        {
                        case UNIV_CSV_DATE:
                            entry = mmGetDateTimeForDisplay(
                                trx_d.m_date().isoDate(),
                                date_format_
                            );
                            break;
                        case UNIV_CSV_PAYEE:
                            entry = trx_dx.real_payee_name(fromAccountID);
                            break;
                        case UNIV_CSV_AMOUNT:
                            entry = amount;
                            itemType = ITransactionsFile::TYPE_NUMBER;
                            break;
                        case UNIV_CSV_ACCOUNT:
                            entry = trx_dx.get_account_name(fromAccountID);
                            break;
                        case UNIV_CSV_CURRENCY:
                            entry = trx_dx.get_currency_code(fromAccountID);
                            break;
                        case UNIV_CSV_CATEGORY:
                            if (category)
                            {
                                if (isIndexPresent(UNIV_CSV_SUBCATEGORY) && category->m_parent_id_n != -1)
                                    entry = wxGetTranslation(CategoryModel::instance().get_id_fullname(category->m_parent_id_n, ":"));
                                else
                                    entry = wxGetTranslation(CategoryModel::instance().get_id_fullname(category->m_id, ":"));
                            }
                            break;
                        case UNIV_CSV_SUBCATEGORY:
                            if(category && category->m_parent_id_n != -1)
                                entry = wxGetTranslation(category->m_name);
                            break;
                        case UNIV_CSV_TAGS:
                        {
                            wxString splitTags;
                            for (const auto& tag_name_id : TagLinkModel::instance().find_ref_mTagName(
                                TrxSplitModel::s_ref_type, tp_d.m_id
                            ))
                                splitTags.Append((splitTags.IsEmpty() ? "" : " ") + tag_name_id.first);
                            entry = trx_dx.TAGNAMES;
                            if (!splitTags.IsEmpty())
                                entry.Append((trx_dx.TAGNAMES.IsEmpty() ? "" : " ") + splitTags);
                            break;
                        }
                        case UNIV_CSV_TRANSNUM:
                            entry = trx_d.m_number;
                            break;
                        case UNIV_CSV_NOTES:
                            entry = trx_d.m_notes.Trim();
                            entry.Replace("\n", "\\n");
                            break;
                        case UNIV_CSV_DEPOSIT:
                            entry = (value > 0.0) ? amount : "";
                            itemType = ITransactionsFile::TYPE_NUMBER;
                            break;
                        case UNIV_CSV_WITHDRAWAL:
                            entry = value >= 0.0 ? "" : amount_abs;
                            itemType = ITransactionsFile::TYPE_NUMBER;
                            break;
                        case UNIV_CSV_BALANCE:
                            entry = CurrencyModel::instance().toStringNoFormatting(account_balance, currency);
                            itemType = ITransactionsFile::TYPE_NUMBER;
                            break;
                        case UNIV_CSV_TYPE:
                            entry = trx_d.m_type.key();
                            break;
                        case UNIV_CSV_ID:
                            entry = wxString::Format("%lld", trx_dx.m_id);
                            break;
                        default:
                            // Custom Fields
                            if (it.first > UNIV_CSV_LAST) {
                                // Get field content
                                const FieldValueData* fv_n = FieldValueModel::instance().get_key_data_n(
                                    CSVFieldName_[it.first].second, TrxModel::s_ref_type, trx_d.m_id
                                );
                                if (fv_n) {
                                    // format date fields
                                    const FieldData* field_n = FieldModel::instance().get_idN_data_n(fv_n->m_field_id);
                                    if (field_n->m_type_n.id_n() == FieldTypeN::e_date)
                                        entry = mmGetDateTimeForDisplay(fv_n->m_content, date_format_);
                                    else
                                        entry = fv_n->m_content;
                                }
                            }
                            break;
                        }
                        pTxFile->AddNewItem(entry, itemType);
                    }

                    ++numRecords;
                }
            }
        }
    }
    // Else if the user wants to export stocks
    else {
        const AccountData* account = AccountModel::instance().get_idN_data_n(fromAccountID);
        for (StockData& stock_d : StockModel::instance().find_data_a(
            StockCol::WHERE_HELDAT(OP_EQ, fromAccountID),
            TableClause::ORDERBY(StockCol::NAME_STOCKID)
        )) {
            // If the transaction happened between the dates that the user selected,
            // or if the user selected to export all the transactions regardless of date,
            // then the row is added to the preview
            if (stock_d.m_purchase_date.dateTime().IsBetween(
                m_date_picker_start->GetValue(),
                m_date_picker_end->GetValue()
            ) || m_haveDatesCheckBox->GetValue()==false) {
                pTxFile->AddNewLine();

                for (const auto& it : csvFieldOrder_) {
                    wxString entry = "";
                    ITransactionsFile::ItemType itemType = ITransactionsFile::TYPE_STRING;
                    switch (it.first)
                    {
                    case UNIV_CSV_ID:
                        entry = wxString::Format("%lld", stock_d.m_id);
                        break;
                    case UNIV_CSV_DATE:
                        entry = mmGetDateTimeForDisplay(stock_d.m_purchase_date.isoDate(), date_format_);
                        break;
                    case UNIV_CSV_COMPANY_NAME:
                        entry = StockModel::instance().get_id_name(stock_d.m_id);
                        break;
                    case UNIV_CSV_SYMBOL:
                        entry = stock_d.m_symbol;
                        break;
                    case UNIV_CSV_SHARE_TOTAL:
                        entry = std::to_wstring(stock_d.m_num_shares);
                        break;
                    case UNIV_CSV_AVG_SHARE_PRICE:
                        entry = std::to_wstring(stock_d.m_purchase_price);
                        break;
                    case UNIV_CSV_TOTAL_COST:
                        entry = std::to_wstring(stock_d.m_purchase_value);
                        break;
                    case UNIV_CSV_REAL_GAIN:
                        entry = std::to_wstring(StockModel::instance().calculate_realized_gain(stock_d));
                        break;
                    case UNIV_CSV_UNREAL_GAIN:
                        entry = std::to_wstring(StockModel::instance().calculate_unrealiazed_gain(stock_d));
                        break;
                    case UNIV_CSV_CURRENT_PRICE:
                        entry = std::to_wstring(stock_d.current_value()/stock_d.m_num_shares);
                        break;
                    case UNIV_CSV_CURRENT_TOTAL_VALUE:
                        entry = std::to_wstring(stock_d.current_value());
                        break;
                    case UNIV_CSV_NOTES:
                        entry = stock_d.m_notes.Trim();
                        break;
                    case UNIV_CSV_COMMISSION:
                        entry = std::to_wstring(stock_d.m_commission);
                        break;
                    case UNIV_CSV_ACCOUNT:
                        entry = account->m_name;
                        break;
                    case UNIV_CSV_CURRENCY:
                        entry = AccountModel::instance().get_data_currency_p(*account)->m_symbol;
                        break;
                    default:
                        break;
                    }
                    pTxFile->AddNewItem(entry, itemType);
                }
                ++numRecords;
            }
        }
    }
    pTxFile->Save(fileName);
    const wxString& msg = wxString::Format(_t("Transactions/Stocks exported: %ld"), numRecords);
    mmErrorDialogs::MessageWarning(this, msg, _t("Export"));
}

void mmUnivCSVDialog::update_preview()
{
    this->m_list_ctrl_->ClearAll();
    m_payee_names.clear();
    m_CSVcategoryNames.clear();
    m_CSVpayeeNames.clear();
    unsigned long colCount = 0;
    this->m_list_ctrl_->InsertColumn(colCount, "#");
    this->m_list_ctrl_->SetColumnWidth(colCount, 30);
    ++colCount;

    const int MAX_ROWS_IN_PREVIEW = 50;
    const int MAX_COLS = 30; // Not including line number col.
    int date_col = -1;
    int payee_col = -1;
    int cat_col = -1;
    int subcat_col = -1;
    for (const auto& field : csvFieldOrder_) {
        int it = field.first;
        const wxString& item_name = this->getCSVFieldName(it);
        this->m_list_ctrl_->InsertColumn(colCount, wxGetTranslation(item_name));
        if (field.second != -1) m_list_ctrl_->SetColumnWidth(colCount, field.second);
        if (it == UNIV_CSV_DATE) {
            date_col = colCount - 1;
        }
        if (it == UNIV_CSV_PAYEE) {
            payee_col = colCount - 1;
        }
        if (it == UNIV_CSV_CATEGORY)
            cat_col = colCount - 1;

        if (it == UNIV_CSV_SUBCATEGORY)
            subcat_col = colCount - 1;

        ++colCount;
    }

    if (IsImporter()) {
        const wxString fileName = m_text_ctrl_->GetValue();
        wxFileName csv_file(fileName);

        if (fileName.IsEmpty() || !csv_file.FileExists()) {
            return;
        }

        if (payee_col >= 0)
            compilePayeeRegEx();

        // Open and parse file
        std::unique_ptr <ITransactionsFile> pImporter(CreateFileHandler());
        pImporter->Load(fileName, MAX_COLS);

        unsigned int totalLines = pImporter->GetLinesCount();
        unsigned int firstRow = m_spinIgnoreFirstRows_->GetValue();
        unsigned int lastRow = totalLines - m_spinIgnoreLastRows_->GetValue();

        std::unique_ptr<mmDateParser> dParser(new mmDateParser);
        wxRegEx categDelimiterRegex(" ?: ?");
        // Import- Add rows to preview
        for (unsigned int row = 0; row < totalLines; row++) {
            unsigned int col = 0;
            wxString buf;
            buf.Printf("%d", col);
            long itemIndex = m_list_ctrl_->InsertItem(row, buf, 0);
            buf.Printf("%d", row + 1);
            m_list_ctrl_->SetItem(itemIndex, col, buf);
            wxString categ_name;
            wxString subcat_name;
            // Cols
            while (col < pImporter->GetItemsCount(row) && col + 1 <= MAX_COLS) {
                // Add a new column
                if (col == colCount - 1) {
                    m_list_ctrl_->InsertColumn(colCount, getCSVFieldName(-1));
                    colCount++;
                }

                auto content = pImporter->GetItem(row, col).Trim().Trim(false);

                // add payee names to list
                if (row >= firstRow && row < lastRow &&
                    col == static_cast<unsigned>(payee_col)
                ) {
                    if (!content.IsEmpty()) {
                        if (m_payee_names.Index(content, false) == wxNOT_FOUND)
                            m_payee_names.Add(content);
                    }
                    else if (m_payee_names.Index(_t("Unknown"), false) == wxNOT_FOUND) {
                        m_payee_names.Add(_t("Unknown"));
                        m_CSVpayeeNames[_t("Unknown")] = std::make_tuple(-1, "", "");
                    }
                }

                if (row >= firstRow && row < lastRow && col == static_cast<unsigned>(cat_col)) {
                    if (!content.IsEmpty()) {
                        // Use the ":" category delimiter to put all imported names in a consistent format.
                        categDelimiterRegex.Replace(&content, ":");
                        m_CSVcategoryNames[content] = -1;
                        categ_name = content;
                    } else
                        m_CSVcategoryNames[_t("Unknown")] = -1;
                }

                if (row >= firstRow && row < lastRow &&
                    col == static_cast<unsigned>(subcat_col)
                ) {
                    subcat_name = content;
                }

                if (!m_userDefinedDateMask && row >= firstRow && row < lastRow &&
                    col == static_cast<unsigned>(date_col)
                ) {
                    dParser->doHandleStatistics(content);
                }

                ++col;
                m_list_ctrl_->SetItem(itemIndex, col, content);
            }

            if (!subcat_name.IsEmpty()) {
                subcat_name.Replace(":", "|");
                categ_name.Append((!categ_name.IsEmpty() ? ":" : "") + subcat_name);
                m_CSVcategoryNames[categ_name] = -1;
            }
        }

        m_spinIgnoreLastRows_->SetRange(
            m_spinIgnoreLastRows_->GetMin(),
            m_list_ctrl_->GetItemCount()
        );
        UpdateListItemBackground();

        if (!m_userDefinedDateMask) {
            dParser->doFinalizeStatistics();
            if (dParser->isDateFormatFound()) {
                const wxString date_mask = dParser->getDateMask();
                date_format_ = dParser->getDateFormat();
                choiceDateFormat_->SetStringSelection(date_mask);
                m_userDefinedDateMask = true;
            }
        }
        refreshTabs(PAYEE_TAB | CAT_TAB);
    }
    // exporter preview
    else {
        const wxString acctName = m_choice_account_->GetStringSelection();
        const AccountData* from_account_n = AccountModel::instance().get_name_data_n(acctName);
        if (!from_account_n)
            return;

        const auto trxId_tpA_m = TrxSplitModel::instance().find_all_mTrxId();
        const auto trxId_glA_m = TagLinkModel::instance().find_refType_mRefId(
            TrxModel::s_ref_type
        );
        int64 from_account_id = from_account_n->m_id;
        size_t count = 0;
        int row = 0;
        const wxString& delimit = this->delimit_;

        double account_balance = from_account_n->m_open_balance;

        //If the user wants to export transactions
        if (m_exportStocksCheckBox->GetValue() == false) {
            for (TrxData& trx_d : TrxModel::instance().find_data_a(
                TableClause::BEGIN_OR(),
                    TrxCol::WHERE_ACCOUNTID(OP_EQ, from_account_id),
                    TrxCol::WHERE_TOACCOUNTID(OP_EQ, from_account_id),
                TableClause::END(),
                TableClause::ORDERBY(TrxCol::NAME_TRANSDATE),
                TableClause::ORDERBY(TrxCol::NAME_TRANSID)
            )) {
                if (!trx_d.is_valid())
                    continue;

                // If the transaction happened between the dates that the user selected
                // or if the user selected to export all the transactions regardless of date
                // then the row is added to the preview
                if (trx_d.m_datetime.dateTime().IsBetween(
                    m_date_picker_start->GetValue(),
                    m_date_picker_end->GetValue()
                ) || !m_haveDatesCheckBox->GetValue()) {
                    TrxModel::DataExt tran(trx_d, trxId_tpA_m, trxId_glA_m);
                    bool has_split = tran.has_split();
                    double value = trx_d.account_flow(from_account_id);
                    account_balance += value;

                    if (!has_split) {
                        TrxSplitData tp_d = TrxSplitData();
                        tp_d.m_trx_id      = tran.m_id;
                        tp_d.m_category_id = tran.m_category_id_n;
                        tp_d.m_amount      = value;
                        tran.m_tp_a.push_back(tp_d);
                    }

                    for (const auto& tp_d : tran.m_tp_a) {
                        int col = 0;
                        wxString buf;
                        buf.Printf("%d", col);
                        long itemIndex = m_list_ctrl_->InsertItem(row, buf, 0);
                        buf.Printf("%d", row + 1);
                        m_list_ctrl_->SetItem(itemIndex, col, buf);
                        m_list_ctrl_->SetItemData(itemIndex, row);
                        const CategoryData* category = CategoryModel::instance().get_idN_data_n(tp_d.m_category_id);

                        const CurrencyData* currency = AccountModel::instance().get_data_currency_p(*from_account_n);

                        double amt = tp_d.m_amount;
                        if (trx_d.is_withdrawal() && has_split) {
                            amt = -amt;
                        }
                        const wxString amount = CurrencyModel::instance().toStringNoFormatting(amt, currency);
                        const wxString amount_abs = CurrencyModel::instance().toStringNoFormatting(fabs(amt), currency);

                        for (const auto& field : csvFieldOrder_) {
                            int it = field.first;
                            wxString text;
                            switch (it)
                            {
                            case UNIV_CSV_ID:
                                text << wxString::Format("%lld", tran.m_id);
                                break;
                            case UNIV_CSV_DATE:
                                text << inQuotes(mmGetDateTimeForDisplay(
                                    trx_d.m_date().isoDate(),
                                    date_format_
                                ), delimit);
                                break;
                            case UNIV_CSV_PAYEE:
                                text << inQuotes(tran.real_payee_name(from_account_id), delimit);
                                break;
                            case UNIV_CSV_ACCOUNT:
                                text << inQuotes(tran.get_account_name(from_account_id), delimit);
                                break;
                            case UNIV_CSV_CURRENCY:
                                text << inQuotes(tran.get_currency_code(from_account_id), delimit);
                                break;
                            case UNIV_CSV_AMOUNT:
                                text << inQuotes(amount, delimit);
                                break;
                            case UNIV_CSV_CATEGORY:
                                if (category) {
                                    if (isIndexPresent(UNIV_CSV_SUBCATEGORY) && category->m_parent_id_n != -1)
                                        text << inQuotes(CategoryModel::instance().get_id_fullname(category->m_parent_id_n, ":"), delimit);
                                    else
                                        text << inQuotes(CategoryModel::instance().get_id_fullname(category->m_id, ":"), delimit);
                                }
                                else text << inQuotes("", delimit);
                                break;
                            case UNIV_CSV_SUBCATEGORY:
                                if (category && category->m_parent_id_n != -1)
                                    text << inQuotes(category ? category->m_name : "", delimit);
                                else text << inQuotes("", delimit);
                                break;
                            case UNIV_CSV_TAGS:
                            {
                                wxString splitTags;
                                for (const auto& tag_name_id : TagLinkModel::instance().find_ref_mTagName(
                                        TrxSplitModel::s_ref_type, tp_d.m_id
                                ))
                                    splitTags.Append((splitTags.IsEmpty() ? "" : " ") + tag_name_id.first);
                                text << inQuotes(tran.TAGNAMES + (tran.TAGNAMES.IsEmpty() ? "" : " ") + splitTags, delimit);
                                break;
                            }
                            case UNIV_CSV_TRANSNUM:
                                text << inQuotes(trx_d.m_number, delimit);
                                break;
                            case UNIV_CSV_NOTES:
                                text << inQuotes(trx_d.m_notes.Trim(), delimit);
                                break;
                            case UNIV_CSV_DEPOSIT:
                                text << inQuotes(value > 0.0 ? amount : "", delimit);
                                break;
                            case UNIV_CSV_WITHDRAWAL:
                                text << inQuotes(value >= 0.0 ? "" : amount_abs, delimit);
                                break;
                            case UNIV_CSV_BALANCE:
                                text << inQuotes(CurrencyModel::instance().toString(account_balance, currency), delimit);
                                break;
                            case UNIV_CSV_TYPE:
                                text << trx_d.m_type.key();
                                break;
                            default:
                                // Custom Fields
                                if (it > UNIV_CSV_LAST) {
                                    const FieldValueData* fv_n = FieldValueModel::instance().get_key_data_n(CSVFieldName_[it].second, TrxModel::s_ref_type, trx_d.m_id);
                                    if (fv_n) {
                                        // Format date fields
                                        const FieldData* field_n = FieldModel::instance().get_idN_data_n(fv_n->m_field_id);
                                        if (field_n->m_type_n.id_n() == FieldTypeN::e_date)
                                            text << inQuotes(mmGetDateTimeForDisplay(fv_n->m_content, date_format_), delimit);
                                        else
                                            text << inQuotes(fv_n->m_content, delimit);
                                    }
                                }
                                break;
                            }

                            if (col >= m_list_ctrl_->GetColumnCount())
                                break;

                            col++;
                            m_list_ctrl_->SetItem(itemIndex, col, text);
                        }
                    }
                    if (++count >= MAX_ROWS_IN_PREVIEW) break;
                    ++row;
                }
            }
            // sort to align all splits together in the preview
            m_list_ctrl_->SortItems(
                [](wxIntPtr itemIndex1, wxIntPtr itemIndex2, wxIntPtr WXUNUSED(sortData))
                {
                    if (itemIndex1 < itemIndex2)
                        return -1;
                    if (itemIndex1 > itemIndex2)
                        return 1;
                    return 0;
                },
                0);
        }
        // Else if the user wants to export stocks
        else {
            const AccountData* account = AccountModel::instance().get_idN_data_n(
                from_account_id
            );
            for (StockData& stock_d : StockModel::instance().find_data_a(
                StockCol::WHERE_HELDAT(OP_EQ, from_account_id),
                TableClause::ORDERBY(StockCol::NAME_STOCKID)
            )) {
                // If the transaction happened between the dates that the user selected
                // or if the user selected to export all the transactions regardless
                // of date then the row is added to the preview
                if (stock_d.m_purchase_date.dateTime().IsBetween(
                    m_date_picker_start->GetValue(),
                    m_date_picker_end->GetValue()
                ) || !m_haveDatesCheckBox->GetValue()) {
                    int col = 0;
                    wxString buf;
                    buf.Printf("%d", col);
                    long itemIndex = m_list_ctrl_->InsertItem(row, buf, 0);
                    buf.Printf("%d", row + 1);
                    m_list_ctrl_->SetItem(itemIndex, col, buf);
                    m_list_ctrl_->SetItemData(itemIndex, row);

                    const CurrencyData* currency_n = AccountModel::instance().get_data_currency_p(*from_account_n);
                    const wxString shareTotal = CurrencyModel::instance().toStringNoFormatting(
                        stock_d.m_num_shares,
                        currency_n
                    );
                    const wxString avgSharePrice = CurrencyModel::instance().toStringNoFormatting(
                        stock_d.m_purchase_price,
                        currency_n
                    );
                    const wxString totalCost = CurrencyModel::instance().toStringNoFormatting(
                        stock_d.m_purchase_value,
                        currency_n
                    );
                    const wxString realGain = CurrencyModel::instance().toStringNoFormatting(
                        StockModel::instance().calculate_realized_gain(stock_d),
                         currency_n
                    );
                    const wxString unrealGain = CurrencyModel::instance().toStringNoFormatting(
                        StockModel::instance().calculate_unrealiazed_gain(stock_d), currency_n
                    );
                    const wxString currentPrice = CurrencyModel::instance().toStringNoFormatting(
                        stock_d.current_value()/stock_d.m_num_shares, currency_n
                    );
                    const wxString currentTotalValue = CurrencyModel::instance().toStringNoFormatting(
                        stock_d.current_value(), currency_n
                    );
                    const wxString commission = CurrencyModel::instance().toStringNoFormatting(
                        stock_d.m_commission,
                        currency_n
                    );

                    for (const auto& field : csvFieldOrder_) {
                        int it = field.first;
                        wxString text;
                        switch (it)
                        {
                        case UNIV_CSV_ID:
                            text << wxString::Format("%lld", stock_d.m_id);
                            break;
                        case UNIV_CSV_DATE:
                            text << inQuotes(mmGetDateTimeForDisplay(
                                stock_d.m_purchase_date.isoDate(),
                                date_format_
                            ), delimit);
                            break;
                        case UNIV_CSV_COMPANY_NAME:
                            text << inQuotes(StockModel::instance().get_id_name(
                                stock_d.m_id
                            ), delimit);
                            break;
                        case UNIV_CSV_SYMBOL:
                            text << inQuotes(stock_d.m_symbol, delimit);
                            break;
                        case UNIV_CSV_SHARE_TOTAL:
                            text << inQuotes(shareTotal, delimit);
                            break;
                        case UNIV_CSV_AVG_SHARE_PRICE:
                            text << inQuotes(avgSharePrice, delimit);
                            break;
                        case UNIV_CSV_TOTAL_COST:
                            text << inQuotes(totalCost, delimit);
                            break;
                        case UNIV_CSV_REAL_GAIN:
                            text << inQuotes(realGain, delimit);
                            break;
                        case UNIV_CSV_UNREAL_GAIN:
                            text << inQuotes(unrealGain, delimit);
                            break;
                        case UNIV_CSV_CURRENT_PRICE:
                            text << inQuotes(currentPrice, delimit);
                            break;
                        case UNIV_CSV_CURRENT_TOTAL_VALUE:
                            text << inQuotes(currentTotalValue, delimit);
                            break;
                        case UNIV_CSV_NOTES:
                            text << inQuotes(stock_d.m_notes.Trim(), delimit);
                            break;
                        case UNIV_CSV_COMMISSION:
                            text << inQuotes(commission, delimit);
                            break;
                        case UNIV_CSV_ACCOUNT:
                            text << inQuotes(account->m_name, delimit);
                            break;
                        case UNIV_CSV_CURRENCY:
                            text << inQuotes(AccountModel::instance().get_data_currency_p(
                                *account
                            )->m_symbol, delimit);
                            break;
                        default:
                            break;
                        }

                        if (col >= m_list_ctrl_->GetColumnCount())
                            break;

                        col++;
                        m_list_ctrl_->SetItem(itemIndex, col, text);
                    }

                    if (++count >= MAX_ROWS_IN_PREVIEW) break;
                    ++row;
                }
            }
        }
        // sort to align all splits together in the preview
        m_list_ctrl_->SortItems(
            [](wxIntPtr itemIndex1, wxIntPtr itemIndex2, wxIntPtr WXUNUSED(sortData)) {
                if (itemIndex1 < itemIndex2)
                    return -1;
                if (itemIndex1 > itemIndex2)
                    return 1;
                return 0;
            },
            0
        );
    }
}

// refresh data in payee & category tabs
void mmUnivCSVDialog::refreshTabs(int tabs) {
    int num = 0;
    if (tabs & DATA_TAB)
        update_preview();
    if (tabs & PAYEE_TAB) {
        validatePayees();
        payeeListBox_->DeleteAllItems();
        for (const auto& payee : m_payee_names) {
            wxVector<wxVariant> data;
            data.push_back(wxVariant(payee));
            if (payee == _t("Unknown") ||
                (m_CSVpayeeNames.find(payee) != m_CSVpayeeNames.end() &&
                    std::get<0>(m_CSVpayeeNames[payee]) != -1
                )
            ) {
                if (std::get<2>(m_CSVpayeeNames[payee]) == wxEmptyString)
                    data.push_back(wxVariant(_t("OK")));
                else
                    data.push_back(wxVariant(wxString::Format(_t("Matched to %1$s by pattern %2$s"),
                        std::get<1>(m_CSVpayeeNames[payee]),
                        std::get<2>(m_CSVpayeeNames[payee])
                    )));
            }
            else if (useUnknownForUnmatchedPayees())
                data.push_back(wxVariant(wxString::Format(_t("Assigned to %s"), _t("Unknown"))));
            else
                data.push_back(wxVariant(_t("Missing")));
            payeeListBox_->AppendItem(data, static_cast<wxUIntPtr>(num++));
        }
    }
    if (tabs & CAT_TAB) {
        validateCategories();
        num = 0;
        categoryListBox_->DeleteAllItems();
        for (const auto& categ : m_CSVcategoryNames) {
            wxVector<wxVariant> data;
            data.push_back(wxVariant(categ.first));
            if (categ.second == -1)
                data.push_back(wxVariant(_t("Missing")));
            else
                data.push_back(wxVariant(_t("OK")));
            categoryListBox_->AppendItem(data, static_cast<wxUIntPtr>(num++));
        }
    }
}

void mmUnivCSVDialog::OnMoveUp(wxCommandEvent& WXUNUSED(event))
{
    int index = csvListBox_->GetSelection();
    if (index != wxNOT_FOUND && index != 0) {
        mmListBoxItem* item = static_cast<mmListBoxItem*>(csvListBox_->GetClientObject(index));
        int item_index = item->getIndex().GetValue();
        const wxString item_name = item->getName();

        csvListBox_->Delete(index);
        csvListBox_->Insert(
            wxGetTranslation(item_name),
            index - 1,
            new mmListBoxItem(item_index, item_name)
        );

        csvListBox_->SetSelection(index - 1, true);
        std::swap(csvFieldOrder_[index - 1], csvFieldOrder_[index]);

        this->update_preview();
    }
}

void mmUnivCSVDialog::OnMoveDown(wxCommandEvent& WXUNUSED(event))
{
    int index = csvListBox_->GetSelection();
    if (index != wxNOT_FOUND && static_cast<size_t>(index) != csvListBox_->GetCount() - 1) {
        mmListBoxItem* item = static_cast<mmListBoxItem*>(csvListBox_->GetClientObject(index));
        int item_index = item->getIndex().GetValue();
        wxString item_name = item->getName();

        csvListBox_->Delete(index);
        csvListBox_->Insert(
            wxGetTranslation(item_name),
            index + 1,
            new mmListBoxItem(item_index, item_name)
        );

        csvListBox_->SetSelection(index + 1, true);
        std::swap(csvFieldOrder_[index + 1], csvFieldOrder_[index]);

        this->update_preview();
    }
}

void mmUnivCSVDialog::OnStandard(wxCommandEvent& WXUNUSED(event))
{
    csvListBox_->Clear();
    csvFieldOrder_.clear();
    int standard[] = {
        UNIV_CSV_ID, UNIV_CSV_DATE, UNIV_CSV_STATUS, UNIV_CSV_TYPE, UNIV_CSV_ACCOUNT,
        UNIV_CSV_PAYEE, UNIV_CSV_CATEGORY, UNIV_CSV_SUBCATEGORY, UNIV_CSV_AMOUNT,
        UNIV_CSV_CURRENCY, UNIV_CSV_TRANSNUM, UNIV_CSV_NOTES
    };
    for (const auto i : standard) {
        csvListBox_->Append(
            wxGetTranslation(CSVFieldName_[i].first),
            new mmListBoxItem(i, CSVFieldName_[i].first)
        );
        csvFieldOrder_.push_back(std::make_pair(i, -1));
    }

    csvFieldCandicate_->Clear();
    int rest[] = {
        UNIV_CSV_NOTES, UNIV_CSV_DONTCARE, UNIV_CSV_WITHDRAWAL, UNIV_CSV_DEPOSIT,
        UNIV_CSV_BALANCE
    };
    for (const auto i : rest) {
        csvFieldCandicate_->Append(
            wxGetTranslation(CSVFieldName_[i].first),
            new mmListBoxItem(i, CSVFieldName_[i].first)
        );
    }

    if (IsImporter())
        updatePayeeOptions();
    update_preview();
}

void mmUnivCSVDialog::OnButtonClearClick(wxCommandEvent& WXUNUSED(event))
{
    int sel = m_choice_preset_name->GetSelection();
    int size = m_choice_preset_name->GetCount();
    if (sel >= 0 && size > 0) {
        wxString preset_name = m_choice_preset_name->GetStringSelection();
        if (wxMessageBox(
            wxString::Format(_t("Preset '%s' will be deleted"), preset_name) + "\n\n" +
                _t("Do you want to continue?"),
            _t("Delete Preset"),
            wxYES_NO | wxICON_WARNING
        ) == wxNO) {
            return;
        }
        wxString preset_id = m_preset_id[preset_name];
        for (int64 setting_id : SettingModel::instance().find_id_a(
            SettingCol::WHERE_SETTINGNAME(OP_EQ, preset_id)
        )) {
            SettingModel::instance().purge_id(setting_id);
        }

        // update default presets to remove any that reference the deleted item
        for (auto& member : m_acct_default_preset)
            if (member.second == preset_id)
                member.second = "";
        saveAccountPresets();

        m_choice_preset_name->Delete(sel);
        m_choice_preset_name->SetSelection(-1);
    }
    SetSettings("{}");
    m_checkbox_preset_default->SetValue(false);
    m_checkbox_preset_default->Disable();
}


void mmUnivCSVDialog::OnFileBrowse(wxCommandEvent& WXUNUSED(event))
{
    wxString fileName = m_text_ctrl_->GetValue();
    wxString header;
    switch (dialogType_)
    {
    case DIALOG_TYPE_IMPORT_CSV:
        header = _t("Choose CSV data file to import");
        break;
    case DIALOG_TYPE_EXPORT_CSV:
        header = _t("Choose CSV data file to export");
        break;
    case DIALOG_TYPE_IMPORT_XML:
        header = _t("Choose XML data file to import");
        break;
    case DIALOG_TYPE_EXPORT_XML:
        header = _t("Choose XML data file to export");
        break;
    default:
        break;
    }

    long flags = IsImporter() ? wxFD_FILE_MUST_EXIST | wxFD_OPEN : wxFD_SAVE;
    const wxString defaultWildcard = IsXML()
        ? wxString() << _t("XML Files (*.xml)") << "|*.xml;*.XML|" <<
            _t("All Files") << "|" << wxFileSelectorDefaultWildcardStr
        : wxString() << _t("CSV Files (*.csv)") << "|*.csv;*.CSV";
    const wxString chooseExt = IsXML() ? "*.xml" : "*.csv";

    if (!IsImporter()) correctEmptyFileExt("csv", fileName);

    fileName = wxFileSelector(header,
        fileName, wxEmptyString, chooseExt, defaultWildcard, flags
    );

    if (!fileName.IsEmpty()) {
        m_text_ctrl_->ChangeValue(fileName);

        if (IsImporter()) {
            wxTextFile tFile(fileName);
            if (!tFile.Open()) {
                *log_field_ << _t("Unable to open file.") << "\n";
                return;
            }

            wxSharedPtr<mmSepParser> sep(new mmSepParser);
            wxString line;
            size_t count = 0;
            for (line = tFile.GetFirstLine(); !tFile.Eof(); line = tFile.GetNextLine()) {
                *log_field_ << line << "\n";
                if (++count >= 10)
                    break;
                sep->search(line);
            }

            *log_field_ << "\n";

            delimit_ = sep->max();
            if (!IsXML())
                m_textDelimiter->ChangeValue(delimit_);

            // TODO: update_preview() is called twice. Once here and once in OnFileNameChanged().
            // This leads to double work and double error messages to the user.
            this->update_preview();
            bImport_->Enable();
        }
    }
}

void mmUnivCSVDialog::OnListBox(wxCommandEvent& event)
{
    if (m_object_in_focus == ID_LISTBOX_CANDICATE)
        OnAdd(event);
    else if (m_object_in_focus == ID_LISTBOX)
        OnRemove(event);
}

void mmUnivCSVDialog::OnDelimiterChange(wxCommandEvent&)
{
    wxString delimit = m_textDelimiter->GetValue();

    if (!delimit.IsEmpty()) {
        if (delimit == "\\") {
            delimit = "\t";
            m_textDelimiter->ChangeValue("\\t");
        }
        m_textDelimiter->SelectAll();
        delimit_ = delimit;
        this->update_preview();
    }
}

void mmUnivCSVDialog::OnHaveStocksChange([[maybe_unused]] wxCommandEvent& event)
{
    this->update_preview();
}

void mmUnivCSVDialog::OnHaveDatesChange(wxCommandEvent& event)
{
    bool checked=event.IsChecked();
    if (checked) {
        m_date_picker_start->Enable(true);
        m_date_picker_end->Enable(true);
    }
    else {
        m_date_picker_start->Enable(false);
        m_date_picker_end->Enable(false);
    }
    this->update_preview();

}

void mmUnivCSVDialog::OnStartDateChange([[maybe_unused]] wxDateEvent& event)
{
    this->update_preview();
}

void mmUnivCSVDialog::OnEndDateChange([[maybe_unused]] wxDateEvent& event)
{
    this->update_preview();
}

void mmUnivCSVDialog::OnDecimalChange(wxCommandEvent& event)
{
    int i = m_choiceDecimalSeparator->GetSelection();
    wxStringClientData* type_obj = static_cast<wxStringClientData*>(
        m_choiceDecimalSeparator->GetClientObject(i)
    );
    if (type_obj) {
        decimal_ = type_obj->GetData();
    }

    event.Skip();
}

void mmUnivCSVDialog::updatePayeeOptions()
{
    const bool hasPayee = isIndexPresent(UNIV_CSV_PAYEE);
    if (!hasPayee) {
        payeeMatchCheckBox_->SetValue(false);
        payeeMatchAddNotes_->SetValue(false);
        payeeMatchUseUnknown_->SetValue(false);
        payeeCopyToNotes_->SetValue(false);
    }

    payeeMatchCheckBox_->Enable(hasPayee);
    const bool patternMatch = hasPayee && payeeMatchCheckBox_->IsChecked();
    payeeMatchAddNotes_->Enable(patternMatch);
    payeeMatchUseUnknown_->Enable(patternMatch);
    payeeCopyToNotes_->Enable(hasPayee);
}

bool mmUnivCSVDialog::useUnknownForUnmatchedPayees() const
{
    return payeeMatchCheckBox_->IsChecked() && payeeMatchUseUnknown_->IsChecked();
}

void mmUnivCSVDialog::compilePayeeRegEx() {
    // pre-compile all payee match strings if not already done
    if (!payeeMatchCheckBox_->IsChecked() || payeeRegExInitialized_)
        return;

    payeeMatchPatterns_.clear();
    // only look at payees that have a match pattern set
    for (const auto& payee_d : PayeeModel::instance().find_data_a(
        PayeeCol::WHERE_PATTERN(OP_NEN, "")
    )) {
        Document json_doc;
        if (json_doc.Parse(payee_d.m_pattern.utf8_str()).HasParseError()) {
            continue;
        }
        int key = -1;
        // loop over all keys in the pattern json data
        for (const auto& member : json_doc.GetObject()) {
            key++;
            wxString pattern = member.value.GetString();
            // add the pattern string (for non-regex match, match notes, and the payee tab preview)
            payeeMatchPatterns_[std::make_pair(payee_d.m_id, payee_d.m_name)][key].first = pattern;
            // complie the regex if necessary
            if (pattern.StartsWith("regex:")) {
                payeeMatchPatterns_[std::make_pair(payee_d.m_id, payee_d.m_name)][key].second.
                    Compile(
                        pattern.Right(pattern.length() - 6),
                        wxRE_ICASE | wxRE_EXTENDED
                    );
            }
        }
    }
    payeeRegExInitialized_ = true;
}

std::tuple<int64, wxString, wxString> mmUnivCSVDialog::resolvePayee(const wxString& payee_name)
{
    // Preserve the existing priority: pattern first, then an existing name.
    if (payeeMatchCheckBox_->IsChecked()) {
        compilePayeeRegEx();
        for (const auto& payeeId : payeeMatchPatterns_) {
            for (const auto& pattern : payeeId.second) {
                bool match = false;
                if (pattern.second.first.StartsWith("regex:"))
                    match = pattern.second.second.Matches(payee_name);
                else
                    match = payee_name.Lower().Matches(pattern.second.first.Lower());

                if (match)
                    return std::make_tuple(payeeId.first.first, payeeId.first.second, pattern.second.first);
            }
        }
    }

    const PayeeData* payee_n = PayeeModel::instance().get_name_data_n(payee_name);
    if (payee_n)
        return std::make_tuple(payee_n->m_id, payee_n->m_name, wxEmptyString);

    return std::make_tuple(int64(-1), wxEmptyString, wxEmptyString);
}

void mmUnivCSVDialog::validatePayees()
{
    for (const auto& payee_name : m_payee_names)
        m_CSVpayeeNames[payee_name] = resolvePayee(payee_name);
}

void mmUnivCSVDialog::validateCategories()
{
    for (const auto& catname : m_CSVcategoryNames) {
        wxString search_name = catname.first;
        int64 parent_id = -1;
        // delimit string by ":"
        wxStringTokenizer categs = wxStringTokenizer(search_name, ":");
        // check each level of category exists
        const CategoryData* cat_n = nullptr;
        while (categs.HasMoreTokens()) {
            wxString cat_name = categs.GetNextToken();
            cat_n = CategoryModel::instance().get_key_data_n(cat_name, parent_id);
            if (!cat_n)
                break;
            parent_id = cat_n->m_id;
        }

        if (cat_n)
            m_CSVcategoryNames[search_name] = cat_n->m_id;
    }
}

void mmUnivCSVDialog::parseToken(int index, const wxString& orig_token, tran_holder& holder)
{
    if (orig_token.IsEmpty()) return;
    wxString token = orig_token.Strip(wxString::leading).Strip(wxString::trailing);

    double amount;

    switch (index)
    {
    case UNIV_CSV_DATE: {
        wxDateTime dtdt;
        if (mmParseDisplayStringToDate(dtdt, token, date_format_))
            holder.Date = dtdt;
        else
            holder.valid = false;
        break;
    }
    case UNIV_CSV_PAYEE: {
        if (token.IsEmpty())
            break;

        if (payeeCopyToNotes_->IsChecked()) {
            holder.OriginalPayeeText = token;
            holder.OriginalPayeeText.Replace("\\n", "\n");
        }

        // Resolve values not present in the preview using the same matching rules.
        auto payee = m_CSVpayeeNames.find(token);
        if (payee == m_CSVpayeeNames.end())
            payee = m_CSVpayeeNames.emplace(token, resolvePayee(token)).first;

        if (std::get<0>(payee->second) != -1) {
            holder.PayeeID = std::get<0>(payee->second);
            const wxString& pattern = std::get<2>(payee->second);
            if (payeeMatchAddNotes_->IsChecked() && !pattern.IsEmpty()) {
                // Avoid repeating the original text when it is already copied to Notes.
                holder.PayeeMatchNotes = payeeCopyToNotes_->IsChecked()
                    ? wxString::Format(_t("Matched by pattern %s"), pattern)
                    : wxString::Format(_t("%1$s matched by %2$s"), token, pattern);
            }
        }
        else if (useUnknownForUnmatchedPayees()) {
            // validateData() finds or creates the existing localized Unknown Payee.
            holder.PayeeID = -1;
        }
        else {
            PayeeData new_payee_d = PayeeData();
            new_payee_d.m_name = token;
            PayeeModel::instance().add_data_n(new_payee_d);
            holder.PayeeID = new_payee_d.m_id;
            payee->second = std::make_tuple(holder.PayeeID, token, wxEmptyString);
        }
        break;
    }

    case UNIV_CSV_AMOUNT:
        mmTrimAmount(token, decimal_, ".").ToCDouble(&amount);

        if (find_if(csvFieldOrder_.begin(), csvFieldOrder_.end(),
            [](const std::pair<int, int>& element) {
                return element.first == UNIV_CSV_TYPE;
            }
        ) == csvFieldOrder_.end()) {
            if ((amount > 0.0 && !m_reverce_sign) || (amount <= 0.0 && m_reverce_sign)) {
                holder.Type = TrxType(TrxType::e_deposit).key();
            }
        }

        holder.Amount = fabs(amount);
        break;

    case UNIV_CSV_CATEGORY: {
        // Convert to standard delimiter for consistency
        wxRegEx categDelimiterRegex(" ?: ?");
        categDelimiterRegex.Replace(&token, ":");
        // check if we already have this category
        if (m_CSVcategoryNames.find(token) != m_CSVcategoryNames.end() &&
            m_CSVcategoryNames[token] != -1
        )
            holder.CategoryID = m_CSVcategoryNames[token];
        // create category and any missing parent categories
        else {
            const CategoryData* cat_n = nullptr;
            int64 parentID = -1;
            wxStringTokenizer tokenizer = wxStringTokenizer(token, ":");
            while (tokenizer.HasMoreTokens()) {
                wxString cat_name = tokenizer.GetNextToken().Trim().Trim(false);
                cat_n = CategoryModel::instance().get_key_data_n(cat_name, parentID);
                if (!cat_n) {
                    CategoryData new_cat_d = CategoryData();
                    new_cat_d.m_name        = cat_name;
                    new_cat_d.m_parent_id_n = parentID;
                    CategoryModel::instance().add_data_n(new_cat_d);
                    cat_n = CategoryModel::instance().get_idN_data_n(new_cat_d.m_id);
                }
                parentID = cat_n->m_id;
            }

            if (cat_n) {
                holder.CategoryID = cat_n->m_id;
                m_CSVcategoryNames[token] = cat_n->m_id;
            }
        }
        break;
    }
    case UNIV_CSV_SUBCATEGORY: {
        if (holder.CategoryID == -1)
            return;

        token.Replace(":", "|");
        wxString categname = CategoryModel::instance().get_id_fullname(holder.CategoryID);
        categname.Append(":" + token);
        if (m_CSVcategoryNames.find(categname) != m_CSVcategoryNames.end() &&
            m_CSVcategoryNames[categname] != -1
        )
            holder.CategoryID = m_CSVcategoryNames[categname];
        else {
            CategoryData new_cat_d = CategoryData();
            new_cat_d.m_name        = token;
            new_cat_d.m_parent_id_n = holder.CategoryID;
            CategoryModel::instance().add_data_n(new_cat_d);

            holder.CategoryID = new_cat_d.m_id;
            m_CSVcategoryNames[categname] = new_cat_d.m_id;
        }
        break;
    }
    case UNIV_CSV_TAGS: {
        // split the tag string at space characters
        wxStringTokenizer tokenizer = wxStringTokenizer(token, " ");
        while (tokenizer.HasMoreTokens()) {
            wxString tag_name = tokenizer.GetNextToken();
            // check for an existing tag
            const TagData* tag_n = TagModel::instance().get_name_data_n(tag_name);
            if (!tag_n) {
                // create a new tag if we didn't find one
                TagData new_tag_d = TagData();
                new_tag_d.m_name = tag_name;
                TagModel::instance().save_data_n(new_tag_d);
                tag_n = TagModel::instance().get_idN_data_n(new_tag_d.m_id);
            }
            // add the tagID to the transaction if it isn't already there
            if (std::find(holder.tagIDs.begin(), holder.tagIDs.end(),
                tag_n->m_id
            ) == holder.tagIDs.end())
                holder.tagIDs.push_back(tag_n->m_id);
        }
        break;
    }
    case UNIV_CSV_TRANSNUM:
        holder.Number = token;
        break;

    case UNIV_CSV_NOTES:
        token.Replace("\\n", "\n");
        holder.Notes += (holder.Notes.IsEmpty() ? "" : "\n") + token;
        break;

    case UNIV_CSV_WITHDRAWAL:
        if (token.IsEmpty())
            return;

        // do nothing if an amount has already been stored by a previous call #3168
        if (holder.Amount != 0.0)
            break;

        if (!mmTrimAmount(token, decimal_, ".").ToCDouble(&amount))
            break;

        if (amount == 0.0)
            break;

        holder.Amount = fabs(amount);
        holder.Type = TrxType(TrxType::e_withdrawal).key();
        break;

    case UNIV_CSV_DEPOSIT:
        if (token.IsEmpty())
            return;

        // do nothing if an amount has already been stored by a previous call #3168
        if (holder.Amount != 0.0)
            break;

        if (!mmTrimAmount(token, decimal_, ".").ToCDouble(&amount))
            break;

        if (amount == 0.0)
            break;

        holder.Amount = fabs(amount);
        holder.Type = TrxType(TrxType::e_deposit).key();
        break;

        // A number of type options are supported to make amount positive
        // ('debit' seems odd but is there for backwards compatability!)
    case UNIV_CSV_TYPE:
        if (m_choiceAmountFieldSign->GetSelection() == DefindByType) {
            if (depositType_.CmpNoCase(token) == 0) {
                holder.Type = TrxType(TrxType::e_deposit).key();
                break;
            }
        }
        else {
            for (const wxString entry : { "debit", "deposit", "+" }) {
                if (entry.CmpNoCase(token) == 0) {
                    holder.Type = TrxType(TrxType::e_deposit).key();
                    break;
                }
            }
        }
        break;
    default:
        if (index > UNIV_CSV_LAST) // custom fields
            holder.customFieldData[CSVFieldName_[index].second] = token;
        break;
    }
}

void mmUnivCSVDialog::OnButtonClear(wxCommandEvent& WXUNUSED(event))
{
    log_field_->Clear();
}

void mmUnivCSVDialog::OnFileNameChanged(wxCommandEvent& event)
{
    wxString file_name = m_text_ctrl_->GetValue();
    if (file_name.Contains("\n") || file_name.Contains("file://")) {

        file_name.Replace("\n", "");
#ifdef __WXGTK__
        file_name.Replace("file://", "");
        file_name.Trim();
#endif
        m_text_ctrl_->SetEvtHandlerEnabled(false);
        m_text_ctrl_->SetValue(file_name);
        m_text_ctrl_->SetEvtHandlerEnabled(true);
    }
    event.Skip();

    wxFileName csv_file(file_name);
    if (csv_file.FileExists())
        this->update_preview();
}
void mmUnivCSVDialog::OnFileNameEntered(wxCommandEvent& event)
{
    wxString file_name = m_text_ctrl_->GetValue();
    file_name.Trim();

    event.Skip();
    wxCommandEvent evt(wxEVT_COMMAND_BUTTON_CLICKED, wxID_BROWSE);
    this->GetEventHandler()->AddPendingEvent(evt);
}

void mmUnivCSVDialog::OnChoiceChanged(wxCommandEvent& event)
{
    int sel = event.GetInt();
    if (sel == wxNOT_FOUND)
        return;
    int i = event.GetId();
    if (i == ID_DATE_FORMAT) {
        wxStringClientData* data = static_cast<wxStringClientData*>(event.GetClientObject());
        if (data) date_format_ = data->GetData();
        *log_field_ << date_format_ << "\n";
    }
    else if (i == wxID_ACCOUNT) {
        wxString acctName = m_choice_account_->GetStringSelection();
        const AccountData* account = AccountModel::instance().get_name_data_n(acctName);
        m_account_id = account->m_id;
        const CurrencyData* currency = AccountModel::instance().get_data_currency_p(*account);
        *log_field_ << _t("Currency:") << " " << wxGetTranslation(currency->m_name) << "\n";

        m_checkbox_preset_default->Enable(m_choice_preset_name->GetSelection() >= 0);
        m_checkbox_preset_default->SetValue(false);
        m_checkbox_preset_default->SetLabelText(
            wxString::Format(_t("Load this Preset when Account is:\n%s"), acctName)
        );
        Fit();
        for (const auto& preset : m_preset_id)
            if (preset.second == m_acct_default_preset[m_account_id]) {
                m_choice_preset_name->SetStringSelection(preset.first);
                SetSettings(GetStoredSettings(m_choice_preset_name->GetSelection()));
                *log_field_ << wxString::Format(_t("Preset '%1$s' loaded because Account '%2$s' selected"), preset.first, acctName) << "\n";
                break;
            }
    }
    else if (i == ID_ENCODING) {
        *log_field_ << m_choiceEncoding->GetStringSelection() << "\n";
    }
    else if (i == wxID_REPLACE) {
        if (m_choiceAmountFieldSign->GetSelection() == DefindByType) {
            wxString depositType = wxGetTextFromUser(
                _t("Please, type the word indicating positive values in the CSV file, e.g., 'credit'."),
                _t("Enter a value"),
                depositType_
            );
            if (!depositType.empty()) {
                depositType_ = depositType;
            }
            m_choiceAmountFieldSign->SetString(
                DefindByType,
                wxString::Format(_t("Positive if type has '%s'"), depositType_)
            );
            m_choiceAmountFieldSign->SetSelection(DefindByType);
        }
        else if (std::find_if(csvFieldOrder_.begin(), csvFieldOrder_.end(),
            [](const std::pair<int, int>& element) {
                return element.first == UNIV_CSV_TYPE;
            }
        ) != csvFieldOrder_.end()) {
            m_choiceAmountFieldSign->Select(DefindByType);
            mmErrorDialogs::ToolTip4Object(m_choiceAmountFieldSign,
                _t("Amount sign must be defined by type when 'Type' is selected for import"),
                _t("Invalid Entry"),
                wxICON_WARNING
            );
        }
    }
    m_userDefinedDateMask = true;
    this->update_preview();
}

void mmUnivCSVDialog::changeFocus(wxChildFocusEvent& event)
{
    wxWindow *w = event.GetWindow();
    if (w)
        m_object_in_focus = w->GetId();
}

void mmUnivCSVDialog::OnSpinCtrlIgnoreRows(wxSpinEvent& WXUNUSED(event))
{
    UpdateListItemBackground();
}

void mmUnivCSVDialog::UpdateListItemBackground()
{
    int firstRow = m_spinIgnoreFirstRows_->GetValue();
    int lastRow = m_list_ctrl_->GetItemCount() - m_spinIgnoreLastRows_->GetValue() - 1;
    for (int row = 0; row < m_list_ctrl_->GetItemCount(); row++) {
        wxColour color = (row >= firstRow && row <= lastRow)
            ? m_list_ctrl_->GetBackgroundColour()
            : *wxLIGHT_GREY;
        m_list_ctrl_->SetItemBackgroundColour(row, color);
    }
}

bool mmUnivCSVDialog::isIndexPresent(int index) const
{
    for (std::vector<std::pair<int, int>>::const_iterator it = csvFieldOrder_.begin();
        it != csvFieldOrder_.end(); ++it
    ) {
        if ((*it).first == index)
            return true;
    }

    return false;
}

bool mmUnivCSVDialog::ShowToolTips()
{
    return true;
}

ITransactionsFile *mmUnivCSVDialog::CreateFileHandler()
{
    // XML
    if (IsXML())
        return new FileXML(this, g_encoding.at(m_choiceEncoding->GetSelection()).second);

    // CSV
    return new FileCSV(this, g_encoding.at(m_choiceEncoding->GetSelection()).first, delimit_);
}

void mmUnivCSVDialog::OnCheckboxClick(wxCommandEvent& event)
{
    auto id = event.GetId();
    if (IsImporter()) {
        if (id == mmID_COLOR && colorButton_)
            colorButton_->Enable(colorCheckBox_->IsChecked());
        else if (id == mmID_PAYEE) {
            payeeMatchAddNotes_->SetValue(false);
            updatePayeeOptions();
            refreshTabs(PAYEE_TAB);
        }
        else if (event.GetEventObject() == payeeMatchUseUnknown_) {
            refreshTabs(PAYEE_TAB);
        }
    }

    if (id == wxID_DEFAULT) {
        wxString preset_name = m_choice_preset_name->GetStringSelection();

        if (m_checkbox_preset_default->IsChecked())
            m_acct_default_preset[m_account_id] = m_preset_id[preset_name];
        else if (m_acct_default_preset[m_account_id] == m_preset_id[preset_name])
            m_acct_default_preset[m_account_id] = "";

        saveAccountPresets();
    }
}

void mmUnivCSVDialog::OnMenuSelected(wxCommandEvent&)
{
    colorButton_->Enable(false);
    colorCheckBox_->SetValue(false);
}

/* Validates the specified string matches the parameters of the target Custom Field.
Cleanses the value and reformats as needed for DB storage
*/
bool mmUnivCSVDialog::validateCustomFieldData(
    int64 fieldId,
    wxString& value,
    wxString& message
) {
    bool is_valid = true;
    long int_val;
    int index;
    double double_val;
    wxDateTime date;
    wxDateTime time;
    wxArrayString choices;
    wxStringTokenizer tokenizer;

    // Set up valid boolean values
    const wxString bool_true[] = { "True", "T", "1", "Y" };
    const wxArrayString bool_true_array(4, bool_true);
    const wxString bool_false[] = { "False", "F", "0", "N", ""};
    const wxArrayString bool_false_array(4, bool_false);

    if (!value.IsEmpty()) {
        const FieldData* field_n = FieldModel::instance().get_idN_data_n(fieldId);
        wxString type_name = wxGetTranslation(field_n->m_type_n.name_n());
        switch (field_n->m_type_n.id_n()) {
        case FieldTypeN::e_integer:
            // Check if string can be read as an integer. Will fail if passed a double.
            value = cleanseNumberString(value, true);
            if (!value.ToCLong(&int_val)) {
                message << " " << wxString::Format(_t("Value %1$s for custom field '%2$s' is not type %3$s."), value, field_n->m_description, type_name);
                is_valid = false;
            }
            else value = wxString::Format("%i", int_val);
            break;

        case FieldTypeN::e_decimal:
            // Check if string can be read as a double
            value = cleanseNumberString(value, true);
            if (!value.ToCDouble(&double_val)) {
                message << " " << wxString::Format(_t("Value %1$s for custom field '%2$s' is not type %3$s."), value, field_n->m_description, type_name);
                is_valid = false;
            }
            else {
                // round to required precision
                int precision = FieldModel::getDigitScale(field_n->m_properties);
                value = wxString::Format("%.*f", precision, double_val);
            }
            break;

        case FieldTypeN::e_boolean:
            // Check if string can be interpreted as "True" or "False" (case insensitive)
            if (bool_true_array.Index(value, false) == wxNOT_FOUND)
                if (bool_false_array.Index(value, false) == wxNOT_FOUND) {
                    message << " " << wxString::Format(_t("Value %1$s for custom field '%2$s' is not type %3$s."), value, field_n->m_description, type_name);
                    is_valid = false;
                }
                else value = "FALSE";
            else value = "TRUE";
            break;

        case FieldTypeN::e_single_choice:
            // Check if string is a valid choice (case insensitive)
            choices = FieldModel::getChoices(field_n->m_properties);
            index = choices.Index(value, false);
            if (index == wxNOT_FOUND) {
                message << " " << wxString::Format(_t("Value %1$s for %2$s custom field '%3$s' is not a valid selection."), value, type_name, field_n->m_description);
                is_valid = false;
            }
            else value = choices[index];
            break;

        case FieldTypeN::e_multi_choice:
            // Check if all of the ';' delimited strings are valid choices (case insensitive)
            choices = FieldModel::getChoices(field_n->m_properties);
            tokenizer = wxStringTokenizer(value, ";");
            value.Clear();
            while (tokenizer.HasMoreTokens()) {
                wxString token = tokenizer.GetNextToken();
                index = choices.Index(token, false);
                if (index != wxNOT_FOUND) {
                    value.Append(choices[index]);
                    if (tokenizer.HasMoreTokens()) value.Append(";");
                }
                else {
                    message << " " << wxString::Format(_t("Value %1$s for %2$s custom field '%3$s' is not a valid selection."), token, type_name, field_n->m_description);
                    is_valid = false;
                }
            }
            break;

        case FieldTypeN::e_date:
            // Parse the date using the user specified format. Convert to ISO date
            if (!mmParseDisplayStringToDate(date, value, date_format_)) {
                message << " " << wxString::Format(_t("Value %1$s for custom field '%2$s' is not type %3$s."), value, field_n->m_description, type_name) <<
                    " " << wxString::Format(_t("Confirm format matches selection %s."), date_format_);
                is_valid = false;
            }
            else value = date.FormatISODate();
            break;

        case FieldTypeN::e_time:
            // Parse the time. Convert to ISO Format
            if (!time.ParseTime(value)) {
                message << " " << wxString::Format(_t("Value %1$s for custom field '%2$s' is not type %3$s."), value, field_n->m_description, type_name);
                is_valid = false;
            }
            else value = time.FormatISOTime();
            break;

        default: break;
        }

        // if regex check is enabled, perform regex validation
        const wxString regExStr = FieldModel::getRegEx(field_n->m_properties);
        if (!regExStr.empty()) {
            wxRegEx regEx(regExStr, wxRE_EXTENDED);

            if (!regEx.Matches(value)) {
                message << " " << wxString::Format(_t("Value %1$s does not match regex %2$s for custom field '%3$s'."), value, regExStr, field_n->m_description);
                is_valid = false;
            }
        }

    }

    return is_valid;
}
