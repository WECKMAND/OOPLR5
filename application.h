#pragma once

#include "attributes.h"
#include "logging.h"
#include "order_request.h"
#include "orders.h"
#include "shop_memento.h"
#include "warehouse.h"

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Command;
class Delivery;
class Discount;
class ShopMediator;

//конкретный вид товара
enum class ProductKind {
    Smartphone,
    Laptop,
    TShirt,
    Jacket,
    Milk,
    Bread
};

std::string to_string(ProductKind kind);
ProductKind product_kind_from_string(const std::string& text);
Category category_of(ProductKind kind);
Weight default_weight(ProductKind kind);


ProductKind default_product_kind(Category category);

//фасад над складом заказами доставкой скидками
class Application {
public:
    explicit Application(std::size_t max_active_per_customer = 5);
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

   
    int create_warehouse(std::size_t capacity);

    
    std::unique_ptr<Warehouse> remove_warehouse(int id);

   
    void restore_warehouse(int id, std::unique_ptr<Warehouse> warehouse);

    bool has_warehouse(int id) const;
    Warehouse& find_warehouse(int id);
    const Warehouse& find_warehouse(int id) const;
    std::vector<int> warehouse_ids() const;

    
    int add_product(int warehouse_id, ProductKind kind,
                    const std::string& name, const Price& price,
                    const Weight& weight, const Quantity& quantity);

    int add_product(int warehouse_id, Category kind,
                    const std::string& name, const Price& price,
                    const Weight& weight, const Quantity& quantity);

    std::shared_ptr<Product> remove_product(int warehouse_id, int product_id);
    void restore_product(int warehouse_id, std::shared_ptr<Product> product);

    void transfer_product(int source_warehouse_id, int target_warehouse_id,
                          int product_id);
    void change_product_quantity(int warehouse_id, int product_id, int delta);
    void set_product_price(int warehouse_id, int product_id, const Price& price);

    std::shared_ptr<Product> find_product_shared(int product_id) const;
    int find_product_warehouse_id(int product_id) const;
    std::size_t product_count() const;

    int create_order(const std::string& customer,
                     std::shared_ptr<Delivery> delivery = nullptr);

    int create_order(const std::string& customer,
                     std::shared_ptr<Delivery> delivery,
                     const std::vector<OrderLineRequest>& lines);

    std::shared_ptr<Order> find_order(int id) const;
    bool has_order(int id) const;
    std::vector<std::shared_ptr<Order>> orders() const;

    int current_order_id() const;
    void select_order(int id);

    void add_item(int order_id, int warehouse_id, int product_id,
                  const Quantity& quantity);

    void add_item(int order_id, int product_id, const Quantity& quantity);

    void remove_item(int order_id, int product_id);

    void reduce_item(int order_id, int product_id, const Quantity& quantity);

    void set_status(int order_id, OrderStatus status);
    void apply_discount(int order_id, std::shared_ptr<Discount> discount);
    void set_delivery(int order_id, std::shared_ptr<Delivery> delivery);

    void pay_order(int order_id);
    void ship_order(int order_id);
    void deliver_order(int order_id);

    void cancel_order(int order_id);

    void remove_order(int order_id);

    void restore_order(std::shared_ptr<Order> order);

    void discard_order(int order_id);


    const Price& get_turnover() const;
    int get_active_orders() const;
    std::size_t get_customer_count() const;
    std::shared_ptr<Customer> find_customer(const std::string& name) const;

    // Логирование
    std::shared_ptr<ILogger> logger() const;
    std::shared_ptr<LoggingProxy> logging_proxy() const;
    void log(LogLevel level, const std::string& source,
             const std::string& message) const;
    void log_user_action(const std::string& line);
    void log_error(const std::string& message);
    void set_logger_type(const std::string& type,
                         const std::string& filename = std::string());
    void set_log_format(const std::string& format);
    std::string logger_name() const;
    std::string formatter_name() const;

    // Активные акции магазина
    void activate_discount(std::shared_ptr<Discount> discount);
    const std::vector<std::shared_ptr<Discount>>& active_discounts() const;
    const ShopSettings& settings() const;

    // Memento и сохранение/загрузка
    ShopMemento createMemento() const;
    void restore(const ShopMemento& memento);
    void save_shop(const std::string& filename) const;
    void load_shop(const std::string& filename);

    void saveShop(const std::string& filename) const { save_shop(filename); }
    void loadShop(const std::string& filename) { load_shop(filename); }

  
    void execute(std::unique_ptr<Command> command);
    void undo_last();

    bool can_undo() const;
    std::size_t history_size() const;
    void clear_history();

private:
    
    void ensure_product_not_reserved(int product_id) const;

    std::map<int, std::unique_ptr<Warehouse>> warehouses_;
    int next_warehouse_id_ = 1;

    std::shared_ptr<LoggingProxy> logging_proxy_;
    std::shared_ptr<ILogger> logger_;
    ShopSettings settings_;
    std::vector<std::shared_ptr<Discount>> active_discounts_;
    std::shared_ptr<OrderManager> manager_;
    std::unique_ptr<ShopMediator> mediator_;
    std::map<int, std::shared_ptr<Order>> orders_;
    std::shared_ptr<Order> current_order_;

    std::vector<std::unique_ptr<Command>> history_;
};
