#include "discounts.h"

#include <cmath>
#include <stdexcept>
#include <string>

#include "Customer.h"
#include "Logger.h"
#include "delivery.h"
#include "orders.h"
#include "product.h"

namespace {

double check_percent(double percent, const char* name) {
    if (percent <= 0.0 || percent >= 100.0)
        throw std::invalid_argument(std::string(name) + ": percent must be in (0, 100)");
    return percent;
}

Price percent_of(const Price& total, double percent) {
    const long double raw = static_cast<long double>(total.kopecks()) * percent / 100.0L;
    return Price::from_kopecks(static_cast<long long>(std::llround(raw)));
}

} 
//процентная скидка
PercentDiscount::PercentDiscount(double percent)
    : percent_(check_percent(percent, "PercentDiscount")) {}

void PercentDiscount::apply(Order& order) const {
    Logger::instance().log(LogSource::Discount,
        "percent discount " + format_number(percent_) + "% applied to order " +
        std::to_string(order.get_id()));
}

Price PercentDiscount::apply_to(const Price& total, const Order&) const {
    const long double raw =
        static_cast<long double>(total.kopecks()) * (1.0L - percent_ / 100.0L);
    return Price::from_kopecks(static_cast<long long>(std::llround(raw)));
}

std::shared_ptr<Discount> PercentDiscount::clone() const {
    return std::make_shared<PercentDiscount>(*this);
}

std::string PercentDiscount::get_name() const {
    return "percent " + format_number(percent_) + "%";
}

//кэшбек
CashbackDiscount::CashbackDiscount(double percent)
    : percent_(check_percent(percent, "CashbackDiscount")) {}

void CashbackDiscount::apply(Order& order) const {
    const Price cashback = percent_of(order.get_total_price(), percent_);
    order.get_customer()->cashback(cashback);

    Logger::instance().log(LogSource::Discount,
        "cashback " + cashback.to_string() + " credited to " +
        order.get_customer()->get_name());
}

std::shared_ptr<Discount> CashbackDiscount::clone() const {
    return std::make_shared<CashbackDiscount>(*this);
}

std::string CashbackDiscount::get_name() const {
    return "cashback " + format_number(percent_) + "%";
}

//бесплатная доставка
void FreeDeliveryDiscount::apply(Order& order) const {
    Logger::instance().log(LogSource::Discount,
        "free delivery applied to order " + std::to_string(order.get_id()));
}

Price FreeDeliveryDiscount::apply_to(const Price& total, const Order& order) const {
    const auto delivery = order.get_delivery();
    if (!delivery) return total;

    const long long after = total.kopecks() - delivery->get_cost(order).kopecks();
    return Price::from_kopecks(after > 0 ? after : 0);
}

std::shared_ptr<Discount> FreeDeliveryDiscount::clone() const {
    return std::make_shared<FreeDeliveryDiscount>(*this);
}

std::string FreeDeliveryDiscount::get_name() const {
    return "free delivery";
}

//подарок
void GiftDiscount::apply(Order& order) const {
    //не товар склада - остаток не проверяется и не списывается
    order.add_gift(std::make_shared<GiftProduct>());
    Logger::instance().log(LogSource::Discount,
        "gift added to order " + std::to_string(order.get_id()));
}

std::shared_ptr<Discount> GiftDiscount::clone() const {
    return std::make_shared<GiftDiscount>(*this);
}

std::string GiftDiscount::get_name() const {
    return "gift";
}
