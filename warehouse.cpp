#include "warehouse.h"

#include <algorithm>
#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>

WarehouseIterator::WarehouseIterator(WarehouseContainer::const_iterator cursor)
    : cursor_(cursor) {
}

WarehouseIterator::reference WarehouseIterator::operator*() const {
    return **cursor_;
}

WarehouseIterator::pointer WarehouseIterator::operator->() const {
    return cursor_->get();
}

WarehouseIterator& WarehouseIterator::operator++() {
    ++cursor_;
    return *this;
}

WarehouseIterator WarehouseIterator::operator++(int) {
    WarehouseIterator copy = *this;
    ++cursor_;
    return copy;
}

bool WarehouseIterator::operator==(const WarehouseIterator& other) const {
    return cursor_ == other.cursor_;
}

bool WarehouseIterator::operator!=(const WarehouseIterator& other) const {
    return !(*this == other);
}

Warehouse::Warehouse(std::size_t capacity) : capacity_(capacity) {
    if (capacity_ == 0) {
        throw std::invalid_argument("Лимит склада должен быть положительным");
    }
    products_.reserve(capacity_);
}

Warehouse::Warehouse(const Warehouse& other)
    : capacity_(other.capacity_), id_(other.id_), logger_(other.logger_) {
    products_.reserve(other.products_.size());
    for (const auto& product : other.products_) {
        products_.push_back(product->clone());
    }
}

Warehouse& Warehouse::operator=(const Warehouse& other) {
    if (this != &other) {
        Warehouse copy(other);
        swap(copy);
    }
    return *this;
}

Warehouse::Warehouse(Warehouse&& other) noexcept
    : products_(std::move(other.products_)), capacity_(other.capacity_),
      id_(other.id_), logger_(std::move(other.logger_)) {
    other.products_.clear();
}

Warehouse& Warehouse::operator=(Warehouse&& other) noexcept {
    if (this != &other) {
        products_ = std::move(other.products_);
        capacity_ = other.capacity_;
        id_ = other.id_;
        logger_ = std::move(other.logger_);
        other.products_.clear();
    }
    return *this;
}

std::size_t Warehouse::capacity() const noexcept {
    return capacity_;
}

std::size_t Warehouse::size() const noexcept {
    return products_.size();
}

bool Warehouse::empty() const noexcept {
    return products_.empty();
}

bool Warehouse::full() const noexcept {
    return products_.size() >= capacity_;
}

int Warehouse::id() const noexcept {
    return id_;
}

void Warehouse::set_id(int id) noexcept {
    id_ = id;
}

void Warehouse::set_logger(std::shared_ptr<ILogger> logger) {
    logger_ = std::move(logger);
}

std::shared_ptr<ILogger> Warehouse::logger() const {
    return logger_;
}

void Warehouse::log(LogLevel level, const std::string& message) const {
    if (!logger_) return;
    log_safely(logger_, LogEvent(level, "WAREHOUSE", message));
}

void Warehouse::add_product(std::unique_ptr<Product> product) {
    if (product == nullptr) throw std::invalid_argument("Нельзя добавить пустой товар");
    if (full()) throw std::out_of_range("На складе нет свободной позиции");
    if (contains_id(product->id())) throw std::invalid_argument("Товар с таким ID уже есть на складе");

    const int product_id = product->id();
    const std::string name = product->name();
    const int quantity = product->quantity().value();

    products_.push_back(std::shared_ptr<Product>(std::move(product)));
    log(LogLevel::Info, "warehouse #" + std::to_string(id_) + ": received " + name +
        " x" + std::to_string(quantity) + ", stock=" +
        std::to_string(find_by_id(product_id) ? find_by_id(product_id)->quantity().value() : 0));
}

void Warehouse::add_product(std::shared_ptr<Product> product) {
    if (!product) throw std::invalid_argument("Нельзя добавить пустой товар");
    if (full()) throw std::out_of_range("На складе нет свободной позиции");
    if (contains_id(product->id())) throw std::invalid_argument("Товар с таким ID уже есть на складе");

    const int product_id = product->id();
    const std::string name = product->name();
    const int quantity = product->quantity().value();

    products_.push_back(std::move(product));
    log(LogLevel::Info, "warehouse #" + std::to_string(id_) + ": received " + name +
        " x" + std::to_string(quantity) + ", stock=" +
        std::to_string(find_by_id(product_id) ? find_by_id(product_id)->quantity().value() : 0));
}

bool Warehouse::remove_by_id(int id) {
    for (auto it = products_.begin(); it != products_.end(); ++it) {
        if ((*it)->id() == id) {
            const std::string name = (*it)->name();
            const int quantity = (*it)->quantity().value();
            products_.erase(it);
            log(LogLevel::Info, "warehouse #" + std::to_string(id_) + ": removed " +
                name + " x" + std::to_string(quantity));
            return true;
        }
    }
    return false;
}

void Warehouse::remove_by_index(std::size_t index) {
    if (index >= products_.size()) throw std::out_of_range("Позиция за пределами склада");
    const std::string name = products_[index]->name();
    const int quantity = products_[index]->quantity().value();
    products_.erase(products_.begin() + static_cast<Container::difference_type>(index));
    log(LogLevel::Info, "warehouse #" + std::to_string(id_) + ": removed " +
        name + " x" + std::to_string(quantity));
}

bool Warehouse::transfer_to(Warehouse& destination, int product_id) {
    if (this == &destination) {
        throw std::logic_error("Нельзя перенести товар на тот же склад");
    }

    auto it = std::find_if(products_.begin(), products_.end(),
                           [product_id](const std::shared_ptr<Product>& product) {
                               return product->id() == product_id;
                           });
    if (it == products_.end()) {
        return false;
    }

    if (destination.full()) {
        throw std::out_of_range("На складе-получателе нет свободной позиции");
    }
    if (destination.contains_id(product_id)) {
        throw std::invalid_argument("На складе-получателе уже есть товар с таким ID");
    }

    const std::string name = (*it)->name();
    const int quantity = (*it)->quantity().value();

    std::shared_ptr<Product> moving = std::move(*it);
    try {
        destination.products_.push_back(std::move(moving));
    } catch (...) {
        if (moving != nullptr) {
            *it = std::move(moving);
        }
        throw;
    }
    products_.erase(it);

    log(LogLevel::Info, "warehouse #" + std::to_string(id_) + " -> #" +
        std::to_string(destination.id_) + ": moved " + name +
        " x" + std::to_string(quantity));
    return true;
}

Product* Warehouse::find_by_id(int id) noexcept {
    for (auto& product : products_) {
        if (product->id() == id) {
            return product.get();
        }
    }
    return nullptr;
}

const Product* Warehouse::find_by_id(int id) const noexcept {
    for (const auto& product : products_) {
        if (product->id() == id) {
            return product.get();
        }
    }
    return nullptr;
}

std::shared_ptr<Product> Warehouse::find_shared_by_id(int id) const {
    for (const auto& product : products_) {
        if (product->id() == id) {
            return product;
        }
    }
    return nullptr;
}

std::vector<const Product*> Warehouse::find_by_category(Category category) const {
    std::vector<const Product*> result;
    for (const auto& product : products_) {
        if (product->category() == category) {
            result.push_back(product.get());
        }
    }
    return result;
}

std::vector<const Product*> Warehouse::find_by_price(const Price& price) const {
    std::vector<const Product*> result;
    for (const auto& product : products_) {
        if (product->price() == price) {
            result.push_back(product.get());
        }
    }
    return result;
}

bool Warehouse::change_quantity(int id, int delta) {
    for (auto& product : products_) {
        if (product->id() == id) {
            const std::string name = product->name();
            product->change_quantity(delta);
            if (delta > 0) {
                log(LogLevel::Info, "warehouse #" + std::to_string(id_) + ": received " +
                    name + " x" + std::to_string(delta) + ", stock=" +
                    std::to_string(product->quantity().value()));
            } else if (delta < 0) {
                log(LogLevel::Info, "warehouse #" + std::to_string(id_) + ": written off " +
                    name + " x" + std::to_string(-static_cast<long long>(delta)) + ", stock=" +
                    std::to_string(product->quantity().value()));
            }
            return true;
        }
    }
    return false;
}

bool Warehouse::set_price(int id, const Price& price) {
    for (auto& product : products_) {
        if (product->id() == id) {
            product->set_price(price);
            return true;
        }
    }
    return false;
}

WarehouseIterator Warehouse::begin() const {
    return WarehouseIterator(products_.cbegin());
}

WarehouseIterator Warehouse::end() const {
    return WarehouseIterator(products_.cend());
}

bool Warehouse::contains_id(int id) const noexcept {
    return std::any_of(products_.begin(), products_.end(),
                       [id](const std::shared_ptr<Product>& product) {
                           return product->id() == id;
                       });
}

void Warehouse::swap(Warehouse& other) noexcept {
    using std::swap;
    swap(products_, other.products_);
    swap(capacity_, other.capacity_);
    swap(id_, other.id_);
    swap(logger_, other.logger_);
}

std::ostream& operator<<(std::ostream& os, const Warehouse& warehouse) {
    os << "Warehouse #" << warehouse.id() << " (" << warehouse.size()
       << "/" << warehouse.capacity() << "):";
    if (warehouse.empty()) {
        os << " empty";
        return os;
    }
    for (const Product& product : warehouse) {
        os << "\n  " << product;
    }
    return os;
}
