/*******************************************************
Copyright (C) 2006-2020 Nikolay Akimov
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

#include "_simple.h"
#include "mmTextCtrl.h"
#include <wx/log.h>
#include <wx/richtooltip.h>
#include <LuaGlue/LuaGlue.h>


mmTextCtrl::mmTextCtrl(
    wxWindow *parent,
    wxWindowID id,
    const wxString &value,
    const wxPoint &pos,
    const wxSize &size,
    long style,
    const CurrencyData* currency,
    const wxString &name
) :
    wxTextCtrl(parent, id, value, pos, size, style, wxDefaultValidator, name),
    m_currency(currency),
    m_prevTabCtrl(nullptr),
    m_decChar(' ')
{
    Bind(wxEVT_KEY_DOWN, &mmTextCtrl::OnKeyDown, this);
    Bind(wxEVT_CHAR, &mmTextCtrl::OnChar, this);
    Bind(wxEVT_TEXT_ENTER, &mmTextCtrl::OnTextEntered, this);
    Bind(wxEVT_KILL_FOCUS, &mmTextCtrl::OnKillFocus, this);
}

void mmTextCtrl::OnTextEntered(wxCommandEvent& event)
{
    Calculate((m_alt_precision != -1)
        ? m_alt_precision
        : m_currency->precision()
    );
    event.Skip();
}

void mmTextCtrl::OnKillFocus(wxFocusEvent& event)
{
    if (!ignore_focus_)
        Calculate((m_alt_precision != -1)
            ? m_alt_precision
            : m_currency->precision()
        );
    event.Skip();
}

void mmTextCtrl::OnKeyDown(wxKeyEvent& event)
{
    if (event.GetKeyCode() == WXK_TAB && !event.AltDown()) {
        if (m_prevTabCtrl && event.ShiftDown()) {
            m_prevTabCtrl->SetFocus();
            return;
        }
    }
    event.Skip();
}

void mmTextCtrl::OnChar(wxKeyEvent& event)
{
    int keyCode = event.GetKeyCode();

    // we don't filter special keys and delete
    if (event.HasModifiers() || keyCode < WXK_SPACE || keyCode == WXK_DELETE || keyCode >= WXK_START) {
        event.Skip();
        return;
    }

    auto CancelChar = [&event]() {  // ignore char and play sound if enabled
        if (!wxValidator::IsSilent())
            wxBell();
        event.Skip(false);
    };

    wxString str(static_cast<wxUniChar>(keyCode), 1);
    if (!(wxIsdigit(str[0]) || wxString("+-.,*/ ()").Contains(str))) {
        CancelChar();
        return;
    }

    const wxString value = GetValue().Trim();

    auto EndsWithOp = [&value]() {
        return value.EndsWith("+") || value.EndsWith("-") || value.EndsWith("*") || value.EndsWith("/");
    };

    if (keyCode == 44 || keyCode == 46) {
        if (m_decChar == ' ')
            m_decChar = GetDecimalPoint();  // Init it once

        size_t ind = value.rfind(m_decChar);
        // Determine selection start/end to allow overwrite of decimal
        long selStart, selEnd;
        GetSelection(&selStart, &selEnd);
        if (ind < value.Length() &&
            (ind < static_cast<size_t>(selStart) || ind >= static_cast<size_t>(selEnd))
        ) {
            // check if after last decimal point there is an operation char (+-/*)
            if (value.find('+', ind + 1) >= value.Length() &&
                value.find('-', ind + 1) >= value.Length() &&
                value.find('*', ind + 1) >= value.Length() &&
                value.find('/', ind + 1) >= value.Length()
            ) {
                CancelChar();
                return;
            }
        }
        // Decimal sign is allowed => write default character and return
        WriteText(m_decChar);
        return;
    }

    bool isOp = false;
    if (wxString("+*/").Contains(str)) {
        if (value.IsEmpty()) { // Do not allow to start with
            CancelChar();
            return;
        }
        isOp = true;
    }

    if (isOp || str == "-") {
        if (EndsWithOp()) { // Check if '+-*/' follow on each other
            CancelChar();
            return;
        }
        else if (value.length() == 1 && value.GetChar(0) == m_decChar) {
            // Do not allow '.' to be followed by operator
            CancelChar();
            return;
        }
    }

    else if (str == ")") {
        // Do not allow close directly on open or operator
        if (value.EndsWith("(") || EndsWithOp()) {
            CancelChar();
            return;
        }
        // Check if there is an open bracket before
        int open = 0;
        for (size_t i = 0; i < value.Length(); ++i) {
            wxUniChar c = value.GetChar(i);
            if (c == '(')
                ++open;
            else if (c == ')')
                --open;
        }
        if (open < 1) {
            CancelChar();
            return;
        }
    }

    else if (str == "(") {
        if (!(value.IsEmpty() || EndsWithOp())) {
            CancelChar();
            return;
        }
    }

    event.Skip();
}

void mmTextCtrl::SetValue(double value)
{
    this->SetValue(CurrencyModel::instance().toString(value, m_currency));
}

void mmTextCtrl::SetValue(double value, int precision)
{
    this->SetValue(CurrencyModel::instance().toString(value, m_currency, precision));
}

void mmTextCtrl::SetValue(double value, const AccountData* account, int precision)
{
    if (account)
        m_currency = CurrencyModel::instance().get_idN_data_n(account->m_currency_id);
    this->SetValue(value, precision > -1 ? precision : log10(m_currency->m_scale.GetValue()));
}

void mmTextCtrl::SetValue(double value, const CurrencyData* currency, int precision)
{
    m_currency = (currency ? currency : CurrencyModel::instance().get_base_data_n());
    this->SetValue(value, precision > -1 ? precision : log10(m_currency->m_scale.GetValue()));
}

bool mmTextCtrl::Calculate(int alt_precision)
{
    const wxString str = CurrencyModel::instance().fromString2CLocale(this->GetValue(), m_currency);
    if (str.empty()) return false;

    LuaGlue state;
    state.open().glue();
    std::string lua_f = std::string(wxString::Format(R"(function calc() return %s; end)", str).mb_str());

    if(!state.doString(lua_f))
    {
        wxRegEx pattern(R"(\d*:([^\>]*)$)");
        wxString err = state.lastError().c_str();
        if (pattern.Matches(err)) {
            err = pattern.GetMatch(err, 1);
        }
        mmErrorDialogs::ToolTip4Object(this, err, _t("Invalid Value"));
        this->ChangeValue(str);
        if (!wxValidator::IsSilent())
            wxBell();
        return false;
    }

    double res = state.invokeFunction<double>("calc");
    int precision = alt_precision >= 0 ? alt_precision : log10(m_currency->m_scale.GetValue());
    const wxString res_str = CurrencyModel::instance().toString(res, m_currency, precision);
    this->ChangeValue(res_str);
    this->SetInsertionPoint(res_str.Len());

    return true;
}

bool mmTextCtrl::GetDouble(double &amount) const
{
    wxString amountStr = this->GetValue().Trim();
    bool r = CurrencyModel::instance().fromString(amountStr, amount, m_currency);
    return r;
}

bool mmTextCtrl::checkValue(double &amount, bool positive_value)
{
    if (!GetDouble(amount) || (positive_value && amount < 0))
    {
        mmErrorDialogs::ToolTip4Object(this
            , positive_value ? _t("Please enter a positive or calculated value.") : _t("Please enter a calculated value.")
            + "\n\n"
            + _t("Tip: For calculations, enter expressions like (2+2)*(2+2)\nCalculations will be evaluated and the result used as the entry.")
            , _t("Invalid Amount.")
            , wxICON_ERROR);
        SetFocus();
        return false;
    }
    return true;
}

wxChar mmTextCtrl::GetDecimalPoint()
{
    wxString dp;

    auto localeStr = InfoModel::instance().getString("LOCALE", "");

    // If there is no defined locale, use the currency decimal
    if (localeStr.empty()) {
        if (m_currency && !m_currency->m_decimal_point.empty()) {
            dp = m_currency->m_decimal_point;
        }
        else {
            dp = CurrencyModel::instance().get_base_data_n()->m_decimal_point;
        }
    }
    else {
        // Locale is set, so use the locale decimal
        dp = CurrencyModel::instance().toString(1.0);
        wxRegEx pattern2(R"([^.,])");
        pattern2.ReplaceAll(&dp, wxEmptyString);
    }

    return dp.IsEmpty() ? '.' : dp[0];
}
