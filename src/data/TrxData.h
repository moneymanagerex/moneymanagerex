/*******************************************************
 Copyright (C) 2026 George Ef (george.a.ef@gmail.com)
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

// TrxData represents a record in table CHECKINGACCOUNT_V1.

#include "base/mmDateTime.h"
#include "_DataEnum.h"
#include "table/TrxTable.h"


struct TrxBaseData
{
    int64       m_id = -1;
    mmDateTime  m_datetime = mmDateTime::invalid();
    TrxType     m_type;
    TrxStatus   m_status;
    int64       m_account_id = -1;       // non-null (> 0) after initialization
    int64       m_to_account_id_n = -1;  // optional (can be null)
    int64       m_payee_id_n = -1;       // optional (can be null)
    int64       m_category_id_n = -1;    // optional (can be null)
    double      m_amount = 0.0;
    double      m_to_amount = 0.0;
    wxString    m_number;
    wxString    m_notes;
    int64       m_followup_id = -1;
    int64       m_color = -1;

    int64 id() const { return m_id; }
    void id(int64 id) { m_id = id; }

    // pseudo-member variables
    auto m_date() const -> const mmDate& { return m_datetime.date(); }
    auto m_isoDate() const -> const wxString { return m_datetime.isoDate(); }
    auto m_isoTime() const -> const wxString { return m_datetime.isoTime(); }
    auto m_isoDateTime() const -> const wxString { return m_datetime.isoDateTime(); }

    bool is_withdrawal() const { return m_type.id() == TrxType::e_withdrawal; }
    bool is_deposit()    const { return m_type.id() == TrxType::e_deposit; }
    bool is_transfer()   const { return m_type.id() == TrxType::e_transfer; }

    bool is_reconciled() const { return m_status.id() == TrxStatus::e_reconciled; }
    bool is_void()       const { return m_status.id() == TrxStatus::e_void; }
};


struct TrxData : TrxBaseData
{
    mmDateTimeN m_updated_utc_n;   // non-null for TrxData; null for SchedData in Journal
    mmDateTimeN m_deleted_utc_n;   // non-null for deleted transactions, null otherwise

    explicit TrxData();
    explicit TrxData(wxSQLite3ResultSet& q);
    TrxData(const TrxData& other) = default;

    TrxRow to_row() const;
    TrxData& from_row(const TrxRow& row);
    void to_insert_stmt(wxSQLite3Statement& stmt, int64 id) const;
    void to_update_stmt(wxSQLite3Statement& stmt) const;
    TrxData& from_select_result(wxSQLite3ResultSet& q);
    wxString to_json() const;
    void as_json(PrettyWriter<StringBuffer>& json_writer) const;
    row_t to_html_row() const;
    void to_html_template(html_template& t) const;
    void destroy() { delete this; }

    TrxData& clone_from(const TrxData& other);
    bool equals(const TrxData* other) const;
    bool operator< (const TrxData& other) const { return id() < other.id(); }
    bool operator< (const TrxData* other) const { return id() < other->id(); }

    // pseudo-member variables
    bool is_deleted()    const { return m_deleted_utc_n.has_value(); }
    bool is_valid()      const { return !is_void() && !is_deleted(); }

    double account_flow(int64 account_id) const;
    double account_inflow(int64 account_id) const;
    double account_outflow(int64 account_id) const;
    double account_recflow(int64 account_id) const;

    struct SorterById
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_id < y.m_id;
        }
    };

    struct SorterByDate
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_isoDate() < y.m_isoDate();
        }
    };

    struct SorterByTime
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_isoTime() < y.m_isoTime();
        }
    };

    struct SorterByDateTime
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_datetime < y.m_datetime;
        }
    };

    struct SorterByDateId
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_isoDate() < y.m_isoDate() || (x.m_isoDate() == y.m_isoDate() &&
                x.m_id < y.m_id
            );
        }
    };

    struct SorterByDateTimeId
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_datetime < y.m_datetime || (x.m_datetime == y.m_datetime &&
                x.m_id < y.m_id
            );
        }
    };

    struct SorterByType
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_type.id() < y.m_type.id();
        }
    };

    struct SorterByStatus
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_status.id() < y.m_status.id();
        }
    };

    struct SorterByAccountId
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_account_id < y.m_account_id;
        }
    };

    struct SorterByToAccountId
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_to_account_id_n < y.m_to_account_id_n;
        }
    };

    struct SorterByPayeeId
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_payee_id_n < y.m_payee_id_n;
        }
    };

    struct SorterByCategoryId
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_category_id_n < y.m_category_id_n;
        }
    };

    struct SorterByAmount
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_amount < y.m_amount;
        }
    };

    struct SorterByToAmount
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_to_amount < y.m_to_amount;
        }
    };

    struct SorterByNumber
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_number.IsNumber() && y.m_number.IsNumber()
                ? (wxAtoi(x.m_number) < wxAtoi(y.m_number))
                : (x.m_number < y.m_number);
        }
    };

    struct SorterByNotes
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_notes < y.m_notes;
        }
    };

    struct SorterByFollowupId
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_followup_id < y.m_followup_id;
        }
    };

    struct SorterByColor
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_color < y.m_color;
        }
    };

    struct SorterByUpdatedTime
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_updated_utc_n.has_value() && (
                !y.m_updated_utc_n.has_value() ||
                x.m_updated_utc_n.value() < y.m_updated_utc_n.value()
            );
        }
    };

    struct SorterByDeletedTime
    {
        bool operator()(const TrxData& x, const TrxData& y)
        {
            return x.m_deleted_utc_n.has_value() && (
                !y.m_deleted_utc_n.has_value() ||
                x.m_deleted_utc_n.value() < y.m_deleted_utc_n.value()
            );
        }
    };
};

inline TrxData::TrxData(wxSQLite3ResultSet& q) :
    TrxData()
{
    from_select_result(q);
}

inline void TrxData::to_insert_stmt(wxSQLite3Statement& stmt, int64 id) const
{
    to_row().to_insert_stmt(stmt, id);
}

inline void TrxData::to_update_stmt(wxSQLite3Statement& stmt) const
{
    to_row().to_update_stmt(stmt);
}

inline TrxData& TrxData::from_select_result(wxSQLite3ResultSet& q)
{
    return from_row(TrxRow().from_select_result(q));
}

inline wxString TrxData::to_json() const
{
    return to_row().to_json();
}

inline void TrxData::as_json(PrettyWriter<StringBuffer>& json_writer) const
{
    to_row().as_json(json_writer);
}

inline row_t TrxData::to_html_row() const
{
    return to_row().to_html_row();
}

inline void TrxData::to_html_template(html_template& t) const
{
    to_row().to_html_template(t);
}

inline TrxData& TrxData::clone_from(const TrxData& other)
{
    *this = other;
    id(-1);
    return *this;
}
