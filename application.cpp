#include "application.h"

#include "commands.h"
#include "delivery.h"
#include "discounts.h"
#include "factories.h"
#include "mediator.h"
#include "shop_serialization.h"

#include <algorithm>
#include <cctype>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

std::string lower_copy(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return text;
}

std::unique_ptr<Product> make_product(ProductKind kind, const std::string& name,
                                      const Price& price, const Weight& weight,
                                      const Quantity& quantity) {
    switch (kind) {
    case ProductKind::Smartphone:
        return SmartphoneFactory().create_product(name, price, weight, quantity);
    case ProductKind::Laptop:
        return LaptopFactory().create_product(name, price, weight, quantity);
    case ProductKind::TShirt:
        return TShirtFactory().create_product(name, price, weight, quantity);
    case ProductKind::Jacket:
        return JacketFactory().create_product(name, price, weight, quantity);
    case ProductKind::Milk:
        return MilkFactory().create_product(name, price, weight, quantity);
    case ProductKind::Bread:
        return BreadFactory().create_product(name, price, weight, quantity);
    }
    throw std::invalid_argument("Неизвестный вид товара");
}

std::string kind_key_for_product(const Product& product) {
    if (product.category() == Category::Gift) return "Gift";
    const std::string type = product.type_name();
    if (type == "Смартфон") return "Smartphone";
    if (type == "Ноутбук") return "Laptop";
    if (type == "Футболка") return "TShirt";
    if (type == "Куртка") return "Jacket";
    if (type == "Молоко") return "Milk";
    if (type == "Хлеб") return "Bread";
    throw std::runtime_error("Неизвестный тип товара при сохранении: " + type);
}

std::shared_ptr<Delivery> make_delivery_by_name(const std::string& name) {
    if (name.rfind("proxy(", 0) == 0 && name.size() > 7 && name.back() == ')') {
        return make_delivery_by_name(name.substr(6, name.size() - 7));
    }
    if (name == "post") return std::make_shared<PostDelivery>();
    if (name == "pickup") return std::make_shared<PickupDelivery>();
    return std::make_shared<CourierDelivery>();
}

DiscountData discount_to_data(const std::shared_ptr<Discount>& discount) {
    if (!discount) throw std::invalid_argument("Discount must not be null");

    DiscountData data;
    if (const auto percent = std::dynamic_pointer_cast<PercentDiscount>(discount)) {
        data.type = "percent";
        data.percent = percent->get_percent();
    } else if (const auto cashback = std::dynamic_pointer_cast<CashbackDiscount>(discount)) {
        data.type = "cashback";
        data.cashback_rate = cashback->get_percent();
    } else if (std::dynamic_pointer_cast<FreeDeliveryDiscount>(discount)) {
        data.type = "free_delivery";
    } else if (std::dynamic_pointer_cast<GiftDiscount>(discount)) {
        data.type = "gift";
    } else {
        throw std::runtime_error("Неизвестный тип скидки при сохранении");
    }
    return data;
}

std::shared_ptr<Discount> discount_from_data(const DiscountData& data) {
    if (data.type == "percent")
        return std::make_shared<PercentDiscount>(data.percent);
    if (data.type == "cashback")
        return std::make_shared<CashbackDiscount>(
            data.cashback_rate > 0.0 ? data.cashback_rate : data.percent);
    if (data.type == "free_delivery")
        return std::make_shared<FreeDeliveryDiscount>();
    if (data.type == "gift")
        return std::make_shared<GiftDiscount>();
    throw std::runtime_error("Неизвестный тип скидки в снимке: " + data.type);
}

}  // namespace

std::string to_string(ProductKind kind) {
    switch (kind) {
    case ProductKind::Smartphone: return "Смартфон";
    case ProductKind::Laptop:     return "Ноутбук";
    case ProductKind::TShirt:     return "Футболка";
    case ProductKind::Jacket:     return "Куртка";
    case ProductKind::Milk:       return "Молоко";
    case ProductKind::Bread:      return "Хлеб";
    }
    return "Неизвестный товар";
}

ProductKind product_kind_from_string(const std::string& text) {
    const std::string key = lower_copy(text);

    if (key == "smartphone" || key == "phone" || key == "смартфон")
        return ProductKind::Smartphone;
    if (key == "laptop" || key == "ноутбук")
        return ProductKind::Laptop;
    if (key == "tshirt" || key == "t-shirt" || key == "футболка")
        return ProductKind::TShirt;
    if (key == "jacket" || key == "куртка")
        return ProductKind::Jacket;
    if (key == "milk" || key == "молоко")
        return ProductKind::Milk;
    if (key == "bread" || key == "хлеб")
        return ProductKind::Bread;

    throw std::invalid_argument("Неизвестный вид товара: " + text);
}

Category category_of(ProductKind kind) {
    switch (kind) {
    case ProductKind::Smartphone:
    case ProductKind::Laptop:
        return Category::Electronics;
    case ProductKind::TShirt:
    case ProductKind::Jacket:
        return Category::Clothing;
    case ProductKind::Milk:
    case ProductKind::Bread:
        return Category::Food;
    }
    throw std::invalid_argument("Неизвестный вид товара");
}

ProductKind default_product_kind(Category category) {
    switch (category) {
    case Category::Electronics:
        return ProductKind::Smartphone;
    case Category::Clothing:
        return ProductKind::TShirt;
    case Category::Food:
        return ProductKind::Milk;
    case Category::Gift:
        break;
    }
    throw std::invalid_argument("Товар-подарок не кладётся на склад");
}

Weight default_weight(ProductKind kind) {
    switch (kind) {
    case ProductKind::Smartphone: return Weight(0.2);
    case ProductKind::Laptop:     return Weight(2.0);
    case ProductKind::TShirt:     return Weight(0.2);
    case ProductKind::Jacket:     return Weight(1.0);
    case ProductKind::Milk:       return Weight(1.0);
    case ProductKind::Bread:      return Weight(0.5);
    }
    throw std::invalid_argument("Неизвестный вид товара");
}

Application::Application(std::size_t max_active_per_customer)
    : logging_proxy_(std::make_shared<LoggingProxy>(
          std::make_unique<ConsoleLogger>(std::make_unique<TextFormatter>()),
          std::make_unique<TextFormatter>())),
      logger_(logging_proxy_),
      manager_(std::make_shared<OrderManager>(max_active_per_customer)),
      mediator_(std::make_unique<ShopMediator>(
          manager_,
          [this](int product_id) { return find_product_shared(product_id); })) {
    settings_.max_active_orders = static_cast<int>(max_active_per_customer);
    manager_->set_logger(logger_);
}

Application::~Application() = default;


//склады

int Application::create_warehouse(std::size_t capacity) {
    auto warehouse = std::make_unique<Warehouse>(capacity); 
    const int id = next_warehouse_id_++;
    warehouse->set_id(id);
    warehouse->set_logger(logger_);

    std::ostringstream out;
    out << "warehouse #" << id << " created: " << *warehouse;
    log(LogLevel::Info, "WAREHOUSE", out.str());

    warehouses_.emplace(id, std::move(warehouse));
    return id;
}

std::unique_ptr<Warehouse> Application::remove_warehouse(int id) {
    const auto it = warehouses_.find(id);
    if (it == warehouses_.end())
        throw std::out_of_range("Нет склада " + std::to_string(id));
    if (!it->second->empty())
        throw std::logic_error("Нельзя удалить непустой склад " + std::to_string(id));

    std::unique_ptr<Warehouse> removed = std::move(it->second);
    warehouses_.erase(it);
    return removed;
}

void Application::restore_warehouse(int id, std::unique_ptr<Warehouse> warehouse) {
    if (!warehouse)
        throw std::invalid_argument("Нельзя восстановить пустой склад");
    if (warehouses_.count(id) != 0)
        throw std::logic_error("Склад с ID " + std::to_string(id) + " уже существует");

    warehouse->set_id(id);
    warehouse->set_logger(logger_);
    warehouses_.emplace(id, std::move(warehouse));
    if (id >= next_warehouse_id_) {
        next_warehouse_id_ = id + 1;
    }
}

bool Application::has_warehouse(int id) const {
    return warehouses_.count(id) != 0;
}

Warehouse& Application::find_warehouse(int id) {
    const auto it = warehouses_.find(id);
    if (it == warehouses_.end())
        throw std::out_of_range("Нет склада " + std::to_string(id));
    return *it->second;
}

const Warehouse& Application::find_warehouse(int id) const {
    const auto it = warehouses_.find(id);
    if (it == warehouses_.end())
        throw std::out_of_range("Нет склада " + std::to_string(id));
    return *it->second;
}

std::vector<int> Application::warehouse_ids() const {
    std::vector<int> ids;
    ids.reserve(warehouses_.size());
    for (const auto& item : warehouses_) {
        ids.push_back(item.first);
    }
    return ids;
}

//товары


int Application::add_product(int warehouse_id, ProductKind kind,
                             const std::string& name, const Price& price,
                             const Weight& weight, const Quantity& quantity) {
    Warehouse& warehouse = find_warehouse(warehouse_id);

    std::unique_ptr<Product> product = make_product(kind, name, price, weight, quantity);
    const int product_id = product->id();
    warehouse.add_product(std::move(product));  // проверит лимит и дубликат ID
    return product_id;
}

int Application::add_product(int warehouse_id, Category kind,
                             const std::string& name, const Price& price,
                             const Weight& weight, const Quantity& quantity) {
    return add_product(warehouse_id, default_product_kind(kind),
                       name, price, weight, quantity);
}

std::shared_ptr<Product> Application::remove_product(int warehouse_id, int product_id) {
    ensure_product_not_reserved(product_id);

    Warehouse& warehouse = find_warehouse(warehouse_id);

    std::shared_ptr<Product> product = warehouse.find_shared_by_id(product_id);
    if (!product)
        throw std::out_of_range("На складе " + std::to_string(warehouse_id) +
                                " нет товара " + std::to_string(product_id));

    if (!warehouse.remove_by_id(product_id))
        throw std::out_of_range("Не удалось снять товар " + std::to_string(product_id));

    return product;
}

void Application::restore_product(int warehouse_id, std::shared_ptr<Product> product) {
    if (!product)
        throw std::invalid_argument("Нельзя восстановить пустой товар");
    find_warehouse(warehouse_id).add_product(std::move(product));
}

void Application::transfer_product(int source_warehouse_id, int target_warehouse_id,
                                   int product_id) {
    Warehouse& source = find_warehouse(source_warehouse_id);
    Warehouse& target = find_warehouse(target_warehouse_id);

    if (!source.transfer_to(target, product_id)) {
        throw std::out_of_range("На складе " + std::to_string(source_warehouse_id) +
                                " нет товара " + std::to_string(product_id));
    }
}

void Application::change_product_quantity(int warehouse_id, int product_id, int delta) {
    Warehouse& warehouse = find_warehouse(warehouse_id);
    if (!warehouse.change_quantity(product_id, delta)) {
        throw std::out_of_range("На складе " + std::to_string(warehouse_id) +
                                " нет товара " + std::to_string(product_id));
    }
}

void Application::set_product_price(int warehouse_id, int product_id, const Price& price) {
    Warehouse& warehouse = find_warehouse(warehouse_id);
    const Product* product = warehouse.find_by_id(product_id);
    if (!product) {
        throw std::out_of_range("На складе " + std::to_string(warehouse_id) +
                                " нет товара " + std::to_string(product_id));
    }

    const Price old_price = product->price();
    if (!warehouse.set_price(product_id, price)) {
        throw std::out_of_range("На складе " + std::to_string(warehouse_id) +
                                " нет товара " + std::to_string(product_id));
    }

    std::ostringstream out;
    out << "price change: " << *product << " old=" << old_price.to_string()
        << " new=" << price.to_string();
    log(LogLevel::Info, "PRICE", out.str());
}

std::shared_ptr<Product> Application::find_product_shared(int product_id) const {
    for (const auto& item : warehouses_) {
        auto product = item.second->find_shared_by_id(product_id);
        if (product)
            return product;
    }
    return nullptr;
}

int Application::find_product_warehouse_id(int product_id) const {
    for (const auto& item : warehouses_) {
        if (item.second->find_by_id(product_id))
            return item.first;
    }
    throw std::out_of_range("Нет товара " + std::to_string(product_id));
}

std::size_t Application::product_count() const {
    std::size_t count = 0;
    for (const auto& item : warehouses_) {
        count += item.second->size();
    }
    return count;
}

//заказы


int Application::create_order(const std::string& customer,
                              std::shared_ptr<Delivery> delivery) {
    return create_order(customer, std::move(delivery), {});
}

int Application::create_order(const std::string& customer,
                              std::shared_ptr<Delivery> delivery,
                              const std::vector<OrderLineRequest>& lines) {
    if (customer.empty())
        throw std::invalid_argument("Имя покупателя не может быть пустым");
    if (!delivery)
        delivery = make_delivery_by_name(settings_.default_delivery_type);

    auto order = mediator_->create_order(customer, std::move(delivery), lines);

    try {
        for (const auto& discount : active_discounts_) {
            if (discount)
                order->apply_discount(discount->clone());
        }
    } catch (...) {
        if (is_active_status(order->get_status()))
            manager_->update_status(*order, OrderStatus::Cancelled);
        throw;
    }

    orders_.emplace(order->get_id(), order);
    current_order_ = order;
    return order->get_id();
}

std::shared_ptr<Order> Application::find_order(int id) const {
    const auto it = orders_.find(id);
    if (it == orders_.end())
        throw std::out_of_range("Нет заказа " + std::to_string(id));
    return it->second;
}

bool Application::has_order(int id) const {
    return orders_.count(id) != 0;
}

std::vector<std::shared_ptr<Order>> Application::orders() const {
    std::vector<std::shared_ptr<Order>> result;
    result.reserve(orders_.size());
    for (const auto& item : orders_) {
        result.push_back(item.second);
    }
    return result;
}

int Application::current_order_id() const {
    return current_order_ ? current_order_->get_id() : -1;
}

void Application::select_order(int id) {
    current_order_ = find_order(id);
}

void Application::add_item(int order_id, int warehouse_id, int product_id,
                           const Quantity& quantity) {
    if (quantity.value() <= 0)
        throw std::invalid_argument("Количество в заказе должно быть положительным");

    const auto order = find_order(order_id);
    if (order->get_status() != OrderStatus::Pending) {
        throw std::logic_error(
            "Состав заказа можно менять только до оплаты, а заказ " +
            to_string(order->get_status()));
    }

    //если одинаковое добавили то их в одну строку, тогда undo добавления
    //уменьшит то количество которое добавила команда.
    const auto& items = order->get_items();
    std::shared_ptr<Product> existing_product;
    Price existing_price;
    long long existing_quantity = 0;
    for (const auto& item : items) {
        if (item.from_stock && item.product && item.product->id() == product_id) {
            if (!existing_product) {
                existing_product = item.product;
                existing_price = item.price;
            }
            existing_quantity += item.quantity.value();
        }
    }

    if (existing_product) {
        const long long total = existing_quantity + quantity.value();
        if (total > std::numeric_limits<int>::max())
            throw std::overflow_error("Слишком большое количество в заказе");

        const long long available_after_return =
            static_cast<long long>(existing_product->quantity().value()) +
            existing_quantity;
        if (total > available_after_return) {
            throw std::out_of_range(
                "Недостаточно товара " + existing_product->name() +
                ": доступно " + std::to_string(available_after_return) +
                ", запрошено " + std::to_string(total));
        }

        while (order->remove_item(product_id)) {
        }
        order->add_item(existing_product, Quantity(static_cast<int>(total)),
                        existing_price);
        return;
    }

    Warehouse& warehouse = find_warehouse(warehouse_id);
    auto product = warehouse.find_shared_by_id(product_id);
    if (!product) {
        throw std::out_of_range("На складе " + std::to_string(warehouse_id) +
                                " нет товара " + std::to_string(product_id));
    }
    order->add_item(product, quantity);
}

void Application::add_item(int order_id, int product_id, const Quantity& quantity) {
    const int warehouse_id = find_product_warehouse_id(product_id);
    add_item(order_id, warehouse_id, product_id, quantity);
}

void Application::remove_item(int order_id, int product_id) {
    const auto order = find_order(order_id);
    if (order->get_status() != OrderStatus::Pending) {
        throw std::logic_error(
            "Состав заказа можно менять только до оплаты, а заказ " +
            to_string(order->get_status()));
    }
    if (!order->remove_item(product_id)) {
        throw std::out_of_range("В заказе " + std::to_string(order_id) +
                                " нет позиции с товаром " + std::to_string(product_id));
    }
}

void Application::reduce_item(int order_id, int product_id,
                              const Quantity& quantity) {
    if (quantity.value() <= 0)
        throw std::invalid_argument("Количество должно быть положительным");

    const auto order = find_order(order_id);
    if (order->get_status() != OrderStatus::Pending) {
        throw std::logic_error(
            "Состав заказа можно менять только до оплаты, а заказ " +
            to_string(order->get_status()));
    }
    const auto& items = order->get_items();

    std::shared_ptr<Product> product;
    Price existing_price;
    long long current = 0;
    for (const auto& item : items) {
        if (item.from_stock && item.product && item.product->id() == product_id) {
            if (!product) {
                product = item.product;
                existing_price = item.price;
            }
            current += item.quantity.value();
        }
    }

    if (!product) {
        throw std::out_of_range("В заказе " + std::to_string(order_id) +
                                " нет позиции с товаром " + std::to_string(product_id));
    }
    if (current < quantity.value()) {
        throw std::logic_error("Нельзя убрать из заказа больше, чем в нём есть");
    }

    while (order->remove_item(product_id)) {
    }

    const long long remaining = current - quantity.value();
    if (remaining > std::numeric_limits<int>::max())
        throw std::overflow_error("Слишком большое количество в заказе");
    if (remaining > 0) {
        order->add_item(product, Quantity(static_cast<int>(remaining)),
                        existing_price);
    }
}

void Application::set_status(int order_id, OrderStatus status) {
    const auto order = find_order(order_id);

    switch (status) {
    case OrderStatus::Pending:
        manager_->update_status(*order, status);
        break;
    case OrderStatus::Paid:
        mediator_->pay(*order);
        break;
    case OrderStatus::Shipped:
        mediator_->ship(*order);
        break;
    case OrderStatus::Delivered:
        mediator_->deliver(*order);
        break;
    case OrderStatus::Cancelled:
        mediator_->cancel(*order);
        break;
    }
}

void Application::pay_order(int order_id) {
    mediator_->pay(*find_order(order_id));
}

void Application::ship_order(int order_id) {
    mediator_->ship(*find_order(order_id));
}

void Application::deliver_order(int order_id) {
    mediator_->deliver(*find_order(order_id));
}

void Application::apply_discount(int order_id, std::shared_ptr<Discount> discount) {
    if (!discount)
        throw std::invalid_argument("Скидка не может быть пустой");

    const auto order = find_order(order_id);
    if (order->get_status() != OrderStatus::Pending) {
        throw std::logic_error(
            "Скидку можно применить только до оплаты, а заказ " +
            to_string(order->get_status()));
    }
    order->apply_discount(std::move(discount));
}

void Application::set_delivery(int order_id, std::shared_ptr<Delivery> delivery) {
    if (!delivery)
        throw std::invalid_argument("Доставка не может быть пустой");

    const auto order = find_order(order_id);
    if (order->get_status() != OrderStatus::Pending) {
        throw std::logic_error(
            "Доставку можно выбрать только до оплаты, а заказ " +
            to_string(order->get_status()));
    }
    order->set_delivery(std::move(delivery));
}

void Application::cancel_order(int order_id) {
    mediator_->cancel(*find_order(order_id));
}

void Application::remove_order(int order_id) {
    const auto it = orders_.find(order_id);
    if (it == orders_.end())
        throw std::out_of_range("Нет заказа " + std::to_string(order_id));

    if (is_active_status(it->second->get_status()))
        throw std::logic_error("Активный заказ нельзя удалить: сначала отмените его");

    if (current_order_ == it->second) {
        current_order_.reset();
    }
    orders_.erase(it);
}

void Application::restore_order(std::shared_ptr<Order> order) {
    if (!order)
        throw std::invalid_argument("Нельзя восстановить пустой заказ");
    if (orders_.count(order->get_id()) != 0)
        throw std::logic_error("Заказ с ID " + std::to_string(order->get_id()) +
                               " уже есть в приложении");
    orders_.emplace(order->get_id(), std::move(order));
}

void Application::discard_order(int order_id) {
    const auto order = find_order(order_id);

    if (is_active_status(order->get_status())) {
        mediator_->cancel(*order);
    }

    if (current_order_ == order) {
        current_order_.reset();
    }
    orders_.erase(order_id);
}

void Application::ensure_product_not_reserved(int product_id) const {
    for (const auto& item : orders_) {
        const auto& order = item.second;
        if (!order || !is_active_status(order->get_status()))
            continue;

        for (const auto& line : order->get_items()) {
            if (line.from_stock && line.product && line.product->id() == product_id) {
                throw std::logic_error(
                    "Нельзя удалить товар " + std::to_string(product_id) +
                    ": он зарезервирован в активном заказе " +
                    std::to_string(order->get_id()));
            }
        }
    }
}

const Price& Application::get_turnover() const {
    return manager_->get_turnover();
}

int Application::get_active_orders() const {
    return manager_->get_active_orders();
}

std::size_t Application::get_customer_count() const {
    return manager_->get_customer_count();
}

std::shared_ptr<Customer> Application::find_customer(const std::string& name) const {
    return manager_->get_customer(name);
}

std::shared_ptr<ILogger> Application::logger() const {
    return logger_;
}

std::shared_ptr<LoggingProxy> Application::logging_proxy() const {
    return logging_proxy_;
}

void Application::log(LogLevel level, const std::string& source,
                      const std::string& message) const {
    log_safely(logger_, LogEvent(level, source, message));
}

void Application::log_user_action(const std::string& line) {
    log(LogLevel::Info, "USER", line);
}

void Application::log_error(const std::string& message) {
    log(LogLevel::Error, "ERROR", message);
}

void Application::set_logger_type(const std::string& type,
                                  const std::string& filename) {
    logging_proxy_->setLoggerFromString(type, filename);
}

void Application::set_log_format(const std::string& format) {
    logging_proxy_->setFormatterFromString(format);
}

std::string Application::logger_name() const {
    return logging_proxy_->logger_name();
}

std::string Application::formatter_name() const {
    return logging_proxy_->formatter_name();
}

void Application::activate_discount(std::shared_ptr<Discount> discount) {
    if (!discount)
        throw std::invalid_argument("Скидка не может быть пустой");
    active_discounts_.push_back(discount->clone());
    log(LogLevel::Info, "DISCOUNT", "activated " + discount->get_name());
}

const std::vector<std::shared_ptr<Discount>>& Application::active_discounts() const {
    return active_discounts_;
}

const ShopSettings& Application::settings() const {
    return settings_;
}

ShopMemento Application::createMemento() const {
    ShopMemento memento;
    memento.version = 1;
    memento.settings = settings_;

    std::map<int, ProductData> products;
    const auto add_product = [&products](const std::shared_ptr<Product>& product) {
        if (!product)
            return;
        ProductData data;
        data.id = product->id();
        data.kind = kind_key_for_product(*product);
        data.name = product->name();
        data.category = product->category();
        data.price_kopecks = product->price().kopecks();
        data.weight_grams = product->weight().grams();
        data.quantity = product->quantity().value();
        data.manufacturer = product->manufacturer();
        data.base_characteristics = product->base_characteristics();
        products[data.id] = std::move(data);
    };

    for (const auto& warehouse_item : warehouses_) {
        const int warehouse_id = warehouse_item.first;
        const Warehouse& warehouse = *warehouse_item.second;

        WarehouseStockData warehouse_data;
        warehouse_data.warehouse_id = warehouse_id;
        warehouse_data.capacity = warehouse.capacity();

        for (const Product& product : warehouse) {
            add_product(warehouse.find_shared_by_id(product.id()));
            warehouse_data.stock.push_back(
                WarehouseStockEntry{product.id(), product.quantity().value()});
        }
        memento.warehouses.push_back(std::move(warehouse_data));
    }

    for (const auto& order : manager_->get_orders()) {
        if (!order) continue;

        OrderData order_data;
        order_data.id = order->get_id();
        order_data.customer = order->get_customer()->get_name();
        order_data.status = order->get_status();
        order_data.delivery_type = order->get_delivery()
                                       ? order->get_delivery()->get_name()
                                       : settings_.default_delivery_type;
        order_data.created_at = order->get_created_at();

        for (const auto& item : order->get_items()) {
            add_product(item.product);
            order_data.items.push_back(OrderItemData{
                item.product->id(),
                item.quantity.value(),
                item.price.kopecks(),
                item.from_stock});
        }
        for (const auto& discount : order->get_discounts())
            order_data.discounts.push_back(discount_to_data(discount));

        memento.orders.push_back(std::move(order_data));
    }

    for (const auto& discount : active_discounts_)
        memento.active_discounts.push_back(discount_to_data(discount));

    for (const auto& customer_item : manager_->get_customers()) {
        const auto& customer = customer_item.second;
        memento.customers.push_back(CustomerData{
            customer->get_name(), customer->get_balance().kopecks()});
    }

    for (const auto& product_item : products)
        memento.products.push_back(product_item.second);

    std::sort(memento.warehouses.begin(), memento.warehouses.end(),
              [](const WarehouseStockData& a, const WarehouseStockData& b) {
                  return a.warehouse_id < b.warehouse_id;
              });
    std::sort(memento.orders.begin(), memento.orders.end(),
              [](const OrderData& a, const OrderData& b) { return a.id < b.id; });

    return memento;
}

void Application::restore(const ShopMemento& memento) {
    if (memento.version != 1)
        throw std::runtime_error("Неподдерживаемая версия снимка");

    ShopSettingsData new_settings = memento.settings;
    if (new_settings.max_active_orders <= 0)
        throw std::runtime_error("Некорректный лимит активных заказов");
    if (new_settings.default_delivery_type.empty())
        new_settings.default_delivery_type = "courier";

    std::map<int, std::shared_ptr<Product>> product_pool;
    for (const auto& data : memento.products) {
        if (product_pool.count(data.id) != 0)
            throw std::runtime_error("Дубликат ID товара в снимке");

        auto product = create_product_with_id(
            data.kind, data.id, data.name,
            Price::from_kopecks(data.price_kopecks),
            Weight::from_grams(data.weight_grams),
            Quantity(data.quantity));
        product->set_manufacturer(data.manufacturer);
        product->set_base_characteristics(data.base_characteristics);
        Product::ensure_next_id_at_least(data.id);
        product_pool[data.id] = std::shared_ptr<Product>(product.release());
    }

    std::map<int, std::unique_ptr<Warehouse>> new_warehouses;
    std::set<int> placed_products;
    for (const auto& data : memento.warehouses) {
        if (new_warehouses.count(data.warehouse_id) != 0)
            throw std::runtime_error("Дубликат ID склада в снимке");

        auto warehouse = std::make_unique<Warehouse>(data.capacity);
        warehouse->set_id(data.warehouse_id);
        warehouse->set_logger(logger_);

        for (const auto& entry : data.stock) {
            if (placed_products.count(entry.product_id) != 0)
                throw std::runtime_error("Товар не может лежать на двух складах сразу");

            const auto product_it = product_pool.find(entry.product_id);
            if (product_it == product_pool.end())
                throw std::runtime_error("В снимке нет товара склада: " +
                                         std::to_string(entry.product_id));

            product_it->second->set_quantity(Quantity(entry.quantity));
            warehouse->add_product(product_it->second);
            placed_products.insert(entry.product_id);
        }

        new_warehouses[data.warehouse_id] = std::move(warehouse);
    }

    std::map<std::string, std::shared_ptr<Customer>> new_customers;
    for (const auto& data : memento.customers) {
        if (new_customers.count(data.name) != 0)
            throw std::runtime_error("Дубликат покупателя в снимке");

        auto customer = std::make_shared<Customer>(data.name);
        if (data.balance_kopecks > 0)
            customer->cashback(Price::from_kopecks(data.balance_kopecks));
        new_customers[data.name] = std::move(customer);
    }

    std::vector<std::shared_ptr<Order>> new_orders;
    std::map<int, std::shared_ptr<Order>> new_order_map;
    for (const auto& data : memento.orders) {
        if (new_order_map.count(data.id) != 0)
            throw std::runtime_error("Дубликат ID заказа в снимке");

        auto customer_it = new_customers.find(data.customer);
        if (customer_it == new_customers.end()) {
            auto customer = std::make_shared<Customer>(data.customer);
            customer_it = new_customers.emplace(data.customer, customer).first;
        }

        const std::string delivery_type = data.delivery_type.empty()
                                              ? new_settings.default_delivery_type
                                              : data.delivery_type;
        auto order = std::make_shared<Order>(
            customer_it->second, make_delivery_by_name(delivery_type),
            data.id, data.created_at, data.status);

        for (const auto& item : data.items) {
            const auto product_it = product_pool.find(item.product_id);
            if (product_it == product_pool.end())
                throw std::runtime_error("В снимке нет товара заказа: " +
                                         std::to_string(item.product_id));
            order->restore_item(product_it->second, Quantity(item.quantity),
                                Price::from_kopecks(item.price_kopecks),
                                item.from_stock);
        }

        for (const auto& discount : data.discounts)
            order->restore_discount(discount_from_data(discount));

        Order::ensure_next_id_at_least(data.id);
        new_orders.push_back(order);
        new_order_map[data.id] = order;
    }

    auto new_manager = std::make_shared<OrderManager>(new_settings.max_active_orders);
    new_manager->set_logger(logger_);
    new_manager->restore_state(new_orders, new_customers,
                               static_cast<std::size_t>(new_settings.max_active_orders));

    std::vector<std::shared_ptr<Discount>> new_active_discounts;
    for (const auto& data : memento.active_discounts)
        new_active_discounts.push_back(discount_from_data(data));

    auto new_mediator = std::make_unique<ShopMediator>(
        new_manager, [this](int product_id) { return find_product_shared(product_id); });

    warehouses_ = std::move(new_warehouses);
    manager_ = std::move(new_manager);
    mediator_ = std::move(new_mediator);
    orders_ = std::move(new_order_map);
    current_order_.reset();
    active_discounts_ = std::move(new_active_discounts);
    settings_ = new_settings;

    next_warehouse_id_ = 1;
    for (const auto& item : warehouses_)
        next_warehouse_id_ = std::max(next_warehouse_id_, item.first + 1);
}

void Application::save_shop(const std::string& filename) const {
    ShopSaver().save(createMemento(), filename);
    log(LogLevel::Info, "SAVE", "saved " + filename);
}

void Application::load_shop(const std::string& filename) {
    const ShopMemento memento = ShopLoader().load(filename);
    restore(memento);
    log(LogLevel::Info, "LOAD", "loaded " + filename);
}


//команды и история


void Application::execute(std::unique_ptr<Command> command) {
    if (!command)
        throw std::invalid_argument("Пустая команда");

    command->execute(*this);  // если бросит - в историю не попадёт
    history_.push_back(std::move(command));
}

void Application::undo_last() {
    if (history_.empty())
        throw std::logic_error("История команд пуста");
    if (!history_.back()->is_undoable())
        throw std::logic_error("Последнюю команду нельзя отменить");

    history_.back()->undo(*this);
    history_.pop_back();
}

bool Application::can_undo() const {
    return !history_.empty() && history_.back()->is_undoable();
}

std::size_t Application::history_size() const {
    return history_.size();
}

void Application::clear_history() {
    history_.clear();
}
