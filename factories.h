#pragma once

#include "product.h"

#include <memory>
#include <string>

class ProductFactory {
public:
    virtual ~ProductFactory() = default;

    virtual std::unique_ptr<Product> create_product(
        const std::string& name,
        const Price& price,
        const Weight& weight,
        const Quantity& quantity) const = 0;
};

class SmartphoneFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> create_product(
        const std::string& name,
        const Price& price,
        const Weight& weight,
        const Quantity& quantity) const override;
};

class LaptopFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> create_product(
        const std::string& name,
        const Price& price,
        const Weight& weight,
        const Quantity& quantity) const override;
};

class TShirtFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> create_product(
        const std::string& name,
        const Price& price,
        const Weight& weight,
        const Quantity& quantity) const override;
};

class JacketFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> create_product(
        const std::string& name,
        const Price& price,
        const Weight& weight,
        const Quantity& quantity) const override;
};

class MilkFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> create_product(
        const std::string& name,
        const Price& price,
        const Weight& weight,
        const Quantity& quantity) const override;
};

class BreadFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> create_product(
        const std::string& name,
        const Price& price,
        const Weight& weight,
        const Quantity& quantity) const override;
};

// Восстановление товара с явным ID из снимка.
std::unique_ptr<Product> create_product_with_id(
    const std::string& kind, int id, const std::string& name,
    const Price& price, const Weight& weight, const Quantity& quantity);
