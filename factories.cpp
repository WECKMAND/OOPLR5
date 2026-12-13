#include "factories.h"

#include <stdexcept>

std::unique_ptr<Product> SmartphoneFactory::create_product(
    const std::string& name, const Price& price,
    const Weight& weight, const Quantity& quantity) const {
    return std::make_unique<Smartphone>(name, price, weight, quantity);
}

std::unique_ptr<Product> LaptopFactory::create_product(
    const std::string& name, const Price& price,
    const Weight& weight, const Quantity& quantity) const {
    return std::make_unique<Laptop>(name, price, weight, quantity);
}

std::unique_ptr<Product> TShirtFactory::create_product(
    const std::string& name, const Price& price,
    const Weight& weight, const Quantity& quantity) const {
    return std::make_unique<TShirt>(name, price, weight, quantity);
}

std::unique_ptr<Product> JacketFactory::create_product(
    const std::string& name, const Price& price,
    const Weight& weight, const Quantity& quantity) const {
    return std::make_unique<Jacket>(name, price, weight, quantity);
}

std::unique_ptr<Product> MilkFactory::create_product(
    const std::string& name, const Price& price,
    const Weight& weight, const Quantity& quantity) const {
    return std::make_unique<Milk>(name, price, weight, quantity);
}

std::unique_ptr<Product> BreadFactory::create_product(
    const std::string& name, const Price& price,
    const Weight& weight, const Quantity& quantity) const {
    return std::make_unique<Bread>(name, price, weight, quantity);
}

std::unique_ptr<Product> create_product_with_id(
    const std::string& kind, int id, const std::string& name,
    const Price& price, const Weight& weight, const Quantity& quantity) {
    if (kind == "Smartphone") return std::make_unique<Smartphone>(id, name, price, weight, quantity);
    if (kind == "Laptop")     return std::make_unique<Laptop>(id, name, price, weight, quantity);
    if (kind == "TShirt")     return std::make_unique<TShirt>(id, name, price, weight, quantity);
    if (kind == "Jacket")     return std::make_unique<Jacket>(id, name, price, weight, quantity);
    if (kind == "Milk")       return std::make_unique<Milk>(id, name, price, weight, quantity);
    if (kind == "Bread")      return std::make_unique<Bread>(id, name, price, weight, quantity);
    if (kind == "Gift")       return std::make_unique<GiftProduct>(id);

    throw std::invalid_argument("Неизвестный вид товара в снимке: " + kind);
}
