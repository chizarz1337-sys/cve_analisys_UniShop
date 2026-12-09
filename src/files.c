#include "unishop/files.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define US_FILE_PATH_MAX 1024U
#define US_COPY_BUFFER 4096U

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

static int valid_filename(const char *filename) {
    if (!filename || filename[0] == '\0') {
        return 0;
    }
    if (strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0) {
        return 0;
    }
    if (strchr(filename, '/') || strchr(filename, '\\')) {
        return 0;
    }
    return 1;
}

static int needs_formula_escape(const char *value) {
    const unsigned char *cursor = (const unsigned char *)value;

    while (*cursor == ' ' || *cursor == '\t' || *cursor == '\r') {
        ++cursor;
    }
    return *cursor == '=' || *cursor == '+' || *cursor == '-' || *cursor == '@';
}

static int needs_quotes(const char *value) {
    size_t i;

    for (i = 0; value[i] != '\0'; ++i) {
        if (value[i] == ',' || value[i] == '"' ||
            value[i] == '\n' || value[i] == '\r') {
            return 1;
        }
    }
    return 0;
}

static int write_csv_field(FILE *file, const char *value) {
    size_t i;
    int quote = needs_quotes(value);
    int formula = needs_formula_escape(value);

    if (quote && fputc('"', file) == EOF) {
        return -1;
    }
    if (formula && fputc('\'', file) == EOF) {
        return -1;
    }
    for (i = 0; value[i] != '\0'; ++i) {
        if (value[i] == '"' && fputc('"', file) == EOF) {
            return -1;
        }
        if (fputc(value[i], file) == EOF) {
            return -1;
        }
    }
    if (quote && fputc('"', file) == EOF) {
        return -1;
    }
    return 0;
}

int us_export_csv(const us_repository_t *repo, const char *directory, const char *filename) {
    char path[US_FILE_PATH_MAX];
    FILE *file;
    size_t i;
    int length;
    int written = 1;

    if (!repo || !directory || !filename || directory[0] == '\0' ||
        !valid_filename(filename)) {
        return US_ERR_ARGUMENT;
    }
    for (i = 0; i < repo->count; ++i) {
        if (!valid_product(&repo->products[i])) {
            return US_ERR_ARGUMENT;
        }
    }

    length = snprintf(path, sizeof(path), "%s/%s", directory, filename);
    if (length < 0 || (size_t)length >= sizeof(path)) {
        return US_ERR_ARGUMENT;
    }

    file = fopen(path, "wb");
    if (!file) {
        return US_ERR_IO;
    }
    if (fputs("sku,name,price_cents,stock\n", file) == EOF) {
        written = 0;
    }
    for (i = 0; written && i < repo->count; ++i) {
        written = write_csv_field(file, repo->products[i].sku) == 0 &&
                  fputc(',', file) != EOF &&
                  write_csv_field(file, repo->products[i].name) == 0 &&
                  fprintf(file, ",%lld,%d\n",
                          (long long)repo->products[i].price_cents,
                          repo->products[i].stock) >= 0;
    }
    if (written && fflush(file) != 0) {
        written = 0;
    }
    if (fclose(file) != 0) {
        written = 0;
    }
    if (!written) {
        (void)remove(path);
        return US_ERR_IO;
    }
    return US_OK;
}

int us_backup_file(const char *source, const char *destination) {
    char temporary[US_FILE_PATH_MAX];
    FILE *input;
    FILE *output;
    unsigned char buffer[US_COPY_BUFFER];
    size_t count;
    int length;
    int copied = 1;

    if (!source || !destination || source[0] == '\0' || destination[0] == '\0' ||
        strcmp(source, destination) == 0) {
        return US_ERR_ARGUMENT;
    }

    length = snprintf(temporary, sizeof(temporary), "%s.tmp", destination);
    if (length < 0 || (size_t)length >= sizeof(temporary)) {
        return US_ERR_ARGUMENT;
    }

    input = fopen(source, "rb");
    if (!input) {
        return US_ERR_IO;
    }
    output = fopen(temporary, "wb");
    if (!output) {
        fclose(input);
        return US_ERR_IO;
    }

    while ((count = fread(buffer, 1, sizeof(buffer), input)) > 0) {
        if (fwrite(buffer, 1, count, output) != count) {
            copied = 0;
            break;
        }
    }
    if (ferror(input)) {
        copied = 0;
    }
    if (fclose(input) != 0) {
        copied = 0;
    }
    if (fclose(output) != 0) {
        copied = 0;
    }
    if (!copied) {
        (void)remove(temporary);
        return US_ERR_IO;
    }
    if (rename(temporary, destination) != 0) {
        (void)remove(temporary);
        return US_ERR_IO;
    }
    return US_OK;
}

static int parse_i64_field(const char *text, int64_t *value) {
    char *end;
    long long parsed;

    errno = 0;
    parsed = strtoll(text, &end, 10);
    if (end == text || errno == ERANGE) {
        return -1;
    }
    while (*end != '\0' && isspace((unsigned char)*end)) {
        ++end;
    }
    if (*end != '\0') {
        return -1;
    }
    *value = (int64_t)parsed;
    return 0;
}

static int parse_int_field(const char *text, int *value) {
    char *end;
    long parsed;

    errno = 0;
    parsed = strtol(text, &end, 10);
    if (end == text || errno == ERANGE || parsed < 0 || parsed > INT_MAX) {
        return -1;
    }
    while (*end != '\0' && isspace((unsigned char)*end)) {
        ++end;
    }
    if (*end != '\0') {
        return -1;
    }
    *value = (int)parsed;
    return 0;
}

int us_parse_product_line(const uint8_t *data, size_t size, us_product_t *product) {
    char buffer[US_PARSE_LINE_MAX];
    char *sku;
    char *name;
    char *price_text;
    const char *stock_text;
    char *separator;
    int64_t price;
    int stock;

    if (!data || !product) {
        return US_ERR_ARGUMENT;
    }
    if (size == 0 || size >= sizeof(buffer) || memchr(data, 0, size) != NULL) {
        return US_ERR_FORMAT;
    }

    memcpy(buffer, data, size);
    buffer[size] = '\0';

    sku = buffer;
    separator = strchr(sku, ',');
    if (!separator) {
        return US_ERR_FORMAT;
    }
    *separator = '\0';
    name = separator + 1;

    separator = strchr(name, ',');
    if (!separator) {
        return US_ERR_FORMAT;
    }
    *separator = '\0';
    price_text = separator + 1;

    separator = strchr(price_text, ',');
    if (!separator) {
        return US_ERR_FORMAT;
    }
    *separator = '\0';
    stock_text = separator + 1;

    if (sku[0] == '\0' || name[0] == '\0' ||
        parse_i64_field(price_text, &price) != 0 ||
        parse_int_field(stock_text, &stock) != 0 ||
        price < 0) {
        return US_ERR_FORMAT;
    }
    if (us_product_init(product, sku, name, price, stock) != US_OK) {
        return US_ERR_FORMAT;
    }
    return US_OK;
}