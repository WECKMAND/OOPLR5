#include "command_chain.h"

#include "application.h"
#include "delivery.h"
#include "discounts.h"

#include <algorithm>
#include <cstddef>
#include <iomanip>
#include <initializer_list>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

bool has_prefix(const std::vector<std::string>& tokens,
                std::initializer_list<const char*> words) {
    if (tokens.size() < words.size()) return false;
    std::size_t index = 0;
    for (const char* word : words) {
        if (tokens[index++] != word) return false;
    }
    return true;
}

[[noreturn]] void bad_usage(const std::string& usage) {
    throw InvalidCommandArgumentsError("Неверные аргументы. Использование: " + usage);
}

int parse_int(const std::string& text, const std::string& what) {
    try {
        std::size_t pos = 0;
        const int value = std::stoi(text, &pos);
        if (pos != text.size())
            throw std::invalid_argument("trailing characters");
        return value;
    } catch (const std::exception&) {
        throw InvalidCommandArgumentsError("Некорректное значение " + what + ": " + text);
    }
}

double parse_double(const std::string& text, const std::string& what) {
    try {
        std::size_t pos = 0;
        const double value = std::stod(text, &pos);
        if (pos != text.size())
            throw std::invalid_argument("trailing characters");
        return value;
    } catch (const std::exception&) {
        throw InvalidCommandArgumentsError("Некорректное значение " + what + ": " + text);
    }
}

Quantity parse_quantity(const std::string& text) {
    const int value = parse_int(text, "количество");
    if (value < 0)
        throw InvalidCommandArgumentsError("Количество не может быть отрицательным: " + text);
    return Quantity(value);
}

Price parse_price(const std::string& text) {
    const double rubles = parse_double(text, "цена");
    try {
        return Price::from_rubles(rubles);
    } catch (const std::exception& error) {
        throw InvalidCommandArgumentsError(std::string("Некорректная цена: ") + error.what());
    }
}

Weight parse_weight(const std::string& text) {
    const double kilograms = parse_double(text, "вес");
    try {
        return Weight(kilograms);
    } catch (const std::exception& error) {
        throw InvalidCommandArgumentsError(std::string("Некорректный вес: ") + error.what());
    }
}

std::size_t parse_capacity(const std::string& text) {
    const int value = parse_int(text, "лимит склада");
    if (value <= 0)
        throw InvalidCommandArgumentsError("Лимит склада должен быть положительным: " + text);
    return static_cast<std::size_t>(value);
}

ProductKind parse_product_kind(const std::string& text) {
    try {
        return product_kind_from_string(text);
    } catch (const std::exception&) {
        throw InvalidCommandArgumentsError(
            "Неизвестный вид товара: " + text +
            ". Используйте Smartphone, Laptop, TShirt, Jacket, Milk или Bread.");
    }
}

bool is_delivery_name(const std::string& text) {
    return text == "courier" || text == "post" || text == "pickup";
}

std::shared_ptr<Delivery> parse_delivery(const std::string& text) {
    if (text == "courier") return std::make_shared<CourierDelivery>();
    if (text == "post") return std::make_shared<PostDelivery>();
    if (text == "pickup") return std::make_shared<PickupDelivery>();
    throw InvalidCommandArgumentsError(
        "Неизвестная доставка: " + text + ". Используйте courier, post или pickup.");
}

OrderLineRequest parse_order_line(const std::string& text) {
    const auto colon = text.find(':');

    if (colon == std::string::npos) {
        // Краткая форма: <productId> означает одну единицу.
        const int product_id = parse_int(text, "ID товара");
        return OrderLineRequest(product_id, Quantity(1));
    }

    if (colon == 0 || colon + 1 == text.size()) {
        throw InvalidCommandArgumentsError(
            "Строка заказа должна иметь вид <productId>:<количество>, получено: " + text);
    }

    const int product_id = parse_int(text.substr(0, colon), "ID товара");
    const int quantity = parse_int(text.substr(colon + 1), "количество");
    if (quantity <= 0) {
        throw InvalidCommandArgumentsError(
            "Количество в строке заказа должно быть положительным: " + text);
    }
    return OrderLineRequest(product_id, Quantity(quantity));
}

std::shared_ptr<Discount> parse_discount(const std::vector<std::string>& tokens,
                                         std::size_t start) {
    if (tokens.size() <= start)
        bad_usage("apply discount <orderId> percent <p> | cashback <p> | free_delivery | gift");

    const std::string& kind = tokens[start];

    if (kind == "percent" || kind == "cashback") {
        if (tokens.size() != start + 2)
            bad_usage("apply discount <orderId> " + kind + " <процент>");
        const double percent = parse_double(tokens[start + 1], "процент");
        try {
            if (kind == "percent")
                return std::make_shared<PercentDiscount>(percent);
            return std::make_shared<CashbackDiscount>(percent);
        } catch (const std::exception& error) {
            throw InvalidCommandArgumentsError(std::string("Некорректная скидка: ") +
                                               error.what());
        }
    }

    if (kind == "free_delivery" || kind == "free-delivery") {
        if (tokens.size() != start + 1)
            bad_usage("apply discount <orderId> free_delivery");
        return std::make_shared<FreeDeliveryDiscount>();
    }

    if (kind == "gift") {
        if (tokens.size() != start + 1)
            bad_usage("apply discount <orderId> gift");
        return std::make_shared<GiftDiscount>();
    }

    throw InvalidCommandArgumentsError(
        "Неизвестная скидка: " + kind +
        ". Используйте percent, cashback, free_delivery или gift.");
}

std::string join_tokens(const std::vector<std::string>& tokens) {
    std::string result;
    for (const auto& token : tokens) {
        if (!result.empty()) result += ' ';
        result += token;
    }
    return result;
}

//товарные команды

class ProductCommandHandler final : public CommandHandler {
public:
    using CommandHandler::CommandHandler;

protected:
    std::unique_ptr<Command> handle_tokens(
        const std::vector<std::string>& tokens) override {

        if (has_prefix(tokens, {"add", "product"}))
            return add_product(tokens);
        if (has_prefix(tokens, {"add", "warehouse"}))
            return add_warehouse(tokens);
        if (has_prefix(tokens, {"remove", "warehouse"}))
            return remove_warehouse(tokens);
        if (has_prefix(tokens, {"remove", "product"}))
            return remove_product(tokens);
        if (has_prefix(tokens, {"set", "price"}) ||
            has_prefix(tokens, {"change", "price"}))
            return set_price(tokens);
        if (has_prefix(tokens, {"change", "quantity"}))
            return change_quantity(tokens);
        if (has_prefix(tokens, {"transfer", "product"}))
            return transfer_product(tokens);
        if (has_prefix(tokens, {"show", "warehouses"}))
            return show_warehouses(tokens);

        return nullptr;
    }

private:
    int default_warehouse_id() const {
        const auto ids = app_.warehouse_ids();
        if (ids.empty()) {
            throw CommandInputError(
                "Нет склада. Сначала выполните: add warehouse <capacity>");
        }
        return ids.front();
    }

    std::unique_ptr<Command> add_product(const std::vector<std::string>& tokens) {
        if (tokens.size() != 6 && tokens.size() != 7) {
            bad_usage("add product <Вид> \"<Название>\" <цена_руб> <количество> [вес_кг]");
        }

        const ProductKind kind = parse_product_kind(tokens[2]);
        const Price price = parse_price(tokens[4]);
        const Quantity quantity = parse_quantity(tokens[5]);
        const Weight weight = (tokens.size() == 7)
                                  ? parse_weight(tokens[6])
                                  : default_weight(kind);

        return std::make_unique<AddProductCommand>(
            default_warehouse_id(), kind, tokens[3], price, weight, quantity);
    }

    std::unique_ptr<Command> add_warehouse(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("add warehouse <capacity>");
        return std::make_unique<CreateWarehouseCommand>(parse_capacity(tokens[2]));
    }

    std::unique_ptr<Command> remove_warehouse(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("remove warehouse <id>");
        return std::make_unique<RemoveWarehouseCommand>(parse_int(tokens[2], "ID склада"));
    }

    std::unique_ptr<Command> remove_product(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("remove product <productId>");
        const int product_id = parse_int(tokens[2], "ID товара");
        const int warehouse_id = app_.find_product_warehouse_id(product_id);
        return std::make_unique<RemoveProductCommand>(warehouse_id, product_id);
    }

    std::unique_ptr<Command> set_price(const std::vector<std::string>& tokens) {
        if (tokens.size() != 4)
            bad_usage("set price <productId> <цена_руб>");
        const int product_id = parse_int(tokens[2], "ID товара");
        const Price price = parse_price(tokens[3]);
        const int warehouse_id = app_.find_product_warehouse_id(product_id);
        return std::make_unique<SetPriceCommand>(warehouse_id, product_id, price);
    }

    std::unique_ptr<Command> change_quantity(const std::vector<std::string>& tokens) {
        if (tokens.size() != 4)
            bad_usage("change quantity <productId> <дельта>");
        const int product_id = parse_int(tokens[2], "ID товара");
        const int delta = parse_int(tokens[3], "изменение количества");
        const int warehouse_id = app_.find_product_warehouse_id(product_id);
        return std::make_unique<ChangeQuantityCommand>(warehouse_id, product_id, delta);
    }

    std::unique_ptr<Command> transfer_product(const std::vector<std::string>& tokens) {
        if (tokens.size() != 4)
            bad_usage("transfer product <productId> <targetWarehouseId>");
        const int product_id = parse_int(tokens[2], "ID товара");
        const int target_warehouse_id = parse_int(tokens[3], "ID склада-получателя");
        const int source_warehouse_id = app_.find_product_warehouse_id(product_id);
        return std::make_unique<TransferProductCommand>(
            source_warehouse_id, target_warehouse_id, product_id);
    }

    std::unique_ptr<Command> show_warehouses(const std::vector<std::string>& tokens) {
        if (tokens.size() != 2)
            bad_usage("show warehouses");
        return std::make_unique<ShowWarehousesCommand>(out_);
    }
};

//заказные команды

class OrderCommandHandler final : public CommandHandler {
public:
    using CommandHandler::CommandHandler;

protected:
    std::unique_ptr<Command> handle_tokens(
        const std::vector<std::string>& tokens) override {

        if (has_prefix(tokens, {"create", "order"}))
            return create_order(tokens);
        if (has_prefix(tokens, {"add", "item"}))
            return add_item(tokens);
        if (has_prefix(tokens, {"remove", "item"}))
            return remove_item(tokens);
        if (has_prefix(tokens, {"confirm", "payment"}))
            return confirm_payment(tokens);
        if (has_prefix(tokens, {"pay"}))
            return pay(tokens);
        if (has_prefix(tokens, {"ship", "order"}))
            return ship_order(tokens);
        if (has_prefix(tokens, {"deliver", "order"}))
            return deliver_order(tokens);
        if (has_prefix(tokens, {"confirm", "delivery"}))
            return confirm_delivery(tokens);
        if (has_prefix(tokens, {"cancel", "order"}))
            return cancel_order(tokens);
        if (has_prefix(tokens, {"delete", "order"}))
            return delete_order(tokens);
        if (has_prefix(tokens, {"apply", "discount"}))
            return apply_discount(tokens);
        if (has_prefix(tokens, {"activate", "discount"}))
            return activate_discount(tokens);
        if (has_prefix(tokens, {"set", "delivery"}))
            return set_delivery(tokens);
        if (has_prefix(tokens, {"show", "order"}))
            return show_order(tokens);
        if (has_prefix(tokens, {"show", "orders"}))
            return show_orders(tokens);

        return nullptr;
    }

private:
    std::unique_ptr<Command> create_order(const std::vector<std::string>& tokens) {
        if (tokens.size() < 3)
            bad_usage("create order \"<Покупатель>\" [<productId>:<количество> ...] [courier|post|pickup]");

        const std::string& customer = tokens[2];
        std::shared_ptr<Delivery> delivery;
        std::vector<OrderLineRequest> lines;

        for (std::size_t index = 3; index < tokens.size(); ++index) {
            if (is_delivery_name(tokens[index])) {
                if (index + 1 != tokens.size()) {
                    throw InvalidCommandArgumentsError(
                        "Доставка указывается последним аргументом команды create order");
                }
                delivery = parse_delivery(tokens[index]);
            } else {
                lines.push_back(parse_order_line(tokens[index]));
            }
        }

        return std::make_unique<CreateOrderCommand>(customer, delivery, std::move(lines));
    }

    std::unique_ptr<Command> add_item(const std::vector<std::string>& tokens) {
        if (tokens.size() != 5)
            bad_usage("add item <orderId> <productId> <количество>");

        const int order_id = parse_int(tokens[2], "ID заказа");
        const int product_id = parse_int(tokens[3], "ID товара");
        const Quantity quantity = parse_quantity(tokens[4]);
        const int warehouse_id = app_.find_product_warehouse_id(product_id);
        return std::make_unique<AddItemCommand>(
            order_id, warehouse_id, product_id, quantity);
    }

    std::unique_ptr<Command> remove_item(const std::vector<std::string>& tokens) {
        if (tokens.size() != 4)
            bad_usage("remove item <orderId> <productId>");
        return std::make_unique<RemoveItemCommand>(
            parse_int(tokens[2], "ID заказа"),
            parse_int(tokens[3], "ID товара"));
    }

    std::unique_ptr<Command> confirm_payment(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("confirm payment <orderId>");
        return std::make_unique<PayOrderCommand>(parse_int(tokens[2], "ID заказа"));
    }

    std::unique_ptr<Command> pay(const std::vector<std::string>& tokens) {
        if (tokens.size() != 2)
            bad_usage("pay <orderId>");
        return std::make_unique<PayOrderCommand>(parse_int(tokens[1], "ID заказа"));
    }

    std::unique_ptr<Command> ship_order(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("ship order <orderId>");
        return std::make_unique<ShipOrderCommand>(parse_int(tokens[2], "ID заказа"));
    }

    std::unique_ptr<Command> deliver_order(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("deliver order <orderId>");
        return std::make_unique<DeliverOrderCommand>(parse_int(tokens[2], "ID заказа"));
    }

    std::unique_ptr<Command> confirm_delivery(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("confirm delivery <orderId>");
        return std::make_unique<DeliverOrderCommand>(parse_int(tokens[2], "ID заказа"));
    }

    std::unique_ptr<Command> cancel_order(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("cancel order <orderId>");
        return std::make_unique<CancelOrderCommand>(parse_int(tokens[2], "ID заказа"));
    }

    std::unique_ptr<Command> delete_order(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("delete order <orderId>");
        return std::make_unique<DeleteOrderCommand>(parse_int(tokens[2], "ID заказа"));
    }

    std::unique_ptr<Command> apply_discount(const std::vector<std::string>& tokens) {
        if (tokens.size() < 4)
            bad_usage("apply discount <orderId> percent <p> | cashback <p> | free_delivery | gift");
        const int order_id = parse_int(tokens[2], "ID заказа");
        auto discount = parse_discount(tokens, 3);
        return std::make_unique<ApplyDiscountCommand>(order_id, std::move(discount));
    }

    std::unique_ptr<Command> activate_discount(const std::vector<std::string>& tokens) {
        if (tokens.size() < 3)
            bad_usage("activate discount percent <p> | cashback <p> | free_delivery | gift");
        auto discount = parse_discount(tokens, 2);
        return std::make_unique<ActivateDiscountCommand>(std::move(discount));
    }

    std::unique_ptr<Command> set_delivery(const std::vector<std::string>& tokens) {
        if (tokens.size() != 4)
            bad_usage("set delivery <orderId> courier|post|pickup");
        const int order_id = parse_int(tokens[2], "ID заказа");
        auto delivery = parse_delivery(tokens[3]);
        return std::make_unique<SetDeliveryCommand>(order_id, std::move(delivery));
    }

    std::unique_ptr<Command> show_order(const std::vector<std::string>& tokens) {
        if (tokens.size() != 3)
            bad_usage("show order <orderId>");
        return std::make_unique<ShowOrderCommand>(
            parse_int(tokens[2], "ID заказа"), out_);
    }

    std::unique_ptr<Command> show_orders(const std::vector<std::string>& tokens) {
        if (tokens.size() != 2)
            bad_usage("show orders");
        return std::make_unique<ShowOrdersCommand>(out_);
    }
};

//команды журнала

class LoggingCommandHandler final : public CommandHandler {
public:
    using CommandHandler::CommandHandler;

protected:
    std::unique_ptr<Command> handle_tokens(
        const std::vector<std::string>& tokens) override {

        if (has_prefix(tokens, {"set_logger"})) {
            if (tokens.size() < 2 || tokens.size() > 3)
                bad_usage("set_logger console | set_logger file <path> | set_logger null");

            const std::string& type = tokens[1];
            if (type == "console" || type == "null") {
                if (tokens.size() != 2)
                    bad_usage("set_logger " + type);
                return std::make_unique<SetLoggerCommand>(type);
            }
            if (type == "file") {
                if (tokens.size() != 3)
                    bad_usage("set_logger file <path>");
                return std::make_unique<SetLoggerCommand>(type, tokens[2]);
            }
            throw InvalidCommandArgumentsError("Неизвестный логгер: " + type);
        }

        if (has_prefix(tokens, {"set_format"})) {
            if (tokens.size() != 2)
                bad_usage("set_format text|json|csv");
            const std::string& format = tokens[1];
            if (format != "text" && format != "json" && format != "csv")
                throw InvalidCommandArgumentsError("Неизвестный формат: " + format);
            return std::make_unique<SetFormatCommand>(format);
        }

        return nullptr;
    }
};

//сохранение и загрузка

class SaveShopHandler final : public CommandHandler {
public:
    using CommandHandler::CommandHandler;

protected:
    std::unique_ptr<Command> handle_tokens(
        const std::vector<std::string>& tokens) override {
        if (!has_prefix(tokens, {"save"}))
            return nullptr;
        if (tokens.size() != 2)
            bad_usage("save <filename>");
        return std::make_unique<SaveShopCommand>(tokens[1]);
    }
};

class LoadShopHandler final : public CommandHandler {
public:
    using CommandHandler::CommandHandler;

protected:
    std::unique_ptr<Command> handle_tokens(
        const std::vector<std::string>& tokens) override {
        if (!has_prefix(tokens, {"load"}))
            return nullptr;
        if (tokens.size() != 2)
            bad_usage("load <filename>");
        return std::make_unique<LoadShopCommand>(tokens[1]);
    }
};

//информационные команды

class InfoCommandHandler final : public CommandHandler {
public:
    using CommandHandler::CommandHandler;

protected:
    std::unique_ptr<Command> handle_tokens(
        const std::vector<std::string>& tokens) override {

        if (has_prefix(tokens, {"show", "products"})) {
            if (tokens.size() != 2)
                bad_usage("show products");
            return std::make_unique<ShowProductsCommand>(out_);
        }

        if (has_prefix(tokens, {"show", "statistics"}) ||
            has_prefix(tokens, {"stats"})) {
            if (tokens.size() != 2)
                bad_usage("show statistics");
            return std::make_unique<ShowStatisticsCommand>(out_);
        }

        if (has_prefix(tokens, {"show", "settings"})) {
            if (tokens.size() != 2)
                bad_usage("show settings");
            return std::make_unique<ShowSettingsCommand>(out_);
        }

        if (has_prefix(tokens, {"help"})) {
            if (tokens.size() != 1)
                bad_usage("help");
            return std::make_unique<HelpCommand>(out_, shop_help_text());
        }

        return nullptr;
    }
};

}  // namespace


//публичная часть


std::vector<std::string> tokenize_command(const std::string& line) {
    std::istringstream input(line);
    std::vector<std::string> tokens;
    std::string token;

    while (input >> std::quoted(token)) {
        tokens.push_back(token);
        token.clear();
    }

    if (input.bad())
        throw InvalidCommandArgumentsError("Не удалось разобрать строку ввода");
    if (input.fail() && !input.eof())
        throw InvalidCommandArgumentsError("Незакрытая кавычка в команде");

    return tokens;
}

std::string shop_help_text() {
    return R"HELP(Магазин и склад. Интерактивный режим.

Склады и товары:
  add warehouse <capacity>                 создать склад
  remove warehouse <id>                    удалить пустой склад
  show warehouses                          список складов
  show products                            товары на всех складах
  add product <Вид> "<Название>" <цена_руб> <количество> [вес_кг]
  remove product <productId>               снять товар со склада
  set price <productId> <цена_руб>         изменить каталожную цену
  change price <productId> <цена_руб>      то же самое
  change quantity <productId> <дельта>     изменить остаток (дельта со знаком)
  transfer product <productId> <targetWarehouseId>

  Виды товара:
    Smartphone | Laptop | TShirt | Jacket | Milk | Bread
  Если вес не указан, используется документированный вес по умолчанию:
    Smartphone 0.2, Laptop 2.0, TShirt 0.2, Jacket 1.0, Milk 1.0, Bread 0.5 кг.
  Новый товар кладётся на первый существующий склад (в CLI изначально это склад #1).

Заказы:
  create order "<Покупатель>" [<productId>:<количество> ...] [courier|post|pickup]
  add item <orderId> <productId> <количество>
  remove item <orderId> <productId>
  apply discount <orderId> percent <процент>
  apply discount <orderId> cashback <процент>
  apply discount <orderId> free_delivery
  apply discount <orderId> gift
  set delivery <orderId> courier|post|pickup
  confirm payment <orderId>                то же: pay <orderId>
  ship order <orderId>
  deliver order <orderId>                  то же: confirm delivery <orderId>
  cancel order <orderId>                   только до отправки
  delete order <orderId>
  show order <orderId>
  show orders
  show statistics
  show settings
  activate discount percent <p>
  activate discount cashback <p>
  activate discount free_delivery
  activate discount gift
  save <filename>
  load <filename>
  set_logger console
  set_logger file <path>
  set_logger null
  set_format text|json|csv
  help
  quit | exit

Единицы и правила:
  Цена вводится в рублях с копейками, внутри хранится в копейках.
  Вес вводится в килограммах, количество — в штуках.
  Название с пробелами заключается в двойные кавычки.
  Создание заказа не оплачивает и не отправляет его: это отдельные команды.
  Добавление товара в заказ сразу резервирует остаток; отмена заказа
  возвращает резерв один раз; отправка не списывает остаток повторно.
  Изменять состав заказа, скидку и доставку можно только до оплаты.
  Цена строки заказа фиксируется при добавлении товара, поэтому изменение
  каталожной цены не меняет уже созданный и оплаченный заказ.
  Неизвестная команда и неверные аргументы — разные ошибки; обе не меняют
  состояние. Ввод не выполняется через eval.
)HELP";
}

CommandHandler::CommandHandler(Application& app, std::ostream& out)
    : app_(app), out_(out) {
}

void CommandHandler::set_next(std::shared_ptr<CommandHandler> next) {
    next_ = std::move(next);
}

std::unique_ptr<Command> CommandHandler::handle(
    const std::vector<std::string>& tokens) {
    if (auto command = handle_tokens(tokens))
        return command;

    if (next_)
        return next_->handle(tokens);

    throw UnknownCommandError(
        "Неизвестная команда: " + join_tokens(tokens) + ". Введите help.");
}

CommandChain::CommandChain(Application& app, std::ostream& out) {
    auto products = std::make_shared<ProductCommandHandler>(app, out);
    auto orders = std::make_shared<OrderCommandHandler>(app, out);
    auto logging = std::make_shared<LoggingCommandHandler>(app, out);
    auto save = std::make_shared<SaveShopHandler>(app, out);
    auto load = std::make_shared<LoadShopHandler>(app, out);
    auto info = std::make_shared<InfoCommandHandler>(app, out);

    products->set_next(orders);
    orders->set_next(logging);
    logging->set_next(save);
    save->set_next(load);
    load->set_next(info);
    head_ = products;
}

std::unique_ptr<Command> CommandChain::parse(const std::string& line) const {
    auto tokens = tokenize_command(line);
    if (tokens.empty())
        return nullptr;
    return head_->handle(tokens);
}
