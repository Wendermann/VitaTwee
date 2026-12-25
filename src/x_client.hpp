#pragma once

#include "models.hpp"

#include <string>
#include <mutex>

namespace vitatwee {

struct HttpResponse {
    long status = 0;
    std::string body;
};

class XClient {
public:
    XClient() = default;
    ~XClient();

    bool initialize(std::string& error);
    void shutdown();

    bool exchange_code(const std::string& client_id, const std::string& redirect_uri, const std::string& code, const std::string& code_verifier, Account& account, std::string& error);
    bool refresh(Account& account, std::string& error);
    bool get_me(Account& account, std::string& error);
    bool get_home_timeline(Account& account, Timeline& timeline, std::string& error);

private:
    HttpResponse request(const std::string& method, const std::string& url, const std::string& access_token, const std::string& content_type, const std::string& body, std::string& error);

    void* net_memory_ = nullptr;
    bool initialized_ = false;
    std::mutex request_mutex_;
};

}
