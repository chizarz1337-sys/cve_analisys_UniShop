#include "unishop/storage.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define US_STORAGE_MAGIC 0x554e4953U
#define US_STORAGE_VERSION 1U
#define US_STORAGE_PATH_MAX 1024U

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

static int write_u32(FILE *file, uint32_t value) {
    return fwrite(&value, sizeof(value), 1, file) == 1;
}

static int write_i32(FILE *file, int32_t value) {
    return fwrite(&value, sizeof(value), 1, file) == 1;
}

static int write_i64(FILE *file, int64_t value) {
    return fwrite(&value, sizeof(value), 1, file) == 1;
}

static int read_u32(FILE *file, uint32_t *value) {
    return fread(value, sizeof(*value), 1, file) == 1;
}

static int read_i32(FILE *file, int32_t *value) {
    return fread(value, sizeof(*value), 1, file) == 1;
}

static int read_i64(FILE *file, int64_t *value) {
    return fread(value, sizeof(*value), 1, file) == 1;
}

void us_repository_init(us_repository_t *repo) {
    if (repo) {
        memset(repo, 0, sizeof(*repo));
    }
}

int us_repository_put(us_repository_t *repo, const us_product_t *product) {
    us_product_t *existing;

    if (!repo || !valid_product(product)) {
        return US_ERR_ARGUMENT;
    }
    existing = us_repository_find(repo, product->sku);
    if (existing) {
        *existing = *product;
        return US_OK;
    }
    if (repo->count >= US_PRODUCTS_MAX) {
        return US_ERR_RANGE;
    }
    repo->products[repo->count++] = *product;
    return US_OK;
}

us_product_t *us_repository_find(us_repository_t *repo, const char *sku) {
    size_t i;

    if (!repo || !sku) {
        return NULL;
    }
    for (i = 0; i < repo->count; ++i) {
        if (strcmp(repo->products[i].sku, sku) == 0) {
            return &repo->products[i];
        }
    }
    return NULL;
}

size_t us_repository_search(const us_repository_t *repo, const char *text,
                            us_product_t *results, size_t capacity) {
    size_t i;
    size_t matched = 0;

    if (!repo || !text || (capacity > 0 && !results)) {
        return 0;
    }
    for (i = 0; i < repo->count; ++i) {
        if (strstr(repo->products[i].name, text)) {
            if (matched < capacity) {
                results[matched] = repo->products[i];
            }
            matched++;
        }
    }
    return matched > capacity ? capacity : matched;
}

int us_repository_save(const us_repository_t *repo, const char *path) {
    char temporary[US_STORAGE_PATH_MAX];
    FILE *file;
    size_t i;
    int written;
    int result;
    int length;

    if (!repo || !path || repo->count > US_PRODUCTS_MAX) {
        return US_ERR_ARGUMENT;
    }
    for (i = 0; i < repo->count; ++i) {
        if (!valid_product(&repo->products[i])) {
            return US_ERR_ARGUMENT;
        }
    }

    length = snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    if (length < 0 || (size_t)length >= sizeof(temporary)) {
        return US_ERR_ARGUMENT;
    }

    file = fopen(temporary, "wb");
    if (!file) {
        return US_ERR_IO;
    }

    written = write_u32(file, US_STORAGE_MAGIC) &&
              write_u32(file, US_STORAGE_VERSION) &&
              write_u32(file, (uint32_t)repo->count);

    for (i = 0; written && i < repo->count; ++i) {
        const us_product_t *product = &repo->products[i];
        size_t sku_length = strlen(product->sku);
        size_t name_length = strlen(product->name);

        written = write_u32(file, (uint32_t)sku_length) &&
                  write_u32(file, (uint32_t)name_length) &&
                  write_i64(file, product->price_cents) &&
                  write_i32(file, (int32_t)product->stock) &&
                  fwrite(product->sku, 1, sku_length, file) == sku_length &&
                  fwrite(product->name, 1, name_length, file) == name_length;
    }

    if (written) {
        written = fflush(file) == 0;
    }
    result = fclose(file);
    if (!written || result != 0) {
        (void)remove(temporary);
        return US_ERR_IO;
    }
    if (rename(temporary, path) != 0) {
        (void)remove(temporary);
        return US_ERR_IO;
    }
    return US_OK;
}

int us_repository_load(us_repository_t *repo, const char *path) {
    FILE *file;
    us_repository_t loaded;
    uint32_t magic;
    uint32_t version;
    uint32_t count;
    uint32_t i;
    int valid = 1;

    if (!repo || !path) {
        return US_ERR_ARGUMENT;
    }

    file = fopen(path, "rb");
    if (!file) {
        return US_ERR_IO;
    }

    if (!read_u32(file, &magic) || !read_u32(file, &version) ||
        !read_u32(file, &count) || magic != US_STORAGE_MAGIC ||
        version != US_STORAGE_VERSION || count > US_PRODUCTS_MAX) {
        fclose(file);
        return US_ERR_FORMAT;
    }

    us_repository_init(&loaded);
    for (i = 0; valid && i < count; ++i) {
        uint32_t sku_length;
        uint32_t name_length;
        int64_t price;
        int32_t stock;
        char sku[US_SKU_MAX];
        char name[US_NAME_MAX];

        if (!read_u32(file, &sku_length) || !read_u32(file, &name_length) ||
            !read_i64(file, &price) || !read_i32(file, &stock) ||
            sku_length == 0 || sku_length >= US_SKU_MAX ||
            name_length >= US_NAME_MAX || price < 0 || stock < 0) {
            valid = 0;
            break;
        }
        if (fread(sku, 1, sku_length, file) != sku_length ||
            fread(name, 1, name_length, file) != name_length) {
            valid = 0;
            break;
        }
        sku[sku_length] = '\0';
        name[name_length] = '\0';
        if (us_product_init(&loaded.products[i], sku, name, price, stock) != US_OK) {
            valid = 0;
            break;
        }
        loaded.count++;
    }

    if (fclose(file) != 0) {
        valid = 0;
    }
    if (!valid) {
        return US_ERR_FORMAT;
    }

    *repo = loaded;
    return US_OK;
}