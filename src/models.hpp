#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace vitatwee {

struct Account {
    std::string id;
    std::string username;
    std::string display_name;
    std::string client_id;
    std::string access_token;
    std::string refresh_token;
    std::int64_t expires_at = 0;
};

struct Post {
    std::string id;
    std::string author_id;
    std::string author_username;
    std::string author_name;
    std::string text;
    std::string created_at;
    std::int32_t replies = 0;
    std::int32_t reposts = 0;
    std::int32_t likes = 0;
};

struct Timeline {
    std::vector<Post> posts;
    std::string next_token;
};

}
