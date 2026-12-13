#pragma once

#include "order_request.h"
#include "orders.h"

#include <functional>
#include <memory>
#include <vector>

class Delivery;

class ShopMediator {
public:
    using ProductResolver = std::function<std::shared_ptr<Product>(int)>;

    ShopMediator(std::shared_ptr<OrderManager> manager, ProductResolver resolver);

    std::shared_ptr<Order> create_order(const std::string& customer,
                                       std::shared_ptr<Delivery> delivery,
                                       const std::vector<OrderLineRequest>& lines);

    void pay(Order& order);
    void ship(Order& order);
    void cancel(Order& order);
    void deliver(Order& order);

private:
    //проверяет все наличия до создания заказа, если хотя бы одного нет, ничего не произойдет
    void validate_lines(const std::vector<OrderLineRequest>& lines) const;

    std::shared_ptr<OrderManager> manager_;
    ProductResolver resolver_;
};
