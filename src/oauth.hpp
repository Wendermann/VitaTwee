#pragma once

#include "models.hpp"
#include "x_client.hpp"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

namespace vitatwee {

class CallbackServer {
public:
    CallbackServer() = default;
    ~CallbackServer();

    bool start(std::uint16_t port, std::string& error);
    void stop();
    bool try_result(std::string& code, std::string& state, std::string& error);

private:
    void run();

    std::atomic<int> listen_fd_{-1};
    std::atomic<bool> stop_requested_{false};
    std::atomic<bool> result_ready_{false};
    std::thread thread_;
    mutable std::mutex mutex_;
    std::string code_;
    std::string state_;
    std::string error_;
};

enum class OAuthState {
    Idle,
    Waiting,
    Exchanging,
    Succeeded,
    Failed
};

class OAuthFlow {
public:
    explicit OAuthFlow(XClient& client);
    ~OAuthFlow();

    bool start(const std::string& client_id, const std::string& redirect_uri, std::string& error);
    void cancel();
    void poll();

    OAuthState state() const;
    const Account& account() const;
    const std::string& redirect_uri() const;
    const std::string& status() const;
    const std::string& error() const;

private:
    static std::string random_value(std::size_t bytes);
    static std::string pkce_challenge(const std::string& verifier);
    static std::uint16_t redirect_port(const std::string& redirect_uri);
    void fail(const std::string& error);

    XClient& client_;
    CallbackServer server_;
    OAuthState state_ = OAuthState::Idle;
    Account account_;
    std::string client_id_;
    std::string redirect_uri_;
    std::string code_verifier_;
    std::string state_value_;
    std::string status_;
    std::string error_;
};

}
