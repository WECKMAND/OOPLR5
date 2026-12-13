#include "demo.h"

#include "Logger.h"
#include "delivery.h"
#include "discounts.h"
#include "factories.h"
#include "orders.h"
#include "warehouse.h"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

void section(const std::string& title) {
    std::cout << "\n=== " << title << " ===\n";
}

std::string yes_no(bool value) {
    return value ? "yes" : "no";
}

void print_warehouse(const std::string& title, const Warehouse& warehouse) {
    std::cout << title << " (" << warehouse.size() << "/" << warehouse.capacity()
              << " позиций):\n";
    if (warehouse.empty()) {
        std::cout << "  (пусто)\n";
        return;
    }
    for (const Product& product : warehouse) {
        std::cout << "  " << product.to_string() << "\n";
    }
}

int stock_of(const Warehouse& warehouse, int product_id) {
    const Product* product = warehouse.find_by_id(product_id);
    return product ? product->quantity().value() : -1;
}

}  // namespace

int run_demo() {
    Logger::instance().set_sink([](const std::string&) {});

    try {
        section("1. Склады");
        Warehouse warehouse_a(4);
        Warehouse warehouse_b(3);

        std::cout << "Склад A: позиций " << warehouse_a.size() << "/" << warehouse_a.capacity()
                  << ", пуст: " << yes_no(warehouse_a.empty()) << "\n";
        std::cout << "Склад B: позиций " << warehouse_b.size() << "/" << warehouse_b.capacity()
                  << ", пуст: " << yes_no(warehouse_b.empty()) << "\n";

        section("2. Товары на складах: фабрики, поиск, лимиты");

        SmartphoneFactory smartphone_factory;
        LaptopFactory laptop_factory;
        MilkFactory milk_factory;
        TShirtFactory tshirt_factory;
        BreadFactory bread_factory;
        JacketFactory jacket_factory;

        auto phone = smartphone_factory.create_product(
            "iPhone 15", Price(90000), Weight(0.2), Quantity(5));
        auto laptop = laptop_factory.create_product(
            "ThinkPad X1", Price(120000), Weight(2.0), Quantity(3));
        auto milk = milk_factory.create_product(
            "Молоко 1л", Price(90), Weight(1.0), Quantity(10));
        auto tshirt = tshirt_factory.create_product(
            "Футболка", Price(1500), Weight(0.2), Quantity(8));
        auto bread = bread_factory.create_product(
            "Хлеб", Price(50), Weight(0.5), Quantity(20));
        auto jacket = jacket_factory.create_product(
            "Куртка", Price(7000), Weight(3.0), Quantity(4));

        const int phone_id = phone->id();
        const int laptop_id = laptop->id();
        const int milk_id = milk->id();
        const int tshirt_id = tshirt->id();
        const int bread_id = bread->id();
        const int jacket_id = jacket->id();

        warehouse_a.add_product(std::move(phone));
        warehouse_a.add_product(std::move(laptop));
        warehouse_a.add_product(std::move(milk));

        warehouse_b.add_product(std::move(tshirt));
        warehouse_b.add_product(std::move(bread));

        print_warehouse("Склад A", warehouse_a);
        print_warehouse("Склад B", warehouse_b);

        const auto food_on_a = warehouse_a.find_by_category(Category::Food);
        std::cout << "Продуктов на складе A: " << food_on_a.size() << "\n";

        const auto bread_by_price = warehouse_b.find_by_price(Price(50));
        std::cout << "Товаров по цене 50 руб. на складе B: " << bread_by_price.size() << "\n";

        try {
            warehouse_b.add_product(warehouse_b.find_by_id(tshirt_id)->clone());
        } catch (const std::exception& error) {
            std::cout << "дубликат ID: " << error.what() << "\n";
        }

        warehouse_b.add_product(std::move(jacket));
        print_warehouse("Склад B после куртки", warehouse_b);

        try {
            warehouse_b.add_product(milk_factory.create_product(
                "Лишний товар", Price(10), Weight(0.1), Quantity(1)));
        } catch (const std::exception& error) {
            std::cout << "лимит склада B: " << error.what() << "\n";
        }

        if (!warehouse_b.transfer_to(warehouse_a, bread_id)) {
            std::cout << "перенос не удался\n";
        }
        print_warehouse("Склад A после переноса хлеба", warehouse_a);
        print_warehouse("Склад B после переноса", warehouse_b);

        Warehouse warehouse_copy(warehouse_a);
        std::cout << "Копия склада A: позиций " << warehouse_copy.size()
                  << ", ID сохранены: " << yes_no(
                         warehouse_copy.find_by_id(phone_id) != nullptr) << "\n";
        warehouse_copy.remove_by_index(0);
        std::cout << "После remove_by_index(0) в копии: " << warehouse_copy.size()
                  << " позиций (склад A не изменился: " << warehouse_a.size() << ")\n";

        section("3. Заказ: товары со склада");

        auto manager = std::make_shared<OrderManager>();
        auto courier = std::make_shared<CourierDelivery>();
        auto order = manager->create_order("Иван", courier);

        std::cout << "молоко на складе до заказа: " << stock_of(warehouse_a, milk_id) << " шт.\n";

        order->add_item(warehouse_a.find_shared_by_id(phone_id), Quantity(2));
        order->add_item(warehouse_a.find_shared_by_id(laptop_id), Quantity(1));
        order->add_item(warehouse_a.find_shared_by_id(milk_id), Quantity(4));
        std::cout << "молоко после добавления 4 шт. в заказ: "
                  << stock_of(warehouse_a, milk_id) << " шт.\n";
        std::cout << "телефоны после добавления 2 шт. в заказ: "
                  << stock_of(warehouse_a, phone_id) << " шт.\n";

        order->add_item(warehouse_b.find_shared_by_id(tshirt_id), Quantity(1));
        order->remove_item(tshirt_id);
        std::cout << "футболки после добавления и удаления позиции: "
                  << stock_of(warehouse_b, tshirt_id) << " шт.\n";

        std::cout << *order;

        section("4. Скидки");

        *order + PercentDiscount(10.0);
        *order + FreeDeliveryDiscount();
        *order + GiftDiscount();
        *order + CashbackDiscount(5.0);

        std::cout << *order;
        std::cout << "скидок в заказе: " << order->get_discounts().size() << "\n";
        std::cout << "кэшбэк Ивана: "
                  << manager->get_customer("Иван")->get_balance().to_string() << "\n";

        section("5. Выбор доставки и прокси с проверками");

        auto post = std::make_shared<PostDelivery>();
        auto logged_post = std::make_shared<DeliveryLoggingProxy>(post);
        auto proxy = std::make_shared<DeliveryProxy>(logged_post);

        *proxy << *order;
        std::cout << "доставка заказа: " << order->get_delivery()->get_name() << "\n";
        std::cout << "срок: " << proxy->get_estimated_time() << "\n";
        std::cout << "доступна: " << yes_no(proxy->is_available(*order)) << "\n";
        std::cout << "стоимость: " << proxy->get_cost(*order).to_string() << "\n";
        std::cout << "стоимость повторно (из кеша): "
                  << proxy->get_cost(*order).to_string() << "\n";

        auto heavy = manager->create_order("Пётр", courier);
        heavy->add_item(warehouse_b.find_shared_by_id(jacket_id), Quantity(4));
        std::cout << "вес тяжёлого заказа: " << heavy->get_total_weight().to_string() << "\n";

        auto post_proxy = std::make_shared<DeliveryProxy>(std::make_shared<PostDelivery>());
        auto pickup_proxy = std::make_shared<DeliveryProxy>(std::make_shared<PickupDelivery>());
        std::cout << "почта (макс. 10 кг) доступна: "
                  << yes_no(post_proxy->is_available(*heavy)) << "\n";
        std::cout << "самовывоз доступен: "
                  << yes_no(pickup_proxy->is_available(*heavy)) << "\n";
        std::cout << "самовывоз стоит: "
                  << pickup_proxy->get_cost(*heavy).to_string() << "\n";

        section("6. Статусы, оборот, лимиты");

        std::cout << "оборот до оплаты: " << manager->get_turnover().to_string() << "\n";
        manager->update_status(*order, OrderStatus::Paid);
        std::cout << "оборот после оплаты: " << manager->get_turnover().to_string() << "\n";
        manager->update_status(*order, OrderStatus::Shipped);
        manager->update_status(*order, OrderStatus::Delivered);
        std::cout << "активных заказов: " << manager->get_active_orders() << "\n";

        try {
            manager->update_status(*order, OrderStatus::Paid);
        } catch (const std::exception& error) {
            std::cout << "проверка перехода: " << error.what() << "\n";
        }

        auto limited = std::make_shared<OrderManager>(2);
        limited->create_order("Лимит");
        limited->create_order("Лимит");
        try {
            limited->create_order("Лимит");
        } catch (const std::exception& error) {
            std::cout << "лимит заказов: " << error.what() << "\n";
        }

        section("7. Отмена заказа возвращает товар на склад");

        auto cancelled_order = manager->create_order("Сергей", courier);
        const int milk_before_cancel = stock_of(warehouse_a, milk_id);
        cancelled_order->add_item(warehouse_a.find_shared_by_id(milk_id), Quantity(3));
        const int milk_reserved = stock_of(warehouse_a, milk_id);
        manager->update_status(*cancelled_order, OrderStatus::Cancelled);
        std::cout << "молоко: " << milk_before_cancel << " -> " << milk_reserved
                  << " (в заказе) -> " << stock_of(warehouse_a, milk_id)
                  << " (после отмены)\n";
        std::cout << "статус заказа: " << to_string(cancelled_order->get_status()) << "\n";

        section("8. Журнал");

        const auto& history = Logger::instance().history();
        std::cout << "записей в журнале: " << history.size() << "\n";
        const std::size_t first = history.size() > 3 ? history.size() - 3 : 0;
        for (std::size_t i = first; i < history.size(); ++i) {
            std::cout << "  " << history[i] << "\n";
        }
    } catch (const std::exception& error) {
        std::cerr << "fatal: " << error.what() << "\n";
        return 1;
    }

    return 0;
}
