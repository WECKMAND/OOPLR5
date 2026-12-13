#pragma once

#include "attributes.h"

struct OrderLineRequest {
    int product_id = 0;
    Quantity quantity;

    OrderLineRequest() = default;
    OrderLineRequest(int product_id_, Quantity quantity_)
        : product_id(product_id_), quantity(quantity_) {
    }
};
