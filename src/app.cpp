#include "app.hpp"

#include "util.hpp"

#include <json/json.h>

#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace vitatwee {
namespace {

struct OAuthConfig {
    std::string client_id;
    std::string redirect_uri = "http://127.0.0.1:8080/callback";
};

bool load_oauth_config(OAuthConfig& config, std::string& error) {
    FILE* file = std::fopen("ux0:data/vitatwee/config.json", "rb");
    if (!file) {
        error = "Brak ux0:data/vitatwee/config.json z Client ID.";
        return false;
    }
    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    std::string data;
    if (size > 0) {
        data.resize(static_cast<std::size_t>(size));
        const std::size_t received = std::fread(data.data(), 1, data.size(), file);
        data.resize(received);
    }
    std::fclose(file);
    Json::CharReaderBuilder builder;
    Json::Value root;
    std::string parse_errors;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
    if (!reader->parse(data.data(), data.data() + data.size(), &root, &parse_errors)) {
        error = "Nieprawidłowy config.json: " + parse_errors;
        return false;
    }
    config.client_id = trim(root["client_id"].asString());
    if (root["redirect_uri"].isString()) config.redirect_uri = trim(root["redirect_uri"].asString());
    if (config.client_id.empty()) {
        error = "Pole client_id jest puste.";
        return false;
    }
    return true;
}

void draw_lines(vita2d_font* font, float x, float y, const std::vector<std::string>& lines, unsigned int size, std::uint32_t color, float line_height = 24) {
    float current_y = y;
    for (const std::string& line : lines) {
        vita2d_font_draw_text(font, static_cast<int>(x), static_cast<int>(current_y), color, size, line.c_str());
        current_y += line_height;
    }
}

}

App::App() : oauth_(x_client_) {
}

App::~App() {
    shutdown();
}

int App::run() {
    std::string error;
    if (!initialize(error)) {
        std::fprintf(stderr, "VitaTwee: %s\n", error.c_str());
        return 1;
    }
    sceCtrlSetSamplingModeExt(SCE_CTRL_MODE_ANALOG_WIDE);
    while (running_) {
        handle_input();
        update();
        draw();
        sceKernelDelayThread(16000);
    }
    shutdown();
    return 0;
}

bool App::initialize(std::string& error) {
    if (vita2d_init() < 0) {
        error = "Nie można zainicjalizować grafiki.";
        return false;
    }
    vita_initialized_ = true;
    vita2d_set_clear_color(theme_.surface);
    regular_font_ = vita2d_load_font_file("app0:assets/Roboto-Regular.ttf");
    bold_font_ = vita2d_load_font_file("app0:assets/Roboto-Bold.ttf");
    if (!regular_font_ || !bold_font_) {
        error = "Nie można wczytać fontów.";
        return false;
    }
    if (!x_client_.initialize(error)) return false;
    std::string store_error;
    if (!store_.load(store_error)) show_message(store_error);
    screen_ = store_.accounts().empty() ? Screen::Onboarding : Screen::Timeline;
    if (!store_.accounts().empty()) refresh_timeline();
    return true;
}

void App::shutdown() {
    if (shutdown_done_) return;
    shutdown_done_ = true;
    if (timeline_thread_.joinable()) timeline_thread_.join();
    oauth_.cancel();
    x_client_.shutdown();
    if (vita_initialized_) {
        if (regular_font_) vita2d_free_font(regular_font_);
        if (bold_font_) vita2d_free_font(bold_font_);
        regular_font_ = nullptr;
        bold_font_ = nullptr;
        vita2d_fini();
        vita_initialized_ = false;
    }
}

void App::handle_input() {
    SceCtrlData pad{};
    sceCtrlPeekBufferPositiveExt2(0, &pad, 1);
    const std::uint32_t pressed = pad.buttons & ~previous_buttons_;
    previous_buttons_ = pad.buttons;
    if (pressed & SCE_CTRL_START) running_ = false;
    if (pressed & SCE_CTRL_CIRCLE) {
        if (screen_ == Screen::Login) {
            oauth_.cancel();
            screen_ = store_.accounts().empty() ? Screen::Onboarding : Screen::Timeline;
        } else {
            running_ = false;
        }
    }
    if (screen_ == Screen::Login) return;
    if (pressed & SCE_CTRL_SELECT) start_login();
    if (pressed & SCE_CTRL_TRIANGLE) refresh_timeline();
    if (pressed & (SCE_CTRL_SQUARE | SCE_CTRL_R1)) switch_account(1);
    if (pressed & SCE_CTRL_L1) switch_account(-1);
    if (pressed & SCE_CTRL_CROSS) {
        if (screen_ == Screen::Onboarding) start_login();
        else refresh_timeline();
    }
    if (pressed & SCE_CTRL_UP) scroll_y_ -= 70;
    if (pressed & SCE_CTRL_DOWN) scroll_y_ += 70;
    const int analog_y = static_cast<int>(pad.ly) - 128;
    if (std::abs(analog_y) > 20) scroll_y_ += analog_y * 0.35f;
    clamp_scroll();
}

void App::update() {
    oauth_.poll();
    if (screen_ == Screen::Login) {
        if (oauth_.state() == OAuthState::Succeeded) {
            store_.add_or_update(oauth_.account());
            std::string error;
            const bool saved = store_.save(error);
            screen_ = Screen::Timeline;
            scroll_y_ = 0;
            refresh_timeline();
            show_message(saved ? "Dodano konto @" + oauth_.account().username : error);
        } else if (oauth_.state() == OAuthState::Failed) {
            show_message(oauth_.error());
            screen_ = store_.accounts().empty() ? Screen::Onboarding : Screen::Timeline;
        }
    }
    poll_timeline();
    if (!message_.empty() && std::time(nullptr) >= message_until_) message_.clear();
}

void App::draw() {
    vita2d_start_drawing();
    vita2d_clear_screen();
    if (screen_ == Screen::Onboarding) draw_onboarding();
    else if (screen_ == Screen::Timeline) draw_timeline();
    else draw_login();
    draw_snackbar();
    vita2d_end_drawing();
    vita2d_swap_buffers();
}

void App::draw_onboarding() {
    ui::rounded_rect(32, 28, 896, 488, 32, theme_.surface_container);
    vita2d_font_draw_text(bold_font_, 64, 64, theme_.primary, 44, "VitaTwee");
    vita2d_font_draw_text(regular_font_, 64, 124, theme_.on_surface, 22, "Twój X na PS Vicie");
    ui::rounded_rect(64, 170, 832, 218, 28, theme_.surface_container_high);
    const std::vector<std::string> instructions = ui::wrap_text(
        regular_font_, 18,
        "1. Utwórz aplikację w X Developer Console i włącz OAuth 2.0.\n"
        "2. Dodaj callback http://127.0.0.1:8080/callback.\n"
        "3. Zapisz Client ID w ux0:data/vitatwee/config.json.\n"
        "For You nie jest dostępne przez oficjalne API.",
        760, 8);
    draw_lines(regular_font_, 88, 196, instructions, 18, theme_.on_surface_variant, 25);
    ui::draw_button(bold_font_, 64, 420, 260, 56, "Dodaj konto", theme_.primary, theme_.on_primary);
    vita2d_font_draw_text(regular_font_, 350, 440, theme_.on_surface_variant, 16, "Krzyżyk: dodaj • Start: wyjście");
}

void App::draw_timeline() {
    vita2d_font_draw_text(bold_font_, 32, 20, theme_.on_surface, 34, "VitaTwee");
    const Account* active = store_.active_account();
    const std::string username = active ? "@" + active->username : "Brak konta";
    vita2d_font_draw_text(regular_font_, 32, 68, theme_.on_surface_variant, 18, username.c_str());
    if (active) {
        const std::size_t active_index = static_cast<std::size_t>(std::find_if(store_.accounts().begin(), store_.accounts().end(), [active](const Account& account) {
            return account.id == active->id;
        }) - store_.accounts().begin());
        const std::string chip = std::to_string(active_index + 1) + "/" + std::to_string(store_.accounts().size()) + "  " + username;
        ui::rounded_rect(690, 24, 238, 46, 23, theme_.primary_container);
        ui::draw_text_centered(regular_font_, 690, 36, 238, 16, theme_.on_primary_container, ui::ellipsize(regular_font_, 16, chip, 214));
    }
    ui::rounded_rect(32, 104, 142, 40, 20, theme_.surface_container_high);
    ui::draw_text_centered(regular_font_, 32, 114, 142, 16, theme_.on_surface_variant, "For You");
    ui::rounded_rect(186, 104, 184, 40, 20, theme_.primary_container);
    ui::draw_text_centered(bold_font_, 186, 114, 184, 16, theme_.on_primary_container, "Obserwowani");

    if (loading_ && posts_.empty()) {
        ui::draw_text_centered(regular_font_, 0, 280, 960, 20, theme_.on_surface_variant, "Ładowanie osi czasu...");
    } else if (posts_.empty()) {
        const std::string text = message_.empty() ? "Brak postów. Naciśnij krzyżyk, aby odświeżyć." : message_;
        const auto lines = ui::wrap_text(regular_font_, 20, text, 760, 4);
        draw_lines(regular_font_, 100, 260, lines, 20, theme_.on_surface_variant);
        ui::draw_button(bold_font_, 100, 370, 240, 54, "Odśwież", theme_.primary, theme_.on_primary);
    } else {
        vita2d_set_clip_rectangle(0, 154, 959, 496);
        float y = 158 - scroll_y_;
        float total_height = 0;
        for (const Post& post : posts_) {
            const auto lines = ui::wrap_text(regular_font_, 18, post.text, 832, 6);
            const float card_height = 92.0f + lines.size() * 24.0f + 30.0f;
            if (y + card_height >= 154 && y <= 496) {
                ui::rounded_rect(32, y, 896, card_height, 24, theme_.surface_container);
                const std::string author = post.author_name.empty() ? post.author_username : post.author_name;
                vita2d_font_draw_text(bold_font_, 56, static_cast<int>(y + 16), theme_.on_surface, 20, ui::ellipsize(bold_font_, 20, author, 500).c_str());
                const std::string handle = "@" + post.author_username;
                vita2d_font_draw_text(regular_font_, 56, static_cast<int>(y + 44), theme_.on_surface_variant, 16, ui::ellipsize(regular_font_, 16, handle, 500).c_str());
                draw_lines(regular_font_, 56, y + 76, lines, 18, theme_.on_surface, 24);
                const std::string metadata = post.created_at + "  ·  " + std::to_string(post.likes) + " polubień  ·  " + std::to_string(post.reposts) + " repostów";
                vita2d_font_draw_text(regular_font_, 56, static_cast<int>(y + card_height - 26), theme_.outline, 14, ui::ellipsize(regular_font_, 14, metadata, 820).c_str());
            }
            y += card_height + 16;
            total_height = y - 158 + scroll_y_;
        }
        content_height_ = total_height;
        vita2d_disable_clipping();
        if (content_height_ > 342) {
            ui::rounded_rect(944, 158, 8, 338, 4, theme_.surface_container_high);
            const float thumb_height = std::max(36.0f, 338.0f * 342.0f / content_height_);
            const float max_scroll = std::max(1.0f, content_height_ - 342);
            const float thumb_y = 158 + (338.0f - thumb_height) * (scroll_y_ / max_scroll);
            ui::rounded_rect(944, thumb_y, 8, thumb_height, 4, theme_.primary);
        }
    }
    vita2d_font_draw_text(regular_font_, 32, 516, theme_.outline, 14, "Select Dodaj   △ Odśwież   □/R1 Konta   ○ Wstecz");
}

void App::draw_login() {
    ui::rounded_rect(32, 28, 896, 488, 32, theme_.surface_container);
    vita2d_font_draw_text(bold_font_, 64, 64, theme_.primary, 36, "Logowanie do X");
    const auto status_lines = ui::wrap_text(regular_font_, 20, oauth_.status(), 820, 5);
    draw_lines(regular_font_, 64, 132, status_lines, 20, theme_.on_surface, 28);
    ui::rounded_rect(64, 250, 832, 142, 28, theme_.surface_container_high);
    const auto notes = ui::wrap_text(
        regular_font_, 17,
        "Callback: " + oauth_.redirect_uri() + "\nTOTP i hasło wpisujesz wyłącznie na stronie logowania X. VitaTwee nie przechwytuje tych danych.",
        760, 5);
    draw_lines(regular_font_, 88, 278, notes, 17, theme_.on_surface_variant, 24);
    ui::draw_button(bold_font_, 64, 424, 200, 56, "Anuluj", theme_.surface_container_high, theme_.on_surface);
}

void App::draw_snackbar() {
    if (message_.empty()) return;
    ui::rounded_rect(140, 478, 680, 46, 23, theme_.primary_container);
    ui::draw_text_centered(regular_font_, 140, 490, 680, 16, theme_.on_primary_container, ui::ellipsize(regular_font_, 16, message_, 640));
}

void App::start_login() {
    if (loading_) {
        show_message("Poczekaj na odświeżanie.");
        return;
    }
    OAuthConfig config;
    std::string error;
    if (!load_oauth_config(config, error)) {
        show_message(error);
        return;
    }
    if (oauth_.start(config.client_id, config.redirect_uri, error)) {
        screen_ = Screen::Login;
    } else {
        show_message(error);
    }
}

void App::refresh_timeline() {
    if (loading_ || screen_ == Screen::Login) return;
    const Account* active = store_.active_account();
    if (!active) {
        screen_ = Screen::Onboarding;
        return;
    }
    Account account = *active;
    loading_ = true;
    timeline_result_ready_ = false;
    timeline_thread_ = std::thread([this, account]() mutable {
        TimelineResult result;
        result.account = account;
        result.success = x_client_.get_home_timeline(result.account, result.timeline, result.error);
        {
            std::lock_guard<std::mutex> lock(timeline_mutex_);
            timeline_result_ = result;
        }
        timeline_result_ready_ = true;
    });
    show_message("Odświeżanie osi czasu...");
}

void App::poll_timeline() {
    if (!loading_ || !timeline_result_ready_) return;
    TimelineResult result;
    {
        std::lock_guard<std::mutex> lock(timeline_mutex_);
        result = timeline_result_;
    }
    if (timeline_thread_.joinable()) timeline_thread_.join();
    loading_ = false;
    timeline_result_ready_ = false;
    if (result.success) {
        store_.add_or_update(result.account);
        std::string error;
        const bool saved = store_.save(error);
        posts_ = result.timeline.posts;
        next_token_ = result.timeline.next_token;
        scroll_y_ = 0;
        if (saved) message_.clear();
        else show_message(error);
    } else {
        show_message(result.error);
    }
}

void App::switch_account(int direction) {
    if (loading_) {
        show_message("Poczekaj na odświeżanie.");
        return;
    }
    if (store_.accounts().size() < 2) {
        show_message("Dodaj drugie konto, aby je przełączać.");
        return;
    }
    const Account* active = store_.active_account();
    std::size_t index = 0;
    if (active) {
        index = static_cast<std::size_t>(std::find_if(store_.accounts().begin(), store_.accounts().end(), [active](const Account& account) {
            return account.id == active->id;
        }) - store_.accounts().begin());
    }
    const std::size_t count = store_.accounts().size();
    index = (index + count + direction) % count;
    store_.set_active(index);
    std::string error;
    const bool saved = store_.save(error);
    scroll_y_ = 0;
    refresh_timeline();
    show_message(saved ? "Konto @" + store_.accounts()[index].username : error);
}

void App::show_message(const std::string& message) {
    message_ = message;
    message_until_ = std::time(nullptr) + 5;
}

void App::clamp_scroll() {
    const float max_scroll = std::max(0.0f, content_height_ - 342.0f);
    scroll_y_ = std::max(0.0f, std::min(scroll_y_, max_scroll));
}

}
