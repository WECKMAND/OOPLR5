cmake_minimum_required(VERSION 3.16)

project(warehouse_orders LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(warehouse_orders
    application.cpp
    attributes.cpp
    cli.cpp
    command_chain.cpp
    commands.cpp
    demo.cpp
    logging.cpp
    mediator.cpp
    product.cpp
    factories.cpp
    warehouse.cpp
    Logger.cpp
    orders.cpp
    delivery.cpp
    discounts.cpp
    shop_demo.cpp
    shop_serialization.cpp
    main.cpp
)

if (MSVC)
    target_compile_options(warehouse_orders PRIVATE /W4 /utf-8)
else()
    target_compile_options(warehouse_orders PRIVATE -Wall -Wextra -Wpedantic)
endif()
