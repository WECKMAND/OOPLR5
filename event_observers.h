#pragma once
#include <memory>

#include "OrderStatus.h"

// событие изменения статуса заказа
struct OrderEvent {
    int order_id = 0;
    OrderStatus old_status = OrderStatus::Pending;
    OrderStatus new_status = OrderStatus::Pending;
    long long timestamp = 0;
};

class IObserver {
public:
    virtual ~IObserver() = default;
    virtual void on_order_event(const OrderEvent& event) = 0;
};

class IObservable {
public:
    virtual ~IObservable() = default;
    virtual void subscribe(std::shared_ptr<IObserver> observer) = 0;
    virtual void unsubscribe(const std::shared_ptr<IObserver>& observer) = 0;
    virtual void notify(const OrderEvent& event) = 0;
};
