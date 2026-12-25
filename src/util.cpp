#include "util.hpp"

#include <cctype>

namespace vitatwee {

std::string base64url_encode(const unsigned char* data, std::size_t size) {
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string output;
    output.reserve((size * 4 + 2) / 3);
    for (std::size_t i = 0; i < size; i += 3) {
        const unsigned int a = data[i];
        const unsigned int b = i + 1 < size ? data[i + 1] : 0;
        const unsigned int c = i + 2 < size ? data[i + 2] : 0;
        const unsigned int value = (a << 16) | (b << 8) | c;
        output.push_back(alphabet[(value >> 18) & 63]);
        output.push_back(alphabet[(value >> 12) & 63]);
        if (i + 1 < size) {
            output.push_back(alphabet[(value >> 6) & 63]);
        }
        if (i + 2 < size) {
            output.push_back(alphabet[value & 63]);
        }
    }
    return output;
}

std::string base64url_encode(const std::string& value) {
    return base64url_encode(reinterpret_cast<const unsigned char*>(value.data()), value.size());
}

std::string url_encode(const std::string& value) {
    static const char hex[] = "0123456789ABCDEF";
    std::string output;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') {
            output.push_back(static_cast<char>(c));
        } else {
            output.push_back('%');
            output.push_back(hex[c >> 4]);
            output.push_back(hex[c & 15]);
        }
    }
    return output;
}

std::string url_decode(const std::string& value) {
    auto hex_value = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string output;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            const int high = hex_value(value[i + 1]);
            const int low = hex_value(value[i + 2]);
            if (high >= 0 && low >= 0) {
                output.push_back(static_cast<char>((high << 4) | low));
                i += 2;
                continue;
            }
        }
        output.push_back(value[i] == '+' ? ' ' : value[i]);
    }
    return output;
}

std::map<std::string, std::string> parse_query(const std::string& query) {
    std::map<std::string, std::string> result;
    for (const std::string& item : split(query, '&')) {
        const std::size_t separator = item.find('=');
        const std::string key = url_decode(item.substr(0, separator));
        const std::string value = separator == std::string::npos ? std::string() : url_decode(item.substr(separator + 1));
        if (!key.empty()) {
            result[key] = value;
        }
    }
    return result;
}

std::string trim(const std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::vector<std::string> split(const std::string& value, char delimiter) {
    std::vector<std::string> result;
    std::size_t start = 0;
    while (true) {
        const std::size_t position = value.find(delimiter, start);
        if (position == std::string::npos) {
            result.push_back(value.substr(start));
            break;
        }
        result.push_back(value.substr(start, position - start));
        start = position + 1;
    }
    return result;
}

bool starts_with(const std::string& value, const std::string& prefix) {
    return value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0;
}

}
