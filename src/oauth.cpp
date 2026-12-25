#include "oauth.hpp"

#include "util.hpp"

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/sha256.h>

#include <psp2/appmgr.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>
#include <vector>

namespace vitatwee {

CallbackServer::~CallbackServer() {
    stop();
}

bool CallbackServer::start(std::uint16_t port, std::string& error) {
    stop();
    stop_requested_ = false;
    result_ready_ = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        code_.clear();
        state_.clear();
        error_.clear();
    }
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        error = "Nie można utworzyć gniazda callback.";
        return false;
    }
    int reuse = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 || listen(fd, 1) < 0) {
        error = "Nie można nasłuchiwać na callbacku OAuth. Sprawdź, czy port jest wolny.";
        close(fd);
        return false;
    }
    listen_fd_ = fd;
    thread_ = std::thread(&CallbackServer::run, this);
    return true;
}

void CallbackServer::stop() {
    stop_requested_ = true;
    const int fd = listen_fd_.exchange(-1);
    if (fd >= 0) {
        shutdown(fd, SHUT_RDWR);
        close(fd);
    }
    if (thread_.joinable()) thread_.join();
}

bool CallbackServer::try_result(std::string& code, std::string& state, std::string& error) {
    if (!result_ready_) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    code = code_;
    state = state_;
    error = error_;
    return true;
}

void CallbackServer::run() {
    const int fd = listen_fd_.load();
    while (!stop_requested_ && fd >= 0) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(fd, &read_fds);
        timeval timeout{};
        timeout.tv_usec = 200000;
        const int ready = select(fd + 1, &read_fds, nullptr, nullptr, &timeout);
        if (ready < 0) {
            if (!stop_requested_) {
                std::lock_guard<std::mutex> lock(mutex_);
                error_ = "Błąd nasłuchiwania callbacku.";
                result_ready_ = true;
            }
            break;
        }
        if (ready == 0) continue;
        const int client = accept(fd, nullptr, nullptr);
        if (client < 0) continue;
        char buffer[8192]{};
        const int received = recv(client, buffer, sizeof(buffer) - 1, 0);
        if (received > 0) {
            const std::string request(buffer, static_cast<std::size_t>(received));
            const std::size_t first_space = request.find(' ');
            const std::size_t second_space = first_space == std::string::npos ? std::string::npos : request.find(' ', first_space + 1);
            const std::string target = first_space == std::string::npos || second_space == std::string::npos ? std::string() : request.substr(first_space + 1, second_space - first_space - 1);
            const std::size_t query_position = target.find('?');
            const std::string path = target.substr(0, query_position);
            if (path != "/callback") {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    error_ = "Nieprawidłowa ścieżka callbacku.";
                    result_ready_ = true;
                }
            } else {
                const auto parameters = parse_query(query_position == std::string::npos ? std::string() : target.substr(query_position + 1));
                std::lock_guard<std::mutex> lock(mutex_);
                if (parameters.count("error")) {
                    error_ = parameters.at("error");
                } else {
                    code_ = parameters.count("code") ? parameters.at("code") : std::string();
                    state_ = parameters.count("state") ? parameters.at("state") : std::string();
                    if (code_.empty()) error_ = "Brak kodu autoryzacji.";
                }
                result_ready_ = true;
            }
        }
        static const char response[] =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html; charset=utf-8\r\n"
            "Connection: close\r\n\r\n"
            "<!doctype html><html><meta charset=\"utf-8\"><body style=\"font-family:sans-serif;background:#141218;color:#e6e0e9\">"
            "<h1>VitaTwee</h1><p>Zamknij przeglądarkę i wróć do aplikacji.</p></body></html>";
        send(client, response, sizeof(response) - 1, 0);
        close(client);
        if (result_ready_) break;
    }
}

OAuthFlow::OAuthFlow(XClient& client) : client_(client) {
}

OAuthFlow::~OAuthFlow() {
    cancel();
}

std::string OAuthFlow::random_value(std::size_t bytes) {
    std::vector<unsigned char> output(bytes);
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, nullptr, 0) == 0 &&
        mbedtls_ctr_drbg_random(&drbg, output.data(), output.size()) == 0) {
        mbedtls_ctr_drbg_free(&drbg);
        mbedtls_entropy_free(&entropy);
        return base64url_encode(output.data(), output.size());
    }
    mbedtls_ctr_drbg_free(&drbg);
    mbedtls_entropy_free(&entropy);
    return {};
}

std::string OAuthFlow::pkce_challenge(const std::string& verifier) {
    unsigned char digest[32]{};
    if (mbedtls_sha256(reinterpret_cast<const unsigned char*>(verifier.data()), verifier.size(), digest, 0) != 0) return {};
    return base64url_encode(digest, sizeof(digest));
}

std::uint16_t OAuthFlow::redirect_port(const std::string& redirect_uri) {
    const std::size_t colon = redirect_uri.rfind(':');
    if (colon == std::string::npos) return 8080;
    const std::size_t slash = redirect_uri.find('/', colon);
    try {
        const int port = std::stoi(redirect_uri.substr(colon + 1, slash - colon - 1));
        if (port > 0 && port <= 65535) return static_cast<std::uint16_t>(port);
    } catch (...) {
    }
    return 8080;
}

bool OAuthFlow::start(const std::string& client_id, const std::string& redirect_uri, std::string& error) {
    if (state_ == OAuthState::Waiting || state_ == OAuthState::Exchanging) {
        error = "Logowanie jest już aktywne.";
        return false;
    }
    server_.stop();
    state_ = OAuthState::Idle;
    account_ = Account{};
    error_.clear();
    status_.clear();
    if (client_id.empty()) {
        error = "Brak Client ID w konfiguracji.";
        return false;
    }
    if (!starts_with(redirect_uri, "http://127.0.0.1:") && !starts_with(redirect_uri, "http://localhost:")) {
        error = "Redirect URI musi wskazywać http://127.0.0.1 lub http://localhost.";
        return false;
    }
    code_verifier_ = random_value(32);
    state_value_ = random_value(16);
    const std::string challenge = pkce_challenge(code_verifier_);
    if (code_verifier_.empty() || state_value_.empty() || challenge.empty()) {
        error = "Nie można wygenerować PKCE.";
        return false;
    }
    client_id_ = client_id;
    redirect_uri_ = redirect_uri;
    if (!server_.start(redirect_port(redirect_uri_), error)) return false;
    const std::string scope = "tweet.read users.read offline.access";
    const std::string authorization_url =
        std::string("https://x.com/i/oauth2/authorize?response_type=code") +
        "&client_id=" + url_encode(client_id_) +
        "&redirect_uri=" + url_encode(redirect_uri_) +
        "&scope=" + url_encode(scope) +
        "&state=" + url_encode(state_value_) +
        "&code_challenge=" + url_encode(challenge) +
        "&code_challenge_method=S256";
    if (sceAppMgrLaunchAppByUri(0x20000, authorization_url.c_str()) < 0) {
        server_.stop();
        error = "Nie można otworzyć przeglądarki.";
        state_ = OAuthState::Failed;
        error_ = error;
        return false;
    }
    state_ = OAuthState::Waiting;
    status_ = "Zaloguj się w przeglądarce X. Kod TOTP wpisujesz na stronie X.";
    error_.clear();
    return true;
}

void OAuthFlow::cancel() {
    server_.stop();
    if (state_ == OAuthState::Waiting || state_ == OAuthState::Exchanging) state_ = OAuthState::Idle;
    status_.clear();
}

void OAuthFlow::poll() {
    if (state_ != OAuthState::Waiting) return;
    std::string code;
    std::string state;
    std::string callback_error;
    if (!server_.try_result(code, state, callback_error)) return;
    if (!callback_error.empty()) {
        fail(callback_error);
        return;
    }
    if (state != state_value_) {
        fail("Niezgodny parametr state callbacku.");
        return;
    }
    state_ = OAuthState::Exchanging;
    status_ = "Wymiana kodu autoryzacji...";
    if (!client_.exchange_code(client_id_, redirect_uri_, code, code_verifier_, account_, error_)) {
        fail(error_);
        return;
    }
    if (!client_.get_me(account_, error_)) {
        fail(error_);
        return;
    }
    server_.stop();
    state_ = OAuthState::Succeeded;
    status_ = "Konto dodane.";
}

OAuthState OAuthFlow::state() const {
    return state_;
}

const Account& OAuthFlow::account() const {
    return account_;
}

const std::string& OAuthFlow::redirect_uri() const {
    return redirect_uri_;
}

const std::string& OAuthFlow::status() const {
    return status_;
}

const std::string& OAuthFlow::error() const {
    return error_;
}

void OAuthFlow::fail(const std::string& error) {
    server_.stop();
    state_ = OAuthState::Failed;
    error_ = error;
    status_.clear();
}

}
