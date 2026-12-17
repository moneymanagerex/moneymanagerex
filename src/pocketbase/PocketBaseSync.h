#pragma once

#include <wx/string.h>
#include <cstddef>
#include <functional>
#include <vector>

enum class PocketBaseConflictChoice { Local, Remote, Skip };

struct PocketBaseSyncOptions {
    std::function<void(const wxString&)> progress;
    std::function<PocketBaseConflictChoice(const wxString&, const wxString&, const wxString&, const wxString&)> resolveConflict;
};

// Which record conflicted and how it was resolved. Collected during sync so
// conflicts remain traceable in the Results section without reproducing the run.
// Full JSON payloads are deliberately not stored.
struct PocketBaseConflictDetail {
    wxString collection;        // PocketBase collection, e.g. ACCOUNTLIST_V1
    wxString recordId;          // PocketBase record id
    wxString localDescription;  // human-readable local record summary (may be empty)
    wxString remoteDescription; // human-readable remote record summary (may be empty)
    wxString resolution;        // e.g. "Resolved using local version", "Skipped", "Failed"
    wxString reason;            // failure or rejection reason (empty when resolved)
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
    std::vector<PocketBaseConflictDetail> conflictDetails;
};

// Per-entity execution result recorded by PocketBaseSyncService::syncAll.
struct PocketBaseSyncStepResult {
    wxString name;
    bool attempted = false;
    bool ok = false;
    size_t imported = 0;
    size_t created = 0;
    size_t updated = 0;
    size_t unchanged = 0;
    size_t skipped = 0;
    size_t conflicts = 0;
    wxString message;
    std::vector<PocketBaseConflictDetail> conflictDetails;
};

// Aggregated result of a full manual synchronization run.
struct PocketBaseSyncAllResult {
    enum class Outcome { Failed, PartialSuccess, Success };
    Outcome outcome = Outcome::Failed;
    std::vector<PocketBaseSyncStepResult> steps;
    PocketBaseSyncResult total; // aggregated counters across all steps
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
    // Manual full synchronization. Reuses the individual entity handlers in
    // dependency order (currencies, accounts, categories, payees, transactions,
    // investments) and gates dependent steps after prerequisite failures.
    static PocketBaseSyncAllResult syncAll(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncAssets(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncStocks(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
    static PocketBaseSyncResult syncStockHistory(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options = {});
};
