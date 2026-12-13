#pragma once

#include "OrderStatus.h"
#include "attributes.h"
#include "product.h"

#include <cstddef>
#include <string>
#include <vector>

struct ProductData {
    int id = 0;
    std::string kind;
    std::string name;
    Category category = Category::Electronics;
    long long price_kopecks = 0;
    long long weight_grams = 0;
    int quantity = 0;
    std::string manufacturer;
    std::string base_characteristics;
};

struct WarehouseStockEntry {
    int product_id = 0;
    int quantity = 0;
};

struct WarehouseStockData {
    int warehouse_id = 0;
    std::size_t capacity = 0;
    std::vector<WarehouseStockEntry> stock;
};

struct OrderItemData {
    int product_id = 0;
    int quantity = 0;
    long long price_kopecks = 0;
    bool from_stock = false;
};

struct DiscountData {
    std::string type;
    double percent = 0.0;
    double cashback_rate = 0.0;
    bool active = true;
    std::string valid_until;
};

struct OrderData {
    int id = 0;
    std::string customer;
    std::vector<OrderItemData> items;
    OrderStatus status = OrderStatus::Pending;
    std::string delivery_type;
    std::vector<DiscountData> discounts;
    std::string created_at;
};

struct CustomerData {
    std::string name;
    long long balance_kopecks = 0;
};

struct ShopSettingsData {
    int max_active_orders = 5;
    std::size_t warehouse_load_limit = 50;
    std::string default_delivery_type = "courier";
    std::string region = "default";
    double vat_rate = 0.0;
};

//мнимок полного состояния
struct ShopMemento {
    int version = 1;
    unsigned int checksum = 0;
    std::vector<ProductData> products;
    std::vector<WarehouseStockData> warehouses;
    std::vector<OrderData> orders;
    std::vector<DiscountData> active_discounts;
    std::vector<CustomerData> customers;
    ShopSettingsData settings;
};

using ShopSettings = ShopSettingsData;
