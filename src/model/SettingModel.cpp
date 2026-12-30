/*******************************************************
 Copyright (C) 2013,2014 Guan Lisheng (guanlisheng@gmail.com)
 Copyright (C) 2014 - 2022 Nikolay Akimov
 Copyright (C) 2021 Mark Whalley (mark@ipx.co.uk)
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

#include "base/_constants.h"
#include "util/mmPath.h"
#include "util/_util.h"

#include "SettingModel.h"
#include "PrefModel.h"

// -- contructor

// Initialize the global SettingModel table.
// Reset the SettingModel table or create the table if it does not exist.
SettingModel& SettingModel::instance(wxSQLite3Database* db)
{
    SettingModel& ins = Singleton<SettingModel>::instance();
    ins.reset_cache();
    ins.m_db = db;
    ins.ensure_table();
    ins.preload_cache();

    return ins;
}

// Return the static instance of SettingModel table.
SettingModel& SettingModel::instance()
{
    return Singleton<SettingModel>::instance();
}

// -- methods

// Returns true if key setting found
bool SettingModel::contains(const wxString& key)
{
    return (find_count(
        SettingCol::WHERE_SETTINGNAME(OP_EQ, key)
    ) > 0);
}

// Raw
void SettingModel::saveRaw(const wxString& key, const wxString& newValue)
{
    // search in cache
    const Data* setting_n = search_cache_n(SettingCol::SETTINGNAME(key));
    if (!setting_n) {
        // not found in cache; search in db
        for (int64 setting_id : find_id_a(
            SettingCol::WHERE_SETTINGNAME(OP_EQ, key)
        )) {
            setting_n = get_idN_data_n(setting_id);
        }
    }

    Data setting_d = setting_n ? *setting_n : Data();
    if (!setting_n) {
        setting_d.m_name = key;
    }
    setting_d.m_value = newValue;
    save_data_n(setting_d);
}

const wxString SettingModel::getRaw(const wxString& key, const wxString& defaultValue)
{
    // search in cache
    const Data* setting_n = search_cache_n(
        SettingCol::SETTINGNAME(key)
    );
    if (setting_n)
        return setting_n->m_value;

    // search in db
    for (const Data& setting_d : find_data_a(
        SettingCol::WHERE_SETTINGNAME(OP_EQ, key)
    )) {
        return setting_d.m_value;
    }

    // not found
    return defaultValue;
}

// String
void SettingModel::saveString(const wxString& key, const wxString& newValue)
{
    saveRaw(key, newValue);
}
const wxString SettingModel::getString(const wxString& key, const wxString& defaultValue)
{
    return getRaw(key, defaultValue);
}

// Bool
void SettingModel::saveBool(const wxString& key, bool newValue)
{
    saveRaw(key, wxString::Format("%s", newValue ? "TRUE" : "FALSE"));
}
bool SettingModel::getBool(const wxString& key, bool defaultValue)
{
    wxString rawValue = getRaw(key, "");
    if (rawValue == "TRUE") return true;
    if (rawValue == "FALSE") return false;
    return defaultValue; 
}

// Int
void SettingModel::saveInt(const wxString& key, int newValue)
{
    saveRaw(key, wxString::Format("%d", newValue));
}
int SettingModel::getInt(const wxString& key, int defaultValue)
{
    wxString rawValue = getRaw(key, "");
    if (!rawValue.IsEmpty() && rawValue.IsNumber())
        return wxAtoi(rawValue);
    return defaultValue;
}

// Colour
void SettingModel::saveColour(const wxString& key, const wxColour& newValue)
{
    saveRaw(key, wxString::Format("%d,%d,%d",
        newValue.Red(), newValue.Green(), newValue.Blue()
    ));
}
const wxColour SettingModel::getColour(const wxString& key, const wxColour& defaultValue)
{
    const wxString rawValue = getRaw(key, "");
    if (!rawValue.IsEmpty()) {
        wxRegEx pattern("([0-9]{1,3}),([0-9]{1,3}),([0-9]{1,3})");
        if (pattern.Matches(rawValue)) {
            const wxString r = pattern.GetMatch(rawValue, 1);
            const wxString g = pattern.GetMatch(rawValue, 2);
            const wxString b = pattern.GetMatch(rawValue, 3);
            return wxColour(wxAtoi(r), wxAtoi(g), wxAtoi(b));
        }
        else {
            return wxColour(rawValue);
        }
    }
    return defaultValue;
}

//-------------------------------------------------------------------
// Jdoc
void SettingModel::saveJdoc(const wxString& key, Document& newValue)
{
    wxString j_str = JSON_PrettyFormated(newValue);
    saveRaw(key, j_str);
}
void SettingModel::saveJdoc(const wxString& key, StringBuffer& newValue)
{
    wxString j_str = wxString::FromUTF8(newValue.GetString());
    saveRaw(key, j_str);
}
Document SettingModel::getJdoc(const wxString& key, const wxString& defaultValue)
{
    Document j_doc;
    wxString j_str = getRaw(key, defaultValue);
    j_doc.Parse(j_str.utf8_str());
    return j_doc;
}

// ArrayString
void SettingModel::saveArrayString(const wxString& key, const wxArrayString& a)
{
    StringBuffer json_buffer;
    PrettyWriter<StringBuffer> json_writer(json_buffer);
    json_writer.StartArray();
    for (const auto& value : a) {
        json_writer.String(value.utf8_str());
    }
    json_writer.EndArray();
    const wxString& json_string = wxString::FromUTF8(json_buffer.GetString());
    saveRaw(key, json_string);
    wxLogDebug("SettingModel::saveArrayString(%s): %s", key, json_string);
}

const wxArrayString SettingModel::getArrayString(const wxString& key)
{
    wxString rawValue = getRaw(key, "");
    Document j_doc;
    if (rawValue.IsEmpty() ||
        j_doc.Parse(rawValue.utf8_str()).HasParseError() ||
        !j_doc.IsArray()
    )
        return wxArrayString();

    wxArrayString a;
    wxLogDebug("{{{ SettingModel::getArrayString(%s)", key);
    for (rapidjson::SizeType i = 0; i < j_doc.Size(); i++) {
        wxASSERT(j_doc[i].IsString());
        const auto value = wxString::FromUTF8(j_doc[i].GetString());
        wxLogDebug("%s", value);
        a.Add(value);
    }
    wxLogDebug("}}}");
    return a;
}

void SettingModel::prependArrayItem(const wxString& key, const wxString& value, int limit)
{
    if (value.IsEmpty())
        return;

    const Data* setting_n = search_cache_n(SettingCol::SETTINGNAME(key));
    if (!setting_n) {
        for (int64 setting_id : find_id_a(
            SettingCol::WHERE_SETTINGNAME(OP_EQ, key)
        )) {
            setting_n = get_idN_data_n(setting_id);
        }
    }

    Data setting_d = setting_n ? *setting_n : Data();
    if (!setting_n) {
        setting_d.m_name = key;
    }

    wxArrayString a;
    a.Add(value);

    Document j_doc;
    if (!j_doc.Parse(setting_d.m_value.utf8_str()).HasParseError()
        && j_doc.IsArray()
    ) {
        int i = 1;
        for (auto& v : j_doc.GetArray()) {
            if (i >= limit && limit != -1) break;
            if (v.IsString()) {
                const auto item = wxString::FromUTF8(v.GetString());
                if (a.Index(item) == wxNOT_FOUND) {
                    a.Add(item);
                    i++;
                }
            }
        }
    }

    StringBuffer json_buffer;
    PrettyWriter<StringBuffer> json_writer(json_buffer);
    json_writer.StartArray();
    for (const auto& entry : a) {
        json_writer.String(entry.utf8_str());
    }
    json_writer.EndArray();

    setting_d.m_value = wxString::FromUTF8(json_buffer.GetString());
    save_data_n(setting_d);
}

//-------------------------------------------------------------------
// VIEWACCOUNTS
void SettingModel::saveViewAccounts(const wxString& newValue)
{
    saveString("VIEWACCOUNTS", newValue);
}
const wxString SettingModel::getViewAccounts()
{
    return getString("VIEWACCOUNTS", VIEW_ACCOUNTS_ALL_STR);
}

// THEME
void SettingModel::saveTheme(const wxString& newValue)
{
    saveString("THEME", newValue);
}
const wxString SettingModel::getTheme()
{
    return getString("THEME", "default");
}

// LASTFILENAME
const wxString SettingModel::getLastDbPath()
{
    wxString path = getString("LASTFILENAME", "");
    if (!mmPath::isPortableMode())
        return path;
    wxString vol = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetVolume();
    if (!vol.IsEmpty()) {
        wxFileName fname(path);
        fname.SetVolume(vol); // database should be on portable device
        if (fname.FileExists()) {
            path = fname.GetFullPath();
        }
    }
    return path;
}

//-------------------------------------------------------------------
// Trim usage settings in case if values greater than 500k
void SettingModel::shrinkUsageTable()
{
    const wxULongLong max_size = 524287;
    const wxULongLong file_size = wxFileName(mmPath::getPathUser(mmPath::SETTINGS)).GetSize();
    if (file_size < max_size)
        return;

    const wxString save_point = "SETTINGS_TRIM_USAGE";
    mmDate date = mmDate::today().minusDateSpan(wxDateSpan::Months(2));
    m_db->Savepoint(save_point);
    try {
        wxString sql = wxString::Format("delete from USAGE_V1 where USAGEDATE < \"%s\";",
            date.isoStart()
        );
        m_db->ExecuteUpdate(sql);
    }
    catch (const wxSQLite3Exception& /*e*/) {
        m_db->Rollback(save_point);
    }
    m_db->ReleaseSavepoint(save_point);
    m_db->Vacuum();
}

// Returns the number of records in the usage history table USAGE_V1.
int64 SettingModel::usageCount()
{
    int64 count = 0;
    try {
        wxSQLite3Statement stmt = m_db->PrepareStatement("SELECT COUNT(*) FROM USAGE_V1");
        wxSQLite3ResultSet q = stmt.ExecuteQuery();
        if (q.NextRow())
            count = q.GetInt64(0).GetValue();
        q.Finalize();
    }
    catch (const wxSQLite3Exception& e) {
        wxLogError("SettingModel::usageCount: Exception %s",
            e.GetMessage().utf8_str()
        );
    }
    return count;
}

// Deletes all records from the usage history table USAGE_V1 and
// compacts the settings database (VACUUM) to reclaim the free pages.
// Returns the number of deleted records, or -1 on error.
int64 SettingModel::purgeUsageData()
{
    const wxString save_point = "MMEX_Purge_Usage";
    m_db->Savepoint(save_point);
    try {
        const int64 deleted = m_db->ExecuteUpdate("DELETE FROM USAGE_V1");
        m_db->ReleaseSavepoint(save_point);
        m_db->Vacuum();
        return deleted;
    }
    catch (const wxSQLite3Exception& e) {
        wxLogError("SettingModel::purgeUsageData: Exception %s",
            e.GetMessage().utf8_str()
        );
        m_db->Rollback(save_point);
        return -1;
    }
}

row_t SettingModel::to_html_row()
{
    row_t row;
    for (const auto& setting_a: find_data_a(
        TableClause::ORDERBY(SettingCol::s_primary_name)
    )) {
        row(setting_a.m_name.ToStdWstring()) = setting_a.m_value;
    }
    return row;
}
