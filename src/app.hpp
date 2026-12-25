#pragma once

#include "account_store.hpp"
#include "oauth.hpp"
#include "theme.hpp"
#include "x_client.hpp"

#include <vita2d.h>

#include <atomic>
#include <ctime>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace vitatwee {

class App {
public:
    App();
    ~App();

    int run();

private:
    enum class Screen {
        Onboarding,
        Timeline,
        Login
    };

    struct TimelineResult {
        Account account;
        Timeline timeline;
        bool success = false;
        std::string error;
    };

    bool initialize(std::string& error);
    void shutdown();
    void handle_input();
    void update();
    void draw();
    void draw_onboarding();
    void draw_timeline();
    void draw_login();
    void draw_snackbar();
    void start_login();
    void refresh_timeline();
    void poll_timeline();
    void switch_account(int direction);
    void show_message(const std::string& message);
    void clamp_scroll();

    vita2d_font* regular_font_ = nullptr;
    vita2d_font* bold_font_ = nullptr;
    ui::Theme theme_;
    AccountStore store_;
    XClient x_client_;
    OAuthFlow oauth_;
    Screen screen_ = Screen::Onboarding;
    bool running_ = true;
    std::uint32_t previous_buttons_ = 0;
    float scroll_y_ = 0;
    float content_height_ = 0;
    bool loading_ = false;
    std::atomic<bool> timeline_result_ready_{false};
    std::thread timeline_thread_;
    std::mutex timeline_mutex_;
    TimelineResult timeline_result_;
    std::vector<Post> posts_;
    std::string next_token_;
    std::string message_;
    std::time_t message_until_ = 0;
    bool vita_initialized_ = false;
    bool shutdown_done_ = false;
};

}
