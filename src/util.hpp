#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace vitatwee {

std::string base64url_encode(const unsigned char* data, std::size_t size);
std::string base64url_encode(const std::string& value);
std::string url_encode(const std::string& value);
std::string url_decode(const std::string& value);
std::map<std::string, std::string> parse_query(const std::string& query);
std::string trim(const std::string& value);
std::vector<std::string> split(const std::string& value, char delimiter);
bool starts_with(const std::string& value, const std::string& prefix);

}
