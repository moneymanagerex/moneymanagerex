/*******************************************************
Copyright (C) 2006-2017 Nikolay Akimov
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

#include <wx/textctrl.h>
#include "model/CurrencyModel.h"
#include "model/AccountModel.h"

class mmTextCtrl : public wxTextCtrl
{
public:
    using wxTextCtrl::SetValue;

    mmTextCtrl() {}
    mmTextCtrl(
        wxWindow *parent,
        wxWindowID id,
        const wxString &value = wxEmptyString,
        const wxPoint &pos = wxDefaultPosition,
        const wxSize &size = wxDefaultSize,
        long style = wxTE_PROCESS_ENTER | wxALIGN_RIGHT,
        const CurrencyData* currency = CurrencyModel::instance().get_base_data_n(),
        const wxString &name = "mmTextCtrl"
    );

    void SetValue(double value);
    void SetValue(double value, int precision);
    void SetValue(double value, const AccountData* account, int precision = -1);
    void SetValue(double value, const CurrencyData* currency, int precision = -1);
    bool Calculate(int alt_precision = -1);
    bool GetDouble(double &amount) const;
    bool checkValue(double &amount, bool positive_value = true);
    wxChar GetDecimalPoint();
    void SetCurrency(const CurrencyData* currency);
    int64 GetCurrencyID() { return m_currency->id(); };
    void SetAltPrecision(int precision);
    void SetIgnoreFocusChange(bool ignore_focus);
    const CurrencyData* GetCurrency();
    void SetPrevTabCtrl(wxWindow* pctrl) { m_prevTabCtrl = pctrl; };

private:
    int m_alt_precision = -1;
    bool ignore_focus_ = false;
    const CurrencyData* m_currency = nullptr;
    wxWindow* m_prevTabCtrl;  // for tab navigation
    wxChar m_decChar;

    void OnTextEntered(wxCommandEvent& event);
    void OnKillFocus(wxFocusEvent& event);
    void OnKeyDown(wxKeyEvent& event);
    void OnChar(wxKeyEvent& event);
};

inline void mmTextCtrl::SetAltPrecision(int precision) { m_alt_precision = precision; }
inline const CurrencyData* mmTextCtrl::GetCurrency() { return m_currency; }
inline void mmTextCtrl::SetCurrency(const CurrencyData* currency) { m_currency = currency; }
inline void mmTextCtrl::SetIgnoreFocusChange(bool ignore_focus) { ignore_focus_ = ignore_focus; }
