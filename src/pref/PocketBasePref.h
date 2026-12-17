/*******************************************************
This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
********************************************************/

#pragma once

#include "_PrefBase.h"
#include "pocketbase/PocketBaseSync.h"

class wxProgressDialog;

class PocketBasePref : public PrefBase
{
    wxDECLARE_EVENT_TABLE();

public:
    explicit PocketBasePref(wxWindow* parent);
    bool SaveSettings() override;

private:
    void RunSync(PocketBaseSyncResult (*sync)(const wxString&, const wxString&, const PocketBaseSyncOptions&));
    void OnPocketBaseSyncAll(wxCommandEvent& event);

    PocketBaseSyncOptions MakeSyncOptions(wxProgressDialog& progress);
    PocketBaseConflictChoice ResolveConflictDialog(wxWindow* parent, const wxString& collection,
        const wxString& id, const wxString& local, const wxString& remote);
    void SetSyncButtonsEnabled(bool enabled);
    void UpdateSyncTimestampLabels();
    void ShowSyncDetailsDialog(const wxString& title, const wxString& details);
    static wxString FormatSyncAllResult(const PocketBaseSyncAllResult& result);

    wxTextCtrl* m_pocketbase_url = nullptr;
    wxTextCtrl* m_pocketbase_email = nullptr;
    wxTextCtrl* m_pocketbase_password = nullptr;
    wxTextCtrl* m_pocketbase_status = nullptr;
    wxButton* m_pocketbase_login = nullptr;
    wxButton* m_pocketbase_logout = nullptr;
    wxButton* m_pocketbase_sync_all = nullptr;
    wxButton* m_pocketbase_sync_currencies = nullptr;
    wxButton* m_pocketbase_sync_accounts = nullptr;
    wxButton* m_pocketbase_sync_categories = nullptr;
    wxButton* m_pocketbase_sync_payees = nullptr;
    wxButton* m_pocketbase_sync_transactions = nullptr;
    wxButton* m_pocketbase_sync_investments = nullptr;
    wxStaticText* m_pocketbase_last_attempt = nullptr;
    wxStaticText* m_pocketbase_last_success = nullptr;
    wxTextCtrl* m_pocketbase_results = nullptr;
    bool m_pocketbase_auth_check = false;

    void OnPocketBaseLogin(wxCommandEvent& event);
    void OnPocketBaseLogout(wxCommandEvent& event);
    void OnPocketBaseSyncCurrencies(wxCommandEvent& event);
    void OnPocketBaseSyncAccounts(wxCommandEvent& event);
    void OnPocketBaseSyncCategories(wxCommandEvent& event);
    void OnPocketBaseSyncPayees(wxCommandEvent& event);
    void OnPocketBaseSyncTransactions(wxCommandEvent& event);
    void OnPocketBaseSyncInvestments(wxCommandEvent& event);
};
