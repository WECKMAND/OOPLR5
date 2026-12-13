#pragma once
#include <stdexcept>
#include <string>
#include <utility>

#include "attributes.h"

//баланс хранится в Price, поэтому кэшбэк начисляется без ошибок округления double
class Customer {
public:
    explicit Customer(std::string name) : name_(std::move(name)), balance_(Price(0)) {
        if (name_.empty()) throw std::invalid_argument("Customer name can't be empty");
    }

    const std::string& get_name() const { return name_; }

    const Price& get_balance() const { return balance_; }

    void cashback(const Price& value) {
        balance_ += value;
    }

private:
    std::string name_;
    Price balance_;
};
