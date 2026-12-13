#pragma once
#include <stdexcept>
#include <string>


enum class OrderStatus {
    Pending, // ожидает оплаты
    Paid, // оплачен
    Shipped, // отправлен
    Delivered, // доставлен
    Cancelled // отменён
};

inline std::string to_string(OrderStatus status) {
    switch (status) {
    case OrderStatus::Pending:   return "pending";
    case OrderStatus::Paid:      return "paid";
    case OrderStatus::Shipped:   return "shipped";
    case OrderStatus::Delivered: return "delivered";
    case OrderStatus::Cancelled: return "cancelled";
    }
    return "unknown";
}

inline OrderStatus order_status_from_string(const std::string& text) {
    if (text == "pending")   return OrderStatus::Pending;
    if (text == "paid")      return OrderStatus::Paid;
    if (text == "shipped")   return OrderStatus::Shipped;
    if (text == "delivered") return OrderStatus::Delivered;
    if (text == "cancelled") return OrderStatus::Cancelled;
    throw std::invalid_argument("Unknown order status: " + text);
}

//заказ живет пока он не доставлен и не отменён
inline bool is_active_status(OrderStatus status) {
    return status == OrderStatus::Pending ||
           status == OrderStatus::Paid ||
           status == OrderStatus::Shipped;
}

//переходы pending -> paid -> shipped -> delivered
inline bool is_valid_transition(OrderStatus from, OrderStatus to) {
    switch (from) {
    case OrderStatus::Pending:
        return to == OrderStatus::Paid || to == OrderStatus::Cancelled;
    case OrderStatus::Paid:
        return to == OrderStatus::Shipped || to == OrderStatus::Cancelled;
    case OrderStatus::Shipped:
        return to == OrderStatus::Delivered || to == OrderStatus::Cancelled;
    case OrderStatus::Delivered:
    case OrderStatus::Cancelled:
        return false;
    }
    return false;
}
