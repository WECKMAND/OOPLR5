#pragma once
#include <cstddef>
#include <iosfwd>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Customer.h"
#include "OrderStatus.h"
#include "event_observers.h"
#include "product.h"

class Delivery;
class Discount;
class ILogger;

// price — снимок цены единицы на момент добавления в заказ
// изменение каталожной цены не меняет уже созданный и оплаченный заказ

struct OrderItem {
    std::shared_ptr<Product> product;
    Quantity quantity;
    Price price;
    bool from_stock = false;

    Price total_price() const;
    Weight total_weight() const;
};

class Order : public IObservable {
public:
    Order(std::shared_ptr<Customer> customer, std::shared_ptr<Delivery> delivery);

    // Восстановление из снимка: ID, статус и дата берутся из файла.
    Order(std::shared_ptr<Customer> customer, std::shared_ptr<Delivery> delivery,
          int id, std::string created_at, OrderStatus status);

    int get_id() const { return id_; }
    OrderStatus get_status() const { return status_; }
    const std::string& get_created_at() const { return created_at_; }

    const std::shared_ptr<Customer>& get_customer() const { return customer_; }
    const std::vector<OrderItem>& get_items() const { return items_; }
    const std::vector<std::shared_ptr<Discount>>& get_discounts() const { return discounts_; }
    std::shared_ptr<Delivery> get_delivery() const { return delivery_; }

    void add_item(std::shared_ptr<Product> product, const Quantity& quantity);

    void add_item(std::shared_ptr<Product> product, const Quantity& quantity,
                  const Price& price);

    //подарок - позиция без проверки и без списания остатка
    void add_gift(std::shared_ptr<Product> product);

    bool remove_item(int product_id);

    Weight get_total_weight() const;

    //стоимость товаров и доставки
    Price get_base_price() const;

    //стоимость после всех скидок
    Price get_total_price() const;

    void set_status(OrderStatus status);
    void apply_discount(std::shared_ptr<Discount> discount);
    void set_delivery(std::shared_ptr<Delivery> delivery);

    // Восстановление позиции/скидки без повторного резерва и побочных
    // эффектов (используется ShopLoader).
    void restore_item(std::shared_ptr<Product> product, const Quantity& quantity,
                      const Price& price, bool from_stock);
    void restore_discount(std::shared_ptr<Discount> discount);
    static void ensure_next_id_at_least(int id);

    void subscribe(std::shared_ptr<IObserver> observer) override;
    void unsubscribe(const std::shared_ptr<IObserver>& observer) override;
    void notify(const OrderEvent& event) override;

private:
    void release_stock();

    static int next_id_;

    int id_;
    std::string created_at_;
    std::shared_ptr<Customer> customer_;
    std::vector<OrderItem> items_;
    std::vector<std::shared_ptr<Discount>> discounts_;
    OrderStatus status_ = OrderStatus::Pending;
    std::shared_ptr<Delivery> delivery_;

    // weak_ptr чтоб не было цикла владений
    std::vector<std::weak_ptr<IObserver>> observers_;
};

Order& operator+(Order& order, const Discount& discount);
Order& operator<<(Delivery& delivery, Order& order);
std::ostream& operator<<(std::ostream& os, const Order& order);


class OrderManager : public IObserver, public std::enable_shared_from_this<OrderManager> {
public:
    
    explicit OrderManager(std::size_t max_active_per_customer = 5);

    std::shared_ptr<Order> create_order(const std::string& customer_name);
    std::shared_ptr<Order> create_order(const std::string& customer_name,
                                        std::shared_ptr<Delivery> delivery);
    std::shared_ptr<Order> create_order(const std::string& customer_name,
                                        const std::vector<OrderItem>& items);

    void update_status(Order& order, OrderStatus status);
    void on_order_event(const OrderEvent& event) override;

    const Price& get_turnover() const { return turnover_; }
    int get_active_orders() const { return active_orders_; }
    int get_max_active_orders() const { return max_active_orders_; }
    std::size_t get_customer_count() const { return customers_.size(); }
    std::size_t get_order_count() const { return orders_.size(); }

    std::shared_ptr<Customer> get_customer(const std::string& name) const;
    int count_active_orders(const std::string& customer_name) const;

    const std::vector<std::shared_ptr<Order>>& get_orders() const;
    const std::map<std::string, std::shared_ptr<Customer>>& get_customers() const;
    std::size_t get_max_active_per_customer() const;

    // Полная замена состояния менеджера при загрузке снимка.
    void restore_state(const std::vector<std::shared_ptr<Order>>& orders,
                       const std::map<std::string, std::shared_ptr<Customer>>& customers,
                       std::size_t max_active_per_customer);

    void set_logger(std::shared_ptr<ILogger> logger);
    std::shared_ptr<ILogger> logger() const;

private:
    std::shared_ptr<Order> create_order_impl(const std::string& customer_name,
                                             std::shared_ptr<Delivery> delivery,
                                             const std::vector<OrderItem>& items);
    std::shared_ptr<Customer> resolve_customer(const std::string& name);
    std::shared_ptr<Order> find_order(int order_id) const;

    std::vector<std::shared_ptr<Order>> orders_;
    std::map<std::string, std::shared_ptr<Customer>> customers_;
    Price turnover_ = Price(0);
    int max_active_orders_ = 0;
    int active_orders_ = 0;
    std::size_t max_active_per_customer_;
    std::shared_ptr<ILogger> logger_;
};
