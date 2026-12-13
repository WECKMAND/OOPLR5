#include "delivery.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "Logger.h"
#include "orders.h"

namespace {

Price weight_based_cost(const Price& base_cost, const Weight& free_weight,
                        const Price& price_per_kg, const Weight& weight) {
    const long long overweight_grams =
        std::max(0LL, weight.grams() - free_weight.grams());

    const long double raw_kopecks =
        static_cast<long double>(overweight_grams) * price_per_kg.kopecks() / 1000.0L;

    return Price::from_kopecks(
        base_cost.kopecks() + static_cast<long long>(std::llround(raw_kopecks)));
}

std::string time_range(int best_time, int worst_time) {
    if (best_time == worst_time) return std::to_string(best_time) + " days";
    return std::to_string(best_time) + "-" + std::to_string(worst_time) + " days";
}

}  

//курьер
Price CourierDelivery::get_cost(const Order& order) const {
    return weight_based_cost(base_cost_, free_weight_, price_per_kg_,
                             order.get_total_weight());
}

std::string CourierDelivery::get_estimated_time() const {
    return time_range(best_time_, worst_time_);
}

bool CourierDelivery::is_available(const Order& order) const {
    return order.get_total_weight().grams() <= max_weight_.grams();
}

//самовывоз
Price PickupDelivery::get_cost(const Order&) const {
    return Price(0);
}

std::string PickupDelivery::get_estimated_time() const {
    return time_range(best_time_, worst_time_);
}

bool PickupDelivery::is_available(const Order&) const {
    return true;
}

//почта
Price PostDelivery::get_cost(const Order& order) const {
    return weight_based_cost(base_cost_, free_weight_, price_per_kg_,
                             order.get_total_weight());
}

std::string PostDelivery::get_estimated_time() const {
    return time_range(best_time_, worst_time_);
}

bool PostDelivery::is_available(const Order& order) const {
    return order.get_total_weight().grams() <= max_weight_.grams();
}

//прокси
DeliveryProxy::DeliveryProxy(std::shared_ptr<Delivery> real_delivery)
    : real_delivery_(std::move(real_delivery)) {
    if (!real_delivery_)
        throw std::invalid_argument("DeliveryProxy requires a real delivery");
}

Price DeliveryProxy::get_cost(const Order& order) const {
    Logger::instance().log(LogSource::Delivery,
        "proxy: get_cost for order " + std::to_string(order.get_id()));

    const long long weight_grams = order.get_total_weight().grams();
    const std::size_t item_count = order.get_items().size();

    if (cache_ && cache_->weight_grams == weight_grams && cache_->item_count == item_count) {
        Logger::instance().log(LogSource::Delivery, "proxy: cache hit, cost = " +
            cache_->cost.to_string());
        return cache_->cost;
    }

    const Price cost = real_delivery_->get_cost(order);
    cache_ = CostCache{weight_grams, item_count, cost};
    return cost;
}

std::string DeliveryProxy::get_estimated_time() const {
    Logger::instance().log(LogSource::Delivery, "proxy: get_estimated_time");
    return real_delivery_->get_estimated_time();
}

bool DeliveryProxy::is_available(const Order& order) const {
    const long long weight_grams = order.get_total_weight().grams();
    const long long max_grams = real_delivery_->get_max_weight().grams();

    if (weight_grams > max_grams) {
        Logger::instance().log(LogSource::Delivery,
            "proxy: reject order " + std::to_string(order.get_id()) + ", weight " +
            order.get_total_weight().to_string() + " > " +
            real_delivery_->get_max_weight().to_string());
        return false;
    }

    const bool available = real_delivery_->is_available(order);
    Logger::instance().log(LogSource::Delivery,
        "proxy: order " + std::to_string(order.get_id()) +
        (available ? " is available" : " is unavailable"));
    return available;
}

Weight DeliveryProxy::get_max_weight() const {
    return real_delivery_->get_max_weight();
}

std::string DeliveryProxy::get_name() const {
    return "proxy(" + real_delivery_->get_name() + ")";
}

// логирующий декоратор
DeliveryLoggingProxy::DeliveryLoggingProxy(std::shared_ptr<Delivery> inner)
    : inner_(std::move(inner)) {
    if (!inner_)
        throw std::invalid_argument("DeliveryLoggingProxy requires a real delivery");
}

Price DeliveryLoggingProxy::get_cost(const Order& order) const {
    const Price cost = inner_->get_cost(order);
    Logger::instance().log(LogSource::Delivery,
        "logging: " + inner_->get_name() + " cost = " + cost.to_string());
    return cost;
}

std::string DeliveryLoggingProxy::get_estimated_time() const {
    const std::string time = inner_->get_estimated_time();
    Logger::instance().log(LogSource::Delivery,
        "logging: " + inner_->get_name() + " time = " + time);
    return time;
}

bool DeliveryLoggingProxy::is_available(const Order& order) const {
    const bool available = inner_->is_available(order);
    Logger::instance().log(LogSource::Delivery,
        "logging: " + inner_->get_name() + " available = " + (available ? "yes" : "no"));
    return available;
}

Weight DeliveryLoggingProxy::get_max_weight() const {
    return inner_->get_max_weight();
}

std::string DeliveryLoggingProxy::get_name() const {
    return inner_->get_name();
}

void DeliveryLoggingProxy::invalidate_cache() const {
    if (inner_)
        inner_->invalidate_cache();
}
