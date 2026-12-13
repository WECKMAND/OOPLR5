#pragma once
#include <memory>
#include <string>

#include "attributes.h"

class Order;

//apply() - разовое действие
//apply_to()  - чистый пересчёт цены

class Discount {
public:
    virtual ~Discount() = default;

    virtual void apply(Order& order) const = 0;
    virtual Price apply_to(const Price& total, const Order& order) const = 0;

    virtual std::shared_ptr<Discount> clone() const = 0;

    virtual std::string get_name() const = 0;
};

class PercentDiscount : public Discount {
    double percent_;
public:
    
    explicit PercentDiscount(double percent = 10.0);

    void apply(Order& order) const override;
    Price apply_to(const Price& total, const Order& order) const override;
    std::shared_ptr<Discount> clone() const override;
    std::string get_name() const override;

    double get_percent() const { return percent_; }
    
};

class CashbackDiscount : public Discount {
    double percent_;
public:
    explicit CashbackDiscount(double percent = 5.0);

    void apply(Order& order) const override;
    Price apply_to(const Price& total, const Order&) const override { return total; }
    std::shared_ptr<Discount> clone() const override;
    std::string get_name() const override;

    double get_percent() const { return percent_; }
};

class FreeDeliveryDiscount : public Discount {
public:
    void apply(Order& order) const override;
    Price apply_to(const Price& total, const Order& order) const override;
    std::shared_ptr<Discount> clone() const override;
    std::string get_name() const override;
};

class GiftDiscount : public Discount {
public:
    void apply(Order& order) const override;
    Price apply_to(const Price& total, const Order&) const override { return total; }
    std::shared_ptr<Discount> clone() const override;
    std::string get_name() const override;
};
