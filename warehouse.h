#pragma once

#include "logging.h"
#include "product.h"

#include <cstddef>
#include <iosfwd>
#include <iterator>
#include <memory>
#include <vector>

using WarehouseContainer = std::vector<std::shared_ptr<Product>>;


class WarehouseIterator {
public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = Product;
    using difference_type = std::ptrdiff_t;
    using pointer = const Product*;
    using reference = const Product&;

    WarehouseIterator() = default;
    explicit WarehouseIterator(WarehouseContainer::const_iterator cursor);

    reference operator*() const;
    pointer operator->() const;

    WarehouseIterator& operator++();
    WarehouseIterator operator++(int);

    bool operator==(const WarehouseIterator& other) const;
    bool operator!=(const WarehouseIterator& other) const;

private:
    WarehouseContainer::const_iterator cursor_{};
};

//склад хранит товары в vector<shared_ptr<Product>>.
class Warehouse {
public:
    using Container = WarehouseContainer;

    explicit Warehouse(std::size_t capacity);

    Warehouse(const Warehouse& other);
    Warehouse& operator=(const Warehouse& other);

    Warehouse(Warehouse&& other) noexcept;
    Warehouse& operator=(Warehouse&& other) noexcept;

    ~Warehouse() = default;

    std::size_t capacity() const noexcept;
    std::size_t size() const noexcept;
    bool empty() const noexcept;
    bool full() const noexcept;

    int id() const noexcept;
    void set_id(int id) noexcept;
    void set_logger(std::shared_ptr<ILogger> logger);
    std::shared_ptr<ILogger> logger() const;

    void add_product(std::unique_ptr<Product> product);

    void add_product(std::shared_ptr<Product> product);

    bool remove_by_id(int id);

    void remove_by_index(std::size_t index);

    bool transfer_to(Warehouse& destination, int product_id);

    Product* find_by_id(int id) noexcept;
    const Product* find_by_id(int id) const noexcept;

    std::shared_ptr<Product> find_shared_by_id(int id) const;

    std::vector<const Product*> find_by_category(Category category) const;
    std::vector<const Product*> find_by_price(const Price& price) const;

    bool change_quantity(int id, int delta);
    bool set_price(int id, const Price& price);

    WarehouseIterator begin() const;
    WarehouseIterator end() const;

private:
    bool contains_id(int id) const noexcept;
    void swap(Warehouse& other) noexcept;
    void log(LogLevel level, const std::string& message) const;

    Container products_;
    std::size_t capacity_;
    int id_ = 0;
    std::shared_ptr<ILogger> logger_;
};

std::ostream& operator<<(std::ostream& os, const Warehouse& warehouse);
