#include "orders.h"

#include <algorithm>
#include <chrono>
#include <ostream>
#include <stdexcept>
#include <utility>

#include "Logger.h"
#include "delivery.h"
#include "discounts.h"
#include "logging.h"

namespace {

long long checked_kopecks(long long kopecks) {
    if (kopecks < 0) throw std::invalid_argument("Price can't be negative");
    return kopecks;
}

}  // namespace

int Order::next_id_ = 1;

//товар в заказе

Price OrderItem::total_price() const {
    if (!product) return Price(0);
    return Price::from_kopecks(price.kopecks() * static_cast<long long>(quantity.value()));
}

Weight OrderItem::total_weight() const {
    if (!product) return Weight(0.0);
    return Weight::from_grams(product->weight().grams() * static_cast<long long>(quantity.value()));
}

//заказ

Order::Order(std::shared_ptr<Customer> customer, std::shared_ptr<Delivery> delivery)
    : id_(next_id_++),
      created_at_(LogEvent::current_timestamp()),
      customer_(std::move(customer)),
      delivery_(std::move(delivery)) {
    if (!customer_) throw std::invalid_argument("Order requires a customer");

    Logger::instance().log(LogSource::Order,
        "order " + std::to_string(id_) + " created for " + customer_->get_name());
}

Order::Order(std::shared_ptr<Customer> customer, std::shared_ptr<Delivery> delivery,
             int id, std::string created_at, OrderStatus status)
    : id_(id), created_at_(std::move(created_at)),
      customer_(std::move(customer)), status_(status),
      delivery_(std::move(delivery)) {
    if (!customer_) throw std::invalid_argument("Order requires a customer");
    if (id_ <= 0) throw std::invalid_argument("Order id must be positive");
    if (created_at_.empty()) created_at_ = LogEvent::current_timestamp();
}

void Order::ensure_next_id_at_least(int id) {
    if (id >= next_id_) next_id_ = id + 1;
}

void Order::restore_item(std::shared_ptr<Product> product, const Quantity& quantity,
                         const Price& price, bool from_stock) {
    if (!product) throw std::invalid_argument("Product must not be null");
    if (quantity.value() <= 0) throw std::invalid_argument("Quantity must be positive");
    items_.push_back(OrderItem{std::move(product), quantity, price, from_stock});
    if (delivery_) delivery_->invalidate_cache();
}

void Order::restore_discount(std::shared_ptr<Discount> discount) {
    if (!discount) throw std::invalid_argument("Discount must not be null");
    discounts_.push_back(std::move(discount));
}

void Order::add_item(std::shared_ptr<Product> product, const Quantity& quantity) {
    if (!product) throw std::invalid_argument("Product must not be null");
    const Price price = product->price();
    add_item(std::move(product), quantity, price);
}

void Order::add_item(std::shared_ptr<Product> product, const Quantity& quantity,
                     const Price& price) {
    if (!product) throw std::invalid_argument("Product must not be null");
    if (quantity.value() <= 0) throw std::invalid_argument("Ordered quantity must be positive");

    if (product->quantity().value() < quantity.value()) {
        throw std::out_of_range(
            "Not enough stock for " + product->name() + ": available " +
            std::to_string(product->quantity().value()) + ", requested " +
            std::to_string(quantity.value()));
    }

    //резерв снимает остаток сразу чтоб не было резерва одной и той же единицы товара
    product->change_quantity(-quantity.value());

    items_.push_back(OrderItem{std::move(product), quantity, price, true});
    if (delivery_)
        delivery_->invalidate_cache();
    Logger::instance().log(LogSource::Order,
        "order " + std::to_string(id_) + ": added " + items_.back().product->name() +
        " x" + std::to_string(quantity.value()));
}

void Order::add_gift(std::shared_ptr<Product> product) {
    if (!product) throw std::invalid_argument("Gift must not be null");

    items_.push_back(OrderItem{std::move(product), Quantity(1), Price(0), false});
    if (delivery_)
        delivery_->invalidate_cache();
    Logger::instance().log(LogSource::Order,
        "order " + std::to_string(id_) + ": gift added");
}

bool Order::remove_item(int product_id) {
    const auto it = std::find_if(items_.begin(), items_.end(),
        [product_id](const OrderItem& item) {
            return item.product && item.product->id() == product_id;
        });

    if (it == items_.end()) return false;

    Logger::instance().log(LogSource::Order,
        "order " + std::to_string(id_) + ": removed " + it->product->name());

    if (it->from_stock) {
        it->product->change_quantity(it->quantity.value());
    }
    items_.erase(it);
    if (delivery_)
        delivery_->invalidate_cache();
    return true;
}

Weight Order::get_total_weight() const {
    long long grams = 0;
    for (const auto& item : items_) {
        grams += item.total_weight().grams();
    }
    return Weight::from_grams(grams);
}

Price Order::get_base_price() const {
    Price base(0);
    for (const auto& item : items_) {
        base += item.total_price();
    }
    if (delivery_) {
        base += delivery_->get_cost(*this);
    }
    return base;
}

Price Order::get_total_price() const {
    Price total = get_base_price();
    for (const auto& discount : discounts_) {
        if (discount) total = discount->apply_to(total, *this);
    }
    return total;
}

void Order::set_status(OrderStatus status) {
    if (status == status_) return;

    if (!is_valid_transition(status_, status)) {
        throw std::logic_error("Invalid status transition for order " + std::to_string(id_) +
            ": " + to_string(status_) + " -> " + to_string(status));
    }

    const OrderStatus old_status = status_;
    status_ = status;

    if (status_ == OrderStatus::Cancelled) {
        release_stock();
    }

    Logger::instance().log(LogSource::Order,
        "order " + std::to_string(id_) + ": " + to_string(old_status) + " -> " +
        to_string(status));

    const OrderEvent event{
        id_,
        old_status,
        status_,
        static_cast<long long>(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()))
    };
    notify(event);
}

void Order::apply_discount(std::shared_ptr<Discount> discount) {
    if (!discount) throw std::invalid_argument("Discount must not be null");

    discounts_.push_back(std::move(discount));
    discounts_.back()->apply(*this);
}

void Order::set_delivery(std::shared_ptr<Delivery> delivery) {
    if (!delivery) throw std::invalid_argument("Delivery must not be null");

    delivery_ = std::move(delivery);
    delivery_->invalidate_cache();
    Logger::instance().log(LogSource::Order,
        "order " + std::to_string(id_) + ": delivery set to " + delivery_->get_name());
}

void Order::subscribe(std::shared_ptr<IObserver> observer) {
    if (!observer) throw std::invalid_argument("Observer must not be null");

    observers_.push_back(observer);
}

void Order::unsubscribe(const std::shared_ptr<IObserver>& observer) {
    observers_.erase(std::remove_if(observers_.begin(), observers_.end(),
        [&observer](const std::weak_ptr<IObserver>& weak_observer) {
            const auto locked = weak_observer.lock();
            return !locked || locked == observer;
        }), observers_.end());
}

void Order::notify(const OrderEvent& event) {
    // удаление подписок сразу
    for (auto it = observers_.begin(); it != observers_.end(); ) {
        if (auto observer = it->lock()) {
            observer->on_order_event(event);
            ++it;
        } else {
            it = observers_.erase(it);
        }
    }
}

void Order::release_stock() {
    for (auto& item : items_) {
        if (item.from_stock && item.product) {
            item.product->change_quantity(item.quantity.value());
            item.from_stock = false;
        }
    }
}

// перегрузки

Order& operator+(Order& order, const Discount& discount) {
    order.apply_discount(discount.clone());
    return order;
}

Order& operator<<(Delivery& delivery, Order& order) {
    try {
        order.set_delivery(delivery.shared_from_this());
    } catch (const std::bad_weak_ptr&) {
        throw std::logic_error(
            "delivery << order requires the delivery to be owned by std::shared_ptr");
    }
    return order;
}

std::ostream& operator<<(std::ostream& os, const Order& order) {
    os << "Order #" << order.get_id()
       << " [" << to_string(order.get_status()) << "]"
       << " customer: " << order.get_customer()->get_name() << "\n";

    for (const auto& item : order.get_items()) {
        os << "  - " << item.product->name()
           << " x" << item.quantity.value()
           << " @ " << item.price.to_string()
           << " = " << item.total_price().to_string();
        if (item.product && item.product->category() == Category::Gift)
            os << " (подарок)";
        os << "\n";
    }

    const auto delivery = order.get_delivery();
    os << "  delivery: " << (delivery ? delivery->get_name() : std::string("none")) << "\n";
    os << "  weight: " << order.get_total_weight().to_string() << "\n";
    os << "  base: " << order.get_base_price().to_string()
       << ", total: " << order.get_total_price().to_string() << "\n";
    return os;
}

//OrderManager

OrderManager::OrderManager(std::size_t max_active_per_customer)
    : max_active_per_customer_(max_active_per_customer) {}

std::shared_ptr<Order> OrderManager::create_order(const std::string& customer_name) {
    return create_order_impl(customer_name, std::make_shared<CourierDelivery>(), {});
}

std::shared_ptr<Order> OrderManager::create_order(const std::string& customer_name,
                                                  std::shared_ptr<Delivery> delivery) {
    return create_order_impl(customer_name, std::move(delivery), {});
}

std::shared_ptr<Order> OrderManager::create_order(
    const std::string& customer_name,
    const std::vector<OrderItem>& items) {
    return create_order_impl(customer_name, std::make_shared<CourierDelivery>(), items);
}

std::shared_ptr<Order> OrderManager::create_order_impl(
    const std::string& customer_name,
    std::shared_ptr<Delivery> delivery,
    const std::vector<OrderItem>& items) {

    if (!delivery) throw std::invalid_argument("Delivery must not be null");

    const auto customer = resolve_customer(customer_name);

    if (count_active_orders(customer_name) >= static_cast<int>(max_active_per_customer_)) {
        Logger::instance().log(LogSource::Manager,
            "limit of " + std::to_string(max_active_per_customer_) +
            " active orders reached for " + customer_name);
        throw std::runtime_error("Active order limit reached for customer: " + customer_name);
    }

    std::shared_ptr<OrderManager> self;
    try {
        self = shared_from_this();
    } catch (const std::bad_weak_ptr&) {
        throw std::logic_error("OrderManager must be owned by std::shared_ptr");
    }

    auto order = std::make_shared<Order>(customer, std::move(delivery));
    for (const auto& item : items) {
        if (item.from_stock) {
            order->add_item(item.product, item.quantity, item.price);
        } else {
            order->add_gift(item.product);
        }
    }

    orders_.push_back(order);
    order->subscribe(self);

    ++active_orders_;
    if (active_orders_ > max_active_orders_) max_active_orders_ = active_orders_;

    Logger::instance().log(LogSource::Manager,
        "order " + std::to_string(order->get_id()) + " registered, active orders = " +
        std::to_string(active_orders_));

    log_safely(logger_, LogEvent(LogLevel::Info, "ORDER",
        "order #" + std::to_string(order->get_id()) + " created for " +
        customer_name + ", status PENDING"));

    return order;
}

void OrderManager::update_status(Order& order, OrderStatus status) {
    if (!find_order(order.get_id()))
        throw std::invalid_argument("Order does not belong to this manager");

    const OrderStatus old_status = order.get_status();
    order.set_status(status);

    if (old_status != status) {
        log_safely(logger_, LogEvent(LogLevel::Info, "ORDER",
            "order #" + std::to_string(order.get_id()) + ": " +
            to_string(old_status) + " -> " + to_string(status)));
    }
}

void OrderManager::on_order_event(const OrderEvent& event) {
    const auto order = find_order(event.order_id);
    if (!order) return;

    if (event.new_status == OrderStatus::Paid) {
        turnover_ += order->get_total_price();
        Logger::instance().log(LogSource::Manager,
            "order " + std::to_string(event.order_id) + " paid, turnover = " +
            format_number(turnover_.rubles()));
    } else if (event.new_status == OrderStatus::Cancelled) {
        if (event.old_status == OrderStatus::Paid) {
            const long long after = turnover_.kopecks() - order->get_total_price().kopecks();
            turnover_ = Price::from_kopecks(checked_kopecks(after > 0 ? after : 0));
        }
        if (active_orders_ > 0) --active_orders_;
        Logger::instance().log(LogSource::Manager,
            "order " + std::to_string(event.order_id) + " cancelled, active orders = " +
            std::to_string(active_orders_));
    } else if (event.new_status == OrderStatus::Delivered) {
        if (active_orders_ > 0) --active_orders_;
        Logger::instance().log(LogSource::Manager,
            "order " + std::to_string(event.order_id) + " delivered, active orders = " +
            std::to_string(active_orders_));
    }
}

std::shared_ptr<Customer> OrderManager::get_customer(const std::string& name) const {
    const auto it = customers_.find(name);
    return it == customers_.end() ? nullptr : it->second;
}

int OrderManager::count_active_orders(const std::string& customer_name) const {
    int count = 0;
    for (const auto& order : orders_) {
        if (!order) continue;
        if (order->get_customer()->get_name() == customer_name &&
            is_active_status(order->get_status())) {
            ++count;
        }
    }
    return count;
}

const std::vector<std::shared_ptr<Order>>& OrderManager::get_orders() const {
    return orders_;
}

const std::map<std::string, std::shared_ptr<Customer>>& OrderManager::get_customers() const {
    return customers_;
}

std::size_t OrderManager::get_max_active_per_customer() const {
    return max_active_per_customer_;
}

void OrderManager::restore_state(
    const std::vector<std::shared_ptr<Order>>& orders,
    const std::map<std::string, std::shared_ptr<Customer>>& customers,
    std::size_t max_active_per_customer) {

    orders_ = orders;
    customers_ = customers;
    max_active_per_customer_ = max_active_per_customer;
    turnover_ = Price(0);
    active_orders_ = 0;

    for (const auto& order : orders_) {
        if (!order) continue;
        order->subscribe(shared_from_this());
        if (is_active_status(order->get_status())) {
            ++active_orders_;
        }
        if (order->get_status() == OrderStatus::Paid ||
            order->get_status() == OrderStatus::Shipped ||
            order->get_status() == OrderStatus::Delivered) {
            turnover_ += order->get_total_price();
        }
    }

    max_active_orders_ = active_orders_;
}

void OrderManager::set_logger(std::shared_ptr<ILogger> logger) {
    logger_ = std::move(logger);
}

std::shared_ptr<ILogger> OrderManager::logger() const {
    return logger_;
}

std::shared_ptr<Order> OrderManager::find_order(int order_id) const {
    const auto it = std::find_if(orders_.begin(), orders_.end(),
        [order_id](const std::shared_ptr<Order>& order) {
            return order && order->get_id() == order_id;
        });
    return it == orders_.end() ? nullptr : *it;
}

std::shared_ptr<Customer> OrderManager::resolve_customer(const std::string& name) {
    const auto it = customers_.find(name);
    if (it != customers_.end()) return it->second;

    auto customer = std::make_shared<Customer>(name);
    customers_.emplace(name, customer);
    Logger::instance().log(LogSource::Manager, "new customer: " + name);
    return customer;
}
