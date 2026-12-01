#include "base/_defs.h"
#include <rapidjson/document.h>
#include <curl/curl.h>
#include <wx/progdlg.h>
#include <chrono>

#include "util/_util.h"
#include "PocketBasePref.h"
#include "pocketbase/PocketBaseSync.h"

namespace {
size_t PocketBaseWrite(char* data, size_t size, size_t count, void* context)
{
    static_cast<std::string*>(context)->append(data, size * count);
    return size * count;
}
}

wxBEGIN_EVENT_TABLE(PocketBasePref, wxPanel)
    EVT_BUTTON(wxID_HIGHEST + 80, PocketBasePref::OnPocketBaseLogin)
    EVT_BUTTON(wxID_HIGHEST + 82, PocketBasePref::OnPocketBaseLogout)
    EVT_BUTTON(wxID_HIGHEST + 83, PocketBasePref::OnPocketBaseSyncCurrencies)
    EVT_BUTTON(wxID_HIGHEST + 84, PocketBasePref::OnPocketBaseSyncAccounts)
    EVT_BUTTON(wxID_HIGHEST + 85, PocketBasePref::OnPocketBaseSyncCategories)
    EVT_BUTTON(wxID_HIGHEST + 86, PocketBasePref::OnPocketBaseSyncPayees)
    EVT_BUTTON(wxID_HIGHEST + 87, PocketBasePref::OnPocketBaseSyncTransactions)
    EVT_BUTTON(wxID_HIGHEST + 88, PocketBasePref::OnPocketBaseSyncInvestments)
wxEND_EVENT_TABLE()

PocketBasePref::PocketBasePref(wxWindow* parent)
    : PrefBase()
{
    wxPanel::Create(parent, wxID_ANY);
    auto* outer = new wxBoxSizer(wxVERTICAL);
    SetSizer(outer);
    auto* panel = new wxScrolledWindow(this, wxID_ANY);
    outer->Add(panel, wxSizerFlags(1).Expand());
    auto* sizer = new wxBoxSizer(wxVERTICAL);
    panel->SetSizer(sizer);
    auto* box = new wxStaticBox(panel, wxID_STATIC, "PocketBase");
    auto* boxSizer = new wxStaticBoxSizer(box, wxVERTICAL);
    sizer->Add(boxSizer, wxSizerFlags(g_flagsExpand));
    auto* grid = new wxFlexGridSizer(0, 2, 0, 10);
    grid->AddGrowableCol(1);
    boxSizer->Add(grid, wxSizerFlags(g_flagsExpand));
    grid->Add(new wxStaticText(box, wxID_ANY, _t("Instance URL")), g_flagsH);
    m_pocketbase_url = new wxTextCtrl(box, wxID_ANY,
        SettingModel::instance().getString("POCKETBASE_URL", ""), wxDefaultPosition, wxSize(300, -1));
    grid->Add(m_pocketbase_url, 1, wxEXPAND | wxALL, 5);
    grid->Add(new wxStaticText(box, wxID_ANY, _t("Account email")), g_flagsH);
    m_pocketbase_email = new wxTextCtrl(box, wxID_ANY,
        SettingModel::instance().getString("POCKETBASE_EMAIL", ""), wxDefaultPosition, wxSize(300, -1));
    grid->Add(m_pocketbase_email, 1, wxEXPAND | wxALL, 5);
    grid->Add(new wxStaticText(box, wxID_ANY, _t("Password")), g_flagsH);
    m_pocketbase_password = new wxTextCtrl(box, wxID_ANY, "", wxDefaultPosition, wxSize(300, -1), wxTE_PASSWORD);
    grid->Add(m_pocketbase_password, 1, wxEXPAND | wxALL, 5);

    const bool signedIn = !SettingModel::instance().getString("POCKETBASE_TOKEN", "").empty();
    m_pocketbase_login = new wxButton(box, wxID_HIGHEST + 80, signedIn ? _t("Check session") : _t("Sign in"));
    m_pocketbase_logout = new wxButton(box, wxID_HIGHEST + 82, _t("Sign out"));
    m_pocketbase_logout->Enable(signedIn);
    auto* sessionActions = new wxBoxSizer(wxHORIZONTAL);
    sessionActions->Add(m_pocketbase_login, wxSizerFlags(1).Expand().Border(wxRIGHT, 8));
    sessionActions->Add(m_pocketbase_logout, wxSizerFlags(1).Expand());
    boxSizer->Add(sessionActions, wxSizerFlags(g_flagsExpand).Border(wxALL, 8));
    m_pocketbase_status = new wxTextCtrl(box, wxID_ANY,
        signedIn ? _t("Saved session available") : _t("Not signed in"),
        wxDefaultPosition, FromDIP(wxSize(-1, 80)), wxTE_MULTILINE | wxTE_READONLY);
    boxSizer->Add(m_pocketbase_status, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, 8));

    m_pocketbase_sync_currencies = new wxButton(box, wxID_HIGHEST + 83, _t("Sync currencies"));
    m_pocketbase_sync_accounts = new wxButton(box, wxID_HIGHEST + 84, _t("Sync accounts"));
    m_pocketbase_sync_categories = new wxButton(box, wxID_HIGHEST + 85, _t("Sync categories"));
    m_pocketbase_sync_payees = new wxButton(box, wxID_HIGHEST + 86, _t("Sync payees"));
    m_pocketbase_sync_transactions = new wxButton(box, wxID_HIGHEST + 87, _t("Sync transactions"));
    m_pocketbase_sync_investments = new wxButton(box, wxID_HIGHEST + 88, _t("Sync investments"));
    auto* actions = new wxGridSizer(2, 8, 8);
    for (auto* button : {m_pocketbase_sync_currencies, m_pocketbase_sync_accounts,
             m_pocketbase_sync_categories, m_pocketbase_sync_payees,
             m_pocketbase_sync_transactions, m_pocketbase_sync_investments}) {
        button->Enable(signedIn);
        actions->Add(button, wxSizerFlags(1).Expand());
    }
    boxSizer->Add(actions, wxSizerFlags(g_flagsExpand).Border(wxALL, 8));
    auto* investmentHelp = new wxStaticText(box, wxID_ANY,
        _t("Investments include assets, stocks, price history, linked transactions and share lot details."));
    investmentHelp->Wrap(380);
    boxSizer->Add(investmentHelp, wxSizerFlags(g_flagsV).Border(wxLEFT | wxRIGHT | wxBOTTOM, 8));
    boxSizer->Add(new wxStaticText(box, wxID_ANY, _t("Use HTTPS for remote instances.")),
        wxSizerFlags(g_flagsV).Border(wxALL, 8));
    auto* deletionHelp = new wxStaticText(box, wxID_ANY,
        _t("Missing records are not treated as deletions and may be imported again."));
    deletionHelp->Wrap(380);
    boxSizer->Add(deletionHelp, wxSizerFlags(g_flagsV).Border(wxLEFT | wxRIGHT | wxBOTTOM, 8));
    auto* conflictHelp = new wxStaticText(box, wxID_ANY,
        _t("Currency, account, category, payee, transaction and stock price history conflicts can be resolved here. Investment-linked conflicts and unsupported share commission groups are left unchanged; independent sync steps continue."));
    conflictHelp->Wrap(380);
    boxSizer->Add(conflictHelp, wxSizerFlags(g_flagsV).Border(wxLEFT | wxRIGHT | wxBOTTOM, 8));
    SetBoldFontToStaticBoxHeader(box);
    panel->SetScrollRate(6, 6);
    panel->FitInside();
}

bool PocketBasePref::SaveSettings()
{
    SettingModel::instance().saveString("POCKETBASE_URL", m_pocketbase_url->GetValue().Trim(false).Trim());
    SettingModel::instance().saveString("POCKETBASE_EMAIL", m_pocketbase_email->GetValue().Trim(false).Trim());
    return true;
}

void PocketBasePref::OnPocketBaseLogin(wxCommandEvent&)
{
    wxString base = m_pocketbase_url->GetValue().Trim(false).Trim();
    while (base.EndsWith("/")) base.RemoveLast();
    SettingModel::instance().saveString("POCKETBASE_URL", base);
    SettingModel::instance().saveString("POCKETBASE_EMAIL", m_pocketbase_email->GetValue().Trim(false).Trim());
    const wxString token = SettingModel::instance().getString("POCKETBASE_TOKEN", "");
    m_pocketbase_auth_check = !token.empty() && m_pocketbase_password->GetValue().empty();
    const wxString endpoint = base + (m_pocketbase_auth_check
        ? "/api/collections/users/auth-refresh"
        : "/api/collections/users/auth-with-password");
    std::string requestBody;
    if (m_pocketbase_auth_check) {
        requestBody = "{}";
    } else {
        rapidjson::Document body;
        body.SetObject();
        auto& alloc = body.GetAllocator();
        const auto email = m_pocketbase_email->GetValue().Trim(false).Trim().utf8_string();
        const auto password = m_pocketbase_password->GetValue().utf8_string();
        body.AddMember("identity", rapidjson::Value(email.c_str(), alloc), alloc);
        body.AddMember("password", rapidjson::Value(password.c_str(), alloc), alloc);
        rapidjson::StringBuffer buffer;
        rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
        body.Accept(writer);
        requestBody = buffer.GetString();
    }
    m_pocketbase_password->Clear();
    m_pocketbase_status->SetValue("Connecting…");
    m_pocketbase_status->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
    m_pocketbase_login->Disable();
    CURL* curl = curl_easy_init();
    std::string responseBody;
    long status = 0;
    if (curl) {
        struct curl_slist* headers = nullptr;
        headers = curl_slist_append(headers, "Content-Type: application/json");
        if (m_pocketbase_auth_check) {
            const auto auth = std::string("Authorization: ") + token.utf8_string().data();
            headers = curl_slist_append(headers, auth.c_str());
        }
        const auto url = endpoint.utf8_string();
        curl_easy_setopt(curl, CURLOPT_URL, url.data());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, requestBody.data());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(requestBody.size()));
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, PocketBaseWrite);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseBody);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        const CURLcode result = curl_easy_perform(curl);
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
        if (result != CURLE_OK) {
            m_pocketbase_login->Enable();
            m_pocketbase_status->SetValue("PocketBase connection failed: " + wxString::FromUTF8(curl_easy_strerror(result)));
            return;
        }
    } else {
        m_pocketbase_login->Enable();
        m_pocketbase_status->SetValue("Could not initialize the HTTP client.");
        return;
    }
    if (status < 200 || status >= 300) {
        m_pocketbase_login->Enable();
        rapidjson::Document error;
        error.Parse(responseBody.c_str());
        wxString message = wxString::Format("PocketBase request failed (%ld).", status);
        if (!error.HasParseError() && error.IsObject() && error.HasMember("message") && error["message"].IsString())
            message += " " + wxString::FromUTF8(error["message"].GetString());
        else if (!responseBody.empty()) message += " " + wxString::FromUTF8(responseBody.c_str());
        m_pocketbase_status->SetValue(message);
        return;
    }
    rapidjson::Document result;
    result.Parse(responseBody.c_str());
    if (result.HasParseError() || !result.IsObject() || !result.HasMember("token") || !result["token"].IsString()) {
        m_pocketbase_status->SetValue("PocketBase returned an invalid authentication response.");
        m_pocketbase_login->Enable();
        return;
    }
    SettingModel::instance().saveString("POCKETBASE_TOKEN", wxString::FromUTF8(result["token"].GetString()));
    m_pocketbase_status->SetValue("Signed in. Session saved in this MMEX database.");
    m_pocketbase_status->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
    m_pocketbase_login->SetLabel("Check session");
    m_pocketbase_login->Enable();
    m_pocketbase_logout->Enable();
    m_pocketbase_sync_currencies->Enable();
    m_pocketbase_sync_accounts->Enable();
    m_pocketbase_sync_categories->Enable();
    m_pocketbase_sync_payees->Enable();
    m_pocketbase_sync_transactions->Enable();
    m_pocketbase_sync_investments->Enable();
    m_pocketbase_auth_check = false;
}

void PocketBasePref::OnPocketBaseLogout(wxCommandEvent&)
{
    SettingModel::instance().saveString("POCKETBASE_TOKEN", "");
    m_pocketbase_login->SetLabel("Sign in");
    m_pocketbase_logout->Disable();
    m_pocketbase_sync_currencies->Disable();
    m_pocketbase_sync_accounts->Disable();
    m_pocketbase_sync_categories->Disable();
    m_pocketbase_sync_payees->Disable();
    m_pocketbase_sync_transactions->Disable();
    m_pocketbase_sync_investments->Disable();
    m_pocketbase_status->SetValue("Signed out.");
    m_pocketbase_status->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
}

void PocketBasePref::RunSync(PocketBaseSyncResult (*sync)(const wxString&, const wxString&, const PocketBaseSyncOptions&))
{
    const wxString base = m_pocketbase_url->GetValue().Trim(false).Trim();
    const wxString token = SettingModel::instance().getString("POCKETBASE_TOKEN", "");
    PocketBaseSyncResult result;
    {
        wxProgressDialog progress(_t("PocketBase synchronization"), _t("Connecting"), 100, this,
            wxPD_APP_MODAL | wxPD_ELAPSED_TIME);
        auto nextUpdate = std::chrono::steady_clock::time_point{};
        PocketBaseSyncOptions options;
        options.progress = [&](const wxString& message) {
            const auto now = std::chrono::steady_clock::now();
            if (now >= nextUpdate) {
                nextUpdate = now + std::chrono::milliseconds(250);
                progress.Pulse(message);
            }
        };
        options.resolveConflict = [&](const wxString& collection, const wxString& id,
            const wxString& local, const wxString& remote) {
            wxDialog dialog(&progress, wxID_ANY, _t("Resolve synchronization conflict"),
                wxDefaultPosition, wxSize(850, 500), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
            auto* layout = new wxBoxSizer(wxVERTICAL);
            dialog.SetSizer(layout);
            wxString warningText = wxString::Format(_t("Record %s (%s) differs. The same ID may represent different records. "
                "Replacing it also affects related records. Back up both databases and stop other clients; "
                "the server cannot lock this record."), id, collection);
            if (collection == "CHECKINGACCOUNT_V1")
                warningText += "\n" + _t("The chosen version also determines whether this transaction is deleted or restored.");
            else if (collection == "CHECKINGACCOUNT_V1_SPLIT_GROUP")
                warningText += "\n" + _t("The chosen version replaces the entire transaction and its split details. Extra split records on the other side will be deleted. Tagged splits cannot be removed.");
            auto* warning = new wxStaticText(&dialog, wxID_ANY, warningText);
            warning->Wrap(800);
            layout->Add(warning, wxSizerFlags().Expand().Border(wxALL, 10));
            auto* columns = new wxBoxSizer(wxHORIZONTAL);
            for (const auto& entry : {std::make_pair(_t("Local"), local), std::make_pair(_t("Remote"), remote)}) {
                auto* column = new wxBoxSizer(wxVERTICAL);
                column->Add(new wxStaticText(&dialog, wxID_ANY, entry.first), wxSizerFlags().Border(wxBOTTOM, 5));
                column->Add(new wxTextCtrl(&dialog, wxID_ANY, entry.second, wxDefaultPosition, wxDefaultSize,
                    wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL), wxSizerFlags(1).Expand());
                columns->Add(column, wxSizerFlags(1).Expand().Border(wxALL, 5));
            }
            layout->Add(columns, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, 5));
            auto* buttons = new wxBoxSizer(wxHORIZONTAL);
            buttons->Add(new wxButton(&dialog, wxID_YES, _t("Use local")), wxSizerFlags().Border(wxALL, 5));
            buttons->Add(new wxButton(&dialog, wxID_NO, _t("Use remote")), wxSizerFlags().Border(wxALL, 5));
            buttons->Add(new wxButton(&dialog, wxID_CANCEL, _t("Skip")), wxSizerFlags().Border(wxALL, 5));
            layout->Add(buttons, wxSizerFlags().Center());
            dialog.Bind(wxEVT_BUTTON, [&](wxCommandEvent&) { dialog.EndModal(wxID_YES); }, wxID_YES);
            dialog.Bind(wxEVT_BUTTON, [&](wxCommandEvent&) { dialog.EndModal(wxID_NO); }, wxID_NO);
            const int selection = dialog.ShowModal();
            if (selection == wxID_YES) return PocketBaseConflictChoice::Local;
            if (selection == wxID_NO) return PocketBaseConflictChoice::Remote;
            return PocketBaseConflictChoice::Skip;
        };
        result = sync(base, token, options);
    }
    m_pocketbase_status->SetValue(result.message);
    if (!result.ok || (sync == &PocketBaseSyncService::syncInvestments && (result.conflicts || result.skipped))) {
        const wxString title = result.ok ? _t("PocketBase synchronization needs attention")
                                         : _t("PocketBase synchronization failed");
        wxString details = result.message;
        if (!result.ok)
            details += "\n\n" + _t("Some changes may already have been applied. Check both sides before retrying.");
        wxDialog dialog(this, wxID_ANY, title,
            wxDefaultPosition, FromDIP(wxSize(700, 450)), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
        auto* layout = new wxBoxSizer(wxVERTICAL);
        dialog.SetSizer(layout);
        layout->Add(new wxTextCtrl(&dialog, wxID_ANY, details, wxDefaultPosition, wxDefaultSize,
            wxTE_MULTILINE | wxTE_READONLY), wxSizerFlags(1).Expand().Border(wxALL, 10));
        layout->Add(dialog.CreateButtonSizer(wxOK), wxSizerFlags().Center().Border(wxLEFT | wxRIGHT | wxBOTTOM, 10));
        dialog.ShowModal();
    }
}

void PocketBasePref::OnPocketBaseSyncCurrencies(wxCommandEvent&)
{
    RunSync(&PocketBaseSyncService::syncCurrencies);
}
void PocketBasePref::OnPocketBaseSyncAccounts(wxCommandEvent&)
{
    RunSync(&PocketBaseSyncService::syncAccounts);
}

void PocketBasePref::OnPocketBaseSyncCategories(wxCommandEvent&)
{
    RunSync(&PocketBaseSyncService::syncCategories);
}

void PocketBasePref::OnPocketBaseSyncPayees(wxCommandEvent&)
{
    RunSync(&PocketBaseSyncService::syncPayees);
}

void PocketBasePref::OnPocketBaseSyncTransactions(wxCommandEvent&)
{
    RunSync(&PocketBaseSyncService::syncTransactions);
}

void PocketBasePref::OnPocketBaseSyncInvestments(wxCommandEvent&)
{
    RunSync(&PocketBaseSyncService::syncInvestments);
}
