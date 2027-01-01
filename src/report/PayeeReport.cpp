/*******************************************************
Copyright (C) 2006-2012
Copyright (C) 2021          Mark Whalley (mark@ipx.co.uk)
Copyright (C) 2026          George Ef (george.a.ef@gmail.com)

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
#include "util/mmDateRange.h"

#include "model/AccountModel.h"
#include "model/CurrencyHistoryModel.h"
#include "model/CurrencyModel.h"
#include "model/PayeeModel.h"
#include "model/PrefModel.h"
#include "model/TrxClassifier.h"

#include "PayeeReport.h"
#include "htmlbuilder.h"

PayeeReport::Data::Data() :
    payee_name(""),
    flow_pos(0.0),
    flow_neg(0.0),
    flow(0.0)
{
}

PayeeReport::PayeeReport() :
    ReportBase(_n("Payee Report"))
{
    setReportParameters(REPORT_ID::Payees);
}

PayeeReport::~PayeeReport()
{
}

void PayeeReport::updateData(Data& data, TrxType trx_type, double amount)
{
    double flow = (trx_type.id() == TrxType::e_deposit) ? amount : -amount;
    if (flow > 0.0)
        data.flow_pos += flow;
    else if (flow < 0.0)
        data.flow_neg += flow;
    data.flow += flow;
}

void PayeeReport::loadData()
{
    m_id_data.clear();

    // P2: unified classification resolver (per-run, read-only).
    const TrxClassifier::Index classifier;
    const auto trxId_tpA_m = TrxSplitModel::instance().find_all_mTrxId();
    for (const auto& trx_d : TrxModel::instance().find_data_a(
        TrxModel::WHERE_DATE(OP_GE, m_date_range2.rangeStartN().value()),
        TrxModel::WHERE_DATE(OP_LE, m_date_range2.rangeEndN().value()),
        TrxModel::WHERE_IS_VALID(true)
    )) {
        // P2: unified classification resolver; unresolved (marker)
        // classifications fall back to the legacy predicate.
        const auto cls = classifier.classify(trx_d);
        if (TrxClassifier::isDefinitive(cls)
                ? !TrxClassifier::isOrdinaryClass(cls)
                : TrxClassifier::legacyTransferSkip(trx_d))
            continue;

        int64 payee_id = trx_d.m_payee_id_n;
        if (payee_id < 0)
            continue;
        auto [it, new_payee] = m_id_data.try_emplace(trx_d.m_payee_id_n, Data{});
        Data& data = it->second;
        if (new_payee) {
            const PayeeData* payee_n = PayeeModel::instance().get_idN_data_n(payee_id);
            data.payee_name = payee_n ? payee_n->m_name : "";
            data.flow_pos = 0.0;
            data.flow_neg = 0.0;
            data.flow = 0.0;
        }

        // NOTE: call to get_id_date_rate() in every transaction is slow
        // if "Use historical currency" is enabled in settings
        const double convRate = CurrencyHistoryModel::instance().get_id_date_rate(
            AccountModel::instance().get_idN_data_n(trx_d.m_account_id)->m_currency_id,
            trx_d.m_date()
        );

        TrxSplitModel::DataA tp_a;
        if (trxId_tpA_m.count(trx_d.m_id))
            tp_a = trxId_tpA_m.at(trx_d.m_id);
        if (tp_a.empty()) {
            updateData(data, trx_d.m_type, trx_d.m_amount * convRate);
        }
        else {
            for (const auto& tp_d : tp_a) {
                updateData(data, trx_d.m_type, tp_d.m_amount * convRate);
            }
        }
    }
}

void  PayeeReport::refreshData()
{
    loadData();

    m_order_net_flow.clear();
    m_total = Data();
    for (const auto& it : m_id_data) {
        m_order_net_flow.push_back(it.first);
        m_order_abs_flow.push_back(it.first);
        m_total.flow_pos += it.second.flow_pos;
        m_total.flow_neg += it.second.flow_neg;
        m_total.flow     += it.second.flow;
    }

    // order by net flow
    std::stable_sort(m_order_net_flow.begin(), m_order_net_flow.end(),
        [this](int64 x_id, int64 y_id) {
            double x_flow = m_id_data[x_id].flow;
            double y_flow = m_id_data[y_id].flow;
            return (x_flow < y_flow) ? true
                : (x_flow > y_flow) ? false
                : m_id_data[x_id].payee_name < m_id_data[y_id].payee_name;
        }
    );

    // order by abs flow
    m_order_abs_flow.clear();
    for (int64 payee_id : m_order_net_flow) {
        m_order_abs_flow.push_back(payee_id);
    }
    std::stable_sort(m_order_abs_flow.begin(), m_order_abs_flow.end(),
        [this](int64 x_id, int64 y_id) {
            double x_flow = m_id_data[x_id].flow;
            double y_flow = m_id_data[y_id].flow;
            return abs(x_flow) > abs(y_flow);
        }
    );
}

wxString PayeeReport::getHTMLText()
{
    // Grab the data
    refreshData();

    // Build the report
    mmHTMLBuilder hb;
    hb.init();
    hb.addReportHeader(getTitle(), m_date_range2.getFirstDay());
    hb.displayDateHeading(m_date_range2);
    // Prime the filter
    m_filter.clear();
    m_filter.setDateRange(m_date_range2);

    // Add the chart
    if (!m_order_abs_flow.empty() && (getChartSelection() == 0)) {
        GraphData gd;
        GraphSeries data_usage;

        data_usage.name = _t("Payees");
        for (int64 payee_id : m_order_abs_flow) {
            gd.labels.push_back(m_id_data[payee_id].payee_name);
            data_usage.values.push_back(m_id_data[payee_id].flow);
        }
        gd.series.push_back(data_usage);
        gd.type = GraphData::PIE;
        hb.addChart(gd);
    }

    hb.addDivContainer("shadow"); 
    {    
        hb.startSortTable();
        {
            hb.startThead();
            {
                hb.startTableRow();
                hb.addTableHeaderCell(_t("Payee"));
                hb.addTableHeaderCell(_t("Incomes"), "text-right");
                hb.addTableHeaderCell(_t("Expenses"), "text-right");
                hb.addTableHeaderCell(_t("Net flow"), "text-right");
                hb.endTableRow();
            }
            hb.endThead();

            hb.startTbody();
            {
                for (int64 payee_id : m_order_net_flow) {
                    const Data& data = m_id_data[payee_id];
                    hb.startTableRow();
                    {
                        hb.addTableCellLink(
                            wxString::Format("viewtrans:-1:-1:%lld", payee_id),
                            data.payee_name
                        );
                        hb.addMoneyCell(data.flow_pos);
                        hb.addMoneyCell(data.flow_neg);
                        hb.addMoneyCell(data.flow);
                    }
                    hb.endTableRow();
                }
            }
            hb.endTbody();
        
            hb.startTfoot();
            {
                std::vector<double> total;
                total.push_back(m_total.flow_pos);
                total.push_back(m_total.flow_neg);
                total.push_back(m_total.flow);
                hb.addMoneyTotalRow(_t("Total:"), 4, total);
            }
            hb.endTfoot();
        }
        hb.endTable();
    }
    hb.endDiv();

    hb.end();

    wxLogDebug("======= mmReportPayess:getHTMLText =======");
    wxLogDebug("%s", hb.getHTMLText());

    return hb.getHTMLText();
}

