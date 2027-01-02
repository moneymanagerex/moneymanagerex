/*******************************************************
 Copyright (C) 2026 MMEX Contributors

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

/**
 * Investment V2 classification resolver (P1).
 *
 * Read-only, business-semantic classification of a single checking
 * transaction, driven by TRANSLINK_V1 + the linked Stock/Asset entity.
 * P1 scope limits (all mandatory):
 *  - no callers yet: this resolver changes NO reporting predicate/output;
 *  - read-only: never writes transactions, links, or schema;
 *  - legacy-preserving: unlinked transactions keep exact current semantics;
 *    linked transactions with TOACCOUNTID == -1 keep current semantics
 *    (explicit historical opt-out);
 *  - undecided situations are NOT guessed: they are returned as explicit
 *    marker values (AmbiguousMultipleLinks, DanglingLink,
 *    UnsupportedLinkType, UnsupportedTransferLink, UnknownTranscode).
 *    Open questions deliberately NOT resolved here:
 *      Q2  FlowReport/ForecastReport cash semantics (untouched);
 *      Q8  Category report split-branch divergence (resolver is
 *          per-transaction and does not consult SPLITTRANSACTIONS_V1);
 *      Q9  e_transfer carrying a Stock/Asset link (UI-unreachable);
 *      multi-link rows and dangling links (explicit markers only).
 *  - the Stock/Asset "Transfer" checkbox is NOT removed by this change.
 */

#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "data/TrxData.h"
#include "data/_DataEnum.h"

namespace TrxClassifier {

/// Business-semantic outcome for one transaction.
enum class Class {
    // --- Definitive, legacy-preserving outcomes ---
    VoidOrDeleted,           ///< STATUS='V' or DELETEDTIME set
    OrdinaryIncome,          ///< counted as income today
    OrdinaryExpense,         ///< counted as expense today
    InternalTransfer,        ///< real transfer or legacy self/32702 marker
    StockPositionActivity,   ///< linked Stock buy/sell (checked state)
    StockInvestmentIncome,   ///< reserved: no code path produces this today
    AssetAcquisition,        ///< linked Asset purchase/improvement (checked)
    AssetDisposal,           ///< linked Asset disposal (checked)
    AssetValuation,          ///< linked Asset revalue (transfer, self)
    OtherAssetActivity,      ///< reserved: no code path produces this today

    // --- Explicit undecided / unsupported markers (do NOT interpret) ---
    AmbiguousMultipleLinks,  ///< >1 TRANSLINK row for one transaction
    DanglingLink,            ///< LINKRECORDID has no Stock/Asset entity
    UnsupportedLinkType,     ///< LINKTYPE outside {Stock, Asset}
    UnsupportedTransferLink, ///< e_transfer carrying a Stock/Asset link (Q9)
    UnknownTranscode,        ///< TRANSCODE outside {Deposit,Withdrawal,Transfer}
};

/// Debug/log helper; returns "Unknown" for unlisted values.
const char* toString(Class c);

/// True when the outcome is one of the definitive classes above.
bool isDefinitive(Class c);

/// True for the definitive classes that belong in ordinary P&L reports
/// (income/expense, category, payee, dashboard).
bool isOrdinaryClass(Class c);

/// Legacy skip predicate, retained for diagnostics/tests only (no longer
/// used by P&L consumers): real transfer, or the legacy "Transfer" checkbox
/// marker (self/32702).
bool legacyTransferSkip(const TrxData& trx);

/// Single P&L exclusion predicate (P3a / decision D6, PocketMMEX-aligned):
/// true for void/deleted, internal transfer, every activity class, and the
/// AmbiguousMultipleLinks / DanglingLink / UnsupportedTransferLink markers
/// (a usable link exists, so the row is not ordinary P&L). False for the
/// ordinary classes plus UnsupportedLinkType / UnknownTranscode: no usable
/// link row, so PocketMMEX-equivalent semantics keep them ordinary.
bool isPnlExcluded(Class c);

/// One TRANSLINK_V1 row, POD, no ownership.
struct LinkInfo {
    RefTypeN type = RefTypeN();   ///< e_stock / e_asset after init, else invalid
    int64 record_id = -1;
};

/**
 * Per-run read-only index.
 * Build once per reporting run (3 queries: TRANSLINK_V1, STOCK_V1 ids,
 * ASSETS_V1 ids => no N+1); classify() is then pure and in-memory.
 * Owned by the caller; deliberately NO global cache (PocketBase sync and
 * transaction rollback must invalidate it; per-run build is simplest).
 */
class Index {
public:
    Index(); ///< prefetches links + stock/asset id sets (read-only)

    /// Pure classification; never touches the database.
    Class classify(const TrxData& trx) const;

    /// Diagnostic accessor (tests/shadow tools); never empty for linked rows.
    const std::vector<LinkInfo>& links(int64 trans_id) const;

private:
    std::map<int64, std::vector<LinkInfo>> m_links;
    std::set<int64> m_stocks;
    std::set<int64> m_assets;
};

} // namespace TrxClassifier