#pragma once

#include "models.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace vitatwee {

class AccountStore {
public:
    bool load(std::string& error);
    bool save(std::string& error) const;

    const std::vector<Account>& accounts() const;
    Account* active_account();
    const Account* active_account() const;
    void set_active(std::size_t index);
    void add_or_update(const Account& account);
    void remove_active();

private:
    std::vector<Account> accounts_;
    std::string active_id_;
    const std::string path_ = "ux0:data/vitatwee/accounts.json";
};

}
