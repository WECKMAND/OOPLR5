#include "attributes.h"

#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

Price::Price(long long rubles) : kopecks_(0) {
    if (rubles < 0) {
        throw std::invalid_argument("Цена не может быть отрицательной");
    }
    if (rubles > std::numeric_limits<long long>::max() / 100) {
        throw std::overflow_error("Цена слишком велика");
    }
    kopecks_ = rubles * 100;
}

Price Price::from_rubles(double rubles) {
    if (!std::isfinite(rubles) || rubles < 0.0) {
        throw std::invalid_argument("Цена не может быть отрицательной или нечисловой");
    }

    const long double raw_kopecks = static_cast<long double>(rubles) * 100.0L;
    if (raw_kopecks > static_cast<long double>(std::numeric_limits<long long>::max())) {
        throw std::overflow_error("Цена слишком велика");
    }

    return from_kopecks(static_cast<long long>(std::llround(raw_kopecks)));
}

Price Price::from_kopecks(long long kopecks) {
    if (kopecks < 0) {
        throw std::invalid_argument("Цена не может быть отрицательной");
    }

    Price result;
    result.kopecks_ = kopecks;
    return result;
}

long long Price::kopecks() const noexcept {
    return kopecks_;
}

double Price::rubles() const noexcept {
    return static_cast<double>(kopecks_) / 100.0;
}

std::string Price::to_string() const {
    std::ostringstream out;
    out << (kopecks_ / 100) << '.'
        << std::setw(2) << std::setfill('0') << (kopecks_ % 100)
        << " руб.";
    return out.str();
}

Price& Price::operator+=(const Price& other) {
    if (other.kopecks_ > std::numeric_limits<long long>::max() - kopecks_) {
        throw std::overflow_error("Сумма цен слишком велика");
    }
    kopecks_ += other.kopecks_;
    return *this;
}

bool Price::operator==(const Price& other) const noexcept {
    return kopecks_ == other.kopecks_;
}

bool Price::operator!=(const Price& other) const noexcept {
    return !(*this == other);
}

Price operator+(const Price& lhs, const Price& rhs) {
    Price result = lhs;
    result += rhs;
    return result;
}

Quantity::Quantity(int value) : value_(0) {
    set_value(value);
}

int Quantity::value() const noexcept {
    return value_;
}

void Quantity::set_value(int value) {
    if (value < 0) {
        throw std::invalid_argument("Количество не может быть отрицательным");
    }
    value_ = value;
}

void Quantity::change(int delta) {
    const long long result = static_cast<long long>(value_) + static_cast<long long>(delta);
    if (result < 0) {
        throw std::invalid_argument("Количество не может стать отрицательным");
    }
    if (result > std::numeric_limits<int>::max()) {
        throw std::overflow_error("Количество слишком велико");
    }
    value_ = static_cast<int>(result);
}

std::string Quantity::to_string() const {
    return std::to_string(value_) + " шт.";
}

Weight::Weight(double kilograms) : grams_(0) {
    if (!std::isfinite(kilograms) || kilograms < 0.0) {
        throw std::invalid_argument("Вес не может быть отрицательным или нечисловым");
    }

    const long double raw_grams = static_cast<long double>(kilograms) * 1000.0L;
    if (raw_grams > static_cast<long double>(std::numeric_limits<long long>::max())) {
        throw std::overflow_error("Вес слишком велик");
    }

    grams_ = static_cast<long long>(std::llround(raw_grams));
}

Weight Weight::from_grams(long long grams) {
    if (grams < 0) {
        throw std::invalid_argument("Вес не может быть отрицательным");
    }

    Weight result;
    result.grams_ = grams;
    return result;
}

long long Weight::grams() const noexcept {
    return grams_;
}

double Weight::kilograms() const noexcept {
    return static_cast<double>(grams_) / 1000.0;
}

std::string Weight::to_string() const {
    std::ostringstream out;
    out << (grams_ / 1000) << '.'
        << std::setw(3) << std::setfill('0') << (grams_ % 1000)
        << " кг";
    return out.str();
}
