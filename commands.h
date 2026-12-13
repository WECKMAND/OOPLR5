#pragma once

#include "application.h"
#include "attributes.h"
#include "delivery.h"
#include "discounts.h"

#include <cstddef>
#include <iosfwd>
#include <memory>
#include <string>
#include <utility>
#include <vector>


//команды у которых нет корректного обратного действия (смена статуса скидки) помечают себя is_undoable() == false

class Command {
public:
    virtual void execute(Application& app) = 0;
    virtual void undo(Application& app) = 0;
    virtual bool is_undoable() const noexcept { return true; }

    virtual ~Command() = default;
};

//склады

class CreateWarehouseCommand final : public Command {
    std::size_t capacity_;
    int warehouse_id_ = -1;
public:
    explicit CreateWarehouseCommand(std::size_t capacity) : capacity_(capacity) {}

    void execute(Application& app) override;
    void undo(Application& app) override;

    int warehouse_id() const noexcept { return warehouse_id_; }
};

class RemoveWarehouseCommand final : public Command {
    int warehouse_id_;
    std::unique_ptr<Warehouse> removed_;
public:
    explicit RemoveWarehouseCommand(int warehouse_id) : warehouse_id_(warehouse_id) {}

    void execute(Application& app) override;
    void undo(Application& app) override;
};

//товары

class AddProductCommand final : public Command {
    int warehouse_id_;
    ProductKind kind_;
    std::string name_;
    Price price_;
    Weight weight_;
    Quantity quantity_;
    int product_id_ = -1;
public:
    AddProductCommand(int warehouse_id, ProductKind kind, std::string name,
                      Price price, Weight weight, Quantity quantity)
        : warehouse_id_(warehouse_id), kind_(kind), name_(std::move(name)),
          price_(price), weight_(weight), quantity_(quantity) {
    }

    AddProductCommand(int warehouse_id, Category kind, std::string name,
                      Price price, Weight weight, Quantity quantity);

    void execute(Application& app) override;
    void undo(Application& app) override;

    int product_id() const noexcept { return product_id_; }
};

class RemoveProductCommand final : public Command {
    int warehouse_id_;
    int product_id_;
    std::shared_ptr<Product> removed_;
public:
    RemoveProductCommand(int warehouse_id, int product_id)
        : warehouse_id_(warehouse_id), product_id_(product_id) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;
};

class TransferProductCommand final : public Command {
    int source_warehouse_id_;
    int target_warehouse_id_;
    int product_id_;
public:
    TransferProductCommand(int source_warehouse_id, int target_warehouse_id,
                           int product_id)
        : source_warehouse_id_(source_warehouse_id),
          target_warehouse_id_(target_warehouse_id),
          product_id_(product_id) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;
};

class ChangeQuantityCommand final : public Command {
    int warehouse_id_;
    int product_id_;
    int delta_;
public:
    ChangeQuantityCommand(int warehouse_id, int product_id, int delta);

    void execute(Application& app) override;
    void undo(Application& app) override;
};

class SetPriceCommand final : public Command {
    int warehouse_id_;
    int product_id_;
    Price new_price_;
    Price old_price_;
    bool executed_ = false;
public:
    SetPriceCommand(int warehouse_id, int product_id, Price new_price)
        : warehouse_id_(warehouse_id), product_id_(product_id),
          new_price_(new_price) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;
};

//заказы

class CreateOrderCommand final : public Command {
    std::string customer_;
    std::shared_ptr<Delivery> delivery_;
    std::vector<OrderLineRequest> lines_;
    int order_id_ = -1;
public:
    explicit CreateOrderCommand(std::string customer);
    CreateOrderCommand(std::string customer, std::shared_ptr<Delivery> delivery);
    CreateOrderCommand(std::string customer, std::shared_ptr<Delivery> delivery,
                       std::vector<OrderLineRequest> lines);

    void execute(Application& app) override;
    void undo(Application& app) override;

    int order_id() const noexcept { return order_id_; }
};

class DeleteOrderCommand final : public Command {
    int order_id_;
    std::shared_ptr<Order> removed_;
    bool cancelled_active_order_ = false;
public:
    explicit DeleteOrderCommand(int order_id) : order_id_(order_id) {}

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return !cancelled_active_order_; }
};

class AddItemCommand final : public Command {
    int order_id_;
    int warehouse_id_;
    int product_id_;
    Quantity quantity_;
public:
    AddItemCommand(int order_id, int warehouse_id, int product_id, Quantity quantity)
        : order_id_(order_id), warehouse_id_(warehouse_id),
          product_id_(product_id), quantity_(quantity) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;
};

class RemoveItemCommand final : public Command {
    int order_id_;
    int product_id_;

    std::shared_ptr<Product> removed_product_;
    Quantity removed_quantity_;
    Price removed_price_;
    bool removed_from_stock_ = false;
    bool captured_ = false;
public:
    RemoveItemCommand(int order_id, int product_id)
        : order_id_(order_id), product_id_(product_id) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;
};

class SetOrderStatusCommand final : public Command {
    int order_id_;
    OrderStatus status_;
public:
    SetOrderStatusCommand(int order_id, OrderStatus status)
        : order_id_(order_id), status_(status) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class CancelOrderCommand final : public Command {
    int order_id_;
public:
    explicit CancelOrderCommand(int order_id) : order_id_(order_id) {}

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class PayOrderCommand final : public Command {
    int order_id_;
public:
    explicit PayOrderCommand(int order_id) : order_id_(order_id) {}

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class ShipOrderCommand final : public Command {
    int order_id_;
public:
    explicit ShipOrderCommand(int order_id) : order_id_(order_id) {}

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class DeliverOrderCommand final : public Command {
    int order_id_;
public:
    explicit DeliverOrderCommand(int order_id) : order_id_(order_id) {}

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class ApplyDiscountCommand final : public Command {
    int order_id_;
    std::shared_ptr<Discount> discount_;
public:
    ApplyDiscountCommand(int order_id, std::shared_ptr<Discount> discount)
        : order_id_(order_id), discount_(std::move(discount)) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class SetDeliveryCommand final : public Command {
    int order_id_;
    std::shared_ptr<Delivery> delivery_;
    std::shared_ptr<Delivery> previous_delivery_;
    bool executed_ = false;
public:
    SetDeliveryCommand(int order_id, std::shared_ptr<Delivery> delivery)
        : order_id_(order_id), delivery_(std::move(delivery)) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;
};


class ShowWarehousesCommand final : public Command {
    std::ostream* out_;
public:
    explicit ShowWarehousesCommand(std::ostream& out) : out_(&out) {}

    void execute(Application& app) override;
    void undo(Application&) override {}
};

class ShowProductsCommand final : public Command {
    std::ostream* out_;
public:
    explicit ShowProductsCommand(std::ostream& out) : out_(&out) {}

    void execute(Application& app) override;
    void undo(Application&) override {}
};

class ShowOrdersCommand final : public Command {
    std::ostream* out_;
public:
    explicit ShowOrdersCommand(std::ostream& out) : out_(&out) {}

    void execute(Application& app) override;
    void undo(Application&) override {}
};

class ShowOrderCommand final : public Command {
    int order_id_;
    std::ostream* out_;
public:
    ShowOrderCommand(int order_id, std::ostream& out)
        : order_id_(order_id), out_(&out) {
    }

    void execute(Application& app) override;
    void undo(Application&) override {}
};

class ShowStatisticsCommand final : public Command {
    std::ostream* out_;
public:
    explicit ShowStatisticsCommand(std::ostream& out) : out_(&out) {}

    void execute(Application& app) override;
    void undo(Application&) override {}
};

class ShowSettingsCommand final : public Command {
    std::ostream* out_;
public:
    explicit ShowSettingsCommand(std::ostream& out) : out_(&out) {}

    void execute(Application&) override;
    void undo(Application&) override {}
};

class HelpCommand final : public Command {
    std::string text_;
    std::ostream* out_;
public:
    HelpCommand(std::ostream& out, std::string text)
        : text_(std::move(text)), out_(&out) {
    }

    void execute(Application&) override;
    void undo(Application&) override {}
};

class SaveShopCommand final : public Command {
    std::string filename_;
public:
    explicit SaveShopCommand(std::string filename) : filename_(std::move(filename)) {}

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class LoadShopCommand final : public Command {
    std::string filename_;
public:
    explicit LoadShopCommand(std::string filename) : filename_(std::move(filename)) {}

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class ActivateDiscountCommand final : public Command {
    std::shared_ptr<Discount> discount_;
public:
    explicit ActivateDiscountCommand(std::shared_ptr<Discount> discount)
        : discount_(std::move(discount)) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class SetLoggerCommand final : public Command {
    std::string type_;
    std::string filename_;
public:
    explicit SetLoggerCommand(std::string type, std::string filename = {})
        : type_(std::move(type)), filename_(std::move(filename)) {
    }

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};

class SetFormatCommand final : public Command {
    std::string format_;
public:
    explicit SetFormatCommand(std::string format) : format_(std::move(format)) {}

    void execute(Application& app) override;
    void undo(Application& app) override;

    bool is_undoable() const noexcept override { return false; }
};
