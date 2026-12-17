#include "PocketBaseSync.h"
#include "base/_defs.h"
#include "model/CurrencyModel.h"
#include "model/AccountModel.h"
#include "model/CategoryModel.h"
#include "data/CategoryData.h"
#include "model/PayeeModel.h"
#include "model/AssetModel.h"
#include "data/AssetData.h"
#include "model/StockModel.h"
#include "model/StockHistoryModel.h"
#include "data/StockData.h"
#include "data/StockHistoryData.h"
#include "data/PayeeData.h"
#include "data/AccountData.h"
#include "model/TrxModel.h"
#include "model/TrxSplitModel.h"
#include "model/TrxLinkModel.h"
#include "model/TrxShareModel.h"
#include <curl/curl.h>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include <rapidjson/prettywriter.h>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <functional>
#include <chrono>
#include <cmath>
#include <limits>

namespace {
bool PocketBaseValuesEqual(const rapidjson::Value& lhs, const rapidjson::Value& rhs, bool allowFloatNoise) {
    if (lhs.IsString() && rhs.IsString()) return std::string(lhs.GetString(), lhs.GetStringLength()) == std::string(rhs.GetString(), rhs.GetStringLength());
    if (lhs.IsNumber() && rhs.IsNumber()) {
        if (!lhs.IsDouble() && !rhs.IsDouble()) {
            if (lhs.IsInt64() && rhs.IsInt64()) return lhs.GetInt64() == rhs.GetInt64();
            if (lhs.IsUint64() && rhs.IsUint64()) return lhs.GetUint64() == rhs.GetUint64();
            return false;
        }
        const auto exactlyRepresentableInteger = [](const rapidjson::Value& value) {
            constexpr int64_t maxExactInteger = 9007199254740992LL;
            if (value.IsDouble()) return true;
            if (value.IsInt64()) return value.GetInt64() >= -maxExactInteger && value.GetInt64() <= maxExactInteger;
            return value.GetUint64() <= static_cast<uint64_t>(maxExactInteger);
        };
        if (!exactlyRepresentableInteger(lhs) || !exactlyRepresentableInteger(rhs)) return false;
        const double left = lhs.GetDouble(), right = rhs.GetDouble();
        if (left == right) return true;
        if (!allowFloatNoise || !lhs.IsDouble() || !std::isfinite(left) || !std::isfinite(right)) return false;
        double current = left;
        for (int i = 0; i < 4; ++i) {
            current = std::nextafter(current, right);
            if (current == right) return true;
        }
        return false;
    }
    if (lhs.IsBool() && rhs.IsBool()) return lhs.GetBool() == rhs.GetBool();
    return lhs.IsNull() && rhs.IsNull();
}
bool PocketBaseRecordEqual(const rapidjson::Value& lhs, const rapidjson::Value& rhs, bool allowFloatNoise = true) {
    if (!lhs.IsObject() || !rhs.IsObject()) return false;
    for (auto field = lhs.MemberBegin(); field != lhs.MemberEnd(); ++field) {
        const auto name = field->name.GetString();
        if (!rhs.HasMember(name) || !PocketBaseValuesEqual(field->value, rhs[name], allowFloatNoise)) return false;
    }
    return true;
}
wxString prettyPocketBaseJson(const rapidjson::Value& record) {
    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
    record.Accept(writer);
    return wxString::FromUTF8(buffer.GetString());
}
size_t PocketBaseWrite(char* data, size_t size, size_t count, void* context) {
    static_cast<std::string*>(context)->append(data, size * count);
    return size * count;
}

struct TransferProgress {
    const PocketBaseSyncOptions& options;
    wxString message;
    std::chrono::steady_clock::time_point next;
};

int reportTransferProgress(void* context, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    auto& progress = *static_cast<TransferProgress*>(context);
    const auto now = std::chrono::steady_clock::now();
    if (progress.options.progress && now >= progress.next) {
        progress.next = now + std::chrono::milliseconds(250);
        progress.options.progress(progress.message);
    }
    return 0;
}

void configurePocketBaseTransfer(CURL* curl, curl_slist* headers, std::string& response,
    long timeoutSeconds, TransferProgress* progress = nullptr)
{
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, PocketBaseWrite);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeoutSeconds);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, progress ? 0L : 1L);
    if (progress) {
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, reportTransferProgress);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, progress);
    }
}

bool fetchPocketBaseCollection(const wxString& base, const wxString& token,
    const char* collection, std::vector<std::string>& records, wxString& error,
    const PocketBaseSyncOptions& options, const wxString& filter = wxString())
{
    const auto auth = std::string("Authorization: ") + token.utf8_string().data();
    CURL* curl = curl_easy_init();
    if (!curl) {
        error = "Could not initialize HTTP client.";
        return false;
    }
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, auth.c_str());
    wxString filterQuery;
    if (!filter.empty()) {
        const auto text = filter.utf8_string();
        char* escaped = curl_easy_escape(curl, text.data(), static_cast<int>(text.length()));
        if (!escaped) {
            error = "Could not encode PocketBase filter.";
            curl_slist_free_all(headers);
            curl_easy_cleanup(curl);
            return false;
        }
        filterQuery = "&filter=" + wxString::FromUTF8(escaped);
        curl_free(escaped);
    }
    for (int page = 1; ; ++page) {
        std::string response;
        long status = 0;
        const auto url = (base + wxString::Format("/api/collections/%s/records?perPage=500&sort=id&page=%d", collection, page) + filterQuery).utf8_string();
        curl_easy_setopt(curl, CURLOPT_URL, url.data());
        TransferProgress progress{options, wxString::Format(_t("Downloading %s, page %d"), wxString::FromUTF8(collection), page), {}};
        configurePocketBaseTransfer(curl, headers, response, 60L, &progress);
        const CURLcode rc = curl_easy_perform(curl);
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        if (rc != CURLE_OK || status < 200 || status >= 300) {
            error = rc != CURLE_OK
                ? wxString::Format("%s list request failed: %s", collection, curl_easy_strerror(rc))
                : wxString::Format("%s list request failed (%ld): %s", collection, status, response);
            curl_slist_free_all(headers);
            curl_easy_cleanup(curl);
            return false;
        }
        rapidjson::Document list;
        list.Parse(response.c_str());
        if (list.HasParseError() || !list.IsObject() || !list.HasMember("items") || !list["items"].IsArray()
            || !list.HasMember("totalPages") || !list["totalPages"].IsInt()
            || list["totalPages"].GetInt() < 0) {
            error = wxString::Format("PocketBase returned an invalid %s list.", collection);
            curl_slist_free_all(headers);
            curl_easy_cleanup(curl);
            return false;
        }
        for (const auto& item : list["items"].GetArray()) {
            if (!item.IsObject()) {
                error = wxString::Format("PocketBase returned an invalid %s record.", collection);
                curl_slist_free_all(headers);
                curl_easy_cleanup(curl);
                return false;
            }
            rapidjson::StringBuffer copy;
            rapidjson::Writer<rapidjson::StringBuffer> writer(copy);
            item.Accept(writer);
            records.emplace_back(copy.GetString(), copy.GetSize());
        }
        if (page >= list["totalPages"].GetInt()) break;
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return true;
}

bool loadPocketBaseRecords(const wxString& base, const wxString& token,
    const char* collection, const char* key,
    std::map<long long, std::pair<wxString, std::string>>& remote, wxString& error,
    const PocketBaseSyncOptions& options, const wxString& filter = wxString())
{
    std::vector<std::string> records;
    if (!fetchPocketBaseCollection(base, token, collection, records, error, options, filter))
        return false;
    for (const auto& json : records) {
        rapidjson::Document record;
        record.Parse(json.c_str());
        if (record.HasParseError() || !record.IsObject() || !record.HasMember(key)
            || !record[key].IsInt64() || record[key].GetInt64() <= 0
            || !record.HasMember("id") || !record["id"].IsString()
            || record["id"].GetStringLength() == 0) {
            error = wxString::Format("PocketBase returned an invalid %s record.", collection);
            return false;
        }
        if (!remote.emplace(record[key].GetInt64(),
                std::make_pair(wxString::FromUTF8(record["id"].GetString()), json)).second) {
            error = wxString::Format("PocketBase contains duplicate %s keys in %s.", key, collection);
            return false;
        }
    }
    return true;
}

int64 pocketBaseInteger(const rapidjson::Value& record, const char* field, int64 fallback = -1)
{
    if (!record.IsObject() || !record.HasMember(field) || !record[field].IsNumber()) return fallback;
    const auto& value = record[field];
    return value.IsInt64() ? value.GetInt64() : static_cast<int64>(value.GetDouble());
}

wxString pocketBaseString(const rapidjson::Value& record, const char* field)
{
    return record.IsObject() && record.HasMember(field) && record[field].IsString()
        ? wxString::FromUTF8(record[field].GetString()) : wxString();
}

bool decodeCurrency(const rapidjson::Value& record, int64 id, CurrencyData& currency, bool strict = false)
{
    if (!record.IsObject()) return false;
    currency.id(id);
    currency.m_name = pocketBaseString(record, "CURRENCYNAME");
    currency.m_symbol = pocketBaseString(record, "CURRENCY_SYMBOL");
    currency.m_type = CurrencyType(pocketBaseString(record, "CURRENCY_TYPE"));
    currency.m_prefix_symbol = pocketBaseString(record, "PFX_SYMBOL");
    currency.m_suffix_symbol = pocketBaseString(record, "SFX_SYMBOL");
    currency.m_decimal_point = pocketBaseString(record, "DECIMAL_POINT");
    currency.m_group_separator = pocketBaseString(record, "GROUP_SEPARATOR");
    currency.m_unit_name = pocketBaseString(record, "UNIT_NAME");
    currency.m_cent_name = pocketBaseString(record, "CENT_NAME");
    currency.m_scale = record.HasMember("SCALE") && record["SCALE"].IsInt64() ? record["SCALE"].GetInt64() : 100;
    currency.m_base_conv_rate = record.HasMember("BASECONVRATE") && record["BASECONVRATE"].IsNumber() ? record["BASECONVRATE"].GetDouble() : 1.0;
    if (!strict) return true;
    if (currency.m_name.empty() || currency.m_symbol.empty()) return false;
    rapidjson::Document roundTrip;
    const auto json = currency.to_json().utf8_string();
    roundTrip.Parse(json.data());
    return !roundTrip.HasParseError() && PocketBaseRecordEqual(roundTrip, record, false);
}

bool decodeAccount(const rapidjson::Value& record, int64 id, AccountData& account)
{
    const auto dateIsValid = [](const wxString& date, bool optional) {
        if (date.empty()) return optional;
        wxDateTime parsed;
        return date.length() == 10 && parsed.ParseISODate(date) && parsed.FormatISODate() == date;
    };
    const auto number = [&record](const char* field) {
        return record.HasMember(field) && record[field].IsNumber() ? record[field].GetDouble() : 0.0;
    };
    const auto openDate = pocketBaseString(record, "INITIALDATE");
    const auto statementDate = pocketBaseString(record, "STATEMENTDATE");
    const auto paymentDate = pocketBaseString(record, "PAYMENTDUEDATE");
    const auto status = pocketBaseString(record, "STATUS");
    const auto favorite = pocketBaseString(record, "FAVORITEACCT");
    const auto currencyId = pocketBaseInteger(record, "CURRENCYID");
    if (pocketBaseString(record, "ACCOUNTNAME").empty()
        || pocketBaseString(record, "ACCOUNTTYPE").empty()
        || (status != "Open" && status != "Closed")
        || (favorite != "TRUE" && favorite != "FALSE")
        || !dateIsValid(openDate, false) || !dateIsValid(statementDate, true)
        || !dateIsValid(paymentDate, true) || currencyId <= 0
        || CurrencyModel::instance().find_data_a(CurrencyCol::WHERE_CURRENCYID(OP_EQ, currencyId)).empty())
        return false;
    account.id(id);
    account.m_name = pocketBaseString(record, "ACCOUNTNAME");
    account.m_type_ = pocketBaseString(record, "ACCOUNTTYPE");
    account.m_currency_id = currencyId;
    account.m_status = AccountStatus(status);
    account.m_favorite = AccountFavorite(favorite);
    account.m_num = pocketBaseString(record, "ACCOUNTNUM");
    account.m_notes = pocketBaseString(record, "NOTES");
    account.m_held_at = pocketBaseString(record, "HELDAT");
    account.m_website = pocketBaseString(record, "WEBSITE");
    account.m_contact_info = pocketBaseString(record, "CONTACTINFO");
    account.m_access_info = pocketBaseString(record, "ACCESSINFO");
    account.m_open_date = mmDate(openDate);
    account.m_open_balance = number("INITIALBAL");
    account.m_stmt_locked = pocketBaseInteger(record, "STATEMENTLOCKED", 0) != 0;
    account.m_stmt_date_n = mmDateN(statementDate);
    account.m_min_balance = number("MINIMUMBALANCE");
    account.m_credit_limit = number("CREDITLIMIT");
    account.m_interest_rate = number("INTERESTRATE");
    account.m_payment_due_date_n = mmDateN(paymentDate);
    account.m_min_payment = number("MINIMUMPAYMENT");
    return true;
}

void normalizeTransactionRecord(rapidjson::Value& record, rapidjson::Document::AllocatorType& allocator,
    bool forComparison = true)
{
    const auto setNull = [&record](const char* field) {
        if (record.HasMember(field)) record[field].SetNull();
    };
    const auto nullWhenUnset = [&record, &setNull](const char* field) {
        if (!record.HasMember(field) || record[field].IsNull()
            || (record[field].IsNumber() && record[field].GetDouble() <= 0)) setNull(field);
    };
    nullWhenUnset("TOACCOUNTID");
    nullWhenUnset("CATEGID");
    nullWhenUnset("FOLLOWUPID");
    if (record.HasMember("COLOR") && record["COLOR"].IsNumber()
        && (record["COLOR"].GetDouble() == -1 || record["COLOR"].GetDouble() == 0))
        setNull("COLOR");
    if (forComparison && record.HasMember("TRANSCODE") && record["TRANSCODE"].IsString()
        && std::string(record["TRANSCODE"].GetString()) != "Transfer") setNull("TOTRANSAMOUNT");

    for (const char* field : {"STATUS", "TRANSACTIONNUMBER", "NOTES", "LASTUPDATEDTIME", "DELETEDTIME"}) {
        if (record.HasMember(field) && record[field].IsNull())
            record[field].SetString("", allocator);
    }
    for (const char* field : {"LASTUPDATEDTIME", "DELETEDTIME"}) {
        if (!record.HasMember(field) || !record[field].IsString()) continue;
        std::string timestamp(record[field].GetString());
        if (timestamp.size() > 10 && timestamp[10] == ' ') {
            timestamp[10] = 'T';
            record[field].SetString(timestamp.c_str(), static_cast<rapidjson::SizeType>(timestamp.size()), allocator);
        }
    }
    if (forComparison && record.HasMember("TRANSDATE") && record["TRANSDATE"].IsString()) {
        std::string date(record["TRANSDATE"].GetString());
        if (date.size() == 10) {
            date += "T12:00:00";
            record["TRANSDATE"].SetString(date.c_str(), static_cast<rapidjson::SizeType>(date.size()), allocator);
        } else if (date.size() > 10 && date[10] == ' ') {
            date[10] = 'T';
            record["TRANSDATE"].SetString(date.c_str(), static_cast<rapidjson::SizeType>(date.size()), allocator);
        }
    }
}

bool supportedTransaction(const TrxData& transaction)
{
    return (transaction.m_type == TrxType(TrxType::e_withdrawal)
        || transaction.m_type == TrxType(TrxType::e_deposit)
        || transaction.m_type == TrxType(TrxType::e_transfer))
        && transaction.m_status.id() >= TrxStatus::e_unreconciled
        && transaction.m_status.id() < TrxStatus::size;
}

bool supportedTransaction(const rapidjson::Value& record)
{
    const auto type = pocketBaseString(record, "TRANSCODE");
    const auto status = pocketBaseString(record, "STATUS");
    return (type == "Withdrawal" || type == "Deposit" || type == "Transfer")
        && (status.empty() || status == "R" || status == "V" || status == "F" || status == "D");
}

bool validTransactionAccounts(const TrxData& transaction, const std::set<int64>& accounts,
    bool allowInvestmentSelfTransfer)
{
    return transaction.m_account_id > 0 && accounts.count(transaction.m_account_id)
        && (transaction.m_type != TrxType(TrxType::e_transfer)
            || (transaction.m_to_account_id_n > 0
                && (allowInvestmentSelfTransfer || transaction.m_to_account_id_n != transaction.m_account_id)
                && accounts.count(transaction.m_to_account_id_n)));
}

bool decodeTransaction(const rapidjson::Value& record, int64 id, TrxData& transaction,
    const std::set<int64>& accounts, const std::set<int64>& payees, const std::set<int64>& categories,
    bool allowInvestmentSelfTransfer = false)
{
    const auto validDateTime = [](wxString value, bool optional, bool dateOnly) {
        if (value.empty()) return optional;
        if (value.length() == 10 && dateOnly) {
            wxDateTime date;
            return date.ParseISODate(value) && date.FormatISODate() == value;
        }
        if (value.length() != 19) return false;
        if (value[10] == ' ') value[10] = 'T';
        wxDateTime datetime;
        return datetime.ParseISOCombined(value) && datetime.FormatISOCombined('T') == value;
    };
    if (!record.IsObject() || !supportedTransaction(record)) return false;
    wxString date = pocketBaseString(record, "TRANSDATE");
    wxString updated = pocketBaseString(record, "LASTUPDATEDTIME");
    wxString deleted = pocketBaseString(record, "DELETEDTIME");
    if (!validDateTime(date, false, true) || !validDateTime(updated, true, false)
        || !validDateTime(deleted, true, false)) return false;
    if (date.length() > 10 && date[10] == ' ') date[10] = 'T';
    if (updated.length() > 10 && updated[10] == ' ') updated[10] = 'T';
    if (deleted.length() > 10 && deleted[10] == ' ') deleted[10] = 'T';
    transaction.id(id);
    transaction.m_account_id = pocketBaseInteger(record, "ACCOUNTID");
    transaction.m_to_account_id_n = pocketBaseInteger(record, "TOACCOUNTID");
    transaction.m_payee_id_n = pocketBaseInteger(record, "PAYEEID");
    transaction.m_category_id_n = pocketBaseInteger(record, "CATEGID");
    transaction.m_type = TrxType(pocketBaseString(record, "TRANSCODE"));
    transaction.m_status = TrxStatus(pocketBaseString(record, "STATUS"));
    transaction.m_amount = record.HasMember("TRANSAMOUNT") && record["TRANSAMOUNT"].IsNumber()
        ? record["TRANSAMOUNT"].GetDouble() : 0.0;
    transaction.m_to_amount = record.HasMember("TOTRANSAMOUNT") && record["TOTRANSAMOUNT"].IsNumber()
        ? record["TOTRANSAMOUNT"].GetDouble() : 0.0;
    transaction.m_number = pocketBaseString(record, "TRANSACTIONNUMBER");
    transaction.m_notes = pocketBaseString(record, "NOTES");
    transaction.m_datetime = mmDateTime(date);
    transaction.m_updated_utc_n = mmDateTimeN(updated);
    transaction.m_deleted_utc_n = mmDateTimeN(deleted);
    transaction.m_followup_id = pocketBaseInteger(record, "FOLLOWUPID");
    transaction.m_color = pocketBaseInteger(record, "COLOR");
    return validTransactionAccounts(transaction, accounts, allowInvestmentSelfTransfer)
        && (transaction.m_payee_id_n <= 0 || payees.count(transaction.m_payee_id_n))
        && (transaction.m_category_id_n <= 0 || categories.count(transaction.m_category_id_n));
}

bool transactionRepresentable(const TrxData& transaction, const rapidjson::Value& remote)
{
    rapidjson::Document roundTrip, copy;
    const auto json = transaction.to_json().utf8_string();
    roundTrip.Parse(json.data());
    if (roundTrip.HasParseError() || !roundTrip.IsObject() || !remote.IsObject()) return false;
    copy.CopyFrom(remote, copy.GetAllocator());
    normalizeTransactionRecord(roundTrip, roundTrip.GetAllocator());
    normalizeTransactionRecord(copy, copy.GetAllocator());
    return PocketBaseRecordEqual(roundTrip, copy, false);
}

class PocketBaseWriter
{
public:
    PocketBaseWriter(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
        : m_base(base), m_options(options), m_curl(curl_easy_init())
    {
        const auto auth = std::string("Authorization: ") + token.utf8_string().data();
        m_headers = curl_slist_append(m_headers, "Content-Type: application/json");
        if (m_headers) {
            auto* headers = curl_slist_append(m_headers, auth.c_str());
            if (headers) m_headers = headers;
            else {
                curl_slist_free_all(m_headers);
                m_headers = nullptr;
            }
        }
    }
    PocketBaseWriter(const PocketBaseWriter&) = delete;
    PocketBaseWriter& operator=(const PocketBaseWriter&) = delete;
    ~PocketBaseWriter()
    {
        if (m_curl) curl_easy_cleanup(m_curl);
        curl_slist_free_all(m_headers);
    }

    bool post(const char* collection, const wxString& payload, wxString& error)
    {
        if (!m_curl || !m_headers) {
            error = "Could not initialize HTTP client.";
            return false;
        }
        std::string response;
        long status = 0;
        const auto url = (m_base + wxString::Format("/api/collections/%s/records", collection)).utf8_string();
        const auto body = payload.utf8_string();
        TransferProgress progress{m_options, wxString::Format(_t("Uploading %s"), wxString::FromUTF8(collection)), {}};
        configurePocketBaseTransfer(m_curl, m_headers, response, 30L, &progress);
        curl_easy_setopt(m_curl, CURLOPT_URL, url.data());
        curl_easy_setopt(m_curl, CURLOPT_CUSTOMREQUEST, nullptr);
        curl_easy_setopt(m_curl, CURLOPT_POST, 1L);
        curl_easy_setopt(m_curl, CURLOPT_POSTFIELDS, body.data());
        curl_easy_setopt(m_curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.length()));
        const CURLcode rc = curl_easy_perform(m_curl);
        curl_easy_getinfo(m_curl, CURLINFO_RESPONSE_CODE, &status);
        if (rc == CURLE_OK && status >= 200 && status < 300) return true;
        error = rc != CURLE_OK
            ? wxString::Format("%s upload transport error: %s", collection, curl_easy_strerror(rc))
            : wxString::Format("%s upload failed (%ld): %s", collection, status, response);
        return false;
    }

    bool get(const char* collection, const wxString& id, std::string& response, wxString& error)
    {
        return recordRequest(collection, id, nullptr, response, error);
    }

    bool patch(const char* collection, const wxString& id, const wxString& payload, wxString& error)
    {
        std::string response;
        return recordRequest(collection, id, &payload, response, error);
    }

    bool batch(const wxString& payload, size_t count, wxString& error)
    {
        if (!m_curl || !m_headers) {
            error = "Could not initialize HTTP client.";
            return false;
        }
        std::string response;
        const auto url = (m_base + "/api/batch").utf8_string();
        const auto body = payload.utf8_string();
        TransferProgress progress{m_options, _t("Uploading transaction group"), {}};
        configurePocketBaseTransfer(m_curl, m_headers, response, 60L, &progress);
        curl_easy_setopt(m_curl, CURLOPT_URL, url.data());
        curl_easy_setopt(m_curl, CURLOPT_CUSTOMREQUEST, nullptr);
        curl_easy_setopt(m_curl, CURLOPT_POST, 1L);
        curl_easy_setopt(m_curl, CURLOPT_POSTFIELDS, body.data());
        curl_easy_setopt(m_curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.length()));
        const auto rc = curl_easy_perform(m_curl);
        long status = 0;
        curl_easy_getinfo(m_curl, CURLINFO_RESPONSE_CODE, &status);
        if (rc != CURLE_OK) {
            error = wxString::Format("Transaction group batch transport error: %s. Its outcome is unknown; check both sides before retrying.", curl_easy_strerror(rc));
            return false;
        }
        if (status < 200 || status >= 300) {
            error = wxString::Format("Transaction group batch failed (%ld): %s. Ensure the PocketBase administrator enabled the batch API and its request limit is sufficient.", status, response);
            return false;
        }
        rapidjson::Document result;
        result.Parse(response.c_str());
        if (result.HasParseError() || !result.IsArray() || result.Size() != count) {
            error = "PocketBase returned an invalid batch response. Check both sides before retrying.";
            return false;
        }
        for (const auto& item : result.GetArray()) {
            if (!item.IsObject() || !item.HasMember("status") || !item["status"].IsInt()
                || item["status"].GetInt() < 200 || item["status"].GetInt() >= 300) {
                error = "PocketBase returned an unsuccessful batch response. Check both sides before retrying.";
                return false;
            }
        }
        return true;
    }

private:
    bool recordRequest(const char* collection, const wxString& id, const wxString* payload,
        std::string& response, wxString& error)
    {
        if (!m_curl || !m_headers) {
            error = "Could not initialize HTTP client.";
            return false;
        }
        const auto idUtf8 = id.utf8_string();
        char* escapedId = curl_easy_escape(m_curl, idUtf8.data(), static_cast<int>(idUtf8.length()));
        if (!escapedId) {
            error = "Could not encode PocketBase record ID.";
            return false;
        }
        const wxString recordUrl = m_base + wxString::Format("/api/collections/%s/records/", collection)
            + wxString::FromUTF8(escapedId);
        curl_free(escapedId);
        const auto url = recordUrl.utf8_string();
        TransferProgress progress{m_options, wxString::Format(_t("Checking %s"), wxString::FromUTF8(collection)), {}};
        configurePocketBaseTransfer(m_curl, m_headers, response, 30L, &progress);
        curl_easy_setopt(m_curl, CURLOPT_URL, url.data());
        wxScopedCharBuffer body;
        if (payload) {
            body = payload->utf8_str();
            curl_easy_setopt(m_curl, CURLOPT_CUSTOMREQUEST, "PATCH");
            curl_easy_setopt(m_curl, CURLOPT_POSTFIELDS, body.data());
            curl_easy_setopt(m_curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.length()));
        } else {
            curl_easy_setopt(m_curl, CURLOPT_CUSTOMREQUEST, nullptr);
            curl_easy_setopt(m_curl, CURLOPT_HTTPGET, 1L);
        }
        const CURLcode rc = curl_easy_perform(m_curl);
        long status = 0;
        curl_easy_getinfo(m_curl, CURLINFO_RESPONSE_CODE, &status);
        if (rc == CURLE_OK && status >= 200 && status < 300) return true;
        error = rc != CURLE_OK
            ? wxString::Format("%s record request failed: %s", collection, curl_easy_strerror(rc))
            : wxString::Format("%s record request failed (%ld): %s", collection, status, response);
        return false;
    }

    wxString m_base;
    const PocketBaseSyncOptions& m_options;
    CURL* m_curl;
    curl_slist* m_headers = nullptr;
};

enum class ConflictResult { Resolved, Skipped, Failed };

// Extract a short human-readable description from a record JSON. Returns an
// empty string when the JSON cannot be parsed. Full payloads are never stored.
wxString describePocketBaseRecord(const wxString& collection, const wxString& json)
{
    rapidjson::Document doc;
    doc.Parse(json.c_str());
    if (doc.HasParseError() || !doc.IsObject()) return wxString();
    if (collection.StartsWith("CHECKINGACCOUNT")) {
        wxString text;
        static const std::vector<const char*> trxKeys = {"TRANSDATE", "TRANSCODE", "TRANSAMOUNT", "DESCRIPTION"};
        for (const auto* key : trxKeys)
            if (doc.HasMember(key) && doc[key].IsString()) {
                if (!text.IsEmpty()) text += " ";
                text += wxString::FromUTF8(doc[key].GetString());
            }
        if (!text.IsEmpty()) return text;
    }
    static const std::vector<const char*> nameKeys = {
        "ACCOUNTNAME", "ASSETNAME", "SECNAME", "PAYEENAME", "CATEGNAME", "CATNAME",
        "CURRENCYNAME", "CURRENCYCODE", "HISTNAME"};
    for (const auto* key : nameKeys)
        if (doc.HasMember(key) && doc[key].IsString())
            return wxString::FromUTF8(doc[key].GetString());
    wxString text;
    for (auto it = doc.MemberBegin(); it != doc.MemberEnd() && text.size() < 120; ++it)
        if (it->value.IsString()) {
            if (!text.IsEmpty()) text += ", ";
            text += wxString::Format("%s=%s", it->name.GetString(), it->value.GetString());
        }
    return text;
}

PocketBaseConflictDetail makeConflictDetail(const wxString& collection, const wxString& recordId,
    const wxString& localJson, const wxString& remoteJson,
    const wxString& resolution, const wxString& reason)
{
    PocketBaseConflictDetail detail;
    detail.collection = collection;
    detail.recordId = recordId;
    detail.localDescription = describePocketBaseRecord(collection, localJson);
    detail.remoteDescription = describePocketBaseRecord(collection, remoteJson);
    detail.resolution = resolution;
    detail.reason = reason;
    return detail;
}

template<typename Data, typename Model, typename Decode, typename ValidateLocal>
ConflictResult resolveRecordConflict(const char* collection, const wxString& keyName,
    const Data& local, const std::pair<wxString, std::string>& remote,
    Model& model, Decode decode, ValidateLocal validateLocal, PocketBaseWriter& writer,
    const PocketBaseSyncOptions& options, std::vector<PocketBaseConflictDetail>& details,
    wxString& error,
    const wxString& uploadPayload = wxString(),
    const std::function<bool(const Data&, const rapidjson::Value&)>& representable = {})
{
    rapidjson::Document remoteRecord;
    remoteRecord.Parse(remote.second.c_str());
    if (remoteRecord.HasParseError() || !remoteRecord.IsObject() || !options.resolveConflict) {
        details.push_back(makeConflictDetail(wxString::FromUTF8(collection),
            wxString::Format("%lld", local.id().GetValue()), local.to_json(), remote.second,
            "Skipped", options.resolveConflict ? "The remote record could not be parsed."
                                               : "No conflict resolver is available."));
        return ConflictResult::Skipped;
    }

    const wxString payload = local.to_json();
    const auto choice = options.resolveConflict(wxString::FromUTF8(collection),
        wxString::Format("%lld", local.id().GetValue()), payload, prettyPocketBaseJson(remoteRecord));
    if (choice == PocketBaseConflictChoice::Skip) {
        details.push_back(makeConflictDetail(wxString::FromUTF8(collection),
            wxString::Format("%lld", local.id().GetValue()), payload, remote.second,
            "Skipped", "Skipped by the user."));
        return ConflictResult::Skipped;
    }

    const auto outcome = [&]() -> ConflictResult {
    Data replacement;
    if (choice == PocketBaseConflictChoice::Local) {
        if (!validateLocal(local)) {
            if (error.empty()) error = wxString::Format("The local %s record cannot be safely applied to PocketBase.", collection);
            return ConflictResult::Failed;
        }
    } else {
        if (!decode(remoteRecord, local.id(), replacement)) {
            if (error.empty()) error = wxString::Format("The remote %s record cannot be safely applied locally.", collection);
            return ConflictResult::Failed;
        }
        const auto json = replacement.to_json().utf8_string();
        rapidjson::Document roundTrip;
        roundTrip.Parse(json.data());
        if (roundTrip.HasParseError()
            || (representable ? !representable(replacement, remoteRecord)
                              : !PocketBaseRecordEqual(roundTrip, remoteRecord, false))) {
            error = wxString::Format("The remote %s record cannot be safely converted.", collection);
            return ConflictResult::Failed;
        }
    }

    std::string currentJson;
    if (!writer.get(collection, remote.first, currentJson, error))
        return ConflictResult::Failed;
    rapidjson::Document currentRemote;
    currentRemote.Parse(currentJson.c_str());
    const auto currentLocal = model.find_data_a(TableClause::WHERE<int64>(keyName, OP_EQ, local.id()));
    if (currentRemote.HasParseError() || currentRemote != remoteRecord
        || currentLocal.size() != 1 || !currentLocal.front().equals(&local)) {
        error = wxString::Format("%s changed while resolving the conflict. Sync again.", collection);
        return ConflictResult::Failed;
    }

    if (choice == PocketBaseConflictChoice::Local) {
        if (!writer.patch(collection, remote.first, uploadPayload.empty() ? payload : uploadPayload, error))
            return ConflictResult::Failed;
    } else {
        if (!model.update_data_n(replacement)) {
            error = wxString::Format("Could not update the local %s record.", collection);
            return ConflictResult::Failed;
        }
    }
    return ConflictResult::Resolved;
    }();

    details.push_back(makeConflictDetail(wxString::FromUTF8(collection),
        wxString::Format("%lld", local.id().GetValue()), payload, remote.second,
        outcome == ConflictResult::Resolved
            ? (choice == PocketBaseConflictChoice::Local ? "Resolved using local version"
                                                         : "Resolved using remote version")
            : "Failed",
        outcome == ConflictResult::Resolved
            ? wxString()
            : (error.empty() ? wxString("The selected version could not be applied.") : error)));
    return outcome;
}

template<typename Data, typename Model, typename Decode>
bool syncPortfolioCollection(const wxString& base, const wxString& token,
    const char* collection, const char* keyField, const std::vector<Data>& local,
    Model& model, Decode decode, PocketBaseSyncResult& result, wxString& error,
    const PocketBaseSyncOptions& options, bool resolveConflicts = false)
{
    std::map<long long, std::pair<wxString, std::string>> remote;
    if (!loadPocketBaseRecords(base, token, collection, keyField, remote, error, options))
        return false;
    std::set<int64> localIds;
    for (const auto& row : local) localIds.insert(row.id());
    for (const auto& [id, item] : remote) {
        if (localIds.count(id)) continue;
        rapidjson::Document record;
        record.Parse(item.second.c_str());
        Data row;
        if (!decode(record, id, row)) {
            ++result.conflicts;
            result.conflictDetails.push_back(makeConflictDetail(collection, wxString::Format("%lld", id),
                wxString(), item.second, "Unresolved", "The record could not be decoded."));
            continue;
        }
        if (resolveConflicts) {
            rapidjson::Document roundTrip;
            const auto payload = row.to_json().utf8_string();
            roundTrip.Parse(payload.data());
            if (roundTrip.HasParseError() || !PocketBaseRecordEqual(roundTrip, record, false)) {
                ++result.conflicts;
                result.conflictDetails.push_back(makeConflictDetail(collection, wxString::Format("%lld", id),
                    row.to_json(), item.second, "Unresolved",
                    "The record could not be represented locally without loss."));
                continue;
            }
        }
        if (model.import_data_n(row, id)) ++result.imported;
        else {
            ++result.conflicts;
            result.conflictDetails.push_back(makeConflictDetail(collection, wxString::Format("%lld", id),
                row.to_json(), item.second, "Unresolved", "The record could not be imported locally."));
        }
    }
    PocketBaseWriter writer(base, token, options);
    for (const auto& row : local) {
        const auto payload = row.to_json().utf8_string();
        rapidjson::Document localRecord;
        localRecord.Parse(payload.data());
        if (localRecord.HasParseError() || !localRecord.IsObject()) {
            ++result.conflicts;
            result.conflictDetails.push_back(makeConflictDetail(collection,
                wxString::Format("%lld", row.id().GetValue()), wxString(), wxString(), "Unresolved",
                "The local record could not be serialized."));
            continue;
        }
        const auto found = remote.find(row.id().GetValue());
        if (found != remote.end()) {
            rapidjson::Document remoteRecord;
            remoteRecord.Parse(found->second.second.c_str());
            if (!remoteRecord.HasParseError() && PocketBaseRecordEqual(localRecord, remoteRecord)) ++result.unchanged;
            else if (!resolveConflicts) {
                ++result.conflicts;
                result.conflictDetails.push_back(makeConflictDetail(collection,
                    wxString::Format("%lld", row.id().GetValue()), payload, found->second.second,
                    "Unresolved", "A conflict resolver is not available."));
            }
            else {
                const auto outcome = resolveRecordConflict(collection, wxString::FromUTF8(keyField),
                    row, found->second, model, decode, [](const Data&) { return true; }, writer, options,
                    result.conflictDetails, error);
                if (outcome == ConflictResult::Resolved) ++result.updated;
                else if (outcome == ConflictResult::Skipped) ++result.conflicts;
                else return false;
            }
            continue;
        }
        if (!writer.post(collection, wxString::FromUTF8(payload.data()), error))
            return false;
        ++result.created;
    }
    return true;
}
}

PocketBaseSyncResult PocketBaseSyncService::syncCurrencies(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult result;
    if (token.empty()) {
        result.message = "Sign in before uploading currencies.";
        return result;
    }
    auto currencies = CurrencyModel::instance().find_data_a();
    size_t created = 0, updated = 0, skipped = 0, conflicts = 0, imported = 0;
    bool failed = false;
    std::map<long long, std::pair<wxString, std::string>> remoteRecords;
    if (!loadPocketBaseRecords(base, token, "CURRENCYFORMATS_V1", "CURRENCYID", remoteRecords, result.message, options))
        return result;
    std::set<long long> localIds;
    for (const auto& currency : currencies) localIds.insert(currency.id().GetValue());
    for (const auto& [businessId, remote] : remoteRecords) {
        if (localIds.count(businessId)) continue;
        rapidjson::Document record;
        record.Parse(remote.second.c_str());
        if (record.HasParseError() || !record.IsObject()) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("CURRENCYFORMATS_V1",
                wxString::Format("%lld", businessId), wxString(), remote.second, "Unresolved",
                "The remote record could not be parsed."));
            continue;
        }
        CurrencyData currency;
        if (!decodeCurrency(record, businessId, currency)) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("CURRENCYFORMATS_V1",
                wxString::Format("%lld", businessId), wxString(), remote.second, "Unresolved",
                "The record could not be decoded."));
            continue;
        }
        if (CurrencyModel::instance().import_data_n(currency, businessId)) ++imported;
        else {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("CURRENCYFORMATS_V1",
                wxString::Format("%lld", businessId), currency.to_json(), remote.second, "Unresolved",
                "The record could not be imported locally."));
        }
    }
    PocketBaseWriter writer(base, token, options);
    for (const auto& currency : currencies) {
        if (failed) break;
        const wxString payload = currency.to_json();
        rapidjson::Document localRecord;
        const auto payloadUtf8 = payload.utf8_string();
        localRecord.Parse(payloadUtf8.data());
        const auto foundRecord = remoteRecords.find(currency.id().GetValue());
        const bool exists = foundRecord != remoteRecords.end();
        if (localRecord.HasParseError() || !localRecord.IsObject()) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("CURRENCYFORMATS_V1",
                wxString::Format("%lld", currency.id().GetValue()), wxString(),
                exists ? foundRecord->second.second : wxString(), "Unresolved",
                "The local record could not be serialized."));
            continue;
        }
        if (exists) {
            rapidjson::Document remoteRecord;
            remoteRecord.Parse(foundRecord->second.second.c_str());
            if (!remoteRecord.HasParseError() && PocketBaseRecordEqual(localRecord, remoteRecord)) {
                ++skipped;
                continue;
            }
            const auto currencyDetail = [&](const wxString& resolution, const wxString& reason) {
                result.conflictDetails.push_back(makeConflictDetail("CURRENCYFORMATS_V1",
                    wxString::Format("%lld", currency.id().GetValue()), payload, foundRecord->second.second,
                    resolution, reason));
            };
            if (remoteRecord.HasParseError() || !remoteRecord.IsObject() || !options.resolveConflict) {
                ++conflicts;
                currencyDetail("Skipped", options.resolveConflict ? "The remote record could not be parsed."
                                                                  : "No conflict resolver is available.");
                continue;
            }
            const auto choice = options.resolveConflict("CURRENCYFORMATS_V1",
                wxString::Format("%lld", currency.id().GetValue()), payload,
                prettyPocketBaseJson(remoteRecord));
            if (choice == PocketBaseConflictChoice::Skip) {
                ++conflicts;
                currencyDetail("Skipped", "Skipped by the user.");
                continue;
            }
            std::string currentJson;
            if (!writer.get("CURRENCYFORMATS_V1", foundRecord->second.first, currentJson, result.message)) {
                currencyDetail("Failed", result.message);
                failed = true;
                break;
            }
            rapidjson::Document currentRemote;
            currentRemote.Parse(currentJson.c_str());
            const auto currentLocal = CurrencyModel::instance().find_data_a(
                CurrencyCol::WHERE_CURRENCYID(OP_EQ, currency.id()));
            if (currentRemote.HasParseError() || currentRemote != remoteRecord
                || currentLocal.size() != 1 || !currentLocal.front().equals(&currency)) {
                result.message = "Currency changed while resolving the conflict. Sync again.";
                currencyDetail("Failed", result.message);
                failed = true;
                break;
            }
            if (choice == PocketBaseConflictChoice::Local) {
                if (!writer.patch("CURRENCYFORMATS_V1", foundRecord->second.first, payload, result.message)) {
                    currencyDetail("Failed", result.message);
                    failed = true;
                    break;
                }
            } else {
                CurrencyData replacement;
                if (!decodeCurrency(remoteRecord, currency.id(), replacement, true)) {
                    result.message = "The remote currency cannot be safely converted. The conflict was not resolved.";
                    currencyDetail("Failed", result.message);
                    failed = true;
                    break;
                }
                if (!CurrencyModel::instance().update_data_n(replacement)) {
                    result.message = "Could not update the local currency. The conflict was not resolved.";
                    currencyDetail("Failed", result.message);
                    failed = true;
                    break;
                }
            }
            currencyDetail(choice == PocketBaseConflictChoice::Local ? "Resolved using local version"
                                                                     : "Resolved using remote version", wxString());
            ++updated;
            continue;
        }
        if (!writer.post("CURRENCYFORMATS_V1", payload, result.message)) { failed = true; break; }
        ++created;
    }
    if (!failed) result.message = wxString::Format("Currency sync complete: %zu downloaded, %zu created, %zu updated, %zu unchanged, %zu conflicts.", imported, created, updated, skipped, conflicts);
    result.imported = imported;
    result.created = created;
    result.updated = updated;
    result.unchanged = skipped;
    result.conflicts = conflicts;
    result.ok = !failed;
    return result;
}


PocketBaseSyncResult PocketBaseSyncService::syncAccounts(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult result;
    if (token.empty()) {
        result.message = "Sign in before uploading accounts.";
        return result;
    }
    auto accounts = AccountModel::instance().find_data_a();
    size_t created = 0, updated = 0, skipped = 0, conflicts = 0, imported = 0;
    bool failed = false;
    std::map<long long, std::pair<wxString, std::string>> remoteRecords;
    if (!loadPocketBaseRecords(base, token, "ACCOUNTLIST_V1", "ACCOUNTID", remoteRecords, result.message, options))
        return result;
    std::set<long long> localAccountIds;
    for (const auto& account : accounts) localAccountIds.insert(account.id().GetValue());
    for (const auto& [businessId, remote] : remoteRecords) {
        if (localAccountIds.count(businessId)) continue;
        rapidjson::Document record;
        record.Parse(remote.second.c_str());
        if (record.HasParseError() || !record.IsObject()) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("ACCOUNTLIST_V1",
                wxString::Format("%lld", businessId), wxString(), remote.second, "Unresolved",
                "The remote record could not be parsed."));
            continue;
        }
        AccountData account;
        if (!decodeAccount(record, businessId, account)) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("ACCOUNTLIST_V1",
                wxString::Format("%lld", businessId), wxString(), remote.second, "Unresolved",
                "The record could not be decoded."));
            continue;
        }
        rapidjson::Document roundTrip;
        const auto json = account.to_json().utf8_string();
        roundTrip.Parse(json.data());
        if (roundTrip.HasParseError() || !PocketBaseRecordEqual(roundTrip, record, false)) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("ACCOUNTLIST_V1",
                wxString::Format("%lld", businessId), account.to_json(), remote.second, "Unresolved",
                "The record could not be represented locally without loss."));
            continue;
        }
        if (AccountModel::instance().import_data_n(account, businessId)) ++imported;
        else {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("ACCOUNTLIST_V1",
                wxString::Format("%lld", businessId), account.to_json(), remote.second, "Unresolved",
                "The record could not be imported locally."));
        }
    }
    PocketBaseWriter writer(base, token, options);
    const auto currencyMatches = [&](int64 currencyId) {
        std::map<long long, std::pair<wxString, std::string>> remoteCurrencies;
        if (!loadPocketBaseRecords(base, token, "CURRENCYFORMATS_V1", "CURRENCYID",
                remoteCurrencies, result.message, options,
                wxString::Format("CURRENCYID = %lld", currencyId.GetValue()))) return false;
        const auto localCurrencies = CurrencyModel::instance().find_data_a(
            CurrencyCol::WHERE_CURRENCYID(OP_EQ, currencyId));
        const auto found = remoteCurrencies.find(currencyId.GetValue());
        if (localCurrencies.size() == 1 && found != remoteCurrencies.end()) {
            rapidjson::Document localCurrency, remoteCurrency;
            const auto json = localCurrencies.front().to_json().utf8_string();
            localCurrency.Parse(json.data());
            remoteCurrency.Parse(found->second.second.c_str());
            if (!localCurrency.HasParseError() && !remoteCurrency.HasParseError()
                && PocketBaseRecordEqual(localCurrency, remoteCurrency)) return true;
        }
        result.message = "The account's currency is missing or differs between local and PocketBase. Sync currencies first.";
        return false;
    };
    for (const auto& account : accounts) {
        if (failed) break;
        const wxString payload = account.to_json();
        rapidjson::Document localRecord;
        const auto payloadUtf8 = payload.utf8_string();
        localRecord.Parse(payloadUtf8.data());
        const auto foundRecord = remoteRecords.find(account.id().GetValue());
        const bool exists = foundRecord != remoteRecords.end();
        if (localRecord.HasParseError() || !localRecord.IsObject()) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("ACCOUNTLIST_V1",
                wxString::Format("%lld", account.id().GetValue()), wxString(),
                exists ? foundRecord->second.second : wxString(), "Unresolved",
                "The local record could not be serialized."));
            continue;
        }
        if (exists) {
            rapidjson::Document remoteRecord;
            remoteRecord.Parse(foundRecord->second.second.c_str());
            if (!remoteRecord.HasParseError() && PocketBaseRecordEqual(localRecord, remoteRecord)) {
                ++skipped;
                continue;
            }
            const auto outcome = resolveRecordConflict("ACCOUNTLIST_V1", AccountCol::NAME_ACCOUNTID,
                account, foundRecord->second, AccountModel::instance(),
                [&currencyMatches](const rapidjson::Value& record, int64 id, AccountData& replacement) {
                    return decodeAccount(record, id, replacement) && currencyMatches(replacement.m_currency_id);
                },
                [&currencyMatches](const AccountData& local) { return currencyMatches(local.m_currency_id); },
                writer, options, result.conflictDetails, result.message);
            if (outcome == ConflictResult::Resolved) ++updated;
            else if (outcome == ConflictResult::Skipped) ++conflicts;
            else { failed = true; break; }
            continue;
        }
        if (!writer.post("ACCOUNTLIST_V1", payload, result.message)) { failed = true; break; }
        ++created;
    }
    if (!failed) result.message = wxString::Format("Account sync complete: %zu downloaded, %zu created, %zu updated, %zu unchanged, %zu conflicts.", imported, created, updated, skipped, conflicts);
    result.imported = imported;
    result.created = created;
    result.updated = updated;
    result.unchanged = skipped;
    result.conflicts = conflicts;
    result.ok = !failed;
    return result;
}


PocketBaseSyncResult PocketBaseSyncService::syncCategories(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult result;
    if (token.empty()) {
        result.message = "Sign in before uploading categories.";
        return result;
    }
    auto categories = CategoryModel::instance().find_data_a();
    size_t created = 0, updated = 0, skipped = 0, conflicts = 0, imported = 0;
    bool failed = false;
    std::map<long long, std::pair<wxString, std::string>> remoteRecords;
    if (!loadPocketBaseRecords(base, token, "CATEGORY_V1", "CATEGID", remoteRecords, result.message, options))
        return result;
    const auto parentsMatch = [&remoteRecords](int64 id) {
        std::set<int64> visited;
        while (id > 0) {
            if (!visited.insert(id).second) return false;
            const auto local = CategoryModel::instance().find_data_a(CategoryCol::WHERE_CATEGID(OP_EQ, id));
            const auto remote = remoteRecords.find(id.GetValue());
            if (local.size() != 1 || remote == remoteRecords.end()) return false;
            rapidjson::Document left, right;
            const auto payload = local.front().to_json().utf8_string();
            left.Parse(payload.data());
            right.Parse(remote->second.second.c_str());
            if (left.HasParseError() || right.HasParseError() || !PocketBaseRecordEqual(left, right)) return false;
            id = local.front().m_parent_id_n;
        }
        return true;
    };
    std::set<long long> localIds;
    for (const auto& category : categories) localIds.insert(category.id().GetValue());
    for (const auto& [businessId, remote] : remoteRecords) {
        if (localIds.count(businessId)) continue;
        rapidjson::Document record;
        record.Parse(remote.second.c_str());
        if (record.HasParseError() || !record.IsObject()) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("CATEGORY_V1",
                wxString::Format("%lld", businessId), wxString(), remote.second, "Unresolved",
                "The remote record could not be parsed."));
            continue;
        }
        CategoryData category;
        category.id(businessId);
        category.m_name = record.HasMember("CATEGNAME") && record["CATEGNAME"].IsString()
            ? wxString::FromUTF8(record["CATEGNAME"].GetString()) : wxString();
        category.m_active = !record.HasMember("ACTIVE") || !record["ACTIVE"].IsNumber() || record["ACTIVE"].GetInt() != 0;
        category.m_parent_id_n = record.HasMember("PARENTID") && record["PARENTID"].IsInt64() ? int64(record["PARENTID"].GetInt64()) : int64(-1);
        if (!parentsMatch(category.m_parent_id_n)) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("CATEGORY_V1",
                wxString::Format("%lld", businessId), wxString(), remote.second, "Unresolved",
                "The parent category is missing locally. Sync categories again."));
            continue;
        }
        if (CategoryModel::instance().import_data_n(category, businessId)) ++imported;
        else {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("CATEGORY_V1",
                wxString::Format("%lld", businessId), category.to_json(), remote.second, "Unresolved",
                "The record could not be imported locally."));
        }
    }
    PocketBaseWriter writer(base, token, options);
    for (const auto& category : categories) {
        if (failed) break;
        const wxString payload = category.to_json();
        rapidjson::Document localRecord;
        const auto payloadUtf8 = payload.utf8_string();
        localRecord.Parse(payloadUtf8.data());
        const auto foundRecord = remoteRecords.find(category.id().GetValue());
        const bool exists = foundRecord != remoteRecords.end();
        if (localRecord.HasParseError() || !localRecord.IsObject()) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("CATEGORY_V1",
                wxString::Format("%lld", category.id().GetValue()), wxString(),
                exists ? foundRecord->second.second : wxString(), "Unresolved",
                "The local record could not be serialized."));
            continue;
        }
        if (exists) {
            rapidjson::Document remoteRecord;
            remoteRecord.Parse(foundRecord->second.second.c_str());
            if (!remoteRecord.HasParseError() && PocketBaseRecordEqual(localRecord, remoteRecord)) {
                ++skipped;
                continue;
            }
            const auto outcome = resolveRecordConflict("CATEGORY_V1", CategoryCol::NAME_CATEGID,
                category, foundRecord->second, CategoryModel::instance(),
                [&parentsMatch](const rapidjson::Value& record, int64 id, CategoryData& replacement) {
                    replacement.id(id);
                    replacement.m_name = pocketBaseString(record, "CATEGNAME");
                    replacement.m_active = pocketBaseInteger(record, "ACTIVE", 1) != 0;
                    replacement.m_parent_id_n = pocketBaseInteger(record, "PARENTID");
                    if (replacement.m_name.empty() || !parentsMatch(replacement.m_parent_id_n)) return false;
                    std::map<int64, int64> parents;
                    for (const auto& item : CategoryModel::instance().find_data_a())
                        parents.emplace(item.id(), item.m_parent_id_n);
                    std::set<int64> visited;
                    int64 parent = replacement.m_parent_id_n;
                    while (parent > 0) {
                        if (parent == id || !visited.insert(parent).second) return false;
                        const auto found = parents.find(parent);
                        if (found == parents.end()) return false;
                        parent = found->second;
                    }
                    return true;
                },
                [&remoteRecords, &parentsMatch](const CategoryData& replacement) {
                    if (!parentsMatch(replacement.m_parent_id_n)) return false;
                    std::set<int64> visited;
                    int64 parent = replacement.m_parent_id_n;
                    while (parent > 0) {
                        if (parent == replacement.id() || !visited.insert(parent).second) return false;
                        const auto found = remoteRecords.find(parent.GetValue());
                        if (found == remoteRecords.end()) return false;
                        rapidjson::Document record;
                        record.Parse(found->second.second.c_str());
                        if (record.HasParseError() || !record.IsObject()
                            || !record.HasMember("PARENTID") || !record["PARENTID"].IsInt64()) return false;
                        parent = record["PARENTID"].GetInt64();
                    }
                    return true;
                }, writer, options, result.conflictDetails, result.message);
            if (outcome == ConflictResult::Resolved) {
                ++updated;
                std::string currentJson;
                if (!writer.get("CATEGORY_V1", foundRecord->second.first, currentJson, result.message)) {
                    failed = true;
                    break;
                }
                foundRecord->second.second = std::move(currentJson);
            }
            else if (outcome == ConflictResult::Skipped) ++conflicts;
            else { failed = true; break; }
            continue;
        }
        if (!parentsMatch(category.m_parent_id_n)) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("CATEGORY_V1",
                wxString::Format("%lld", category.id().GetValue()), payload, wxString(), "Unresolved",
                "The parent category is missing locally. Sync categories again."));
            continue;
        }
        if (!writer.post("CATEGORY_V1", payload, result.message)) { failed = true; break; }
        ++created;
        remoteRecords.emplace(category.id().GetValue(), std::make_pair(wxString(), std::string(payloadUtf8.data())));
    }
    if (!failed) result.message = wxString::Format("Category sync complete: %zu downloaded, %zu created, %zu updated, %zu unchanged, %zu conflicts.", imported, created, updated, skipped, conflicts);
    result.imported = imported;
    result.created = created;
    result.updated = updated;
    result.unchanged = skipped;
    result.conflicts = conflicts;
    result.ok = !failed;
    return result;
}


PocketBaseSyncResult PocketBaseSyncService::syncPayees(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult result;
    if (token.empty()) {
        result.message = "Sign in before uploading payees.";
        return result;
    }
    auto payees = PayeeModel::instance().find_data_a();
    size_t created = 0, updated = 0, skipped = 0, conflicts = 0, imported = 0;
    bool failed = false;
    std::map<long long, std::pair<wxString, std::string>> remoteRecords;
    if (!loadPocketBaseRecords(base, token, "PAYEE_V1", "PAYEEID", remoteRecords, result.message, options))
        return result;
    std::set<long long> localIds;
    for (const auto& payee : payees) localIds.insert(payee.id().GetValue());
    for (const auto& [businessId, remote] : remoteRecords) {
        if (localIds.count(businessId)) continue;
        rapidjson::Document record;
        record.Parse(remote.second.c_str());
        if (record.HasParseError() || !record.IsObject()) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("PAYEE_V1",
                wxString::Format("%lld", businessId), wxString(), remote.second, "Unresolved",
                "The remote record could not be parsed."));
            continue;
        }
        PayeeData payee;
        payee.id(businessId);
        payee.m_name = record.HasMember("PAYEENAME") && record["PAYEENAME"].IsString() ? wxString::FromUTF8(record["PAYEENAME"].GetString()) : wxString();
        payee.m_number = record.HasMember("NUMBER") && record["NUMBER"].IsString() ? wxString::FromUTF8(record["NUMBER"].GetString()) : wxString();
        payee.m_website = record.HasMember("WEBSITE") && record["WEBSITE"].IsString() ? wxString::FromUTF8(record["WEBSITE"].GetString()) : wxString();
        payee.m_notes = record.HasMember("NOTES") && record["NOTES"].IsString() ? wxString::FromUTF8(record["NOTES"].GetString()) : wxString();
        payee.m_pattern = record.HasMember("PATTERN") && record["PATTERN"].IsString() ? wxString::FromUTF8(record["PATTERN"].GetString()) : wxString();
        payee.m_active = !record.HasMember("ACTIVE") || !record["ACTIVE"].IsNumber() || record["ACTIVE"].GetInt() != 0;
        payee.m_category_id_n = record.HasMember("CATEGID") && record["CATEGID"].IsInt64() ? int64(record["CATEGID"].GetInt64()) : int64(-1);
        if (payee.m_category_id_n > 0 && !CategoryModel::instance().get_idN_data_n(payee.m_category_id_n)) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("PAYEE_V1",
                wxString::Format("%lld", businessId), wxString(), remote.second, "Unresolved",
                "The payee's category is missing locally. Sync categories first."));
            continue;
        }
        if (PayeeModel::instance().import_data_n(payee, businessId)) ++imported;
        else {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("PAYEE_V1",
                wxString::Format("%lld", businessId), payee.to_json(), remote.second, "Unresolved",
                "The record could not be imported locally."));
        }
    }
    PocketBaseWriter writer(base, token, options);
    for (const auto& payee : payees) {
        if (failed) break;
        const wxString payload = payee.to_json();
        rapidjson::Document localRecord;
        const auto payloadUtf8 = payload.utf8_string();
        localRecord.Parse(payloadUtf8.data());
        const auto foundRecord = remoteRecords.find(payee.id().GetValue());
        const bool exists = foundRecord != remoteRecords.end();
        if (localRecord.HasParseError() || !localRecord.IsObject()) {
            ++conflicts;
            result.conflictDetails.push_back(makeConflictDetail("PAYEE_V1",
                wxString::Format("%lld", payee.id().GetValue()), wxString(),
                exists ? foundRecord->second.second : wxString(), "Unresolved",
                "The local record could not be serialized."));
            continue;
        }
        if (exists) {
            rapidjson::Document remoteRecord;
            remoteRecord.Parse(foundRecord->second.second.c_str());
            if (!remoteRecord.HasParseError() && PocketBaseRecordEqual(localRecord, remoteRecord)) {
                ++skipped;
                continue;
            }
            const auto outcome = resolveRecordConflict("PAYEE_V1", PayeeCol::NAME_PAYEEID,
                payee, foundRecord->second, PayeeModel::instance(),
                [](const rapidjson::Value& record, int64 id, PayeeData& replacement) {
                    replacement.id(id);
                    replacement.m_name = pocketBaseString(record, "PAYEENAME");
                    replacement.m_number = pocketBaseString(record, "NUMBER");
                    replacement.m_website = pocketBaseString(record, "WEBSITE");
                    replacement.m_notes = pocketBaseString(record, "NOTES");
                    replacement.m_pattern = pocketBaseString(record, "PATTERN");
                    replacement.m_active = pocketBaseInteger(record, "ACTIVE", 1) != 0;
                    replacement.m_category_id_n = pocketBaseInteger(record, "CATEGID");
                    return !replacement.m_name.empty()
                        && (replacement.m_category_id_n <= 0
                            || !CategoryModel::instance().find_data_a(
                                CategoryCol::WHERE_CATEGID(OP_EQ, replacement.m_category_id_n)).empty());
                },
                [](const PayeeData&) { return true; }, writer, options, result.conflictDetails, result.message);
            if (outcome == ConflictResult::Resolved) ++updated;
            else if (outcome == ConflictResult::Skipped) ++conflicts;
            else { failed = true; break; }
            continue;
        }
        if (!writer.post("PAYEE_V1", payload, result.message)) { failed = true; break; }
        ++created;
    }
    if (!failed) result.message = wxString::Format("Payee sync complete: %zu downloaded, %zu created, %zu updated, %zu unchanged, %zu conflicts.", imported, created, updated, skipped, conflicts);
    result.imported = imported;
    result.created = created;
    result.updated = updated;
    result.unchanged = skipped;
    result.conflicts = conflicts;
    result.ok = !failed;
    return result;
}

PocketBaseSyncResult PocketBaseSyncService::syncAssets(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult result;
    if (token.empty()) {
        result.message = "Sign in before syncing assets.";
        return result;
    }
    const auto local = AssetModel::instance().find_data_a();
    std::map<int64, std::pair<wxString, std::string>> remote;
    std::vector<std::string> records;
    wxString error;
    if (!fetchPocketBaseCollection(base, token, "ASSETS_V1", records, error, options)) {
        result.message = error;
        return result;
    }
    for (const auto& json : records) {
        rapidjson::Document record;
        record.Parse(json.c_str());
        if (record.HasParseError() || !record.IsObject() || !record.HasMember("id")
            || !record["id"].IsString() || pocketBaseInteger(record, "ASSETID") <= 0) {
            result.message = "PocketBase returned an invalid ASSETS_V1 record.";
            return result;
        }
        rapidjson::StringBuffer copy;
        rapidjson::Writer<rapidjson::StringBuffer> writer(copy);
        record.Accept(writer);
        if (!remote.emplace(pocketBaseInteger(record, "ASSETID"),
                std::make_pair(wxString::FromUTF8(record["id"].GetString()),
                    std::string(copy.GetString(), copy.GetSize()))).second) {
            result.message = "PocketBase contains duplicate ASSETID keys in ASSETS_V1.";
            return result;
        }
    }
    std::set<int64> localIds, currencies;
    for (const auto& item : local) localIds.insert(item.m_id);
    for (const auto& currency : CurrencyModel::instance().find_data_a()) currencies.insert(currency.m_id);
    for (const auto& [id, value] : remote) {
        if (localIds.count(id)) continue;
        rapidjson::Document record;
        record.Parse(value.second.c_str());
        AssetData asset;
        asset.m_id = id;
        asset.m_name = pocketBaseString(record, "ASSETNAME");
        asset.m_type = AssetType(pocketBaseString(record, "ASSETTYPE"));
        asset.m_status = AssetStatus(pocketBaseString(record, "ASSETSTATUS"));
        asset.m_change = AssetChange(pocketBaseString(record, "VALUECHANGE"));
        asset.m_change_mode = AssetChangeMode(pocketBaseString(record, "VALUECHANGEMODE"));
        asset.m_notes = pocketBaseString(record, "NOTES");
        const auto startDate = pocketBaseString(record, "STARTDATE");
        wxDateTime parsedDate;
        if (asset.m_name.empty() || !parsedDate.ParseISODate(startDate.BeforeFirst('T'))) {
            ++result.conflicts;
            continue;
        }
        asset.m_start_date = mmDate(startDate);
        const int64 currencyId = pocketBaseInteger(record, "CURRENCYID", -1);
        asset.m_currency_id_n = currencyId > 0 ? currencyId : -1;
        if (asset.m_currency_id_n > 0 && !currencies.count(asset.m_currency_id_n)) {
            ++result.conflicts;
            continue;
        }
        asset.m_value = record.HasMember("VALUE") && record["VALUE"].IsNumber() ? record["VALUE"].GetDouble() : 0.0;
        asset.m_change_rate = record.HasMember("VALUECHANGERATE") && record["VALUECHANGERATE"].IsNumber() ? record["VALUECHANGERATE"].GetDouble() : 0.0;
        if (AssetModel::instance().import_data_n(asset, id)) ++result.imported;
        else ++result.conflicts;
    }
    bool failed = false;
    PocketBaseWriter writer(base, token, options);
    for (const auto& asset : local) {
        const auto found = remote.find(asset.m_id);
        const wxString payload = asset.to_json();
        const auto body = payload.utf8_string();
        rapidjson::Document localRecord;
        localRecord.Parse(body.data());
        if (localRecord.HasParseError() || !localRecord.IsObject()) { ++result.conflicts; continue; }
        if (found != remote.end()) {
            rapidjson::Document remoteRecord;
            remoteRecord.Parse(found->second.second.c_str());
            if (!remoteRecord.HasParseError() && PocketBaseRecordEqual(localRecord, remoteRecord)) ++result.unchanged;
            else ++result.conflicts;
            continue;
        }
        if (!writer.post("ASSETS_V1", payload, result.message)) {
            failed = true;
            break;
        }
        ++result.created;
    }
    if (!failed) result.message = wxString::Format("Asset sync complete: %zu downloaded, %zu created, %zu unchanged, %zu conflicts.",
        result.imported, result.created, result.unchanged, result.conflicts);
    result.ok = !failed;
    return result;
}

PocketBaseSyncResult PocketBaseSyncService::syncStocks(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult result;
    if (token.empty()) { result.message = "Sign in before syncing stocks."; return result; }
    wxString error;
    std::set<int64> accountIds;
    for (const auto& account : AccountModel::instance().find_data_a()) accountIds.insert(account.m_id);
    auto local = StockModel::instance().find_data_a();
    const bool ok = syncPortfolioCollection(base, token, "STOCK_V1", "STOCKID", local,
        StockModel::instance(), [&accountIds](const rapidjson::Value& record, int64 id, StockData& stock) {
            stock.m_id = id;
            stock.m_account_id_n = pocketBaseInteger(record, "HELDAT", -1);
            if (stock.m_account_id_n > 0 && !accountIds.count(stock.m_account_id_n)) return false;
            stock.m_name = pocketBaseString(record, "STOCKNAME");
            stock.m_symbol = pocketBaseString(record, "SYMBOL");
            stock.m_notes = pocketBaseString(record, "NOTES");
            const auto date = pocketBaseString(record, "PURCHASEDATE");
            wxDateTime parsed;
            if (stock.m_name.empty() || !parsed.ParseISODate(date.BeforeFirst('T'))) return false;
            stock.m_purchase_date = mmDate(date);
            stock.m_num_shares = record.HasMember("NUMSHARES") && record["NUMSHARES"].IsNumber() ? record["NUMSHARES"].GetDouble() : 0.0;
            stock.m_purchase_price = record.HasMember("PURCHASEPRICE") && record["PURCHASEPRICE"].IsNumber() ? record["PURCHASEPRICE"].GetDouble() : 0.0;
            stock.m_current_price = record.HasMember("CURRENTPRICE") && record["CURRENTPRICE"].IsNumber() ? record["CURRENTPRICE"].GetDouble() : 0.0;
            stock.m_purchase_value = record.HasMember("VALUE") && record["VALUE"].IsNumber() ? record["VALUE"].GetDouble() : 0.0;
            stock.m_commission = record.HasMember("COMMISSION") && record["COMMISSION"].IsNumber() ? record["COMMISSION"].GetDouble() : 0.0;
            return true;
        }, result, error, options);
    result.ok = ok;
    if (ok) result.message = wxString::Format("Stock sync complete: %zu downloaded, %zu created, %zu unchanged, %zu conflicts.", result.imported, result.created, result.unchanged, result.conflicts);
    else result.message = error;
    return result;
}

PocketBaseSyncResult PocketBaseSyncService::syncStockHistory(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult result;
    if (token.empty()) { result.message = "Sign in before syncing stock price history."; return result; }
    wxString error;
    auto local = StockHistoryModel::instance().find_data_a();
    const bool ok = syncPortfolioCollection(base, token, "STOCKHISTORY_V1", "HISTID", local,
        StockHistoryModel::instance(), [](const rapidjson::Value& record, int64 id, StockHistoryData& history) {
            history.m_id = id;
            history.m_symbol = pocketBaseString(record, "SYMBOL");
            const auto date = pocketBaseString(record, "DATE");
            wxDateTime parsed;
            if (history.m_symbol.empty() || date.length() != 10
                || !parsed.ParseISODate(date) || parsed.FormatISODate() != date
                || !record.HasMember("VALUE") || !record["VALUE"].IsNumber()) return false;
            history.m_date = mmDate(date);
            history.m_price = record["VALUE"].GetDouble();
            history.m_update_type = UpdateType::from_code(
                static_cast<int>(pocketBaseInteger(record, "UPDTYPE", 0).GetValue()));
            return true;
        }, result, error, options, true);
    result.ok = ok;
    if (ok) result.message = wxString::Format("Stock price history sync complete: %zu downloaded, %zu created, %zu updated, %zu unchanged, %zu conflicts.", result.imported, result.created, result.updated, result.unchanged, result.conflicts);
    else result.message = error;
    return result;
}

namespace {
struct RemoteSplit
{
    TrxSplitData data;
    wxString recordId;
    std::string json;
};

using SplitRows = std::map<int64, TrxSplitData>;
using RemoteSplitRows = std::map<int64, RemoteSplit>;

bool decodeSplit(const rapidjson::Value& record, TrxSplitData& split)
{
    if (!record.IsObject() || !record.HasMember("SPLITTRANSID") || !record["SPLITTRANSID"].IsInt64()
        || !record.HasMember("TRANSID") || !record["TRANSID"].IsInt64()
        || !record.HasMember("CATEGID") || !record["CATEGID"].IsInt64()
        || !record.HasMember("SPLITTRANSAMOUNT") || !record["SPLITTRANSAMOUNT"].IsNumber()
        || !record.HasMember("NOTES") || !record["NOTES"].IsString()) return false;
    split.m_id = record["SPLITTRANSID"].GetInt64();
    split.m_trx_id = record["TRANSID"].GetInt64();
    split.m_category_id = record["CATEGID"].GetInt64();
    split.m_amount = record["SPLITTRANSAMOUNT"].GetDouble();
    split.m_notes = pocketBaseString(record, "NOTES");
    return split.m_id > 0 && split.m_trx_id > 0 && split.m_category_id > 0
        && std::isfinite(split.m_amount);
}

bool splitTotalMatches(const TrxData& transaction, const SplitRows& splits)
{
    if (splits.empty()) return true;
    double total = 0.0;
    double magnitude = 0.0;
    for (const auto& entry : splits) {
        total += entry.second.m_amount;
        magnitude += std::abs(entry.second.m_amount);
    }
    return std::isfinite(total) && std::isfinite(magnitude) && std::isfinite(transaction.m_amount)
        && std::abs(total - transaction.m_amount)
            <= 1e-8 + std::numeric_limits<double>::epsilon()
                * static_cast<double>(splits.size() + 1) * magnitude;
}

bool addBatchRequest(rapidjson::Document& batch, const char* method, const char* collection,
    const wxString& id, const wxString& body, wxString& error)
{
    for (const auto ch : id) {
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')
            || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) {
            error = "PocketBase returned an invalid record ID.";
            return false;
        }
    }
    auto& allocator = batch.GetAllocator();
    rapidjson::Value request(rapidjson::kObjectType);
    request.AddMember("method", rapidjson::Value(method, allocator), allocator);
    wxString path = wxString::Format("/api/collections/%s/records", collection);
    if (!id.empty()) path += "/" + id;
    const auto pathUtf8 = path.utf8_string();
    request.AddMember("url", rapidjson::Value(pathUtf8.data(), allocator), allocator);
    if (!body.empty()) {
        rapidjson::Document value;
        const auto text = body.utf8_string();
        value.Parse(text.data());
        if (value.HasParseError() || !value.IsObject()) {
            error = "Could not serialize split transaction batch.";
            return false;
        }
        rapidjson::Value copy;
        copy.CopyFrom(value, allocator);
        request.AddMember("body", copy, allocator);
    }
    batch["requests"].PushBack(request, allocator);
    return true;
}

PocketBaseSyncResult syncTransactionsImpl(const wxString& base, const wxString& token,
    bool includeInvestmentTransactions, const PocketBaseSyncOptions& options,
    size_t* knownCommissionSkips = nullptr);

PocketBaseSyncResult syncInvestmentTransactionLinks(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult result;
    wxString error;
    std::set<int64> transactionIds, assetIds, stockIds;
    for (const auto& row : TrxModel::instance().find_data_a()) transactionIds.insert(row.m_id);
    for (const auto& row : AssetModel::instance().find_data_a()) assetIds.insert(row.m_id);
    for (const auto& row : StockModel::instance().find_data_a()) stockIds.insert(row.m_id);
    const auto local = TrxLinkModel::instance().find_data_a();
    const bool ok = syncPortfolioCollection(base, token, "TRANSLINK_V1", "TRANSLINKID", local,
        TrxLinkModel::instance(), [&transactionIds, &assetIds, &stockIds](const rapidjson::Value& record, int64 id, TrxLinkData& link) {
            link.m_id = id;
            link.m_trx_id = pocketBaseInteger(record, "CHECKINGACCOUNTID");
            link.m_ref_type = RefTypeN(pocketBaseString(record, "LINKTYPE"));
            link.m_ref_id = pocketBaseInteger(record, "LINKRECORDID");
            const bool validRef = (link.m_ref_type.id_n() == RefTypeN::e_asset && assetIds.count(link.m_ref_id))
                || (link.m_ref_type.id_n() == RefTypeN::e_stock && stockIds.count(link.m_ref_id));
            return transactionIds.count(link.m_trx_id) && validRef;
        }, result, error, options);
    result.ok = ok;
    if (ok) result.message = wxString::Format("Investment transaction links synced: %zu downloaded, %zu created, %zu unchanged, %zu conflicts.", result.imported, result.created, result.unchanged, result.conflicts);
    else result.message = error;
    return result;
}

PocketBaseSyncResult syncInvestmentShareDetails(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult result;
    wxString error;
    std::set<int64> transactionIds;
    for (const auto& row : TrxModel::instance().find_data_a()) transactionIds.insert(row.m_id);
    const auto local = TrxShareModel::instance().find_data_a();
    const bool ok = syncPortfolioCollection(base, token, "SHAREINFO_V1", "SHAREINFOID", local,
        TrxShareModel::instance(), [&transactionIds](const rapidjson::Value& record, int64 id, TrxShareData& share) {
            share.m_id = id;
            share.m_trx_id = pocketBaseInteger(record, "CHECKINGACCOUNTID");
            if (!transactionIds.count(share.m_trx_id)) return false;
            share.m_number = record.HasMember("SHARENUMBER") && record["SHARENUMBER"].IsNumber() ? record["SHARENUMBER"].GetDouble() : 0.0;
            share.m_price = record.HasMember("SHAREPRICE") && record["SHAREPRICE"].IsNumber() ? record["SHAREPRICE"].GetDouble() : 0.0;
            share.m_commission = record.HasMember("SHARECOMMISSION") && record["SHARECOMMISSION"].IsNumber() ? record["SHARECOMMISSION"].GetDouble() : 0.0;
            share.m_lot = pocketBaseString(record, "SHARELOT");
            return true;
        }, result, error, options);
    result.ok = ok;
    if (ok) result.message = wxString::Format("Investment share details synced: %zu downloaded, %zu created, %zu unchanged, %zu conflicts.", result.imported, result.created, result.unchanged, result.conflicts);
    else result.message = error;
    return result;
}
}

PocketBaseSyncResult PocketBaseSyncService::syncInvestments(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncResult total;
    if (token.empty()) { total.message = "Sign in before syncing investments."; return total; }
    wxString blockedSteps, unresolvedSteps;
    const auto runStep = [&](const char* name, bool ready, auto sync, bool& clean) {
        clean = false;
        if (!ready) {
            if (!blockedSteps.empty()) blockedSteps += ", ";
            blockedSteps += wxString::FromUTF8(name);
            return true;
        }
        const auto result = sync(base, token, options);
        total.imported += result.imported;
        total.created += result.created;
        total.updated += result.updated;
        total.unchanged += result.unchanged;
        total.skipped += result.skipped;
        total.conflicts += result.conflicts;
        total.conflictDetails.insert(total.conflictDetails.end(),
            result.conflictDetails.begin(), result.conflictDetails.end());
        if (!result.ok) {
            total.message = wxString::Format("Investment sync stopped at %s: %s", name, result.message);
            return false;
        }
        if (result.conflicts || result.skipped) {
            if (!unresolvedSteps.empty()) unresolvedSteps += "\n";
            unresolvedSteps += wxString::Format("%s: %s", name, result.message);
        }
        clean = result.conflicts == 0 && result.skipped == 0;
        return true;
    };
    bool currencies, accounts, categories, payees, assets, stocks, history, transactions, links, shares;
    size_t commissionSkips = 0;
    bool onlyCommissionSkips = false;
    if (!runStep("currencies", true, &PocketBaseSyncService::syncCurrencies, currencies)
        || !runStep("accounts", currencies, &PocketBaseSyncService::syncAccounts, accounts)
        || !runStep("categories", true, &PocketBaseSyncService::syncCategories, categories)
        || !runStep("payees", categories, &PocketBaseSyncService::syncPayees, payees)
        || !runStep("assets", currencies, &PocketBaseSyncService::syncAssets, assets)
        || !runStep("stocks", accounts, &PocketBaseSyncService::syncStocks, stocks)
        || !runStep("stock price history", true, &PocketBaseSyncService::syncStockHistory, history)
        || !runStep("investment transactions", accounts && categories && payees && assets && stocks,
            [&](const wxString& instance, const wxString& auth, const PocketBaseSyncOptions& opts) {
                const auto txnResult = syncTransactionsImpl(instance, auth, true, opts, &commissionSkips);
                // Known share-commission skips are intentional and permanent; they must not
                // block dependent steps. Any conflict, transport failure, or other skip still does.
                onlyCommissionSkips = txnResult.ok && txnResult.conflicts == 0
                    && commissionSkips > 0 && commissionSkips == txnResult.skipped;
                return txnResult;
            }, transactions)
        || !runStep("investment transaction links", transactions || onlyCommissionSkips, &syncInvestmentTransactionLinks, links)
        || !runStep("investment share details", links, &syncInvestmentShareDetails, shares))
        return total;
    total.ok = true;
    total.message = wxString::Format("Investment sync finished: %zu downloaded, %zu created, %zu updated, %zu unchanged, %zu skipped, %zu conflicts.", total.imported, total.created, total.updated, total.unchanged, total.skipped, total.conflicts);
    if (!unresolvedSteps.empty())
        total.message += "\nUnresolved records:\n" + unresolvedSteps;
    if (onlyCommissionSkips)
        total.message += "\nKnown share-commission records were intentionally skipped; dependent investment steps were still run.";
    if (!blockedSteps.empty())
        total.message += "\nDependent steps not run: " + blockedSteps + ". Review earlier conflicts or skipped records before syncing again.";
    return total;
}

namespace {
PocketBaseSyncResult syncTransactionsImpl(const wxString& base, const wxString& token,
    bool includeInvestmentTransactions, const PocketBaseSyncOptions& options,
    size_t* knownCommissionSkips)
{
    PocketBaseSyncResult result;
    if (token.empty()) {
        result.message = "Sign in before syncing transactions.";
        return result;
    }

    auto transactions = TrxModel::instance().find_data_a();
    std::set<int64> localIds, localAccounts, localCategories, localPayees;
    std::set<int64> localUnsupported, localLinked, localEligibleInvestment, localInvalidLinks;
    std::set<int64> localStocksLinked, localShares, localShareIds;
    std::map<int64, int64> localShareTransactions;
    std::map<int64, SplitRows> localSplitGroups;
    std::map<int64, int64> localSplitOwners;
    for (const auto& transaction : transactions) localIds.insert(transaction.m_id);
    for (const auto& account : AccountModel::instance().find_data_a()) localAccounts.insert(account.m_id);
    for (const auto& category : CategoryModel::instance().find_data_a()) localCategories.insert(category.m_id);
    for (const auto& payee : PayeeModel::instance().find_data_a()) localPayees.insert(payee.m_id);
    for (const auto& split : TrxSplitModel::instance().find_data_a()) {
        localUnsupported.insert(split.m_trx_id);
        localSplitGroups[split.m_trx_id].emplace(split.id(), split);
        localSplitOwners.emplace(split.id(), split.m_trx_id);
    }
    std::set<int64> localAssetIds, localStockIds;
    for (const auto& asset : AssetModel::instance().find_data_a()) localAssetIds.insert(asset.m_id);
    for (const auto& stock : StockModel::instance().find_data_a()) localStockIds.insert(stock.m_id);
    for (const auto& link : TrxLinkModel::instance().find_data_a()) {
        localLinked.insert(link.m_trx_id);
        if ((link.m_ref_type.id_n() == RefTypeN::e_asset && localAssetIds.count(link.m_ref_id))
            || (link.m_ref_type.id_n() == RefTypeN::e_stock && localStockIds.count(link.m_ref_id))) {
            localEligibleInvestment.insert(link.m_trx_id);
            if (link.m_ref_type.id_n() == RefTypeN::e_stock) localStocksLinked.insert(link.m_trx_id);
        } else localInvalidLinks.insert(link.m_trx_id);
    }
    for (const auto& share : TrxShareModel::instance().find_data_a()) {
        localShares.insert(share.m_trx_id);
        localShareIds.insert(share.id());
        localShareTransactions.emplace(share.id(), share.m_trx_id);
    }
    for (const auto& id : localLinked) {
        if (!includeInvestmentTransactions || localInvalidLinks.count(id) || !localEligibleInvestment.count(id)
            || (localStocksLinked.count(id) && !localShares.count(id))) localUnsupported.insert(id);
    }
    for (const auto& id : localShares) {
        if (!includeInvestmentTransactions || !localEligibleInvestment.count(id)) localUnsupported.insert(id);
    }

    std::vector<std::string> transactionRecords, splitRecords, linkRecords, shareRecords;
    wxString error;
    for (const auto& [collection, records] : std::vector<std::pair<const char*, std::vector<std::string>*>>{
        {"CHECKINGACCOUNT_V1", &transactionRecords}, {"SPLITTRANSACTIONS_V1", &splitRecords},
        {"TRANSLINK_V1", &linkRecords}, {"SHAREINFO_V1", &shareRecords}}) {
        if (!fetchPocketBaseCollection(base, token, collection, *records, error, options)) {
            result.message = error;
            return result;
        }
    }

    std::set<int64> remoteUnsupported, remoteLinked, remoteEligibleInvestment, remoteInvalidLinks;
    std::set<int64> remoteStocksLinked, remoteShares, remoteShareIds, assetIds, stockIds;
    std::map<int64, int64> remoteShareTransactions;
    std::map<int64, RemoteSplitRows> remoteSplitGroups;
    std::map<int64, int64> remoteSplitOwners;
    for (const auto& asset : AssetModel::instance().find_data_a()) assetIds.insert(asset.m_id);
    for (const auto& stock : StockModel::instance().find_data_a()) stockIds.insert(stock.m_id);
    for (const auto& json : splitRecords) {
        rapidjson::Document record; record.Parse(json.c_str());
        TrxSplitData split;
        if (record.HasParseError() || !decodeSplit(record, split)
            || !record.HasMember("id") || !record["id"].IsString()
            || record["id"].GetStringLength() == 0
            || !remoteSplitOwners.emplace(split.id(), split.m_trx_id).second) {
            result.message = "PocketBase contains an invalid or duplicate split transaction record.";
            return result;
        }
        remoteUnsupported.insert(split.m_trx_id);
        remoteSplitGroups[split.m_trx_id].emplace(split.id(), RemoteSplit{
            split, wxString::FromUTF8(record["id"].GetString()), json});
    }
    for (const auto& json : linkRecords) {
        rapidjson::Document record; record.Parse(json.c_str());
        const int64 trxId = pocketBaseInteger(record, "CHECKINGACCOUNTID");
        const auto type = pocketBaseString(record, "LINKTYPE");
        const int64 refId = pocketBaseInteger(record, "LINKRECORDID");
        if (trxId <= 0) continue;
        remoteLinked.insert(trxId);
        if ((type == "Asset" && assetIds.count(refId)) || (type == "Stock" && stockIds.count(refId))) {
            remoteEligibleInvestment.insert(trxId);
            if (type == "Stock") remoteStocksLinked.insert(trxId);
        } else remoteInvalidLinks.insert(trxId);
    }
    for (const auto& json : shareRecords) {
        rapidjson::Document record; record.Parse(json.c_str());
        const int64 id = pocketBaseInteger(record, "CHECKINGACCOUNTID");
        const int64 shareId = pocketBaseInteger(record, "SHAREINFOID");
        if (id > 0) remoteShares.insert(id);
        if (shareId > 0) {
            remoteShareIds.insert(shareId);
            if (id > 0) remoteShareTransactions.emplace(shareId, id);
        }
    }
    std::set<int64> shareCommissionTransactions;
    for (const auto& shares : {localShareTransactions, remoteShareTransactions}) {
        for (const auto& [shareId, transactionId] : shares) {
            if (localSplitGroups.count(shareId) || remoteSplitGroups.count(shareId)) {
                shareCommissionTransactions.insert(transactionId);
                localUnsupported.insert(transactionId);
                remoteUnsupported.insert(transactionId);
            }
        }
    }
    for (const auto& id : remoteLinked) {
        if (!includeInvestmentTransactions || remoteInvalidLinks.count(id) || !remoteEligibleInvestment.count(id)
            || (remoteStocksLinked.count(id) && !remoteShares.count(id))) remoteUnsupported.insert(id);
    }
    for (const auto& id : remoteShares) {
        if (!includeInvestmentTransactions || !remoteEligibleInvestment.count(id)) remoteUnsupported.insert(id);
    }

    std::map<int64, std::pair<wxString, std::string>> remoteByBusinessId;
    size_t conflicts = 0, skipped = 0, imported = 0, created = 0, updated = 0, unchanged = 0;
    size_t skippedShareSplitGroups = 0;
    size_t skippedKnownCommission = 0;
    wxString unresolvedDetails;
    const auto noteUnresolved = [&](const char* kind, int64 id, const wxString& reason) {
        unresolvedDetails += wxString::Format("\n%s %lld: %s", kind, id.GetValue(), reason);
    };
    for (const auto& json : transactionRecords) {
        rapidjson::Document record;
        record.Parse(json.c_str());
        if (record.HasParseError() || !record.IsObject()
            || !record.HasMember("id") || !record["id"].IsString()) {
            result.message = "PocketBase returned an invalid CHECKINGACCOUNT_V1 record.";
            return result;
        }
        const int64 businessId = pocketBaseInteger(record, "TRANSID");
        if (businessId <= 0) {
            result.message = "PocketBase returned an invalid CHECKINGACCOUNT_V1 record.";
            return result;
        }
        rapidjson::StringBuffer copy;
        rapidjson::Writer<rapidjson::StringBuffer> writer(copy);
        record.Accept(writer);
        if (!remoteByBusinessId.emplace(businessId,
                std::make_pair(wxString::FromUTF8(record["id"].GetString()),
                    std::string(copy.GetString(), copy.GetSize()))).second) {
            result.message = "PocketBase contains duplicate TRANSID keys in CHECKINGACCOUNT_V1.";
            return result;
        }
    }

    std::map<long long, std::pair<wxString, std::string>> remoteAccounts, remoteCurrencies, remotePayees, remoteCategories;
    std::map<int64, bool> accountMatchesCache, currencyMatchesCache, payeeMatchesCache, categoryMatchesCache;
    bool dependenciesLoaded = false;
    bool failed = false;
    const auto loadDependencies = [&]() {
        if (dependenciesLoaded) return true;
        if (!loadPocketBaseRecords(base, token, "ACCOUNTLIST_V1", "ACCOUNTID", remoteAccounts, result.message, options)
            || !loadPocketBaseRecords(base, token, "CURRENCYFORMATS_V1", "CURRENCYID", remoteCurrencies, result.message, options)
            || !loadPocketBaseRecords(base, token, "PAYEE_V1", "PAYEEID", remotePayees, result.message, options)
            || !loadPocketBaseRecords(base, token, "CATEGORY_V1", "CATEGID", remoteCategories, result.message, options))
            return false;
        dependenciesLoaded = true;
        return true;
    };
    const auto matchesSnapshot = [](const auto& local, const auto& remote, int64 id) {
        const auto found = remote.find(id.GetValue());
        if (local.size() != 1 || found == remote.end()) return false;
        rapidjson::Document left, right;
        const auto json = local.front().to_json().utf8_string();
        left.Parse(json.data());
        right.Parse(found->second.second.c_str());
        return !left.HasParseError() && !right.HasParseError() && PocketBaseRecordEqual(left, right);
    };
    const auto categoryMatchesSnapshot = [&](int64 id) {
        std::set<int64> visited;
        while (id > 0) {
            const auto cached = categoryMatchesCache.find(id);
            if (cached != categoryMatchesCache.end()) return cached->second;
            if (!visited.insert(id).second) return false;
            const auto local = CategoryModel::instance().find_data_a(CategoryCol::WHERE_CATEGID(OP_EQ, id));
            if (!matchesSnapshot(local, remoteCategories, id)) {
                for (const auto& item : visited) categoryMatchesCache[item] = false;
                return false;
            }
            id = local.front().m_parent_id_n;
        }
        for (const auto& item : visited) categoryMatchesCache[item] = true;
        return true;
    };
    const auto accountMatchesSnapshot = [&](int64 id) {
        const auto cached = accountMatchesCache.find(id);
        if (cached != accountMatchesCache.end()) return cached->second;
        const auto local = AccountModel::instance().find_data_a(AccountCol::WHERE_ACCOUNTID(OP_EQ, id));
        bool matches = matchesSnapshot(local, remoteAccounts, id);
        if (matches) {
            const int64 currencyId = local.front().m_currency_id;
            const auto currencyCached = currencyMatchesCache.find(currencyId);
            if (currencyCached != currencyMatchesCache.end()) matches = currencyCached->second;
            else {
                matches = currencyId > 0 && matchesSnapshot(CurrencyModel::instance().find_data_a(
                    CurrencyCol::WHERE_CURRENCYID(OP_EQ, currencyId)), remoteCurrencies, currencyId);
                currencyMatchesCache[currencyId] = matches;
            }
        }
        accountMatchesCache[id] = matches;
        return matches;
    };
    const auto referencesMatchSnapshot = [&](const TrxData& transaction) {
        bool matches = accountMatchesSnapshot(transaction.m_account_id)
            && (transaction.m_type != TrxType(TrxType::e_transfer)
                || accountMatchesSnapshot(transaction.m_to_account_id_n))
            && categoryMatchesSnapshot(transaction.m_category_id_n);
        if (matches && transaction.m_payee_id_n > 0) {
            const auto cached = payeeMatchesCache.find(transaction.m_payee_id_n);
            if (cached != payeeMatchesCache.end()) matches = cached->second;
            else {
                const auto local = PayeeModel::instance().find_data_a(
                    PayeeCol::WHERE_PAYEEID(OP_EQ, transaction.m_payee_id_n));
                matches = matchesSnapshot(local, remotePayees, transaction.m_payee_id_n)
                    && categoryMatchesSnapshot(local.front().m_category_id_n);
                payeeMatchesCache[transaction.m_payee_id_n] = matches;
            }
        }
        return matches;
    };
    for (const auto& [businessId, remote] : remoteByBusinessId) {
        if (localIds.count(businessId)) continue;
        if (remoteSplitGroups.count(businessId) || localSplitGroups.count(businessId)) continue;
        rapidjson::Document record;
        record.Parse(remote.second.c_str());
        if (remoteUnsupported.count(businessId) || !supportedTransaction(record)) {
            ++skipped;
            const bool commissionSkip = shareCommissionTransactions.count(businessId) > 0;
            if (commissionSkip) ++skippedKnownCommission;
            noteUnresolved("Remote transaction", businessId, commissionSkip
                ? "associated share commission split group cannot be synchronized."
                : "unsupported type or investment details.");
            continue;
        }
        TrxData transaction;
        if (!decodeTransaction(record, businessId, transaction, localAccounts, localPayees, localCategories,
                includeInvestmentTransactions && remoteEligibleInvestment.count(businessId))) {
            ++conflicts;
            noteUnresolved("Remote transaction", businessId, "invalid type, status or date, or missing local account, payee or category.");
            continue;
        }
        if (!transactionRepresentable(transaction, record)) {
            ++conflicts;
            noteUnresolved("Remote transaction", businessId, "cannot be converted locally without loss.");
            continue;
        }
        if (!loadDependencies()) { failed = true; break; }
        if (!referencesMatchSnapshot(transaction)) {
            ++conflicts;
            noteUnresolved("Remote transaction", businessId, "referenced account, currency, payee or category differs or is missing.");
            continue;
        }
        if (TrxModel::instance().import_data_n(transaction, businessId)) ++imported;
        else {
            ++conflicts;
            noteUnresolved("Remote transaction", businessId, "could not be imported locally.");
        }
    }

    PocketBaseWriter writer(base, token, options);
    const auto referencesMatch = [&](const TrxData& transaction, const SplitRows& selectedSplits, bool allowSplits) {
        if ((!allowSplits && TrxSplitModel::instance().find_count(TrxSplitCol::WHERE_TRANSID(OP_EQ, transaction.id())))
            || TrxLinkModel::instance().find_count(TrxLinkCol::WHERE_CHECKINGACCOUNTID(OP_EQ, transaction.id()))
            || TrxShareModel::instance().find_count(TrxShareCol::WHERE_CHECKINGACCOUNTID(OP_EQ, transaction.id()))) {
            result.message = "This transaction has split or investment details and cannot be resolved independently.";
            return false;
        }
        for (const auto& entry : std::vector<std::pair<const char*, const char*>>{
            {"SPLITTRANSACTIONS_V1", "TRANSID"}, {"TRANSLINK_V1", "CHECKINGACCOUNTID"},
            {"SHAREINFO_V1", "CHECKINGACCOUNTID"}}) {
            if (allowSplits && std::string(entry.first) == "SPLITTRANSACTIONS_V1") continue;
            std::vector<std::string> records;
            const auto filter = wxString::Format("%s = %lld", entry.second, transaction.id().GetValue());
            if (!fetchPocketBaseCollection(base, token, entry.first, records, result.message, options, filter)) return false;
            for (const auto& json : records) {
                rapidjson::Document record;
                record.Parse(json.c_str());
                if (record.HasParseError() || !record.IsObject() || !record.HasMember(entry.second)
                    || !record[entry.second].IsInt64() || record[entry.second].GetInt64() <= 0) {
                    result.message = wxString::Format("PocketBase returned an invalid %s reference.", entry.first);
                    return false;
                }
                if (record[entry.second].GetInt64() == transaction.id().GetValue()) {
                    result.message = "This transaction has remote split or investment details and cannot be resolved independently.";
                    return false;
                }
            }
        }
        const auto matches = [&](const auto& local, const char* collection, const char* key, int64 id) {
            if (local.size() != 1) return false;
            std::map<long long, std::pair<wxString, std::string>> remote;
            const auto filter = wxString::Format("%s = %lld", key, id.GetValue());
            if (!loadPocketBaseRecords(base, token, collection, key, remote, result.message, options, filter))
                return false;
            const auto found = remote.find(id.GetValue());
            if (found == remote.end()) return false;
            rapidjson::Document left, right;
            const auto json = local.front().to_json().utf8_string();
            left.Parse(json.data());
            right.Parse(found->second.second.c_str());
            return !left.HasParseError() && !right.HasParseError() && PocketBaseRecordEqual(left, right);
        };
        const auto categoryMatches = [&](int64 id) {
            std::set<int64> visited;
            while (id > 0) {
                if (!visited.insert(id).second) return false;
                const auto local = CategoryModel::instance().find_data_a(CategoryCol::WHERE_CATEGID(OP_EQ, id));
                if (!matches(local, "CATEGORY_V1", "CATEGID", id)) return false;
                id = local.front().m_parent_id_n;
            }
            return true;
        };
        const auto accountMatches = [&](int64 id) {
            const auto local = AccountModel::instance().find_data_a(AccountCol::WHERE_ACCOUNTID(OP_EQ, id));
            if (!matches(local, "ACCOUNTLIST_V1", "ACCOUNTID", id)) return false;
            const int64 currencyId = local.front().m_currency_id;
            return currencyId > 0 && matches(CurrencyModel::instance().find_data_a(
                CurrencyCol::WHERE_CURRENCYID(OP_EQ, currencyId)), "CURRENCYFORMATS_V1", "CURRENCYID", currencyId);
        };
        bool valid = accountMatches(transaction.m_account_id)
            && (transaction.m_type != TrxType(TrxType::e_transfer)
                || accountMatches(transaction.m_to_account_id_n))
            && categoryMatches(transaction.m_category_id_n);
        if (valid && transaction.m_payee_id_n > 0) {
            const auto local = PayeeModel::instance().find_data_a(PayeeCol::WHERE_PAYEEID(OP_EQ, transaction.m_payee_id_n));
            valid = matches(local, "PAYEE_V1", "PAYEEID", transaction.m_payee_id_n)
                && categoryMatches(local.front().m_category_id_n);
        }
        for (const auto& entry : selectedSplits) {
            if (valid) valid = categoryMatches(entry.second.m_category_id);
        }
        if (!valid && result.message.empty())
            result.message = "A referenced account, currency, payee or category is missing or differs between local and PocketBase. Sync those records first.";
        return valid;
    };

    std::map<int64, TrxData> localTransactions;
    for (const auto& transaction : transactions) localTransactions.emplace(transaction.id(), transaction);
    std::set<int64> handledInvestmentTransactions, handledCommissionGroups;
    if (includeInvestmentTransactions) {
        for (const auto& transaction : transactions) {
            if (failed) break;
            if (!shareCommissionTransactions.count(transaction.id())) continue;
            const auto reject = [&transaction, &noteUnresolved](const wxString& reason) {
                noteUnresolved("Share commission transaction", transaction.id(), reason);
            };
            if (!localStocksLinked.count(transaction.id()) || localInvalidLinks.count(transaction.id())) {
                reject("not linked to a stock, or its stock link is invalid.");
                continue;
            }
            const auto links = TrxLinkModel::instance().find_data_a(
                TrxLinkCol::WHERE_CHECKINGACCOUNTID(OP_EQ, transaction.id()));
            const auto shares = TrxShareModel::instance().find_data_a(
                TrxShareCol::WHERE_CHECKINGACCOUNTID(OP_EQ, transaction.id()));
            if (links.size() != 1 || shares.size() != 1 || links.front().m_ref_type.id_n() != RefTypeN::e_stock) {
                reject("expected exactly one stock link and one share record for this transaction.");
                continue;
            }
            const auto& link = links.front();
            const auto& share = shares.front();
            const auto splitGroup = localSplitGroups.find(share.id());
            if (splitGroup == localSplitGroups.end() || splitGroup->second.empty()) {
                reject("no split group found for the share commission.");
                continue;
            }
            if (localSplitGroups.count(transaction.id()) || remoteSplitGroups.count(transaction.id())) {
                reject("unexpected split group keyed by the transaction id.");
                continue;
            }
            if (localIds.count(share.id()) || remoteByBusinessId.count(share.id())) {
                reject("the share info id collides with a transaction id.");
                continue;
            }
            if (!supportedTransaction(transaction)) {
                reject("transaction type or status is not supported.");
                continue;
            }
            if (!validTransactionAccounts(transaction, localAccounts, true)) {
                reject("account reference is invalid or missing.");
                continue;
            }
            if (transaction.m_payee_id_n > 0 && !localPayees.count(transaction.m_payee_id_n)) {
                reject("payee is missing locally.");
                continue;
            }
            if (transaction.m_category_id_n > 0 && !localCategories.count(transaction.m_category_id_n)) {
                reject("category is missing locally.");
                continue;
            }
            TrxData commissionTotal = transaction;
            commissionTotal.m_amount = share.m_commission;
            if (!std::isfinite(share.m_number) || !std::isfinite(share.m_price)
                || !std::isfinite(share.m_commission)) {
                reject("share number, price or commission is not a finite value.");
                continue;
            }
            if (!splitTotalMatches(commissionTotal, splitGroup->second)) {
                reject("the split totals do not equal the share commission amount.");
                continue;
            }
            bool validSplits = true;
            for (const auto& [splitId, split] : splitGroup->second) {
                if (splitId <= 0 || split.m_trx_id != share.id() || split.m_category_id <= 0
                    || !std::isfinite(split.m_amount)) validSplits = false;
            }
            if (!validSplits) {
                reject("a split record is invalid or references the wrong transaction.");
                continue;
            }

            const auto remoteParent = remoteByBusinessId.find(transaction.id());
            if (remoteParent != remoteByBusinessId.end()) {
                rapidjson::Document localRecord, remoteRecord;
                const auto json = transaction.to_json().utf8_string();
                localRecord.Parse(json.data());
                remoteRecord.Parse(remoteParent->second.second.c_str());
                if (localRecord.HasParseError() || remoteRecord.HasParseError()
                    || !localRecord.IsObject() || !remoteRecord.IsObject()) {
                    reject("a remote transaction record could not be parsed.");
                    continue;
                }
                normalizeTransactionRecord(localRecord, localRecord.GetAllocator());
                normalizeTransactionRecord(remoteRecord, remoteRecord.GetAllocator());
                if (!PocketBaseRecordEqual(localRecord, remoteRecord)) {
                    reject("the remote transaction record differs from the local one.");
                    continue;
                }
            }
            if (remoteParent != remoteByBusinessId.end()
                && remoteLinked.count(transaction.id()) && remoteShares.count(transaction.id())
                && remoteSplitGroups.count(share.id())) {
                std::map<long long, std::pair<wxString, std::string>> remoteLinks, remoteShareRows;
                const auto filter = wxString::Format("CHECKINGACCOUNTID = %lld", transaction.id().GetValue());
                if (!loadPocketBaseRecords(base, token, "TRANSLINK_V1", "TRANSLINKID", remoteLinks, result.message, options, filter)
                    || !loadPocketBaseRecords(base, token, "SHAREINFO_V1", "SHAREINFOID", remoteShareRows, result.message, options, filter)) {
                    failed = true;
                    break;
                }
                bool equal = remoteLinks.size() == 1 && remoteShareRows.size() == 1
                    && matchesSnapshot(links, remoteLinks, link.id())
                    && matchesSnapshot(shares, remoteShareRows, share.id())
                    && remoteSplitGroups.at(share.id()).size() == splitGroup->second.size();
                for (const auto& [splitId, split] : splitGroup->second) {
                    const auto found = remoteSplitGroups.at(share.id()).find(splitId);
                    if (found == remoteSplitGroups.at(share.id()).end()) {
                        equal = false;
                        continue;
                    }
                    rapidjson::Document left, right;
                    const auto json = split.to_json().utf8_string();
                    left.Parse(json.data());
                    right.Parse(found->second.json.c_str());
                    if (left.HasParseError() || right.HasParseError() || !PocketBaseRecordEqual(left, right))
                        equal = false;
                }
                if (equal) {
                    handledInvestmentTransactions.insert(transaction.id());
                    handledCommissionGroups.insert(share.id());
                    ++unchanged;
                }
                continue;
            }
            std::map<long long, std::pair<wxString, std::string>> remoteLinks, remoteShareRows;
            bool linksAlreadySynced = false, sharesAlreadySynced = false;
            if (remoteSplitGroups.count(share.id())) {
                // A full comparison already ran above and found a mismatch.
                reject("PocketBase already contains related records for this share commission that cannot be reconciled automatically.");
                continue;
            }
            if (remoteLinked.count(transaction.id()) || remoteShares.count(transaction.id())
                || remoteShareIds.count(share.id())) {
                // The links/share-details steps may have uploaded these rows already.
                // They may only be treated as synced when they equal the local records.
                const auto relatedFilter = wxString::Format("CHECKINGACCOUNTID = %lld", transaction.id().GetValue());
                if (!loadPocketBaseRecords(base, token, "TRANSLINK_V1", "TRANSLINKID", remoteLinks, result.message, options, relatedFilter)
                    || !loadPocketBaseRecords(base, token, "SHAREINFO_V1", "SHAREINFOID", remoteShareRows, result.message, options, relatedFilter)) {
                    failed = true;
                    break;
                }
                linksAlreadySynced = remoteLinks.size() == 1 && matchesSnapshot(links, remoteLinks, link.id());
                sharesAlreadySynced = remoteShareRows.size() == 1 && matchesSnapshot(shares, remoteShareRows, share.id());
                if (!linksAlreadySynced || !sharesAlreadySynced) {
                    reject(wxString::Format("PocketBase already contains related investment records that do not match this transaction (remote links: %zu, remote share rows: %zu).",
                        remoteLinks.size(), remoteShareRows.size()));
                    continue;
                }
            }
            for (const auto& [splitId, split] : splitGroup->second) {
                if (remoteSplitOwners.count(splitId)) validSplits = false;
            }
            if (!validSplits) {
                reject("a split record is already owned by another PocketBase record.");
                continue;
            }
            if (!loadDependencies()) { failed = true; break; }
            if (!referencesMatchSnapshot(transaction)) {
                reject("a referenced account, currency, payee or category is missing or differs.");
                continue;
            }
            for (const auto& [splitId, split] : splitGroup->second) {
                if (!categoryMatchesSnapshot(split.m_category_id)) validSplits = false;
            }
            if (!validSplits) {
                reject("a split category is missing or differs between local and PocketBase.");
                continue;
            }
            std::map<long long, std::pair<wxString, std::string>> remoteStock;
            if (!loadPocketBaseRecords(base, token, "STOCK_V1", "STOCKID", remoteStock, result.message,
                    options, wxString::Format("STOCKID = %lld", link.m_ref_id.GetValue()))) {
                failed = true;
                break;
            }
            const auto stock = StockModel::instance().find_data_a(StockCol::WHERE_STOCKID(OP_EQ, link.m_ref_id));
            if (!matchesSnapshot(stock, remoteStock, link.m_ref_id)) {
                reject("the stock record is missing in PocketBase or differs.");
                continue;
            }

            const auto remoteEmpty = [&](const char* collection, const char* key, const wxString& filter) {
                std::map<long long, std::pair<wxString, std::string>> records;
                if (!loadPocketBaseRecords(base, token, collection, key, records, result.message, options, filter)) {
                    failed = true;
                    return false;
                }
                return records.empty();
            };
            const auto byTransaction = wxString::Format("CHECKINGACCOUNTID = %lld", transaction.id().GetValue());
            bool remoteSlotsFree = true;
            const auto slotFree = [&](const char* collection, const char* key, const wxString& filter) {
                if (!remoteSlotsFree) return;
                remoteSlotsFree = remoteEmpty(collection, key, filter);
            };
            if (!linksAlreadySynced) {
                slotFree("TRANSLINK_V1", "TRANSLINKID", byTransaction);
                slotFree("TRANSLINK_V1", "TRANSLINKID", wxString::Format("TRANSLINKID = %lld", link.id().GetValue()));
            }
            if (!sharesAlreadySynced) {
                slotFree("SHAREINFO_V1", "SHAREINFOID", byTransaction);
                slotFree("SHAREINFO_V1", "SHAREINFOID", wxString::Format("SHAREINFOID = %lld", share.id().GetValue()));
            }
            slotFree("SPLITTRANSACTIONS_V1", "SPLITTRANSID", wxString::Format("TRANSID = %lld", share.id().GetValue()));
            slotFree("CHECKINGACCOUNT_V1", "TRANSID", wxString::Format("TRANSID = %lld", share.id().GetValue()));
            if (failed) break;
            if (!remoteSlotsFree) {
                reject("PocketBase already contains records for this transaction or share.");
                continue;
            }
            for (const auto& [splitId, split] : splitGroup->second) {
                if (!remoteEmpty("SPLITTRANSACTIONS_V1", "SPLITTRANSID",
                        wxString::Format("SPLITTRANSID = %lld", splitId.GetValue()))) {
                    validSplits = false;
                    break;
                }
            }
            if (failed) break;
            if (!validSplits) {
                reject("a split record already exists in PocketBase.");
                continue;
            }
            std::map<long long, std::pair<wxString, std::string>> currentParent;
            if (!loadPocketBaseRecords(base, token, "CHECKINGACCOUNT_V1", "TRANSID", currentParent,
                    result.message, options, wxString::Format("TRANSID = %lld", transaction.id().GetValue()))) {
                failed = true;
                break;
            }
            if (remoteParent == remoteByBusinessId.end()) {
                if (!currentParent.empty()) {
                    reject("the transaction appeared in PocketBase during this sync.");
                    continue;
                }
            } else {
                const auto current = currentParent.find(transaction.id().GetValue());
                if (currentParent.size() != 1 || current == currentParent.end()
                    || current->second.first != remoteParent->second.first) {
                    reject("the remote transaction changed during this sync.");
                    continue;
                }
                rapidjson::Document before, after;
                before.Parse(remoteParent->second.second.c_str());
                after.Parse(current->second.second.c_str());
                if (before.HasParseError() || after.HasParseError() || before != after) {
                    reject("the remote transaction changed during this sync.");
                    continue;
                }
            }
            const auto currentTransaction = TrxModel::instance().find_data_a(TrxCol::WHERE_TRANSID(OP_EQ, transaction.id()));
            const auto currentLinks = TrxLinkModel::instance().find_data_a(TrxLinkCol::WHERE_CHECKINGACCOUNTID(OP_EQ, transaction.id()));
            const auto currentShares = TrxShareModel::instance().find_data_a(TrxShareCol::WHERE_CHECKINGACCOUNTID(OP_EQ, transaction.id()));
            const auto currentSplits = TrxSplitModel::instance().find_data_a(TrxSplitCol::WHERE_TRANSID(OP_EQ, share.id()));
            if (currentTransaction.size() != 1 || !currentTransaction.front().equals(&transaction)
                || currentLinks.size() != 1 || !currentLinks.front().equals(&link)
                || currentShares.size() != 1 || !currentShares.front().equals(&share)
                || currentSplits.size() != splitGroup->second.size()
                || TrxModel::instance().find_count(TrxCol::WHERE_TRANSID(OP_EQ, share.id()))) {
                reject("local transaction, link, share or split data changed during this sync.");
                continue;
            }
            for (const auto& split : currentSplits) {
                const auto found = splitGroup->second.find(split.id());
                if (found == splitGroup->second.end() || !split.equals(&found->second)) validSplits = false;
            }
            if (!validSplits) {
                reject("local split data changed during this sync.");
                continue;
            }

            rapidjson::Document batch;
            batch.SetObject();
            batch.AddMember("requests", rapidjson::Value(rapidjson::kArrayType), batch.GetAllocator());
            if (remoteParent == remoteByBusinessId.end()) {
                rapidjson::Document payload;
                const auto json = transaction.to_json().utf8_string();
                payload.Parse(json.data());
                if (payload.HasParseError() || !payload.IsObject()) {
                    result.message = "Could not serialize investment transaction.";
                    failed = true;
                    break;
                }
                normalizeTransactionRecord(payload, payload.GetAllocator(), false);
                rapidjson::StringBuffer buffer;
                rapidjson::Writer<rapidjson::StringBuffer> jsonWriter(buffer);
                payload.Accept(jsonWriter);
                if (!addBatchRequest(batch, "POST", "CHECKINGACCOUNT_V1", "", wxString::FromUTF8(buffer.GetString()), result.message)) {
                    failed = true;
                    break;
                }
            }
            if ((!linksAlreadySynced && !addBatchRequest(batch, "POST", "TRANSLINK_V1", "", link.to_json(), result.message))
                || (!sharesAlreadySynced && !addBatchRequest(batch, "POST", "SHAREINFO_V1", "", share.to_json(), result.message))) {
                failed = true;
                break;
            }
            for (const auto& [splitId, split] : splitGroup->second) {
                if (!addBatchRequest(batch, "POST", "SPLITTRANSACTIONS_V1", "", split.to_json(), result.message)) {
                    failed = true;
                    break;
                }
            }
            if (failed) break;
            rapidjson::StringBuffer buffer;
            rapidjson::Writer<rapidjson::StringBuffer> jsonWriter(buffer);
            batch.Accept(jsonWriter);
            if (!writer.batch(wxString::FromUTF8(buffer.GetString()), batch["requests"].Size(), result.message)) {
                failed = true;
                break;
            }
            handledInvestmentTransactions.insert(transaction.id());
            handledCommissionGroups.insert(share.id());
            if (remoteParent == remoteByBusinessId.end()) ++created; else ++updated;
        }
    }
    std::set<int64> splitTransactionIds;
    for (const auto& entry : localSplitGroups) splitTransactionIds.insert(entry.first);
    for (const auto& entry : remoteSplitGroups) splitTransactionIds.insert(entry.first);
    for (const auto& id : splitTransactionIds) {
        if (failed) break;
        if (handledCommissionGroups.count(id)) continue;
        if (localShareIds.count(id) || remoteShareIds.count(id)) {
            ++skipped;
            ++skippedShareSplitGroups;
            ++skippedKnownCommission;
            noteUnresolved("Split group ID (matches SHAREINFOID)", id,
                "may be a share commission split group; this group cannot be synchronized safely.");
            continue;
        }
        if (localLinked.count(id) || remoteLinked.count(id) || localShares.count(id) || remoteShares.count(id)) {
            ++skipped;
            noteUnresolved("Split transaction", id, "investment-linked split transactions cannot be synchronized independently.");
            continue;
        }
        const auto localParent = localTransactions.find(id);
        const auto remoteParent = remoteByBusinessId.find(id);
        const bool hasLocal = localParent != localTransactions.end();
        const bool hasRemote = remoteParent != remoteByBusinessId.end();
        bool splitConflictResolved = false;
        const auto localGroup = localSplitGroups[id];
        const auto remoteGroup = remoteSplitGroups[id];
        if ((!hasLocal && !localGroup.empty()) || (!hasRemote && !remoteGroup.empty())
            || (!hasLocal && !hasRemote)) {
            ++conflicts;
            noteUnresolved("Split transaction", id, "split details have no parent transaction on the same side.");
            continue;
        }

        TrxData remoteTransaction;
        SplitRows remoteRows;
        rapidjson::Document remoteRecord;
        if (hasRemote) {
            remoteRecord.Parse(remoteParent->second.second.c_str());
            if (remoteRecord.HasParseError()
                || !decodeTransaction(remoteRecord, id, remoteTransaction, localAccounts, localPayees, localCategories)) {
                ++conflicts;
                noteUnresolved("Split transaction", id, "remote transaction has an invalid type, status or date, or missing local account, payee or category.");
                continue;
            }
            if (!transactionRepresentable(remoteTransaction, remoteRecord)) {
                ++conflicts;
                noteUnresolved("Split transaction", id, "remote transaction cannot be converted locally without loss.");
                continue;
            }
        }
        for (const auto& entry : remoteGroup) remoteRows.emplace(entry.first, entry.second.data);
        if ((hasLocal && (!supportedTransaction(localParent->second)
                || !splitTotalMatches(localParent->second, localGroup)))
            || (hasRemote && !splitTotalMatches(remoteTransaction, remoteRows))) {
            ++conflicts;
            noteUnresolved("Split transaction", id, "unsupported transaction or split amounts do not match the transaction total.");
            continue;
        }
        bool same = hasLocal && hasRemote && localGroup.size() == remoteRows.size();
        if (same) {
            rapidjson::Document localRecord, remoteComparison;
            const auto payload = localParent->second.to_json().utf8_string();
            localRecord.Parse(payload.data());
            remoteComparison.CopyFrom(remoteRecord, remoteComparison.GetAllocator());
            if (localRecord.HasParseError()) same = false;
            else {
                normalizeTransactionRecord(localRecord, localRecord.GetAllocator());
                normalizeTransactionRecord(remoteComparison, remoteComparison.GetAllocator());
                same = PocketBaseRecordEqual(localRecord, remoteComparison);
            }
            for (const auto& entry : localGroup) {
                const auto found = remoteGroup.find(entry.first);
                if (found == remoteGroup.end()) { same = false; continue; }
                rapidjson::Document left, right;
                const auto json = entry.second.to_json().utf8_string();
                left.Parse(json.data());
                right.Parse(found->second.json.c_str());
                if (left.HasParseError() || right.HasParseError() || !PocketBaseRecordEqual(left, right)) same = false;
            }
        }
        if (same) { ++unchanged; continue; }

        PocketBaseConflictChoice choice = hasLocal ? PocketBaseConflictChoice::Local : PocketBaseConflictChoice::Remote;
        if (hasLocal && hasRemote) {
            if (!options.resolveConflict) {
                ++conflicts;
                noteUnresolved("Split transaction", id, "a conflict resolver is not available.");
                continue;
            }
            wxString localDisplay = localParent->second.to_json() + "\n\nSplit details:\n";
            wxString remoteDisplay = prettyPocketBaseJson(remoteRecord) + "\n\nSplit details:\n";
            for (const auto& entry : localGroup) localDisplay += entry.second.to_json() + "\n";
            for (const auto& entry : remoteGroup) {
                rapidjson::Document split;
                split.Parse(entry.second.json.c_str());
                if (split.HasParseError() || !split.IsObject()) {
                    result.message = "PocketBase returned an invalid split transaction record.";
                    failed = true;
                    break;
                }
                remoteDisplay += prettyPocketBaseJson(split) + "\n";
            }
            if (failed) break;
            choice = options.resolveConflict("CHECKINGACCOUNT_V1_SPLIT_GROUP",
                wxString::Format("%lld", id.GetValue()), localDisplay, remoteDisplay);
            if (choice == PocketBaseConflictChoice::Skip) {
                ++conflicts;
                noteUnresolved("Split transaction", id, "conflict skipped.");
                result.conflictDetails.push_back(makeConflictDetail("CHECKINGACCOUNT_V1_SPLIT_GROUP",
                    wxString::Format("%lld", id.GetValue()), localParent->second.to_json(), remoteTransaction.to_json(),
                    "Skipped", "Skipped by the user."));
                continue;
            }
            splitConflictResolved = true;
        }
        const auto& selectedTransaction = choice == PocketBaseConflictChoice::Local ? localParent->second : remoteTransaction;
        const auto& selectedSplits = choice == PocketBaseConflictChoice::Local ? localGroup : remoteRows;
        if (!loadDependencies()) { failed = true; break; }
        if (!referencesMatchSnapshot(selectedTransaction)) {
            result.message = "A split transaction references records that do not match on both sides. Sync its dependencies first.";
            failed = true;
            break;
        }
        bool validCategories = true;
        for (const auto& entry : selectedSplits) {
            if (entry.first <= 0 || entry.second.m_trx_id != id || entry.second.m_category_id <= 0
                || !std::isfinite(entry.second.m_amount)
                || !categoryMatchesSnapshot(entry.second.m_category_id)) validCategories = false;
            const auto& otherOwners = choice == PocketBaseConflictChoice::Local ? remoteSplitOwners : localSplitOwners;
            const auto found = otherOwners.find(entry.first);
            if (found != otherOwners.end() && found->second != id) validCategories = false;
        }
        if (!validCategories) {
            result.message = "A split category differs between sides, or a split ID belongs to another transaction.";
            failed = true;
            break;
        }
        if (!referencesMatch(selectedTransaction, selectedSplits, true)) { failed = true; break; }

        if (choice == PocketBaseConflictChoice::Local) {
            for (const auto& entry : remoteGroup) {
                if (localGroup.count(entry.first)) continue;
                std::vector<std::string> tags;
                const auto filter = wxString::Format("REFTYPE = \"TransactionSplit\" && REFID = %lld", entry.first.GetValue());
                if (!fetchPocketBaseCollection(base, token, "TAGLINK_V1", tags, result.message, options, filter)) {
                    failed = true;
                    break;
                }
                if (!tags.empty()) {
                    result.message = "A remote split to be removed has tags. Remove or reassign its tags before resolving.";
                    failed = true;
                    break;
                }
            }
        }
        if (failed) break;

        std::map<long long, std::pair<wxString, std::string>> currentRemoteParents, currentRemoteSplits;
        if (!loadPocketBaseRecords(base, token, "CHECKINGACCOUNT_V1", "TRANSID", currentRemoteParents,
                result.message, options, wxString::Format("TRANSID = %lld", id.GetValue()))
            || !loadPocketBaseRecords(base, token, "SPLITTRANSACTIONS_V1", "SPLITTRANSID", currentRemoteSplits,
                result.message, options, wxString::Format("TRANSID = %lld", id.GetValue()))) {
            failed = true;
            break;
        }
        bool unchangedRemote = hasRemote ? currentRemoteParents.size() == 1 && currentRemoteParents.count(id.GetValue())
                                         : currentRemoteParents.empty();
        if (unchangedRemote && hasRemote) {
            rapidjson::Document current;
            current.Parse(currentRemoteParents.at(id.GetValue()).second.c_str());
            unchangedRemote = !current.HasParseError() && current == remoteRecord;
        }
        unchangedRemote = unchangedRemote && currentRemoteSplits.size() == remoteGroup.size();
        for (const auto& entry : remoteGroup) {
            const auto found = currentRemoteSplits.find(entry.first.GetValue());
            if (found == currentRemoteSplits.end() || found->second.first != entry.second.recordId) {
                unchangedRemote = false;
                continue;
            }
            rapidjson::Document before, after;
            before.Parse(entry.second.json.c_str());
            after.Parse(found->second.second.c_str());
            if (before.HasParseError() || after.HasParseError() || before != after) unchangedRemote = false;
        }
        if (!unchangedRemote) {
            result.message = "The transaction or its split details changed during synchronization. Sync again.";
            failed = true;
            break;
        }

        for (const auto& entry : selectedSplits) {
            if (choice == PocketBaseConflictChoice::Local && !remoteGroup.count(entry.first)) {
                std::map<long long, std::pair<wxString, std::string>> existing;
                if (!loadPocketBaseRecords(base, token, "SPLITTRANSACTIONS_V1", "SPLITTRANSID", existing,
                        result.message, options, wxString::Format("SPLITTRANSID = %lld", entry.first.GetValue()))) {
                    failed = true;
                    break;
                }
                if (!existing.empty()) {
                    result.message = "A split ID now exists on PocketBase. Sync again.";
                    failed = true;
                    break;
                }
            } else if (choice == PocketBaseConflictChoice::Remote && !localGroup.count(entry.first)
                && !TrxSplitModel::instance().find_data_a(TrxSplitCol::WHERE_SPLITTRANSID(OP_EQ, entry.first)).empty()) {
                result.message = "A split ID now exists locally. Sync again.";
                failed = true;
                break;
            }
        }
        if (failed) break;
        const auto currentParent = TrxModel::instance().find_data_a(TrxCol::WHERE_TRANSID(OP_EQ, id));
        const auto currentSplits = TrxSplitModel::instance().find_data_a(TrxSplitCol::WHERE_TRANSID(OP_EQ, id));
        bool unchangedLocal = hasLocal ? currentParent.size() == 1 && currentParent.front().equals(&localParent->second)
                                       : currentParent.empty();
        unchangedLocal = unchangedLocal && currentSplits.size() == localGroup.size();
        for (const auto& split : currentSplits) {
            const auto found = localGroup.find(split.id());
            if (found == localGroup.end() || !split.equals(&found->second)) unchangedLocal = false;
        }
        if (!unchangedLocal) {
            result.message = "The local transaction or its split details changed during synchronization. Sync again.";
            failed = true;
            break;
        }
        if (TrxLinkModel::instance().find_count(TrxLinkCol::WHERE_CHECKINGACCOUNTID(OP_EQ, id))
            || TrxShareModel::instance().find_count(TrxShareCol::WHERE_CHECKINGACCOUNTID(OP_EQ, id))) {
            result.message = "The local transaction acquired investment details during synchronization. Sync again.";
            failed = true;
            break;
        }
        if (choice == PocketBaseConflictChoice::Remote) {
            for (const auto& entry : localGroup) {
                if (!remoteRows.count(entry.first)
                    && TagLinkModel::instance().find_count(
                        TagLinkCol::WHERE_REFTYPE(OP_EQ, TrxSplitModel::s_ref_type.key_n()),
                        TagLinkCol::WHERE_REFID(OP_EQ, entry.first))) {
                    result.message = "A local split to be removed has tags. Remove or reassign its tags before resolving.";
                    failed = true;
                    break;
                }
            }
            if (failed) break;
        }

        if (choice == PocketBaseConflictChoice::Local) {
            rapidjson::Document batch;
            batch.SetObject();
            batch.AddMember("requests", rapidjson::Value(rapidjson::kArrayType), batch.GetAllocator());
            rapidjson::Document payload;
            const auto text = selectedTransaction.to_json().utf8_string();
            payload.Parse(text.data());
            normalizeTransactionRecord(payload, payload.GetAllocator(), false);
            rapidjson::StringBuffer buffer;
            rapidjson::Writer<rapidjson::StringBuffer> jsonWriter(buffer);
            payload.Accept(jsonWriter);
            if (!addBatchRequest(batch, hasRemote ? "PATCH" : "POST", "CHECKINGACCOUNT_V1",
                    hasRemote ? remoteParent->second.first : wxString(), wxString::FromUTF8(buffer.GetString()), result.message)) {
                failed = true;
                break;
            }
            for (const auto& entry : selectedSplits) {
                const auto found = remoteGroup.find(entry.first);
                if (!addBatchRequest(batch, found == remoteGroup.end() ? "POST" : "PATCH", "SPLITTRANSACTIONS_V1",
                        found == remoteGroup.end() ? wxString() : found->second.recordId, entry.second.to_json(), result.message)) {
                    failed = true;
                    break;
                }
            }
            for (const auto& entry : remoteGroup) {
                if (!selectedSplits.count(entry.first)
                    && !addBatchRequest(batch, "DELETE", "SPLITTRANSACTIONS_V1", entry.second.recordId, "", result.message)) {
                    failed = true;
                    break;
                }
            }
            if (failed) break;
            rapidjson::StringBuffer batchBuffer;
            rapidjson::Writer<rapidjson::StringBuffer> batchWriter(batchBuffer);
            batch.Accept(batchWriter);
            if (!writer.batch(wxString::FromUTF8(batchBuffer.GetString()), batch["requests"].Size(), result.message)) {
                failed = true;
                break;
            }
            if (hasRemote) ++updated; else ++created;
            if (splitConflictResolved)
                result.conflictDetails.push_back(makeConflictDetail("CHECKINGACCOUNT_V1_SPLIT_GROUP",
                    wxString::Format("%lld", id.GetValue()), localParent->second.to_json(), remoteTransaction.to_json(),
                    "Resolved using local version", wxString()));
        } else {
            auto& model = TrxModel::instance();
            auto& splits = TrxSplitModel::instance();
            const wxString savepoint = "MMEX_POCKETBASE_SPLIT";
            bool saved = false;
            bool savepointActive = false;
            try {
                model.db_savepoint(savepoint);
                savepointActive = true;
                TrxData replacement = selectedTransaction;
                saved = hasLocal ? model.update_data_n(replacement) : model.import_data_n(replacement, id);
                for (const auto& entry : localGroup) {
                    if (saved && !selectedSplits.count(entry.first)) saved = splits.unsafe_remove_id(entry.first);
                }
                for (const auto& entry : selectedSplits) {
                    if (!saved) break;
                    TrxSplitData split = entry.second;
                    saved = localGroup.count(entry.first) ? splits.update_data_n(split) : splits.import_data_n(split, entry.first);
                }
                if (!saved) model.db_rollback(savepoint);
                model.db_release_savepoint(savepoint);
                savepointActive = false;
            } catch (const wxSQLite3Exception& e) {
                result.message = wxString::Format("Could not save split transaction: %s", e.GetMessage());
                if (savepointActive) {
                    try {
                        model.db_rollback(savepoint);
                        model.db_release_savepoint(savepoint);
                    } catch (const wxSQLite3Exception& rollbackError) {
                        result.message += wxString::Format(" Rollback failed: %s. Check the local database.", rollbackError.GetMessage());
                    }
                }
                saved = false;
                failed = true;
            }
            if (!saved || failed) {
                model.reset_cache();
                splits.reset_cache();
                if (result.message.empty()) result.message = "Could not save the split transaction; local changes were rolled back.";
                failed = true;
                break;
            }
            if (hasLocal) ++updated; else ++imported;
            if (splitConflictResolved)
                result.conflictDetails.push_back(makeConflictDetail("CHECKINGACCOUNT_V1_SPLIT_GROUP",
                    wxString::Format("%lld", id.GetValue()), localParent->second.to_json(), remoteTransaction.to_json(),
                    "Resolved using remote version", wxString()));
        }
    }

    for (const auto& transaction : transactions) {
        if (failed) break;
        if (handledInvestmentTransactions.count(transaction.id())) continue;
        if (localSplitGroups.count(transaction.id()) || remoteSplitGroups.count(transaction.id())) continue;
        if (localUnsupported.count(transaction.m_id) || !supportedTransaction(transaction)) {
            ++skipped;
            const bool commissionSkip = shareCommissionTransactions.count(transaction.m_id) > 0;
            if (commissionSkip) ++skippedKnownCommission;
            noteUnresolved("Local transaction", transaction.m_id, commissionSkip
                ? "associated share commission split group cannot be synchronized."
                : "unsupported type or investment details.");
            continue;
        }
        const bool validAccounts = validTransactionAccounts(transaction, localAccounts,
            includeInvestmentTransactions && localEligibleInvestment.count(transaction.m_id));
        const bool validPayee = transaction.m_payee_id_n <= 0 || localPayees.count(transaction.m_payee_id_n);
        const bool validCategory = transaction.m_category_id_n <= 0 || localCategories.count(transaction.m_category_id_n);
        if (!validAccounts || !validPayee || !validCategory) {
            ++conflicts;
            wxString reason;
            if (!validAccounts)
                reason += wxString::Format(" invalid or missing ACCOUNTID %lld / TOACCOUNTID %lld;",
                    transaction.m_account_id.GetValue(), transaction.m_to_account_id_n.GetValue());
            if (!validPayee) reason += wxString::Format(" missing PAYEEID %lld;", transaction.m_payee_id_n.GetValue());
            if (!validCategory) reason += wxString::Format(" missing CATEGID %lld;", transaction.m_category_id_n.GetValue());
            unresolvedDetails += wxString::Format("\nLocal transaction %lld:%s", transaction.m_id.GetValue(), reason);
            continue;
        }

        const auto found = remoteByBusinessId.find(transaction.m_id);
        const bool exists = found != remoteByBusinessId.end();
        if (exists && remoteUnsupported.count(transaction.m_id)) {
            ++skipped;
            noteUnresolved("Transaction", transaction.m_id, "remote investment details are unsupported.");
            continue;
        }
        wxString payload = transaction.to_json();
        rapidjson::Document localRecord;
        const auto payloadUtf8 = payload.utf8_string();
        localRecord.Parse(payloadUtf8.data());
        if (localRecord.HasParseError() || !localRecord.IsObject()) {
            ++conflicts;
            noteUnresolved("Local transaction", transaction.m_id, "could not serialize the record.");
            continue;
        }
        normalizeTransactionRecord(localRecord, localRecord.GetAllocator());
        rapidjson::Document uploadRecord;
        uploadRecord.Parse(payloadUtf8.data());
        normalizeTransactionRecord(uploadRecord, uploadRecord.GetAllocator(), false);
        rapidjson::StringBuffer bodyBuffer;
        rapidjson::Writer<rapidjson::StringBuffer> bodyWriter(bodyBuffer);
        uploadRecord.Accept(bodyWriter);
        const wxString uploadPayload = wxString::FromUTF8(bodyBuffer.GetString());
        if (exists) {
            rapidjson::Document remoteRecord;
            remoteRecord.Parse(found->second.second.c_str());
            if (remoteRecord.HasParseError() || !remoteRecord.IsObject()) {
                ++conflicts;
                noteUnresolved("Remote transaction", transaction.m_id, "invalid record.");
                continue;
            }
            normalizeTransactionRecord(remoteRecord, remoteRecord.GetAllocator());
            if (PocketBaseRecordEqual(localRecord, remoteRecord)) {
                ++unchanged;
                continue;
            }
            if (localLinked.count(transaction.m_id) || localShares.count(transaction.m_id)
                || remoteLinked.count(transaction.m_id) || remoteShares.count(transaction.m_id)) {
                ++skipped;
                noteUnresolved("Transaction", transaction.m_id, "investment-linked conflict cannot be resolved independently.");
                continue;
            }
            const auto outcome = resolveRecordConflict<TrxData>("CHECKINGACCOUNT_V1", TrxCol::NAME_TRANSID,
                transaction, found->second, TrxModel::instance(),
                [&](const rapidjson::Value& record, int64 id, TrxData& replacement) {
                    std::set<int64> accounts, payees, categories;
                    for (const auto& item : AccountModel::instance().find_data_a()) accounts.insert(item.id());
                    for (const auto& item : PayeeModel::instance().find_data_a()) payees.insert(item.id());
                    for (const auto& item : CategoryModel::instance().find_data_a()) categories.insert(item.id());
                    return decodeTransaction(record, id, replacement, accounts, payees, categories)
                        && referencesMatch(replacement, {}, false);
                }, [&](const TrxData& candidate) { return referencesMatch(candidate, {}, false); },
                writer, options, result.conflictDetails, result.message, uploadPayload,
                std::function<bool(const TrxData&, const rapidjson::Value&)>(transactionRepresentable));
            if (outcome == ConflictResult::Resolved) ++updated;
            else if (outcome == ConflictResult::Skipped) {
                ++conflicts;
                noteUnresolved("Transaction", transaction.m_id,
                    options.resolveConflict ? "conflict skipped." : "a conflict resolver is not available.");
            }
            else { failed = true; break; }
            continue;
        }

        if (!loadDependencies()) { failed = true; break; }
        if (!referencesMatchSnapshot(transaction)) {
            ++conflicts;
            noteUnresolved("Local transaction", transaction.m_id, "referenced account, currency, payee or category differs or is missing.");
            continue;
        }
        if (!writer.post("CHECKINGACCOUNT_V1", uploadPayload, result.message)) {
            if (transaction.m_amount == 0.0 && result.message.Contains("TRANSAMOUNT")) {
                result.message = "PocketBase rejected a zero-value transaction: CHECKINGACCOUNT_V1.TRANSAMOUNT is marked Required, which rejects zero. Make this Number field optional in PocketBase and retry. The schema import files have been corrected.";
            }
            failed = true;
            break;
        }
        ++created;
    }

    if (!failed) {
        result.message = wxString::Format("Transaction sync complete: %zu downloaded, %zu created, %zu updated, %zu unchanged, %zu skipped (unsupported or investment-linked), %zu conflicts.",
            imported, created, updated, unchanged, skipped, conflicts);
        if (skippedShareSplitGroups)
            result.message += wxString::Format(" %zu share commission split groups were not synchronized.", skippedShareSplitGroups);
    }
    if (!unresolvedDetails.empty()) result.message += "\nUnresolved transaction details:" + unresolvedDetails;
    result.imported = imported;
    result.created = created;
    result.updated = updated;
    result.unchanged = unchanged;
    result.skipped = skipped;
    result.conflicts = conflicts;
    result.ok = !failed;
    if (knownCommissionSkips) *knownCommissionSkips = skippedKnownCommission;
    return result;
}
}

PocketBaseSyncResult PocketBaseSyncService::syncTransactions(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    return syncTransactionsImpl(base, token, false, options);
}

PocketBaseSyncAllResult PocketBaseSyncService::syncAll(const wxString& base, const wxString& token, const PocketBaseSyncOptions& options)
{
    PocketBaseSyncAllResult all;
    if (token.empty()) {
        all.total.message = "Sign in before syncing.";
        return all;
    }
    std::map<wxString, bool> completed;
    const auto runStep = [&](const char* name, const std::vector<const char*>& prerequisites,
                             PocketBaseSyncResult (*sync)(const wxString&, const wxString&, const PocketBaseSyncOptions&)) {
        PocketBaseSyncStepResult step;
        step.name = wxString::FromUTF8(name);
        wxString missing;
        for (const auto* prerequisite : prerequisites)
            if (!completed.count(wxString::FromUTF8(prerequisite))) {
                if (!missing.IsEmpty()) missing += ", ";
                missing += wxString::FromUTF8(prerequisite);
            }
        if (!missing.IsEmpty()) {
            step.message = wxString::Format("Not attempted because %s failed. Resolve that first.", missing);
            all.steps.push_back(step);
            return;
        }
        step.attempted = true;
        const auto result = sync(base, token, options);
        step.ok = result.ok;
        step.imported = result.imported;
        step.created = result.created;
        step.updated = result.updated;
        step.unchanged = result.unchanged;
        step.skipped = result.skipped;
        step.conflicts = result.conflicts;
        step.message = result.message;
        step.conflictDetails = result.conflictDetails;
        all.total.imported += result.imported;
        all.total.created += result.created;
        all.total.updated += result.updated;
        all.total.unchanged += result.unchanged;
        all.total.skipped += result.skipped;
        all.total.conflicts += result.conflicts;
        all.steps.push_back(step);
        if (result.ok) completed.emplace(step.name, true);
    };
    // Order matches the audited dependency chain: accounts need currencies,
    // payees need categories, transactions need accounts, categories and
    // payees. syncInvestments re-runs the earlier entities internally (with
    // its own readiness gating), which is safe and idempotent; keep it as is.
    runStep("Currencies", {}, &PocketBaseSyncService::syncCurrencies);
    runStep("Accounts", {"Currencies"}, &PocketBaseSyncService::syncAccounts);
    runStep("Categories", {}, &PocketBaseSyncService::syncCategories);
    runStep("Payees", {"Categories"}, &PocketBaseSyncService::syncPayees);
    runStep("Transactions", {"Accounts", "Categories", "Payees"}, &PocketBaseSyncService::syncTransactions);
    runStep("Investments", {"Currencies", "Accounts", "Categories", "Payees"}, &PocketBaseSyncService::syncInvestments);

    size_t done = 0;
    for (const auto& step : all.steps)
        if (step.attempted && step.ok) ++done;
    all.total.ok = done > 0;
    all.total.message = wxString::Format("Sync all finished: %zu of %zu steps completed, %zu downloaded, %zu created, %zu updated, %zu unchanged, %zu skipped, %zu conflicts.",
        done, all.steps.size(), all.total.imported, all.total.created, all.total.updated,
        all.total.unchanged, all.total.skipped, all.total.conflicts);
    if (done == 0)
        all.outcome = PocketBaseSyncAllResult::Outcome::Failed;
    else if (done == all.steps.size() && all.total.conflicts == 0 && all.total.skipped == 0)
        all.outcome = PocketBaseSyncAllResult::Outcome::Success;
    else
        all.outcome = PocketBaseSyncAllResult::Outcome::PartialSuccess;
    return all;
}

