#pragma once

#include <wx/string.h>
#include <cstddef>
#include <functional>

enum class PocketBaseConflictChoice { Local, Remote, Skip };

struct PocketBaseSyncOptions {
    std::function<void(const wxString&)> progress;
    std::function<PocketBaseConflictChoice(const wxString&, const wxString&, const wxString&, const wxString&)> resolveConflict;
};

struct PocketBaseSyncResult {
    bool ok = false;
    wxString message;
    size_t imported = 0;
    size_t created = 0;
    size_t updated = 0;
    size_t unchanged = 0;
    size_t skipped = 0;
    size_t conflicts = 0;
};


// PocketBase synchronization service. This interface is independent of UI.
class PocketBaseSyncService
{
public:
    static PocketBaseSyncResult syncCurrencies(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncAccounts(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncCategories(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncPayees(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncTransactions(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncInvestments(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncAssets(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncStocks(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncStockHistory(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
};
