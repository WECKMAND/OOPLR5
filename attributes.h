#pragma once

#include <string>



class Price {
public:
   
    explicit Price(long long rubles = 0);

    static Price from_rubles(double rubles);

    static Price from_kopecks(long long kopecks);

    long long kopecks() const noexcept;
    double rubles() const noexcept;
    std::string to_string() const;

    Price& operator+=(const Price& other);

    bool operator==(const Price& other) const noexcept;
    bool operator!=(const Price& other) const noexcept;

private:
    long long kopecks_;
};

Price operator+(const Price& lhs, const Price& rhs);

class Quantity {
public:
  
    explicit Quantity(int value = 0);

    int value() const noexcept;
    void set_value(int value);

    void change(int delta);

    std::string to_string() const;

private:
    int value_;
};

class Weight {
public:
    explicit Weight(double kilograms = 0.0);

    static Weight from_grams(long long grams);

    long long grams() const noexcept;
    double kilograms() const noexcept;
    std::string to_string() const; 

private:
    long long grams_;
};
