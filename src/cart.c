#include "unishop/cart.h"

#include <limits.h>
#include <string.h>

static size_t bounded_length(const char *text, size_t limit) {
    size_t length = 0;
    if (!text) {
        return limit;
    }
    while (length < limit && text[length] != '\0') {
        ++length;
    }
    return length;
}

static int valid_product(const us_product_t *product) {
    size_t sku_length;
    size_t name_length;

    if (!product) {
        return 0;
    }
    sku_length = bounded_length(product->sku, US_SKU_MAX);
    name_length = bounded_length(product->name, US_NAME_MAX);
    return sku_length > 0 && sku_length < US_SKU_MAX &&
           name_length < US_NAME_MAX &&
           product->price_cents >= 0 && product->stock >= 0;
}

void us_cart_init(us_cart_t *cart) {
    if (cart) {
        memset(cart, 0, sizeof(*cart));
    }
}

int us_cart_add(us_cart_t *cart, us_product_t *product, int quantity) {
    size_t i;

    if (!cart || !product || quantity < 0 || !valid_product(product)) {
        return US_ERR_ARGUMENT;
    }

    for (i = 0; i < cart->count; ++i) {
        if (strcmp(cart->lines[i].product->sku, product->sku) == 0) {
            if (quantity > INT_MAX - cart->lines[i].quantity) {
                return US_ERR_RANGE;
            }
            cart->lines[i].quantity += quantity;
            return US_OK;
        }
    }

    if (cart->count >= US_CART_MAX) {
        return US_ERR_RANGE;
    }

    cart->lines[cart->count].product = product;
    cart->lines[cart->count].quantity = quantity;
    cart->count++;
    return US_OK;
}

int us_cart_remove(us_cart_t *cart, const char *sku) {
    size_t i;

    if (!cart || !sku || sku[0] == '\0') {
        return US_ERR_ARGUMENT;
    }

    for (i = 0; i < cart->count; ++i) {
        if (strcmp(cart->lines[i].product->sku, sku) == 0) {
            if (i + 1 < cart->count) {
                memmove(&cart->lines[i], &cart->lines[i + 1],
                        (cart->count - i - 1) * sizeof(cart->lines[0]));
            }
            cart->count--;
            memset(&cart->lines[cart->count], 0, sizeof(cart->lines[0]));
            return US_OK;
        }
    }

    return US_OK;
}

int64_t us_cart_subtotal(const us_cart_t *cart) {
    int64_t total = 0;
    size_t i;

    if (!cart) {
        return 0;
    }

    for (i = 0; i < cart->count; ++i) {
        const us_cart_line_t *line = &cart->lines[i];
        int64_t item;

        if (!line->product || line->quantity < 0 || line->product->price_cents < 0) {
            continue;
        }
        if (line->quantity != 0 &&
            line->product->price_cents > INT64_MAX / line->quantity) {
            return INT64_MAX;
        }
        item = line->product->price_cents * (int64_t)line->quantity;
        if (total > INT64_MAX - item) {
            return INT64_MAX;
        }
        total += item;
    }

    return total;
}

void us_cart_clear(us_cart_t *cart) {
    if (cart) {
        memset(cart, 0, sizeof(*cart));
    }
}