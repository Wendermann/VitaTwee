#include "x_client.hpp"

#include "util.hpp"

#include <curl/curl.h>
#include <json/json.h>

#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>

#include <ctime>
#include <cstdlib>
#include <map>
#include <memory>

namespace vitatwee {
namespace {

constexpr std::size_t kNetMemorySize = 4 * 1024 * 1024;

std::size_t write_callback(void* data, std::size_t size, std::size_t count, void* user) {
    const std::size_t length = size * count;
    static_cast<std::string*>(user)->append(static_cast<const char*>(data), length);
    return length;
}

Json::Value parse_json(const std::string& body, std::string& error) {
    Json::CharReaderBuilder builder;
    Json::Value root;
    std::string parse_errors;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
    if (!reader->parse(body.data(), body.data() + body.size(), &root, &parse_errors)) {
        error = "Nieprawidłowa odpowiedź JSON: " + parse_errors;
        return Json::Value();
    }
    return root;
}

std::string api_error(const HttpResponse& response) {
    if (response.status == 0) return "Błąd połączenia z X.";
    std::string parse_errors;
    const Json::Value root = parse_json(response.body, parse_errors);
    if (root.isObject()) {
        if (root["detail"].isString()) return root["detail"].asString();
        if (root["title"].isString()) return root["title"].asString();
        if (root["error"].isString()) return root["error"].asString();
        if (root["error_description"].isString()) return root["error_description"].asString();
    }
    return "X API zwróciło HTTP " + std::to_string(response.status) + ".";
}

bool parse_tokens(const HttpResponse& response, Account& account, std::string& error) {
    if (response.status != 200) {
        error = api_error(response);
        return false;
    }
    const Json::Value root = parse_json(response.body, error);
    if (!root.isObject() || !root["access_token"].isString()) {
        if (error.empty()) error = "Odpowiedź tokena jest nieprawidłowa.";
        return false;
    }
    account.access_token = root["access_token"].asString();
    if (root["refresh_token"].isString()) account.refresh_token = root["refresh_token"].asString();
    account.expires_at = std::time(nullptr) + (root["expires_in"].isNumeric() ? root["expires_in"].asInt64() : 7200) - 60;
    return true;
}

}

XClient::~XClient() {
    shutdown();
}

bool XClient::initialize(std::string& error) {
    if (initialized_) return true;
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        error = "Nie można zainicjalizować libcurl.";
        return false;
    }
    if (sceSysmoduleLoadModule(SCE_SYSMODULE_NET) < 0) {
        error = "Nie można załadować modułu sieci.";
        curl_global_cleanup();
        return false;
    }
    net_memory_ = std::malloc(kNetMemorySize);
    if (!net_memory_) {
        error = "Brak pamięci sieciowej.";
        sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
        curl_global_cleanup();
        return false;
    }
    SceNetInitParam params{};
    params.memory = net_memory_;
    params.size = kNetMemorySize;
    params.flags = 0;
    if (sceNetInit(&params) < 0 || sceNetCtlInit() < 0) {
        error = "Nie można zainicjalizować stosu sieciowego.";
        std::free(net_memory_);
        net_memory_ = nullptr;
        sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
        curl_global_cleanup();
        return false;
    }
    initialized_ = true;
    return true;
}

void XClient::shutdown() {
    if (!initialized_) return;
    curl_global_cleanup();
    sceNetCtlTerm();
    sceNetTerm();
    sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
    std::free(net_memory_);
    net_memory_ = nullptr;
    initialized_ = false;
}

HttpResponse XClient::request(const std::string& method, const std::string& url, const std::string& access_token, const std::string& content_type, const std::string& body, std::string& error) {
    std::lock_guard<std::mutex> lock(request_mutex_);
    CURL* curl = curl_easy_init();
    if (!curl) {
        error = "Nie można utworzyć zapytania HTTP.";
        return {};
    }
    std::string response_body;
    curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Accept: application/json");
    if (!access_token.empty()) {
        headers = curl_slist_append(headers, ("Authorization: Bearer " + access_token).c_str());
    }
    if (!content_type.empty()) {
        headers = curl_slist_append(headers, ("Content-Type: " + content_type).c_str());
    }
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    if (method == "POST") curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);
    curl_easy_setopt(curl, CURLOPT_CAINFO, "app0:assets/cacert.pem");
    curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "VitaTwee/1.0");
    const CURLcode result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (result != CURLE_OK) {
        error = std::string("Błąd sieci: ") + curl_easy_strerror(result);
        return {};
    }
    return {status, response_body};
}

bool XClient::exchange_code(const std::string& client_id, const std::string& redirect_uri, const std::string& code, const std::string& code_verifier, Account& account, std::string& error) {
    const std::string form =
        std::string("grant_type=authorization_code") +
        "&code=" + url_encode(code) +
        "&redirect_uri=" + url_encode(redirect_uri) +
        "&client_id=" + url_encode(client_id) +
        "&code_verifier=" + url_encode(code_verifier);
    std::string request_error;
    const HttpResponse response = request("POST", "https://api.x.com/2/oauth2/token", "", "application/x-www-form-urlencoded", form, request_error);
    if (response.status == 0) {
        error = request_error;
        return false;
    }
    account.client_id = client_id;
    return parse_tokens(response, account, error);
}

bool XClient::refresh(Account& account, std::string& error) {
    if (account.refresh_token.empty() || account.client_id.empty()) {
        error = "Brak refresh tokena lub Client ID.";
        return false;
    }
    const std::string form =
        std::string("grant_type=refresh_token") +
        "&refresh_token=" + url_encode(account.refresh_token) +
        "&client_id=" + url_encode(account.client_id);
    std::string request_error;
    const HttpResponse response = request("POST", "https://api.x.com/2/oauth2/token", "", "application/x-www-form-urlencoded", form, request_error);
    if (response.status == 0) {
        error = request_error;
        return false;
    }
    return parse_tokens(response, account, error);
}

bool XClient::get_me(Account& account, std::string& error) {
    std::string request_error;
    const HttpResponse response = request("GET", "https://api.x.com/2/users/me?user.fields=username,name", account.access_token, "", "", request_error);
    if (response.status == 0) {
        error = request_error;
        return false;
    }
    if (response.status != 200) {
        error = api_error(response);
        return false;
    }
    const Json::Value root = parse_json(response.body, error);
    if (!root.isObject() || !root["data"].isObject()) {
        if (error.empty()) error = "Nie można odczytać profilu X.";
        return false;
    }
    const Json::Value& data = root["data"];
    account.id = data["id"].asString();
    account.username = data["username"].asString();
    account.display_name = data["name"].asString();
    if (account.username.empty()) account.username = account.id;
    if (account.id.empty()) {
        error = "Profil X nie zwrócił identyfikatora.";
        return false;
    }
    return true;
}

bool XClient::get_home_timeline(Account& account, Timeline& timeline, std::string& error) {
    if (account.expires_at > 0 && account.expires_at < std::time(nullptr) + 300 && !account.refresh_token.empty()) {
        if (!refresh(account, error)) return false;
    }
    const std::string url =
        "https://api.x.com/2/users/" + url_encode(account.id) +
        "/timelines/reverse_chronological?max_results=20"
        "&tweet.fields=created_at,author_id,public_metrics"
        "&expansions=author_id&user.fields=username,name";
    std::string request_error;
    const HttpResponse response = request("GET", url, account.access_token, "", "", request_error);
    if (response.status == 0) {
        error = request_error;
        return false;
    }
    if (response.status != 200) {
        error = api_error(response);
        return false;
    }
    const Json::Value root = parse_json(response.body, error);
    if (!root.isObject()) {
        if (error.empty()) error = "Nieprawidłowa odpowiedź osi czasu.";
        return false;
    }
    std::map<std::string, Json::Value> users;
    if (root["includes"]["users"].isArray()) {
        for (const Json::Value& user : root["includes"]["users"]) {
            users[user["id"].asString()] = user;
        }
    }
    timeline.posts.clear();
    if (root["data"].isArray()) {
        for (const Json::Value& item : root["data"]) {
            Post post;
            post.id = item["id"].asString();
            post.author_id = item["author_id"].asString();
            post.text = item["text"].asString();
            post.created_at = item["created_at"].asString();
            const Json::Value& metrics = item["public_metrics"];
            post.replies = metrics["reply_count"].asInt();
            post.reposts = metrics["retweet_count"].asInt();
            post.likes = metrics["like_count"].asInt();
            const auto user = users.find(post.author_id);
            if (user != users.end()) {
                post.author_username = user->second["username"].asString();
                post.author_name = user->second["name"].asString();
            }
            timeline.posts.push_back(post);
        }
    }
    timeline.next_token = root["meta"]["next_token"].asString();
    return true;
}

}
