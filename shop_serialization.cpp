#include "shop_serialization.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t kMagicSize = 12;
constexpr std::size_t kHeaderSize = kMagicSize + 4 + 4 + 8;

class Writer {
public:
    void u8(unsigned char value) { data_.push_back(value); }
    void u32(std::uint32_t value) {
        for (int i = 0; i < 4; ++i)
            data_.push_back(static_cast<unsigned char>((value >> (8 * i)) & 0xFF));
    }
    void u64(std::uint64_t value) {
        for (int i = 0; i < 8; ++i)
            data_.push_back(static_cast<unsigned char>((value >> (8 * i)) & 0xFF));
    }
    void i32(std::int32_t value) { u32(static_cast<std::uint32_t>(value)); }
    void i64(std::int64_t value) { u64(static_cast<std::uint64_t>(value)); }
    void real(double value) {
        std::uint64_t bits = 0;
        static_assert(sizeof(bits) == sizeof(value), "double must be 8 bytes");
        std::memcpy(&bits, &value, sizeof(bits));
        u64(bits);
    }
    void str(const std::string& value) {
        if (value.size() > std::numeric_limits<std::uint32_t>::max())
            throw std::runtime_error("Строка слишком длинна для файла сохранения");
        u32(static_cast<std::uint32_t>(value.size()));
        data_.insert(data_.end(), value.begin(), value.end());
    }
    const std::vector<unsigned char>& data() const { return data_; }

private:
    std::vector<unsigned char> data_;
};

class Reader {
public:
    explicit Reader(const std::vector<unsigned char>& data) : data_(data) {}

    unsigned char u8() {
        need(1);
        return data_[pos_++];
    }
    std::uint32_t u32() {
        need(4);
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i)
            value |= static_cast<std::uint32_t>(data_[pos_++]) << (8 * i);
        return value;
    }
    std::uint64_t u64() {
        need(8);
        std::uint64_t value = 0;
        for (int i = 0; i < 8; ++i)
            value |= static_cast<std::uint64_t>(data_[pos_++]) << (8 * i);
        return value;
    }
    std::int32_t i32() { return static_cast<std::int32_t>(u32()); }
    std::int64_t i64() { return static_cast<std::int64_t>(u64()); }
    double real() {
        const std::uint64_t bits = u64();
        double value = 0.0;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
    std::string str() {
        const std::uint32_t size = u32();
        if (size > remaining())
            throw std::runtime_error("Повреждённая строка в файле сохранения");
        if (size == 0)
            return std::string();
        std::string value(reinterpret_cast<const char*>(&data_[pos_]), size);
        pos_ += size;
        return value;
    }
    bool finished() const { return pos_ == data_.size(); }

private:
    void need(std::size_t count) const {
        if (count > remaining())
            throw std::runtime_error("Неожиданный конец файла сохранения");
    }
    std::size_t remaining() const { return data_.size() - pos_; }

    const std::vector<unsigned char>& data_;
    std::size_t pos_ = 0;
};

std::vector<unsigned char> read_all(std::istream& in) {
    std::vector<unsigned char> bytes;
    char ch = 0;
    while (in.get(ch))
        bytes.push_back(static_cast<unsigned char>(ch));
    if (in.bad())
        throw std::runtime_error("Ошибка чтения файла сохранения");
    return bytes;
}

std::uint32_t read_u32(const std::vector<unsigned char>& bytes, std::size_t offset) {
    std::uint32_t value = 0;
    for (int i = 0; i < 4; ++i)
        value |= static_cast<std::uint32_t>(bytes[offset + i]) << (8 * i);
    return value;
}

std::uint64_t read_u64(const std::vector<unsigned char>& bytes, std::size_t offset) {
    std::uint64_t value = 0;
    for (int i = 0; i < 8; ++i)
        value |= static_cast<std::uint64_t>(bytes[offset + i]) << (8 * i);
    return value;
}

std::uint32_t xor_checksum(const std::vector<unsigned char>& body) {
    std::uint32_t checksum = 0;
    for (unsigned char byte : body)
        checksum ^= byte;
    return checksum;
}

void check_header(const std::vector<unsigned char>& bytes) {
    if (bytes.size() < kHeaderSize)
        throw std::runtime_error("Файл сохранения слишком маленький");

    if (std::memcmp(bytes.data(), FileValidator::signature, kMagicSize) != 0)
        throw std::runtime_error("Неверная сигнатура файла сохранения");

    const std::uint32_t version = read_u32(bytes, kMagicSize);
    if (version != static_cast<std::uint32_t>(FileValidator::format_version))
        throw std::runtime_error("Неподдерживаемая версия файла сохранения");

    const std::uint32_t stored_checksum = read_u32(bytes, kMagicSize + 4);
    const std::uint64_t body_size = read_u64(bytes, kMagicSize + 8);

    if (body_size != bytes.size() - kHeaderSize)
        throw std::runtime_error("Неверный размер тела файла сохранения");

    const std::vector<unsigned char> body(bytes.begin() + kHeaderSize, bytes.end());
    if (xor_checksum(body) != stored_checksum)
        throw std::runtime_error("Контрольная сумма файла сохранения не совпала");
}

void write_settings(Writer& out, const ShopSettingsData& settings) {
    out.i32(settings.max_active_orders);
    out.u64(settings.warehouse_load_limit);
    out.str(settings.default_delivery_type);
    out.str(settings.region);
    out.real(settings.vat_rate);
}

ShopSettingsData read_settings(Reader& in) {
    ShopSettingsData settings;
    settings.max_active_orders = in.i32();
    settings.warehouse_load_limit = static_cast<std::size_t>(in.u64());
    settings.default_delivery_type = in.str();
    settings.region = in.str();
    settings.vat_rate = in.real();
    if (settings.max_active_orders <= 0)
        throw std::runtime_error("Некорректный лимит активных заказов в снимке");
    return settings;
}

void write_discount(Writer& out, const DiscountData& discount) {
    out.str(discount.type);
    out.real(discount.percent);
    out.real(discount.cashback_rate);
    out.u8(discount.active ? 1 : 0);
    out.str(discount.valid_until);
}

DiscountData read_discount(Reader& in) {
    DiscountData discount;
    discount.type = in.str();
    discount.percent = in.real();
    discount.cashback_rate = in.real();
    discount.active = in.u8() != 0;
    discount.valid_until = in.str();
    return discount;
}

void write_memento(Writer& out, const ShopMemento& memento) {
    write_settings(out, memento.settings);

    out.u32(static_cast<std::uint32_t>(memento.products.size()));
    for (const auto& product : memento.products) {
        out.i32(product.id);
        out.str(product.kind);
        out.str(product.name);
        out.i32(static_cast<std::int32_t>(product.category));
        out.i64(product.price_kopecks);
        out.i64(product.weight_grams);
        out.i32(product.quantity);
        out.str(product.manufacturer);
        out.str(product.base_characteristics);
    }

    out.u32(static_cast<std::uint32_t>(memento.warehouses.size()));
    for (const auto& warehouse : memento.warehouses) {
        out.i32(warehouse.warehouse_id);
        out.u64(warehouse.capacity);
        out.u32(static_cast<std::uint32_t>(warehouse.stock.size()));
        for (const auto& entry : warehouse.stock) {
            out.i32(entry.product_id);
            out.i32(entry.quantity);
        }
    }

    out.u32(static_cast<std::uint32_t>(memento.orders.size()));
    for (const auto& order : memento.orders) {
        out.i32(order.id);
        out.str(order.customer);
        out.i32(static_cast<std::int32_t>(order.status));
        out.str(order.delivery_type);
        out.str(order.created_at);
        out.u32(static_cast<std::uint32_t>(order.items.size()));
        for (const auto& item : order.items) {
            out.i32(item.product_id);
            out.i32(item.quantity);
            out.i64(item.price_kopecks);
            out.u8(item.from_stock ? 1 : 0);
        }
        out.u32(static_cast<std::uint32_t>(order.discounts.size()));
        for (const auto& discount : order.discounts)
            write_discount(out, discount);
    }

    out.u32(static_cast<std::uint32_t>(memento.active_discounts.size()));
    for (const auto& discount : memento.active_discounts)
        write_discount(out, discount);

    out.u32(static_cast<std::uint32_t>(memento.customers.size()));
    for (const auto& customer : memento.customers) {
        out.str(customer.name);
        out.i64(customer.balance_kopecks);
    }
}

ShopMemento read_memento(Reader& in) {
    ShopMemento memento;
    memento.version = FileValidator::format_version;
    memento.settings = read_settings(in);

    const std::uint32_t product_count = in.u32();
    for (std::uint32_t i = 0; i < product_count; ++i) {
        ProductData product;
        product.id = in.i32();
        product.kind = in.str();
        product.name = in.str();
        const int category = in.i32();
        if (category < 0 || category > 3)
            throw std::runtime_error("Некорректная категория товара в снимке");
        product.category = static_cast<Category>(category);
        product.price_kopecks = in.i64();
        product.weight_grams = in.i64();
        product.quantity = in.i32();
        product.manufacturer = in.str();
        product.base_characteristics = in.str();
        if (product.id <= 0 || product.name.empty() || product.price_kopecks < 0 ||
            product.weight_grams < 0 || product.quantity < 0)
            throw std::runtime_error("Некорректные данные товара в снимке");
        memento.products.push_back(std::move(product));
    }

    const std::uint32_t warehouse_count = in.u32();
    for (std::uint32_t i = 0; i < warehouse_count; ++i) {
        WarehouseStockData warehouse;
        warehouse.warehouse_id = in.i32();
        warehouse.capacity = static_cast<std::size_t>(in.u64());
        const std::uint32_t stock_count = in.u32();
        for (std::uint32_t j = 0; j < stock_count; ++j) {
            WarehouseStockEntry entry;
            entry.product_id = in.i32();
            entry.quantity = in.i32();
            if (entry.quantity < 0)
                throw std::runtime_error("Отрицательный остаток в снимке");
            warehouse.stock.push_back(entry);
        }
        if (warehouse.warehouse_id <= 0 || warehouse.capacity == 0)
            throw std::runtime_error("Некорректные данные склада в снимке");
        memento.warehouses.push_back(std::move(warehouse));
    }

    const std::uint32_t order_count = in.u32();
    for (std::uint32_t i = 0; i < order_count; ++i) {
        OrderData order;
        order.id = in.i32();
        order.customer = in.str();
        const int status = in.i32();
        if (status < 0 || status > 4)
            throw std::runtime_error("Некорректный статус заказа в снимке");
        order.status = static_cast<OrderStatus>(status);
        order.delivery_type = in.str();
        order.created_at = in.str();
        const std::uint32_t item_count = in.u32();
        for (std::uint32_t j = 0; j < item_count; ++j) {
            OrderItemData item;
            item.product_id = in.i32();
            item.quantity = in.i32();
            item.price_kopecks = in.i64();
            item.from_stock = in.u8() != 0;
            if (item.quantity <= 0 || item.price_kopecks < 0)
                throw std::runtime_error("Некорректная строка заказа в снимке");
            order.items.push_back(item);
        }
        const std::uint32_t discount_count = in.u32();
        for (std::uint32_t j = 0; j < discount_count; ++j)
            order.discounts.push_back(read_discount(in));
        if (order.id <= 0 || order.customer.empty())
            throw std::runtime_error("Некорректный заказ в снимке");
        memento.orders.push_back(std::move(order));
    }

    const std::uint32_t active_count = in.u32();
    for (std::uint32_t i = 0; i < active_count; ++i)
        memento.active_discounts.push_back(read_discount(in));

    const std::uint32_t customer_count = in.u32();
    for (std::uint32_t i = 0; i < customer_count; ++i) {
        CustomerData customer;
        customer.name = in.str();
        customer.balance_kopecks = in.i64();
        if (customer.name.empty() || customer.balance_kopecks < 0)
            throw std::runtime_error("Некорректный покупатель в снимке");
        memento.customers.push_back(std::move(customer));
    }

    if (!in.finished())
        throw std::runtime_error("Лишние данные в файле сохранения");

    return memento;
}

std::vector<unsigned char> load_file_bytes(const std::string& filename) {
    std::ifstream in(filename, std::ios::binary);
    if (!in.is_open())
        throw std::runtime_error("Не удалось открыть файл сохранения: " + filename);
    return read_all(in);
}

}  // namespace

bool FileValidator::validateSignature(std::istream& in) {
    try {
        const auto bytes = read_all(in);
        return bytes.size() >= kMagicSize &&
               std::memcmp(bytes.data(), signature, kMagicSize) == 0;
    } catch (...) {
        return false;
    }
}

bool FileValidator::validateVersion(std::istream& in) {
    try {
        const auto bytes = read_all(in);
        return bytes.size() >= kHeaderSize &&
               std::memcmp(bytes.data(), signature, kMagicSize) == 0 &&
               read_u32(bytes, kMagicSize) == static_cast<std::uint32_t>(format_version);
    } catch (...) {
        return false;
    }
}

bool FileValidator::validateChecksum(std::istream& in) {
    try {
        const auto bytes = read_all(in);
        check_header(bytes);
        return true;
    } catch (...) {
        return false;
    }
}

bool FileValidator::validate(const std::string& filename) {
    try {
        check(filename);
        return true;
    } catch (...) {
        return false;
    }
}

void FileValidator::check(const std::string& filename) {
    const auto bytes = load_file_bytes(filename);
    check_header(bytes);
}

void ShopSaver::save(const ShopMemento& memento, const std::string& filename) const {
    Writer body;
    write_memento(body, memento);
    const auto& body_data = body.data();

    std::ofstream out(filename, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!out.is_open())
        throw std::runtime_error("Не удалось открыть файл для сохранения: " + filename);

    out.write(FileValidator::signature, kMagicSize);

    Writer header;
    header.u32(static_cast<std::uint32_t>(FileValidator::format_version));
    header.u32(xor_checksum(body_data));
    header.u64(static_cast<std::uint64_t>(body_data.size()));
    out.write(reinterpret_cast<const char*>(header.data().data()),
              static_cast<std::streamsize>(header.data().size()));
    out.write(reinterpret_cast<const char*>(body_data.data()),
              static_cast<std::streamsize>(body_data.size()));
    out.flush();
    if (!out)
        throw std::runtime_error("Ошибка записи файла сохранения: " + filename);
}

ShopMemento ShopLoader::load(const std::string& filename) const {
    FileValidator::check(filename);

    const auto bytes = load_file_bytes(filename);
    const std::vector<unsigned char> body(bytes.begin() + kHeaderSize, bytes.end());
    Reader reader(body);
    ShopMemento memento = read_memento(reader);
    memento.checksum = read_u32(bytes, kMagicSize + 4);
    return memento;
}
