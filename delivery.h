#pragma once
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <string>

#include "attributes.h"

class Order;

//enable_shared_from_this нужен для delivery << order
class Delivery : public std::enable_shared_from_this<Delivery> {
public:
    virtual ~Delivery() = default;

    virtual Price get_cost(const Order& order) const = 0;
    virtual std::string get_estimated_time() const = 0;
    virtual bool is_available(const Order& order) const = 0;
    virtual Weight get_max_weight() const = 0;
    virtual std::string get_name() const = 0;

    // Сбрасывает закешированные данные, зависящие от заказа.
    // Для стратегий без кеша это пустая операция.
    virtual void invalidate_cache() const {}
};

class CourierDelivery : public Delivery {
    Price base_cost_{500};
    Weight free_weight_{10.0};
    Price price_per_kg_{25};
    Weight max_weight_{20.0};
    int best_time_ = 1;
    int worst_time_ = 2;
public:
    Price get_cost(const Order& order) const override;
    std::string get_estimated_time() const override;
    bool is_available(const Order& order) const override;
    Weight get_max_weight() const override { return max_weight_; }
    std::string get_name() const override { return "courier"; } 
};

class PickupDelivery : public Delivery {
    int best_time_ = 1;
    int worst_time_ = 3;
public:
    Price get_cost(const Order&) const override;
    std::string get_estimated_time() const override;
    bool is_available(const Order&) const override;
    //самовывоз не ограничен по весу и предел только максимальное значение Weight
    Weight get_max_weight() const override {
        return Weight::from_grams(std::numeric_limits<long long>::max());
    }
    std::string get_name() const override { return "pickup"; }   
};

class PostDelivery : public Delivery {
    Price base_cost_{200};
    Weight free_weight_{3.0};
    Price price_per_kg_{20};
    Weight max_weight_{10.0};
    int best_time_ = 5;
    int worst_time_ = 10;
public:
    Price get_cost(const Order& order) const override;
    std::string get_estimated_time() const override;
    bool is_available(const Order& order) const override;
    Weight get_max_weight() const override { return max_weight_; }
    std::string get_name() const override { return "post"; }    
};


class DeliveryProxy : public Delivery {
    struct CostCache {
        long long weight_grams = 0;
        std::size_t item_count = 0;
        Price cost;
    };

    std::shared_ptr<Delivery> real_delivery_;
    mutable std::optional<CostCache> cache_;
public:
    explicit DeliveryProxy(std::shared_ptr<Delivery> real_delivery);

    Price get_cost(const Order& order) const override;
    std::string get_estimated_time() const override;
    bool is_available(const Order& order) const override;
    Weight get_max_weight() const override;
    std::string get_name() const override;

    void invalidate_cache() const override { cache_.reset(); }
};

//логирование
class DeliveryLoggingProxy : public Delivery {
public:
    explicit DeliveryLoggingProxy(std::shared_ptr<Delivery> inner);

    Price get_cost(const Order& order) const override;
    std::string get_estimated_time() const override;
    bool is_available(const Order& order) const override;
    Weight get_max_weight() const override;
    std::string get_name() const override;
    void invalidate_cache() const override;

private:
    std::shared_ptr<Delivery> inner_;
};
