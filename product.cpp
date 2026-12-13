#include "product.h"

#include <atomic>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {

std::atomic<int> next_product_id{1};

int generate_product_id() {
    return next_product_id.fetch_add(1, std::memory_order_relaxed);
}

} 

std::string to_string(Category category) {
    switch (category) {
    case Category::Electronics:
        return "Электроника";
    case Category::Clothing:
        return "Одежда";
    case Category::Food:
        return "Продукты";
    case Category::Gift:
        return "Подарок";
    }
    return "Неизвестная категория";
}

Product::Product(std::string name, Price price, Weight weight,
                 Category category, Quantity quantity)
    : Product(generate_product_id(), std::move(name), std::move(price),
              std::move(weight), category, std::move(quantity)) {
}

Product::Product(int id, std::string name, Price price, Weight weight,
                 Category category, Quantity quantity)
    : id_(id),
      name_(std::move(name)),
      price_(std::move(price)),
      weight_(std::move(weight)),
      category_(category),
      quantity_(std::move(quantity)) {
    if (id_ <= 0) {
        throw std::invalid_argument("ID товара должен быть положительным");
    }
    if (name_.empty()) {
        throw std::invalid_argument("Название товара не может быть пустым");
    }
}

void Product::ensure_next_id_at_least(int id) {
    int current = next_product_id.load(std::memory_order_relaxed);
    while (current <= id &&
           !next_product_id.compare_exchange_weak(current, id + 1,
                                                  std::memory_order_relaxed)) {
    }
}

int Product::id() const noexcept {
    return id_;
}

const std::string& Product::name() const noexcept {
    return name_;
}

Category Product::category() const noexcept {
    return category_;
}

std::string Product::category_name() const {
    return ::to_string(category_);
}

const Price& Product::price() const noexcept {
    return price_;
}

const Weight& Product::weight() const noexcept {
    return weight_;
}

const Quantity& Product::quantity() const noexcept {
    return quantity_;
}

const std::string& Product::manufacturer() const noexcept {
    return manufacturer_;
}

const std::string& Product::base_characteristics() const noexcept {
    return base_characteristics_;
}

void Product::set_manufacturer(std::string manufacturer) {
    manufacturer_ = std::move(manufacturer);
}

void Product::set_base_characteristics(std::string characteristics) {
    base_characteristics_ = std::move(characteristics);
}

void Product::set_price(const Price& price) {
    price_ = price;
}

void Product::set_quantity(const Quantity& quantity) {
    quantity_ = quantity;
}

void Product::change_quantity(int delta) {
    quantity_.change(delta);
}

std::string Product::to_string() const {
    std::ostringstream out;
    out << "ID: " << id_
        << " | тип: " << type_name()
        << " | название: " << name_
        << " | категория: " << category_name()
        << " | цена: " << price_.to_string()
        << " | вес: " << weight_.to_string()
        << " | остаток: " << quantity_.to_string();
    return out.str();
}

std::ostream& operator<<(std::ostream& os, const Product& product) {
    return os << product.to_string();
}

Electronics::Electronics(std::string name, Price price, Weight weight, Quantity quantity)
    : Product(std::move(name), std::move(price), std::move(weight),
              Category::Electronics, std::move(quantity)) {
}

Electronics::Electronics(int id, std::string name, Price price, Weight weight, Quantity quantity)
    : Product(id, std::move(name), std::move(price), std::move(weight),
              Category::Electronics, std::move(quantity)) {
}

Clothing::Clothing(std::string name, Price price, Weight weight, Quantity quantity)
    : Product(std::move(name), std::move(price), std::move(weight),
              Category::Clothing, std::move(quantity)) {
}

Clothing::Clothing(int id, std::string name, Price price, Weight weight, Quantity quantity)
    : Product(id, std::move(name), std::move(price), std::move(weight),
              Category::Clothing, std::move(quantity)) {
}

Food::Food(std::string name, Price price, Weight weight, Quantity quantity)
    : Product(std::move(name), std::move(price), std::move(weight),
              Category::Food, std::move(quantity)) {
}

Food::Food(int id, std::string name, Price price, Weight weight, Quantity quantity)
    : Product(id, std::move(name), std::move(price), std::move(weight),
              Category::Food, std::move(quantity)) {
}

Smartphone::Smartphone(std::string name, Price price, Weight weight, Quantity quantity)
    : Electronics(std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

Smartphone::Smartphone(int id, std::string name, Price price, Weight weight, Quantity quantity)
    : Electronics(id, std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

std::unique_ptr<Product> Smartphone::clone() const {
    return std::make_unique<Smartphone>(*this);
}

std::string Smartphone::type_name() const {
    return "Смартфон";
}

Laptop::Laptop(std::string name, Price price, Weight weight, Quantity quantity)
    : Electronics(std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

Laptop::Laptop(int id, std::string name, Price price, Weight weight, Quantity quantity)
    : Electronics(id, std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

std::unique_ptr<Product> Laptop::clone() const {
    return std::make_unique<Laptop>(*this);
}

std::string Laptop::type_name() const {
    return "Ноутбук";
}

TShirt::TShirt(std::string name, Price price, Weight weight, Quantity quantity)
    : Clothing(std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

TShirt::TShirt(int id, std::string name, Price price, Weight weight, Quantity quantity)
    : Clothing(id, std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

std::unique_ptr<Product> TShirt::clone() const {
    return std::make_unique<TShirt>(*this);
}

std::string TShirt::type_name() const {
    return "Футболка";
}

Jacket::Jacket(std::string name, Price price, Weight weight, Quantity quantity)
    : Clothing(std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

Jacket::Jacket(int id, std::string name, Price price, Weight weight, Quantity quantity)
    : Clothing(id, std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

std::unique_ptr<Product> Jacket::clone() const {
    return std::make_unique<Jacket>(*this);
}

std::string Jacket::type_name() const {
    return "Куртка";
}

Milk::Milk(std::string name, Price price, Weight weight, Quantity quantity)
    : Food(std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

Milk::Milk(int id, std::string name, Price price, Weight weight, Quantity quantity)
    : Food(id, std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

std::unique_ptr<Product> Milk::clone() const {
    return std::make_unique<Milk>(*this);
}

std::string Milk::type_name() const {
    return "Молоко";
}

Bread::Bread(std::string name, Price price, Weight weight, Quantity quantity)
    : Food(std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

Bread::Bread(int id, std::string name, Price price, Weight weight, Quantity quantity)
    : Food(id, std::move(name), std::move(price), std::move(weight), std::move(quantity)) {
}

std::unique_ptr<Product> Bread::clone() const {
    return std::make_unique<Bread>(*this);
}

std::string Bread::type_name() const {
    return "Хлеб";
}

//подарок
GiftProduct::GiftProduct()
    : Product("Подарок", Price(0), Weight(0.0), Category::Gift, Quantity(1)) {
}

GiftProduct::GiftProduct(int id)
    : Product(id, "Подарок", Price(0), Weight(0.0), Category::Gift, Quantity(1)) {
}

std::unique_ptr<Product> GiftProduct::clone() const {
    return std::make_unique<GiftProduct>(*this);
}

std::string GiftProduct::type_name() const {
    return "Подарок";
}
