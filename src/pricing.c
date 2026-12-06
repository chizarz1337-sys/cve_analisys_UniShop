#include "unishop/pricing.h"

#include <limits.h>
#include <string.h>

static int64_t add_saturated(int64_t left, int64_t right) {
    if (left > INT64_MAX - right) {
        return INT64_MAX;
    }
    return left + right;
}

static int64_t round_half_up(int64_t value, int64_t numerator, int64_t denominator) {
    int64_t product;

    if (value <= 0 || numerator <= 0 || denominator <= 0) {
        return 0;
    }
    if (value > INT64_MAX / numerator) {
        return INT64_MAX;
    }
    product = value * numerator;
    if (product > INT64_MAX - denominator / 2) {
        return INT64_MAX;
    }
    return (product + denominator / 2) / denominator;
}

int us_calculate_total(const us_cart_t *cart, const char *coupon, int vip,
                       int tax_basis_points, us_price_t *out) {
    int64_t subtotal;
    int64_t coupon_discount = 0;
    int64_t vip_discount = 0;
    int64_t discount;
    int64_t discounted;
    int64_t tax;
    int64_t shipping;
    int64_t total;

    if (!cart || !out || tax_basis_points < 0 || tax_basis_points > 10000) {
        return US_ERR_ARGUMENT;
    }

    subtotal = us_cart_subtotal(cart);
    if (subtotal < 0) {
        return US_ERR_RANGE;
    }

    if (coupon && strcmp(coupon, "SAVE10") == 0 && subtotal >= 10000) {
        coupon_discount = round_half_up(subtotal, 10, 100);
    } else if (coupon && strcmp(coupon, "FIXED5") == 0) {
        coupon_discount = subtotal < 500 ? subtotal : 500;
    }

    if (vip) {
        int64_t after_coupon = subtotal - coupon_discount;
        vip_discount = round_half_up(after_coupon, 5, 100);
    }

    discount = add_saturated(coupon_discount, vip_discount);
    if (discount > subtotal) {
        discount = subtotal;
    }
    discounted = subtotal - discount;
    tax = round_half_up(discounted, tax_basis_points, 10000);
    shipping = discounted >= 5000 ? 0 : 499;
    total = add_saturated(discounted, tax);
    total = add_saturated(total, shipping);

    out->subtotal = subtotal;
    out->discount = discount;
    out->tax = tax;
    out->shipping = shipping;
    out->total = total;
    return US_OK;
}