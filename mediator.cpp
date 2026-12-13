#include "mediator.h"

#include "delivery.h"

#include <map>
#include <stdexcept>
#include <string>
#include <utility>

ShopMediator::ShopMediator(std::shared_ptr<OrderManager> manager,
                           ProductResolver resolver)
    : manager_(std::move(manager)), resolver_(std::move(resolver)) {
    if (!manager_)
        throw std::invalid_argument("ShopMediator требует OrderManager");
    if (!resolver_)
        throw std::invalid_argument("ShopMediator требует ProductResolver");
}

void ShopMediator::validate_lines(const std::vector<OrderLineRequest>& lines) const {
    std::map<int, long long> requested;
    for (const auto& line : lines) {
        if (line.quantity.value() <= 0)
            throw std::invalid_argument("Количество в строке заказа должно быть положительным");
        requested[line.product_id] += line.quantity.value();
    }

    for (const auto& item : requested) {
        const auto product = resolver_(item.first);
        if (!product)
            throw std::out_of_range("Нет товара " + std::to_string(item.first));

        if (product->quantity().value() < item.second) {
            throw std::out_of_range(
                "Недостаточно товара " + product->name() + ": доступно " +
                std::to_string(product->quantity().value()) + ", запрошено " +
                std::to_string(item.second));
        }
    }
}

std::shared_ptr<Order> ShopMediator::create_order(
    const std::string& customer, std::shared_ptr<Delivery> delivery,
    const std::vector<OrderLineRequest>& lines) {

    validate_lines(lines);

    auto order = manager_->create_order(customer, std::move(delivery));
    if (lines.empty())
        return order;

    try {
        for (const auto& line : lines) {
            auto product = resolver_(line.product_id);
            if (!product) {
                throw std::out_of_range("Нет товара " + std::to_string(line.product_id));
            }
            order->add_item(product, line.quantity);
        }
    } catch (...) {
        //откат возвращает резерв на склад
        try {
            if (is_active_status(order->get_status()))
                manager_->update_status(*order, OrderStatus::Cancelled);
        } catch (...) {
        }
        throw;
    }

    return order;
}

void ShopMediator::pay(Order& order) {
    if (order.get_status() == OrderStatus::Paid)
        return;  // повторная оплата не создаёт второй оборот
    if (order.get_status() != OrderStatus::Pending) {
        throw std::logic_error("Оплатить можно только заказ в статусе pending, а он " +
                               to_string(order.get_status()));
    }
    manager_->update_status(order, OrderStatus::Paid);
}

void ShopMediator::ship(Order& order) {
    if (order.get_status() == OrderStatus::Shipped)
        return;  // повторная отправка не меняет учёт
    if (order.get_status() != OrderStatus::Paid) {
        throw std::logic_error("Отправить можно только оплаченный заказ, а он " +
                               to_string(order.get_status()));
    }

    const auto delivery = order.get_delivery();
    if (!delivery)
        throw std::logic_error("У заказа не выбрана доставка");

    DeliveryProxy proxy(delivery);
    if (!proxy.is_available(order)) {
        throw std::runtime_error(
            "Доставка " + delivery->get_name() + " недоступна для заказа " +
            std::to_string(order.get_id()) + ": вес " +
            order.get_total_weight().to_string() + ", максимум " +
            delivery->get_max_weight().to_string());
    }

    manager_->update_status(order, OrderStatus::Shipped);
}

void ShopMediator::cancel(Order& order) {
    if (order.get_status() == OrderStatus::Cancelled)
        return;  // повторная отмена не возвращает резерв второй раз

    if (order.get_status() == OrderStatus::Shipped ||
        order.get_status() == OrderStatus::Delivered) {
        throw std::logic_error("Отменить заказ можно только до отправки, а он " +
                               to_string(order.get_status()));
    }

    manager_->update_status(order, OrderStatus::Cancelled);
}

void ShopMediator::deliver(Order& order) {
    if (order.get_status() == OrderStatus::Delivered)
        return;  // повторное подтверждение ничего не меняет
    if (order.get_status() != OrderStatus::Shipped) {
        throw std::logic_error("Подтвердить доставку можно только для отправленного заказа, а он " +
                               to_string(order.get_status()));
    }
    manager_->update_status(order, OrderStatus::Delivered);
}
