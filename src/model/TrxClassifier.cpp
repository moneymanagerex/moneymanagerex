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

#include "TrxClassifier.h"

#include "AssetModel.h"
#include "StockModel.h"
#include "TrxLinkModel.h"

#include <cstring>

namespace TrxClassifier {

namespace {

// Mirrors TrxModel::is_foreignAsTransfer (TrxModel.cpp:119-126):
// the legacy "Transfer" checkbox marker, i.e. TOACCOUNTID == self or 32702.
bool is_foreign_as_transfer(const TrxData& trx)
{
    return !trx.is_transfer()
        && trx.m_to_account_id_n > 0
        && (trx.m_to_account_id_n == trx.m_account_id
            || trx.m_to_account_id_n == TrxLinkModel::AS_TRANSFER);
}

// Ordinary income/expense by transcode; UnknownTranscode if the domain is
// violated (TRANSCODE is {Deposit, Withdrawal, Transfer} per schema comment).
Class ordinary_class(const TrxData& trx)
{
    if (trx.is_deposit()) return Class::OrdinaryIncome;
    if (trx.is_withdrawal()) return Class::OrdinaryExpense;
    return Class::UnknownTranscode;
}

} // namespace

const char* toString(Class c)
{
    switch (c) {
    case Class::VoidOrDeleted: return "VoidOrDeleted";
    case Class::OrdinaryIncome: return "OrdinaryIncome";
    case Class::OrdinaryExpense: return "OrdinaryExpense";
    case Class::InternalTransfer: return "InternalTransfer";
    case Class::StockPositionActivity: return "StockPositionActivity";
    case Class::StockInvestmentIncome: return "StockInvestmentIncome";
    case Class::AssetAcquisition: return "AssetAcquisition";
    case Class::AssetDisposal: return "AssetDisposal";
    case Class::AssetValuation: return "AssetValuation";
    case Class::OtherAssetActivity: return "OtherAssetActivity";
    case Class::AmbiguousMultipleLinks: return "AmbiguousMultipleLinks";
    case Class::DanglingLink: return "DanglingLink";
    case Class::UnsupportedLinkType: return "UnsupportedLinkType";
    case Class::UnsupportedTransferLink: return "UnsupportedTransferLink";
    case Class::UnknownTranscode: return "UnknownTranscode";
    }
    return "Unknown";
}

bool isDefinitive(Class c)
{
    switch (c) {
    case Class::VoidOrDeleted:
    case Class::OrdinaryIncome:
    case Class::OrdinaryExpense:
    case Class::InternalTransfer:
    case Class::StockPositionActivity:
    case Class::StockInvestmentIncome:
    case Class::AssetAcquisition:
    case Class::AssetDisposal:
    case Class::AssetValuation:
    case Class::OtherAssetActivity:
        return true;
    case Class::AmbiguousMultipleLinks:
    case Class::DanglingLink:
    case Class::UnsupportedLinkType:
    case Class::UnsupportedTransferLink:
    case Class::UnknownTranscode:
        return false;
    }
    return false;
}

bool isOrdinaryClass(Class c)
{
    return c == Class::OrdinaryIncome
        || c == Class::OrdinaryExpense
        || c == Class::StockInvestmentIncome;
}

bool legacyTransferSkip(const TrxData& trx)
{
    return trx.is_transfer() || is_foreign_as_transfer(trx);
}

// -- Index

Index::Index()
{
    // 3 queries total (no N+1). Read-only: nothing is written.
    for (const auto& tl_d : TrxLinkModel::instance().find_data_a()) {
        m_links[tl_d.m_trx_id].push_back(LinkInfo{tl_d.m_ref_type, tl_d.m_ref_id});
    }
    for (const auto& s_d : StockModel::instance().find_data_a()) {
        m_stocks.insert(s_d.m_id);
    }
    for (const auto& a_d : AssetModel::instance().find_data_a()) {
        m_assets.insert(a_d.m_id);
    }
}

const std::vector<LinkInfo>& Index::links(int64 trans_id) const
{
    static const std::vector<LinkInfo> empty;
    auto it = m_links.find(trans_id);
    return it == m_links.end() ? empty : it->second;
}

Class Index::classify(const TrxData& trx) const
{
    if (!trx.is_valid()) {
        return Class::VoidOrDeleted;
    }

    const auto it = m_links.find(trx.id());
    if (it == m_links.end() || it->second.empty()) {
        // No link: exact current reporting semantics (legacy preserving).
        if (trx.is_transfer()) {
            return Class::InternalTransfer;
        }
        if (is_foreign_as_transfer(trx)) {
            return Class::InternalTransfer;
        }
        return ordinary_class(trx);
    }

    // Undecided: more than one link row for the same transaction.
    // TRANSLINK has no uniqueness constraint on CHECKINGACCOUNTID
    // (tables.sql:524 plain index); PocketBase enforces 1:1
    // (PocketBaseSync.cpp:2040) but local DBs may diverge. Do NOT guess.
    if (it->second.size() > 1) {
        return Class::AmbiguousMultipleLinks;
    }

    const LinkInfo& link = it->second.front();
    if (link.type != RefTypeN(RefTypeN::e_stock)
        && link.type != RefTypeN(RefTypeN::e_asset)) {
        // LINKTYPE domain is {Stock, Asset} per schema comment
        // (tables.sql:521) but not enforced by CHECK; do NOT guess.
        return Class::UnsupportedLinkType;
    }

    const int64 to = trx.m_to_account_id_n;
    const bool self_or_checked = (to == trx.m_account_id
        || to == TrxLinkModel::AS_TRANSFER);

    if (link.type == RefTypeN(RefTypeN::e_stock)) {
        if (!m_stocks.count(link.record_id)) {
            return Class::DanglingLink; // entity missing; do NOT guess
        }
        if (trx.is_transfer()) {
            return Class::UnsupportedTransferLink; // Q9: UI-unreachable
        }
        if (to == -1) {
            // Explicit historical opt-out: keep current semantics.
            return ordinary_class(trx);
        }
        if (self_or_checked) {
            return Class::StockPositionActivity;
        }
        // Linked but TO = another account: counted as ordinary today
        // (is_foreign true, foreignAsTransfer false); UI-unreachable.
        return ordinary_class(trx);
    }

    // Asset link.
    if (!m_assets.count(link.record_id)) {
        return Class::DanglingLink; // entity missing; do NOT guess
    }
    if (trx.is_transfer()) {
        if (to == trx.m_account_id) {
            return Class::AssetValuation; // revalue; AssetModel.cpp:215-219
        }
        return Class::UnsupportedTransferLink; // Q9 family
    }
    if (to == -1) {
        return ordinary_class(trx); // historical opt-out
    }
    if (self_or_checked) {
        if (trx.is_deposit()) return Class::AssetDisposal;
        if (trx.is_withdrawal()) return Class::AssetAcquisition;
        return Class::UnknownTranscode;
    }
    // Linked but TO = another account: ordinary today; UI-unreachable.
    return ordinary_class(trx);
}

} // namespace TrxClassifier