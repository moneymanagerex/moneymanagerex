/*******************************************************
Copyright (C) 2017 Gabriele-V
Copyright (C) 2018, 2021, 2022 Nikolay Akimov
Copyright (C) 2022 Mark Whalley (mark@ipx.co.uk)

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
#include "util/mmTextCtrl.h"
#include "model/FieldModel.h"
#include "model/TrxModel.h"

class wxDialog;

class FieldValueDialog : public wxDialog
{
// -- static

private:
    const int FIELDMULTIPLIER = 4;
    const int CONTROLOFFSET = FIELDMULTIPLIER - 1;

// -- state

private:
    const RefTypeN m_ref_type;
    int64 m_ref_id = -1;
    FieldModel::DataA m_field_a;
    std::map<wxWindowID, wxString> m_data_changed;

    wxWindowID   m_base_id = wxID_ANY;
    wxDialog*    w_dlg     = nullptr;
    wxStaticBox* w_box     = nullptr;

public:
    void ResetRefID() { m_ref_id = -1; }
    auto GetCustomFieldsCount() const -> size_t { return m_field_a.size(); }

// -- constructor

public:
    FieldValueDialog();
    FieldValueDialog(wxDialog* dlg, RefTypeN ref_type, int64 ref_id);
    FieldValueDialog(wxDialog* dlg, RefTypeN ref_type, int64 ref_id, wxWindowID base_id);
    ~FieldValueDialog();

// -- methods

public:
    bool FillCustomFields(wxBoxSizer* box_sizer, wxWindow* parent = nullptr);
    bool SaveCustomValues(RefTypeN ref_type, int64 ref_id);
    void UpdateCustomValues(RefTypeN ref_type, int64 ref_id);
    void SetStringValue(int fieldIndex, const wxString& value, bool hasChanged = false);
    bool ValidateCustomValues();
    auto GetWidgetData(wxWindowID controlID) const -> const wxString;
    void SetWidgetData(wxWindowID controlID, const wxString& value);
    int  GetWidgetType(wxWindowID controlID) const;
    int  GetPrecision(wxWindowID controlID) const;
    auto GetActiveCustomFieldsCount() const -> size_t;
    auto GetActiveCustomFields() const -> std::map<int64, wxString>;
    bool IsSomeWidgetChanged() const;
    bool IsDataFound(const TrxModel::DataExt &tran);
    void ResetWidgetsChanged();
    void ClearSettings();
    bool IsCustomPanelShown() const;
    void ShowHideCustomPanel() const;
    void ShowCustomPanel() const;

private:
    bool IsWidgetChanged(wxWindowID id);
    void SetWidgetChanged(wxWindowID id, const wxString& data);
    void ResetWidgetChanged(wxWindowID id);

// -- event handlers

private:
    void OnStringChanged(      wxCommandEvent& event);
    void OnDateChanged(        wxDateEvent&    event);
    void OnTimeChanged(        wxDateEvent&    event);
    void OnMultiChoice(        wxCommandEvent& event);
    void OnSingleChoice(       wxCommandEvent& event);
    void OnRadioButtonChanged( wxCommandEvent& event);
    void OnCheckBoxActivated(  wxCommandEvent& event);
};
