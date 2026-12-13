#include "commands.h"

#include "application.h"

#include <algorithm>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <utility>

//склады

void CreateWarehouseCommand::execute(Application& app) {
    warehouse_id_ = app.create_warehouse(capacity_);
}

void CreateWarehouseCommand::undo(Application& app) {
    //если отменять создание склада, он к тому моменту должен быть пуст, но добавление товаров будет отменяться раньше создания склада
    app.remove_warehouse(warehouse_id_);
}

void RemoveWarehouseCommand::execute(Application& app) {
    removed_ = app.remove_warehouse(warehouse_id_);
}

void RemoveWarehouseCommand::undo(Application& app) {
    if (!removed_)
        throw std::logic_error("Склад не был удалён: откатывать нечего");
    app.restore_warehouse(warehouse_id_, std::move(removed_));
}

//товары
AddProductCommand::AddProductCommand(int warehouse_id, Category kind,
                                     std::string name, Price price,
                                     Weight weight, Quantity quantity)
    : AddProductCommand(warehouse_id, default_product_kind(kind), std::move(name),
                        price, weight, quantity) {
}

void AddProductCommand::execute(Application& app) {
    product_id_ = app.add_product(warehouse_id_, kind_, name_, price_,
                                  weight_, quantity_);
}

void AddProductCommand::undo(Application& app) {
    app.remove_product(warehouse_id_, product_id_);
}

void RemoveProductCommand::execute(Application& app) {
    removed_ = app.remove_product(warehouse_id_, product_id_);
}

void RemoveProductCommand::undo(Application& app) {
    if (!removed_)
        throw std::logic_error("Товар не был удалён: откатывать нечего");
    app.restore_product(warehouse_id_, removed_);
}

void TransferProductCommand::execute(Application& app) {
    app.transfer_product(source_warehouse_id_, target_warehouse_id_, product_id_);
}

void TransferProductCommand::undo(Application& app) {
    app.transfer_product(target_warehouse_id_, source_warehouse_id_, product_id_);
}

ChangeQuantityCommand::ChangeQuantityCommand(int warehouse_id, int product_id, int delta)
    : warehouse_id_(warehouse_id), product_id_(product_id), delta_(delta) {
    if (delta_ == std::numeric_limits<int>::min())
        throw std::invalid_argument("Изменение количества вне допустимого диапазона");
}

void ChangeQuantityCommand::execute(Application& app) {
    app.change_product_quantity(warehouse_id_, product_id_, delta_);
}

void ChangeQuantityCommand::undo(Application& app) {
    app.change_product_quantity(warehouse_id_, product_id_, -delta_);
}

void SetPriceCommand::execute(Application& app) {
    const Warehouse& warehouse = app.find_warehouse(warehouse_id_);
    const Product* product = warehouse.find_by_id(product_id_);
    if (!product)
        throw std::out_of_range("На складе " + std::to_string(warehouse_id_) +
                                " нет товара " + std::to_string(product_id_));

    old_price_ = product->price();
    app.set_product_price(warehouse_id_, product_id_, new_price_);
    executed_ = true;
}

void SetPriceCommand::undo(Application& app) {
    if (!executed_)
        throw std::logic_error("Цена не менялась: откатывать нечего");
    app.set_product_price(warehouse_id_, product_id_, old_price_);
}

//заказы

CreateOrderCommand::CreateOrderCommand(std::string customer)
    : CreateOrderCommand(std::move(customer), nullptr, {}) {
}

CreateOrderCommand::CreateOrderCommand(std::string customer,
                                       std::shared_ptr<Delivery> delivery)
    : CreateOrderCommand(std::move(customer), std::move(delivery), {}) {
}

CreateOrderCommand::CreateOrderCommand(std::string customer,
                                       std::shared_ptr<Delivery> delivery,
                                       std::vector<OrderLineRequest> lines)
    : customer_(std::move(customer)), delivery_(std::move(delivery)),
      lines_(std::move(lines)) {
}

void CreateOrderCommand::execute(Application& app) {
    order_id_ = app.create_order(customer_, delivery_, lines_);
}

void CreateOrderCommand::undo(Application& app) {
    //отменять создание заказа этой командой можно только пока он pending
    const auto order = app.find_order(order_id_);
    if (order->get_status() != OrderStatus::Pending) {
        throw std::logic_error(
            "Нельзя отменить создание заказа после оплаты/отправки: статус " +
            to_string(order->get_status()));
    }

    app.discard_order(order_id_);
}

void DeleteOrderCommand::execute(Application& app) {
    removed_ = app.find_order(order_id_);
    //активный заказ сначала надо отменить чтоб он вернул все обороты
    cancelled_active_order_ = is_active_status(removed_->get_status());
    if (cancelled_active_order_) {
        app.cancel_order(order_id_);
    }

    app.remove_order(order_id_);
}

void DeleteOrderCommand::undo(Application& app) {
    if (cancelled_active_order_)
        throw std::logic_error("Удаление активного заказа нельзя отменить");
    if (!removed_)
        throw std::logic_error("Заказ не был удалён: откатывать нечего");
    app.restore_order(removed_);
}

void AddItemCommand::execute(Application& app) {
    app.add_item(order_id_, warehouse_id_, product_id_, quantity_);
}

void AddItemCommand::undo(Application& app) {
    app.reduce_item(order_id_, product_id_, quantity_);
}

void RemoveItemCommand::execute(Application& app) {
    const auto order = app.find_order(order_id_);

    const auto& items = order->get_items();
    const auto it = std::find_if(items.begin(), items.end(),
        [this](const OrderItem& item) {
            return item.product && item.product->id() == product_id_;
        });

    if (it == items.end()) {
        throw std::out_of_range("В заказе " + std::to_string(order_id_) +
                                " нет позиции с товаром " + std::to_string(product_id_));
    }

    removed_product_ = it->product;
    removed_quantity_ = it->quantity;
    removed_price_ = it->price;
    removed_from_stock_ = it->from_stock;
    captured_ = true;

    app.remove_item(order_id_, product_id_);
}

void RemoveItemCommand::undo(Application& app) {
    if (!captured_ || !removed_product_)
        throw std::logic_error("Позиция не была удалена: откатывать нечего");

    const auto order = app.find_order(order_id_);
    if (order->get_status() != OrderStatus::Pending) {
        throw std::logic_error(
            "Нельзя вернуть позицию в заказ после оплаты/отправки: статус " +
            to_string(order->get_status()));
    }

    if (removed_from_stock_) {
        //та цена что была до удаления
        order->add_item(removed_product_, removed_quantity_, removed_price_);
    } else {
        order->add_gift(removed_product_);
    }
}

void SetOrderStatusCommand::execute(Application& app) {
    app.set_status(order_id_, status_);
}

void SetOrderStatusCommand::undo(Application&) {
    throw std::logic_error(
        "Смену статуса нельзя отменить: переходы заказа необратимы");
}

void CancelOrderCommand::execute(Application& app) {
    app.cancel_order(order_id_);
}

void CancelOrderCommand::undo(Application&) {
    throw std::logic_error("Отмену заказа нельзя отменить");
}

void PayOrderCommand::execute(Application& app) {
    app.pay_order(order_id_);
}

void PayOrderCommand::undo(Application&) {
    throw std::logic_error("Оплату нельзя отменить общей командой undo");
}

void ShipOrderCommand::execute(Application& app) {
    app.ship_order(order_id_);
}

void ShipOrderCommand::undo(Application&) {
    throw std::logic_error("Отправку нельзя отменить общей командой undo");
}

void DeliverOrderCommand::execute(Application& app) {
    app.deliver_order(order_id_);
}

void DeliverOrderCommand::undo(Application&) {
    throw std::logic_error("Подтверждение доставки нельзя отменить общей командой undo");
}

void ApplyDiscountCommand::execute(Application& app) {
    app.apply_discount(order_id_, discount_);
}

void ApplyDiscountCommand::undo(Application&) {
    throw std::logic_error("Применение скидки нельзя отменить");
}

void SetDeliveryCommand::execute(Application& app) {
    const auto order = app.find_order(order_id_);
    previous_delivery_ = order->get_delivery();
    app.set_delivery(order_id_, delivery_);
    executed_ = true;
}

void SetDeliveryCommand::undo(Application& app) {
    if (!executed_)
        throw std::logic_error("Доставка не менялась: откатывать нечего");
    if (!previous_delivery_)
        throw std::logic_error("У заказа не было предыдущей доставки");
    app.set_delivery(order_id_, previous_delivery_);
}

//просмотр и отправка

void ShowWarehousesCommand::execute(Application& app) {
    if (!out_) return;

    const auto ids = app.warehouse_ids();
    if (ids.empty()) {
        *out_ << "Складов нет.\n";
        return;
    }

    for (int id : ids) {
        const Warehouse& warehouse = app.find_warehouse(id);
        *out_ << "Склад #" << id << ": позиций " << warehouse.size()
              << "/" << warehouse.capacity() << "\n";
    }
}

void ShowProductsCommand::execute(Application& app) {
    if (!out_) return;

    const auto ids = app.warehouse_ids();
    if (ids.empty()) {
        *out_ << "Складов нет.\n";
        return;
    }

    for (int id : ids) {
        const Warehouse& warehouse = app.find_warehouse(id);
        *out_ << "Склад #" << id << " (" << warehouse.size() << "/"
              << warehouse.capacity() << "):\n";
        if (warehouse.empty()) {
            *out_ << "  (пусто)\n";
            continue;
        }
        for (const Product& product : warehouse) {
            *out_ << "  " << product.to_string() << "\n";
        }
    }
}

void ShowOrdersCommand::execute(Application& app) {
    if (!out_) return;

    const auto all = app.orders();
    if (all.empty()) {
        *out_ << "Заказов нет.\n";
        return;
    }

    for (const auto& order : all) {
        *out_ << *order << "\n";
    }
}

void ShowOrderCommand::execute(Application& app) {
    if (!out_) return;
    *out_ << *app.find_order(order_id_) << "\n";
}

void ShowStatisticsCommand::execute(Application& app) {
    if (!out_) return;

    *out_ << "Оборот: " << app.get_turnover().to_string() << "\n";
    *out_ << "Активных заказов: " << app.get_active_orders() << "\n";
    *out_ << "Покупателей: " << app.get_customer_count() << "\n";
    *out_ << "Заказов в приложении: " << app.orders().size() << "\n";
    *out_ << "Складов: " << app.warehouse_ids().size() << "\n";
    *out_ << "Товарных позиций на складах: " << app.product_count() << "\n";
    *out_ << "Активных акций: " << app.active_discounts().size() << "\n";
}

void ShowSettingsCommand::execute(Application& app) {
    if (!out_) return;

    *out_ << "Журнал: " << app.logger_name() << "/" << app.formatter_name() << "\n";
    *out_ << "Лимит активных заказов на покупателя: "
          << app.settings().max_active_orders << "\n";
    *out_ << "Лимит нагрузки на склад: " << app.settings().warehouse_load_limit << "\n";
    *out_ << "Доставка по умолчанию: " << app.settings().default_delivery_type << "\n";
    *out_ << "Регион: " << app.settings().region << "\n";
    *out_ << "Ставка НДС: " << app.settings().vat_rate << "\n";
    *out_ << "Активных акций: " << app.active_discounts().size() << "\n";
    *out_ << "Единицы:\n"
          << "  цена — рубли, внутри копейки (long long);\n"
          << "  вес — килограммы, внутри граммы (long long);\n"
          << "  количество — штуки (int).\n";
    *out_ << "Виды товара: Smartphone, Laptop, TShirt, Jacket, Milk, Bread.\n";
    *out_ << "Вес по умолчанию: Smartphone 0.2, Laptop 2.0, TShirt 0.2, "
          << "Jacket 1.0, Milk 1.0, Bread 0.5 кг.\n";
    *out_ << "Доставка:\n"
          << "  courier — база 500 руб., бесплатно до 10 кг, 25 руб./кг, максимум 20 кг, 1-2 дня;\n"
          << "  post    — база 200 руб., бесплатно до 3 кг, 20 руб./кг, максимум 10 кг, 5-10 дней;\n"
          << "  pickup  — 0 руб., без ограничения веса, 1-3 дня.\n";
    *out_ << "Скидки: percent, cashback, free_delivery, gift.\n";
    *out_ << "Статусы: pending -> paid -> shipped -> delivered; "
          << "отмена разрешена до отправки.\n";
    *out_ << "Резерв: добавление в заказ сразу уменьшает доступный остаток, "
          << "отмена возвращает его один раз.\n";
    *out_ << "Состав заказа, скидка и доставка меняются только до оплаты; "
          << "цена строки фиксируется при добавлении.\n";
    *out_ << "Лимит активных заказов на покупателя по умолчанию: 5.\n";
}

void HelpCommand::execute(Application&) {
    if (!out_) return;
    *out_ << text_;
    if (!text_.empty() && text_.back() != '\n') *out_ << "\n";
}

void SaveShopCommand::execute(Application& app) {
    app.save_shop(filename_);
}

void SaveShopCommand::undo(Application&) {
    throw std::logic_error("Сохранение нельзя отменить общей командой undo");
}

void LoadShopCommand::execute(Application& app) {
    app.load_shop(filename_);
}

void LoadShopCommand::undo(Application&) {
    throw std::logic_error("Загрузку нельзя отменить общей командой undo");
}

void ActivateDiscountCommand::execute(Application& app) {
    app.activate_discount(discount_);
}

void ActivateDiscountCommand::undo(Application&) {
    throw std::logic_error("Активацию акции нельзя отменить общей командой undo");
}

void SetLoggerCommand::execute(Application& app) {
    app.set_logger_type(type_, filename_);
}

void SetLoggerCommand::undo(Application&) {
    throw std::logic_error("Смену логгера нельзя отменить общей командой undo");
}

void SetFormatCommand::execute(Application& app) {
    app.set_log_format(format_);
}

void SetFormatCommand::undo(Application&) {
    throw std::logic_error("Смену формата журнала нельзя отменить общей командой undo");
}
