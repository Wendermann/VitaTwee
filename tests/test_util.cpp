#include "util.hpp"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void expect(bool condition, const std::string& name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        ++failures;
    }
}

}

int main() {
    using namespace vitatwee;
    expect(base64url_encode(std::string("foo")) == "Zm9v", "base64url foo");
    expect(base64url_encode(std::string("foobar")) == "Zm9vYmFy", "base64url foobar");
    const unsigned char binary[] = {0xfb, 0xff, 0xfe};
    expect(base64url_encode(binary, sizeof(binary)) == "-__-", "base64url binary");
    expect(url_encode("a b+c/=") == "a%20b%2Bc%2F%3D", "url encode");
    expect(url_decode("a%20b%2Bc%2F%3D") == "a b+c/=", "url decode");
    expect(url_decode("a+b") == "a b", "url decode plus");
    const auto query = parse_query("code=a%20b&state=x%2Fy&empty=");
    expect(query.at("code") == "a b", "query code");
    expect(query.at("state") == "x/y", "query state");
    expect(query.at("empty").empty(), "query empty");
    expect(trim("  VitaTwee\n") == "VitaTwee", "trim");
    const auto parts = split("a,b,", ',');
    expect(parts.size() == 3 && parts[2].empty(), "split");
    expect(starts_with("http://127.0.0.1:8080", "http://127.0.0.1:"), "starts with");
    expect(!starts_with("https://example.com", "http://127.0.0.1:"), "starts with negative");
    if (failures != 0) return 1;
    std::cout << "All utility tests passed\n";
    return 0;
}
