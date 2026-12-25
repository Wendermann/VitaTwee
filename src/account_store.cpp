#include "account_store.hpp"

#include <json/json.h>

#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>

#include <algorithm>
#include <cstdio>
#include <memory>

namespace vitatwee {
namespace {

bool read_file(const std::string& path, std::string& data, std::string& error) {
    const int fd = sceIoOpen(path.c_str(), SCE_O_RDONLY, 0);
    if (fd < 0) {
        error = "Nie można otworzyć pliku kont.";
        return false;
    }
    const auto size = sceIoLseek(fd, 0, SEEK_END);
    sceIoLseek(fd, 0, SEEK_SET);
    if (size <= 0) {
        sceIoClose(fd);
        data.clear();
        return true;
    }
    data.resize(static_cast<std::size_t>(size));
    const int received = sceIoRead(fd, data.data(), static_cast<unsigned int>(size));
    sceIoClose(fd);
    if (received != size) {
        error = "Nie można odczytać pliku kont.";
        return false;
    }
    return true;
}

bool write_file(const std::string& path, const std::string& data, std::string& error) {
    sceIoMkdir("ux0:data/vitatwee", 0700);
    const int fd = sceIoOpen(path.c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0600);
    if (fd < 0) {
        error = "Nie można zapisać pliku kont.";
        return false;
    }
    const int written = sceIoWrite(fd, data.data(), static_cast<unsigned int>(data.size()));
    sceIoClose(fd);
    if (written != static_cast<int>(data.size())) {
        error = "Nie można zapisać całego pliku kont.";
        return false;
    }
    return true;
}

Json::Value account_to_json(const Account& account) {
    Json::Value value(Json::objectValue);
    value["id"] = account.id;
    value["username"] = account.username;
    value["display_name"] = account.display_name;
    value["client_id"] = account.client_id;
    value["access_token"] = account.access_token;
    value["refresh_token"] = account.refresh_token;
    value["expires_at"] = Json::Int64(account.expires_at);
    return value;
}

}

bool AccountStore::load(std::string& error) {
    accounts_.clear();
    active_id_.clear();
    SceIoStat stat{};
    if (sceIoGetstat(path_.c_str(), &stat) < 0) return true;
    std::string data;
    if (!read_file(path_, data, error)) return false;
    if (data.empty()) return true;

    Json::CharReaderBuilder builder;
    Json::Value root;
    std::string parse_errors;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
    if (!reader->parse(data.data(), data.data() + data.size(), &root, &parse_errors)) {
        error = "Uszkodzony plik kont: " + parse_errors;
        return false;
    }
    if (!root.isObject() || !root["accounts"].isArray()) {
        error = "Nieprawidłowy format pliku kont.";
        return false;
    }
    for (const Json::Value& item : root["accounts"]) {
        Account account;
        account.id = item["id"].asString();
        account.username = item["username"].asString();
        account.display_name = item["display_name"].asString();
        account.client_id = item["client_id"].asString();
        account.access_token = item["access_token"].asString();
        account.refresh_token = item["refresh_token"].asString();
        account.expires_at = item["expires_at"].asInt64();
        if (!account.id.empty() && !account.access_token.empty()) {
            accounts_.push_back(account);
        }
    }
    if (root["active_account_id"].isString()) {
        active_id_ = root["active_account_id"].asString();
    }
    if (active_id_.empty() && !accounts_.empty()) active_id_ = accounts_.front().id;
    return true;
}

bool AccountStore::save(std::string& error) const {
    Json::Value root(Json::objectValue);
    root["active_account_id"] = active_id_;
    root["accounts"] = Json::Value(Json::arrayValue);
    for (const Account& account : accounts_) {
        root["accounts"].append(account_to_json(account));
    }
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "  ";
    return write_file(path_, Json::writeString(builder, root), error);
}

const std::vector<Account>& AccountStore::accounts() const {
    return accounts_;
}

Account* AccountStore::active_account() {
    if (accounts_.empty()) return nullptr;
    auto it = std::find_if(accounts_.begin(), accounts_.end(), [this](const Account& account) {
        return account.id == active_id_;
    });
    if (it == accounts_.end()) {
        active_id_ = accounts_.front().id;
        return &accounts_.front();
    }
    return &*it;
}

const Account* AccountStore::active_account() const {
    if (accounts_.empty()) return nullptr;
    const auto it = std::find_if(accounts_.begin(), accounts_.end(), [this](const Account& account) {
        return account.id == active_id_;
    });
    if (it == accounts_.end()) return &accounts_.front();
    return &*it;
}

void AccountStore::set_active(std::size_t index) {
    if (index < accounts_.size()) {
        active_id_ = accounts_[index].id;
    }
}

void AccountStore::add_or_update(const Account& account) {
    auto it = std::find_if(accounts_.begin(), accounts_.end(), [&account](const Account& item) {
        return item.id == account.id;
    });
    if (it == accounts_.end()) {
        accounts_.push_back(account);
    } else {
        *it = account;
    }
    if (active_id_.empty()) active_id_ = account.id;
}

void AccountStore::remove_active() {
    if (accounts_.empty()) return;
    auto it = std::find_if(accounts_.begin(), accounts_.end(), [this](const Account& account) {
        return account.id == active_id_;
    });
    const std::size_t index = it == accounts_.end() ? 0 : static_cast<std::size_t>(it - accounts_.begin());
    accounts_.erase(accounts_.begin() + index);
    active_id_.clear();
    if (!accounts_.empty()) active_id_ = accounts_[std::min(index, accounts_.size() - 1)].id;
}

}
