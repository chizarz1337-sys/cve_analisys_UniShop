#include "unishop/product.h"

#include <ctype.h>
#include <limits.h>
#include <string.h>

static int normalize_sku(const char *input, char out[US_SKU_MAX]) {
    const unsigned char *start;
    const unsigned char *end;
    size_t length;
    size_t i;

    if (!input) {
        return US_ERR_ARGUMENT;
    }

    start = (const unsigned char *)input;
    while (*start != 0 && isspace(*start)) {
        ++start;
    }
    end = start + strlen((const char *)start);
    while (end > start && isspace(end[-1])) {
        --end;
    }

    length = (size_t)(end - start);
    if (length == 0 || length >= US_SKU_MAX) {
        return US_ERR_ARGUMENT;
    }

    for (i = 0; i < length; ++i) {
        out[i] = (char)toupper(start[i]);
    }
    out[length] = '\0';
    return US_OK;
}

int us_product_init(us_product_t *product, const char *sku, const char *name,
                    int64_t price_cents, int stock) {
    char normalized[US_SKU_MAX];
    size_t name_length;

    if (!product || !sku || !name || price_cents < 0 || stock < 0) {
        return US_ERR_ARGUMENT;
    }
    if (normalize_sku(sku, normalized) != US_OK) {
        return US_ERR_ARGUMENT;
    }

    name_length = strlen(name);
    if (name_length >= US_NAME_MAX) {
        return US_ERR_ARGUMENT;
    }

    memcpy(product->sku, normalized, strlen(normalized) + 1);
    memcpy(product->name, name, name_length + 1);
    product->price_cents = price_cents;
    product->stock = stock;
    return US_OK;
}

int us_product_reserve(us_product_t *product, int quantity) {
    if (!product || quantity < 0) {
        return US_ERR_ARGUMENT;
    }
    if (quantity > product->stock) {
        return US_ERR_STOCK;
    }
    product->stock -= quantity;
    return US_OK;
}

int us_product_release(us_product_t *product, int quantity) {
    if (!product || quantity < 0) {
        return US_ERR_ARGUMENT;
    }
    if (quantity > INT_MAX - product->stock) {
        return US_ERR_RANGE;
    }
    product->stock += quantity;
    return US_OK;
}