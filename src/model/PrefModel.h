/*******************************************************
 Copyright (C) 2006 Madhan Kanagavel
 Copyright (C) 2021-2025 Mark Whalley (mark@ipx.co.uk)
 Copyright (C) 2026 George Ef (george.a.ef@gmail.com)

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
#include "data/_DataEnum.h"
#include "util/mmDateRange2.h"
#include "util/_primitive.h"

// mmOptions caches the options for MMEX so that we don't hit the DB
// that often for data.

class PrefModel
{
// -- static

public:
    enum USAGE_TYPE {
        NONE = 0,
        LASTUSED,
        UNUSED,
        DEFAULT
    };
    enum TRX_INITIAL_FOCUS {
        FOCUS_FIRST = 0,    // first field of the dialog (date)
        FOCUS_AMOUNT,
        FOCUS_PAYEE
    };
    enum THEME_MODE {
        AUTO = 0,
        LIGHT,
        DARK
    };
    enum COMPOUNDING_ID {
        COMPOUNDING_ID_DAY = 0,
        COMPOUNDING_ID_WEEK,
        COMPOUNDING_ID_MONTH,
        COMPOUNDING_ID_YEAR,
        COMPOUNDING_ID_size
    };
    static const std::vector<std::pair<COMPOUNDING_ID, wxString>> COMPOUNDING_NAME;
    static const std::vector<std::pair<COMPOUNDING_ID, int>> COMPOUNDING_N;
    static const std::vector<std::pair<wxString, wxString>> CHECKING_RANGE_DEFAULT;
    static const std::vector<std::pair<wxString, wxString>> REPORTING_RANGE_DEFAULT;

// -- state

private:
    bool m_database_updated = false;
    wxLanguage m_language = wxLANGUAGE_UNKNOWN;

    // stored in InfoModel
    wxString m_locale_name;                             // LOCALE
    wxString m_date_format;                             // DATEFORMAT
    wxString m_user_name;                               // USERNAME
    int64 m_base_currency_id = -1;                      // BASECURRENCYID
    bool m_use_currency_history = false;                // USECURRENCYHISTORY
    int m_share_precision = 4;                          // SHARE_PRECISION
    int m_asset_compounding = 0;                        // ASSET_COMPOUNDING
    int m_reporting_first_day = 1;                      // REPORTING_FIRSTDAY
    wxDateTime::WeekDay m_reporting_first_weekday =     // REPORTING_FIRST_WEEKDAY
        wxDateTime::WeekDay::Sun;
    int m_financial_first_day;                          // FINANCIAL_YEAR_START_DAY
    wxDateTime::Month m_financial_first_month;          // FINANCIAL_YEAR_START_MONTH
    int m_budget_days_offset = 0;                       // BUDGET_DAYS_OFFSET
    int m_homepage_incexp_range = 0;                    // HOMEPAGE_INCEXP_RANGE

    // stored in SettingModel
    bool m_hide_share_accounts = true;                  // HIDE_SHARE_ACCOUNTS
    bool m_hide_deleted_transactions = false;           // HIDE_DELETED_TRANSACTIONS
    bool m_budget_financial_years = false;              // BUDGET_FINANCIAL_YEARS
    bool m_budget_include_transfers = false;            // BUDGET_INCLUDE_TRANSFERS
    bool m_budget_summary_without_categories = true;    // BUDGET_SUMMARY_WITHOUT_CATEGORIES
    bool m_budget_override = false;                     // BUDGET_OVERRIDE
    bool m_budget_deduct_monthly = false;               // BUDGET_DEDUCT_MONTH_FROM_YEAR
    bool m_ignore_future_transactions = false;          // IGNORE_FUTURE_TRANSACTIONS
    bool m_ignore_future_transactions_home = false;     // IGNORE_FUTURE_TRANSACTIONS_HOMEPAGE
    bool m_show_reconciled_in_home_page = true;         // SHOW_RECONCILED_IN_HOME_PAGE
    bool m_do_not_color_future = true;                  // DO_NOT_COLOR_FUTURE_TRANSACTIONS
    bool m_do_special_color_reconciled = true;          // SPECIAL_COLOR_RECONCILED_TRANSACTIONS
    bool m_do_panel_resize = false;                     // RESIZE_TRANSACTION_PANEL
    bool m_store_account_specific_filter = false;       // USE_PER_ACCOUNT_FILTER
    bool m_show_tooltips = true;                        // IGNORE_SHOW_TOOLTIPS
    bool m_show_moneytips = true;                       // IGNORE_SHOW_MONEYTIPS
    bool m_use_trans_datetime = false;                  // TRANSACTION_USE_DATE_TIME
    bool m_treat_date_as_SN = true;                     // TRANSACTION_TREAT_DATE_AS_SN
    bool m_category_search_contains = false;            // CATEGORY_SEARCH_CONTAINS
    bool m_payee_search_contains = false;               // PAYEE_SEARCH_CONTAINS
    bool m_show_navigator_cashLedger = true;            // NAVIGATOR_SHOW_CASHLEDGER

    int m_trans_payee_none = PrefModel::NONE;              // TRANSACTION_PAYEE_NONE
    int m_trans_category_none = PrefModel::NONE;           // TRANSACTION_CATEGORY_NONE
    int m_trans_category_transfer_none = PrefModel::NONE;  // TRANSACTION_CATEGORY_TRANSFER_NONE
    TrxStatus m_trx_status = TrxStatus();               // TRANSACTION_STATUS_RECONCILED
    int m_trans_date_default = 0;                       // TRANSACTION_DATE_DEFAULT
    int m_trans_initial_focus = FOCUS_FIRST;            // TRANSACTION_INITIAL_FOCUS
    bool m_send_usage_stats = true;                     // SENDUSAGESTATS
    bool m_check_news = true;                           // CHECKNEWS
    int m_theme_mode = PrefModel::AUTO;                 // THEMEMODE
    int m_html_scale = 100;                             // HTMLSCALE
    int m_icon_size = 16;                               // ICONSIZE
    int m_font_size = 0;                                // UI_FONT_SIZE
    int m_toolbar_icon_size = 32;                       // TOOLBARICONSIZE
    int m_navigation_icon_size = 24;                    // NAVIGATIONICONSIZE
    wxArrayString m_checking_range;                     // CHECKING_RANGE
    wxArrayString m_reporting_range;                    // REPORTING_RANGE

    // derived
    std::vector<mmDateRange2::Range> m_checking_range_a;  // m_checking_range
    int m_checking_range_m;                               // m_checking_range
    std::vector<mmDateRange2::Range> m_reporting_range_a; // m_reporting_range
    int m_reporting_range_m;                              // m_reporting_range

// -- constructor

public:
    PrefModel();

    static PrefModel& instance();

// -- methods

public:
    void load(const bool include_infotable = true);

    // m_database_updated
    void setDatabaseUpdated(const bool value);
    bool getDatabaseUpdated() const noexcept;

    // m_language
    wxLanguage getLanguageID(const bool get_db = false);
    // get 2-letter ISO 639-1 code
    const wxString getLanguageCode(const bool get_db = false);
    void saveLanguage(const wxLanguage& language);

    // m_locale_name
    void saveLocaleName(const wxString& locale);
    const wxString& getLocaleName() const;

    // m_date_format
    void loadDateFormat();
    void saveDateFormat(const wxString& date_format);
    const wxString getDateFormat() const;

    // m_user_name
    void loadUserName();
    void saveUserName(const wxString& username);
    const wxString& getUserName() const;

    // m_base_currency_id
    void loadBaseCurrencyID();
    void saveBaseCurrencyID(const int64 base_currency_id);
    int64 getBaseCurrencyID() const noexcept;

    // m_use_currency_history
    void loadUseCurrencyHistory();
    void saveUseCurrencyHistory(const bool value);
    bool getUseCurrencyHistory() const noexcept;

    // m_share_precision
    void loadSharePrecision();
    void saveSharePrecision(const int value);
    int getSharePrecision() const noexcept;

    // m_asset_compounding
    void loadAssetCompounding();
    void saveAssetCompounding(const int value);
    int getAssetCompounding() const noexcept;

    // m_reporting_first_day: allows the 'first day' in the month to be adjusted
    void loadReportingFirstDay();
    void saveReportingFirstDay(const int value);
    int getReportingFirstDay() const noexcept;

    // m_reporting_first_weekday
    void loadReportingFirstWeekday();
    void saveReportingFirstWeekday(const wxDateTime::WeekDay value);
    wxDateTime::WeekDay getReportingFirstWeekday() const noexcept;

    // m_financial_first_day
    void loadFinancialFirstDay();
    void saveFinancialFirstDay(int value);
    int getFinancialFirstDay() const;

    // m_financial_first_month
    void loadFinancialFirstMonth();
    void saveFinancialFirstMonth(const wxDateTime::Month value);
    wxDateTime::Month getFinancialFirstMonth() const;

    // m_budget_days_offset: allows a year to start before or after the 1st of the month.
    void loadBudgetDaysOffset();
    void saveBudgetDaysOffset(const int value);
    int getBudgetDaysOffset() const noexcept;
    void addBudgetDateOffset(wxDateTime& dateTime) const;
    void addBudgetDateOffset(mmDate& date) const;

    // m_homepage_incexp_range: homepage income vs expenses graph range
    void loadHomePageIncExpRange();
    void saveHomePageIncExpRange(const int value);
    int getHomePageIncExpRange() const noexcept;

    // m_hide_share_accounts
    void loadHideShareAccounts();
    void saveHideShareAccounts(const bool value);
    bool getHideShareAccounts() const noexcept;

    // m_hide_deleted_transactions
    void loadHideDeletedTransactions();
    void saveHideDeletedTransactions(const bool value);
    bool getHideDeletedTransactions() const noexcept;

    // m_budget_financial_years
    void loadBudgetFinancialYears();
    void saveBudgetFinancialYears(const bool value);
    bool getBudgetFinancialYears() const noexcept;

    // m_budget_include_transfers
    void loadBudgetIncludeTransfers();
    void saveBudgetIncludeTransfers(const bool value);
    bool getBudgetIncludeTransfers() const noexcept;

    // m_budget_summary_without_categories
    void loadBudgetSummaryWithoutCategories();
    void saveBudgetSummaryWithoutCategories(const bool value);
    bool getBudgetSummaryWithoutCategories() const noexcept;

    // m_budget_override
    void loadBudgetOverride();
    void saveBudgetOverride(const bool value);
    bool getBudgetOverride() const noexcept;

    // m_use_trans_datetime
    void loadUseTransDateTime();
    bool saveUseTransDateTime(const bool value);
    bool getUseTransDateTime() const noexcept;

    // m_treat_date_as_SN
    void loadTreatDateAsSN();
    bool saveTreatDateAsSN(const bool value);
    bool getTreatDateAsSN() const noexcept;

    // m_category_search_contains
    void loadCategorySearchContains();
    bool saveCategorySearchContains(const bool value);
    bool getCategorySearchContains() const noexcept;

    // m_payee_search_contains
    void loadPayeeSearchContains();
    bool savePayeeSearchContains(const bool value);
    bool getPayeeSearchContains() const noexcept;


    // m_budget_deduct_monthly: Deduct monthly budget from yearly budget
    void loadBudgetDeductMonthly();
    void saveBudgetDeductMonthly(const bool value);
    bool getBudgetDeductMonthly() const noexcept;

    // m_trans_payee_none
    void loadTransPayeeNone();
    void saveTransPayeeNone(const int value);
    int getTransPayeeNone() const noexcept;

    // m_trans_category_none
    void loadTransCategoryNone();
    void saveTransCategoryNone(const int value);
    int getTransCategoryNone() const noexcept;

    // m_trans_category_transfer_none
    void loadTransCategoryTransferNone();
    void saveTransCategoryTransferNone(const int value);
    int getTransCategoryTransferNone() const noexcept;

    // m_trx_status
    void loadTrxStatus();
    void saveTrxStatus(const TrxStatus value);
    auto getTrxStatus() const noexcept -> TrxStatus;

    // m_trans_date_default
    void loadTransDateDefault();
    void saveTransDateDefault(const int value);
    int getTransDateDefault() const noexcept;

    // m_trans_initial_focus
    void loadTransInitialFocus();
    void saveTransInitialFocus(const int value);
    int getTransInitialFocus() const noexcept;

    // m_send_usage_stats
    void loadSendUsageStats();
    void saveSendUsageStats(const bool value);
    bool getSendUsageStats() const noexcept;
    bool doSendUsageStats() const noexcept;

    // m_check_news
    void loadCheckNews();
    void saveCheckNews(const bool value);
    bool getCheckNews() const noexcept;

    // m_html_scale: scale factor for html font and other objects, in percantage
    void loadHtmlScale();
    void saveHtmlScale(const int value);
    int getHtmlScale() const noexcept;

    // m_theme_mode
    void loadThemeMode();
    void saveThemeMode(const int value);
    int getThemeMode() const noexcept;

    // m_font_size
    void loadFontSize();
    void saveFontSize(const int value);
    int getFontSize() const noexcept;

    // m_icon_size
    void loadIconSize();
    void saveIconSize(const int value);
    int getIconSize() const noexcept;

    // m_toolbar_icon_size
    void loadToolbarIconSize();
    void saveToolbarIconSize(const int value);
    int getToolbarIconSize() const noexcept;

    // m_navigation_icon_size
    void loadNavigationIconSize();
    void saveNavigationIconSize(const int value);
    int getNavigationIconSize() const noexcept;

    int AccountImageId(const int64 account_id, const bool def, const bool ignoreClosure = false);

    // m_ignore_future_transactions
    void loadIgnoreFutureTransactions();
    void saveIgnoreFutureTransactions(const bool value);
    bool getIgnoreFutureTransactions() const noexcept;

    // m_ignore_future_transactions_homepage
    void loadIgnoreFutureTransactionsHomePage();
    void saveIgnoreFutureTransactionsHomePage(const bool value);
    bool getIgnoreFutureTransactionsHomePage() const noexcept;

    // m_show_reconciled_in_home_page
    void loadShowReconciledInHomePage();
    void saveShowReconciledInHomePage(const bool value);
    bool getShowReconciledInHomePage() const noexcept;

    // m_doNotColorFuture
    void loadDoNotColorFuture();
    void saveDoNotColorFuture(const bool value);
    bool getDoNotColorFuture() const noexcept;

    // m_doSpecialColorReconciled
    void loadDoSpecialColorReconciled();
    void saveDoSpecialColorReconciled(const bool value);
    bool getDoSpecialColorReconciled() const noexcept;

    // m_doPanelResize
    void loadDoPanelResize();
    void saveDoPanelResize(const bool value);
    bool getDoPanelResize() const noexcept;

    // m_store_account_specific_filter
    void loadUsePerAccountFilter();
    void saveUsePerAccountFilter(const bool value);
    bool getUsePerAccountFilter() const noexcept;

    // m_show_tooltips
    void loadShowToolTips();
    void saveShowToolTips(const bool value);
    bool getShowToolTips() const noexcept;

    // m_show_moneytips
    void loadShowMoneyTips();
    void saveShowMoneyTips(const bool value);
    bool getShowMoneyTips() const noexcept;

    // m_checking_range, m_checking_range_a, m_checking_range_m
    void loadCheckingRange();
    void saveCheckingRange(const wxArrayString &a);
    void parseCheckingRange();
    const wxArrayString getCheckingRange() const noexcept;
    const std::vector<mmDateRange2::Range> getCheckingRangeA() const noexcept;
    int getCheckingRangeM() const noexcept;

    // m_reporting_range, m_reporting_range_a, m_reporting_range_m
    void loadReportingRange();
    void saveReportingRange(const wxArrayString &a);
    void parseReportingRange();
    const wxArrayString getReportingRange() const noexcept;
    const std::vector<mmDateRange2::Range> getReportingRangeA() const noexcept;
    int getReportingRangeM() const noexcept;

    // m_show_navigator_cashLedger
    void loadShowNavigatorCashLedger();
    void saveShowNavigatorCashLedger(const bool value);
    bool getShowNavigatorCashLedger() const noexcept;
};

inline void PrefModel::setDatabaseUpdated(const bool value)
{
    m_database_updated = value;
}
inline bool PrefModel::getDatabaseUpdated() const noexcept
{
    return m_database_updated;
}

inline const wxString& PrefModel::getLocaleName() const
{
    return m_locale_name;
}

inline const wxString PrefModel::getDateFormat() const
{
    return m_date_format;
}

inline const wxString& PrefModel::getUserName() const
{
    return m_user_name;
}

inline int64 PrefModel::getBaseCurrencyID() const noexcept
{
    return m_base_currency_id;
}

inline bool PrefModel::getUseCurrencyHistory() const noexcept
{
    return m_use_currency_history;
}

inline int PrefModel::getSharePrecision() const noexcept
{
    return m_share_precision;
}

inline int PrefModel::getAssetCompounding() const noexcept
{
    return m_asset_compounding;
}

inline int PrefModel::getReportingFirstDay() const noexcept
{
    return m_reporting_first_day;
}

inline wxDateTime::WeekDay PrefModel::getReportingFirstWeekday() const noexcept
{
    return m_reporting_first_weekday;
}

inline int PrefModel::getFinancialFirstDay() const
{
    return m_financial_first_day;
}

inline wxDateTime::Month PrefModel::getFinancialFirstMonth() const {
    return m_financial_first_month;
}

inline int PrefModel::getBudgetDaysOffset() const noexcept
{
    return m_budget_days_offset;
}

inline int PrefModel::getHomePageIncExpRange() const noexcept
{
    return m_homepage_incexp_range;
}

inline int PrefModel::getIconSize() const noexcept
{
    return m_icon_size;
}

inline int PrefModel::getNavigationIconSize() const noexcept
{
    return m_navigation_icon_size;
}

inline int PrefModel::getToolbarIconSize() const noexcept
{
    return m_toolbar_icon_size;
}

inline int PrefModel::getTransCategoryNone() const noexcept
{
    return m_trans_category_none;
}

inline int PrefModel::getTransCategoryTransferNone() const noexcept
{
    return m_trans_category_transfer_none;
}

inline int PrefModel::getTransPayeeNone() const noexcept
{
    return m_trans_payee_none;
}

inline TrxStatus PrefModel::getTrxStatus() const noexcept
{
    return m_trx_status;
}

inline int PrefModel::getTransDateDefault() const noexcept
{
    return m_trans_date_default;
}

inline int PrefModel::getTransInitialFocus() const noexcept
{
    return m_trans_initial_focus;
}

inline bool PrefModel::getCheckNews() const noexcept
{
    return m_check_news;
}

inline bool PrefModel::getHideShareAccounts() const noexcept
{
    return m_hide_share_accounts;
}

inline bool PrefModel::getHideDeletedTransactions() const noexcept
{
    return m_hide_deleted_transactions;
}

inline bool PrefModel::getBudgetFinancialYears() const noexcept
{
    return m_budget_financial_years;
}

inline bool PrefModel::getBudgetIncludeTransfers() const noexcept
{
    return m_budget_include_transfers;
}

inline bool PrefModel::getBudgetSummaryWithoutCategories() const noexcept
{
    return m_budget_summary_without_categories;
}

inline bool PrefModel::getUseTransDateTime() const noexcept
{
    return m_use_trans_datetime;
}

inline bool PrefModel::getTreatDateAsSN() const noexcept
{
    return m_treat_date_as_SN;
}

inline bool PrefModel::getCategorySearchContains() const noexcept
{
    return m_category_search_contains;
}

inline bool PrefModel::getPayeeSearchContains() const noexcept
{
    return m_payee_search_contains;
}

inline bool PrefModel::getBudgetOverride() const noexcept
{
    return m_budget_override;
}

inline bool PrefModel::getBudgetDeductMonthly() const noexcept
{
    return m_budget_deduct_monthly;
}

inline int PrefModel::getThemeMode() const noexcept
{
    return m_theme_mode;
}

inline int PrefModel::getFontSize() const noexcept
{
    return m_font_size;
}

inline bool PrefModel::getSendUsageStats() const noexcept
{
    return m_send_usage_stats;
}

inline bool PrefModel::doSendUsageStats() const noexcept
{
#ifdef _DEBUG
    return false;
#else
    return m_send_usage_stats;
#endif
}

inline bool PrefModel::getIgnoreFutureTransactions() const noexcept
{
    return m_ignore_future_transactions;
}

inline bool PrefModel::getIgnoreFutureTransactionsHomePage() const noexcept
{
    return m_ignore_future_transactions_home;
}

inline bool PrefModel::getShowReconciledInHomePage() const noexcept
{
    return m_show_reconciled_in_home_page;
}

inline bool PrefModel::getDoNotColorFuture() const noexcept
{
    return m_do_not_color_future;
}

inline bool PrefModel::getDoSpecialColorReconciled() const noexcept
{
    return m_do_special_color_reconciled;
}

inline bool PrefModel::getDoPanelResize() const noexcept
{
    return m_do_panel_resize;
}

inline bool PrefModel::getUsePerAccountFilter() const noexcept
{
    return m_store_account_specific_filter;
}

inline bool PrefModel::getShowToolTips() const noexcept
{
    return m_show_tooltips;
}

inline bool PrefModel::getShowMoneyTips() const noexcept
{
    return m_show_moneytips;
}

inline const wxArrayString PrefModel::getCheckingRange() const noexcept
{
    return m_checking_range;
}

inline const std::vector<mmDateRange2::Range> PrefModel::getCheckingRangeA() const noexcept
{
    return m_checking_range_a;
}

inline int PrefModel::getCheckingRangeM() const noexcept
{
    return m_checking_range_m;
}

inline const wxArrayString PrefModel::getReportingRange() const noexcept
{
    return m_reporting_range;
}

inline const std::vector<mmDateRange2::Range> PrefModel::getReportingRangeA() const noexcept
{
    return m_reporting_range_a;
}

inline int PrefModel::getReportingRangeM() const noexcept
{
    return m_reporting_range_m;
}

inline bool PrefModel::getShowNavigatorCashLedger() const noexcept
{
    return m_show_navigator_cashLedger;
}
