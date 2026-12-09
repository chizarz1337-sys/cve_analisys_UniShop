#include "unishop/auth.h"

#include <ctype.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#define US_SALT_BYTES 16U
#define US_HASH_BYTES 32U
#ifndef US_KDF_ITERATIONS
#define US_KDF_ITERATIONS 10000U
#endif
#define US_RESET_TOKEN_BYTES 15U

typedef struct {
    uint32_t state[8];
    uint64_t bit_length;
    uint8_t data[64];
    size_t data_length;
} sha256_ctx;

static const uint32_t sha256_constants[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U,
    0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U,
    0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
    0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
    0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U,
    0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U,
    0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U,
    0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
    0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
};

static uint32_t rotr32(uint32_t value, unsigned shift) {
    return (value >> shift) | (value << (32U - shift));
}

static void sha256_transform(sha256_ctx *ctx, const uint8_t block[64]) {
    uint32_t words[64];
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
    uint32_t e;
    uint32_t f;
    uint32_t g;
    uint32_t h;
    size_t i;

    for (i = 0; i < 16; ++i) {
        words[i] = ((uint32_t)block[i * 4] << 24) |
                   ((uint32_t)block[i * 4 + 1] << 16) |
                   ((uint32_t)block[i * 4 + 2] << 8) |
                   (uint32_t)block[i * 4 + 3];
    }
    for (i = 16; i < 64; ++i) {
        uint32_t s0 = rotr32(words[i - 15], 7) ^ rotr32(words[i - 15], 18) ^
                      (words[i - 15] >> 3);
        uint32_t s1 = rotr32(words[i - 2], 17) ^ rotr32(words[i - 2], 19) ^
                      (words[i - 2] >> 10);
        words[i] = words[i - 16] + s0 + words[i - 7] + s1;
    }

    a = ctx->state[0];
    b = ctx->state[1];
    c = ctx->state[2];
    d = ctx->state[3];
    e = ctx->state[4];
    f = ctx->state[5];
    g = ctx->state[6];
    h = ctx->state[7];

    for (i = 0; i < 64; ++i) {
        uint32_t s1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        uint32_t choose = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + s1 + choose + sha256_constants[i] + words[i];
        uint32_t s0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = s0 + majority;

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
    ctx->state[5] += f;
    ctx->state[6] += g;
    ctx->state[7] += h;
}

static void sha256_init(sha256_ctx *ctx) {
    ctx->data_length = 0;
    ctx->bit_length = 0;
    ctx->state[0] = 0x6a09e667U;
    ctx->state[1] = 0xbb67ae85U;
    ctx->state[2] = 0x3c6ef372U;
    ctx->state[3] = 0xa54ff53aU;
    ctx->state[4] = 0x510e527fU;
    ctx->state[5] = 0x9b05688cU;
    ctx->state[6] = 0x1f83d9abU;
    ctx->state[7] = 0x5be0cd19U;
}

static void sha256_update(sha256_ctx *ctx, const uint8_t *data, size_t length) {
    size_t i;

    for (i = 0; i < length; ++i) {
        ctx->data[ctx->data_length++] = data[i];
        if (ctx->data_length == 64U) {
            sha256_transform(ctx, ctx->data);
            ctx->bit_length += 512U;
            ctx->data_length = 0;
        }
    }
}

static void sha256_final(sha256_ctx *ctx, uint8_t hash[32]) {
    size_t i;

    ctx->bit_length += (uint64_t)ctx->data_length * 8U;
    ctx->data[ctx->data_length++] = 0x80U;

    if (ctx->data_length > 56U) {
        while (ctx->data_length < 64U) {
            ctx->data[ctx->data_length++] = 0;
        }
        sha256_transform(ctx, ctx->data);
        ctx->data_length = 0;
    }
    while (ctx->data_length < 56U) {
        ctx->data[ctx->data_length++] = 0;
    }
    for (i = 0; i < 8U; ++i) {
        ctx->data[63U - i] = (uint8_t)(ctx->bit_length >> (i * 8U));
    }
    sha256_transform(ctx, ctx->data);

    for (i = 0; i < 8U; ++i) {
        hash[i * 4] = (uint8_t)(ctx->state[i] >> 24);
        hash[i * 4 + 1] = (uint8_t)(ctx->state[i] >> 16);
        hash[i * 4 + 2] = (uint8_t)(ctx->state[i] >> 8);
        hash[i * 4 + 3] = (uint8_t)ctx->state[i];
    }
}

static void sha256(const uint8_t *data, size_t length, uint8_t hash[32]) {
    sha256_ctx ctx;
    sha256_init(&ctx);
    sha256_update(&ctx, data, length);
    sha256_final(&ctx, hash);
}

static void hmac_sha256(const uint8_t *key, size_t key_length,
                        const uint8_t *data, size_t data_length,
                        uint8_t output[32]) {
    uint8_t key_block[64];
    uint8_t inner_hash[32];
    sha256_ctx ctx;
    size_t i;

    memset(key_block, 0, sizeof(key_block));
    if (key_length > sizeof(key_block)) {
        sha256(key, key_length, key_block);
    } else {
        memcpy(key_block, key, key_length);
    }

    for (i = 0; i < sizeof(key_block); ++i) {
        key_block[i] ^= 0x36U;
    }
    sha256_init(&ctx);
    sha256_update(&ctx, key_block, sizeof(key_block));
    sha256_update(&ctx, data, data_length);
    sha256_final(&ctx, inner_hash);

    for (i = 0; i < sizeof(key_block); ++i) {
        key_block[i] ^= 0x36U ^ 0x5cU;
    }
    sha256_init(&ctx);
    sha256_update(&ctx, key_block, sizeof(key_block));
    sha256_update(&ctx, inner_hash, sizeof(inner_hash));
    sha256_final(&ctx, output);
}

static void pbkdf2_sha256(const uint8_t *password, size_t password_length,
                          const uint8_t *salt, size_t salt_length,
                          uint32_t iterations, uint8_t output[32]) {
    uint8_t block[32];
    uint8_t accumulator[32];
    uint8_t salt_block[32];
    uint8_t counter[4] = {0, 0, 0, 1};
    uint32_t iteration;
    size_t i;

    memcpy(salt_block, salt, salt_length);
    memcpy(salt_block + salt_length, counter, sizeof(counter));
    hmac_sha256(password, password_length, salt_block, salt_length + sizeof(counter), block);
    memcpy(accumulator, block, sizeof(accumulator));

    for (iteration = 1; iteration < iterations; ++iteration) {
        hmac_sha256(password, password_length, block, sizeof(block), block);
        for (i = 0; i < sizeof(accumulator); ++i) {
            accumulator[i] ^= block[i];
        }
    }

    memcpy(output, accumulator, sizeof(accumulator));
}

static void bytes_to_hex(const uint8_t *input, size_t length, char *output) {
    static const char digits[] = "0123456789abcdef";
    size_t i;

    for (i = 0; i < length; ++i) {
        output[i * 2] = digits[input[i] >> 4];
        output[i * 2 + 1] = digits[input[i] & 0x0fU];
    }
    output[length * 2] = '\0';
}

static int hex_value(char character) {
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }
    return -1;
}

static int hex_to_bytes(const char *text, uint8_t *output, size_t output_length) {
    size_t i;

    if (!text || strlen(text) != output_length * 2) {
        return -1;
    }
    for (i = 0; i < output_length; ++i) {
        int high = hex_value(text[i * 2]);
        int low = hex_value(text[i * 2 + 1]);
        if (high < 0 || low < 0) {
            return -1;
        }
        output[i] = (uint8_t)((high << 4) | low);
    }
    return 0;
}

static int random_bytes(uint8_t *buffer, size_t length) {
    int descriptor = open("/dev/urandom", O_RDONLY);
    size_t offset = 0;

    if (descriptor < 0) {
        return -1;
    }
    while (offset < length) {
        ssize_t result = read(descriptor, buffer + offset, length - offset);
        if (result <= 0) {
            close(descriptor);
            return -1;
        }
        offset += (size_t)result;
    }
    close(descriptor);
    return 0;
}

static int derive_password(const char *password, const char *salt_hex, char output[65]) {
    uint8_t salt[US_SALT_BYTES];
    uint8_t digest[US_HASH_BYTES];

    if (hex_to_bytes(salt_hex, salt, sizeof(salt)) != 0) {
        return US_ERR_AUTH;
    }
    pbkdf2_sha256((const uint8_t *)password, strlen(password), salt, sizeof(salt),
                  US_KDF_ITERATIONS, digest);
    bytes_to_hex(digest, sizeof(digest), output);
    return US_OK;
}

static int normalize_username(const char *input, char output[US_USER_MAX]) {
    size_t length;
    size_t i;

    if (!input) {
        return US_ERR_ARGUMENT;
    }
    length = strlen(input);
    if (length == 0 || length >= US_USER_MAX) {
        return US_ERR_ARGUMENT;
    }
    for (i = 0; i < length; ++i) {
        output[i] = (char)tolower((unsigned char)input[i]);
    }
    output[length] = '\0';
    return US_OK;
}

static int password_is_valid(const char *password) {
    size_t length;
    size_t i;
    int has_letter = 0;
    int has_digit = 0;

    if (!password) {
        return 0;
    }
    length = strlen(password);
    if (length < 8U) {
        return 0;
    }
    for (i = 0; i < length; ++i) {
        unsigned char character = (unsigned char)password[i];
        if (isalpha(character)) {
            has_letter = 1;
        } else if (isdigit(character)) {
            has_digit = 1;
        }
    }
    return has_letter && has_digit;
}

static int constant_time_equal(const char *left, const char *right, size_t length) {
    unsigned char difference = 0;
    size_t i;

    for (i = 0; i < length; ++i) {
        difference |= (unsigned char)left[i] ^ (unsigned char)right[i];
    }
    return difference == 0;
}

static int constant_time_string_equal(const char *left, const char *right) {
    size_t left_length = strlen(left);
    size_t right_length = strlen(right);
    size_t length = left_length > right_length ? left_length : right_length;
    unsigned char difference = (left_length == right_length) ? (unsigned char)0U : (unsigned char)1U;
    size_t i;

    for (i = 0; i < length; ++i) {
        unsigned char left_character = i < left_length ? (unsigned char)left[i] : 0U;
        unsigned char right_character = i < right_length ? (unsigned char)right[i] : 0U;
        difference |= left_character ^ right_character;
    }
    return difference == 0;
}

static us_user_t *find_user(us_auth_t *auth, const char *username) {
    size_t i;

    for (i = 0; i < auth->count; ++i) {
        if (strcmp(auth->users[i].username, username) == 0) {
            return &auth->users[i];
        }
    }
    return NULL;
}

void us_auth_init(us_auth_t *auth) {
    if (auth) {
        memset(auth, 0, sizeof(*auth));
    }
}

int us_auth_register(us_auth_t *auth, const char *username, const char *password,
                     const char *email) {
    char normalized[US_USER_MAX];
    char salt_hex[US_SALT_BYTES * 2 + 1];
    char hash[65];
    uint8_t salt[US_SALT_BYTES];
    us_user_t *user;
    size_t email_length;

    if (!auth || !username || !password || !email || !password_is_valid(password)) {
        return US_ERR_ARGUMENT;
    }
    if (normalize_username(username, normalized) != US_OK) {
        return US_ERR_ARGUMENT;
    }
    email_length = strlen(email);
    if (email_length >= US_EMAIL_MAX) {
        return US_ERR_ARGUMENT;
    }
    if (auth->count >= US_USERS_MAX) {
        return US_ERR_RANGE;
    }
    if (find_user(auth, normalized)) {
        return US_ERR_STATE;
    }

    if (random_bytes(salt, sizeof(salt)) != 0) {
        return US_ERR_IO;
    }
    bytes_to_hex(salt, sizeof(salt), salt_hex);
    if (derive_password(password, salt_hex, hash) != US_OK) {
        return US_ERR_AUTH;
    }

    user = &auth->users[auth->count];
    memset(user, 0, sizeof(*user));
    memcpy(user->username, normalized, strlen(normalized) + 1);
    memcpy(user->salt, salt_hex, sizeof(salt_hex));
    memcpy(user->password_hash, hash, sizeof(hash));
    memcpy(user->email, email, email_length + 1);
    auth->count++;
    return US_OK;
}

int us_auth_login(us_auth_t *auth, const char *username, const char *password, time_t now) {
    char normalized[US_USER_MAX];
    char digest[65];
    us_user_t *user;

    if (!auth || !username || !password) {
        return US_ERR_ARGUMENT;
    }
    if (normalize_username(username, normalized) != US_OK) {
        return US_ERR_ARGUMENT;
    }

    user = find_user(auth, normalized);
    if (!user) {
        return US_ERR_AUTH;
    }
    if (user->locked_until != 0 && now < user->locked_until) {
        return US_ERR_AUTH;
    }
    if (derive_password(password, user->salt, digest) != US_OK) {
        return US_ERR_AUTH;
    }
    if (!constant_time_equal(digest, user->password_hash, 64)) {
        if (user->failed_attempts < UINT_MAX) {
            user->failed_attempts++;
        }
        if (user->failed_attempts >= 5U) {
            user->locked_until = now + 600;
        }
        return US_ERR_AUTH;
    }

    user->failed_attempts = 0;
    user->locked_until = 0;
    return US_OK;
}

int us_auth_issue_reset(us_auth_t *auth, const char *username, time_t now,
                        char *token, size_t token_size) {
    char normalized[US_USER_MAX];
    uint8_t raw[US_RESET_TOKEN_BYTES];
    us_user_t *user;
    size_t token_length;

    if (!auth || !username || !token || token_size < US_RESET_TOKEN_BYTES * 2U + 1U) {
        return US_ERR_ARGUMENT;
    }
    if (normalize_username(username, normalized) != US_OK) {
        return US_ERR_ARGUMENT;
    }

    user = find_user(auth, normalized);
    if (!user) {
        return US_ERR_NOT_FOUND;
    }
    if (random_bytes(raw, sizeof(raw)) != 0) {
        return US_ERR_IO;
    }

    bytes_to_hex(raw, sizeof(raw), user->reset_token);
    user->reset_expires = now + 900;
    token_length = strlen(user->reset_token);
    memcpy(token, user->reset_token, token_length + 1);
    return US_OK;
}

int us_auth_reset_password(us_auth_t *auth, const char *username, const char *token,
                           const char *new_password, time_t now) {
    char normalized[US_USER_MAX];
    char salt_hex[US_SALT_BYTES * 2 + 1];
    char hash[65];
    uint8_t salt[US_SALT_BYTES];
    us_user_t *user;

    if (!auth || !username || !token || !new_password || !password_is_valid(new_password)) {
        return US_ERR_ARGUMENT;
    }
    if (normalize_username(username, normalized) != US_OK) {
        return US_ERR_ARGUMENT;
    }

    user = find_user(auth, normalized);
    if (!user) {
        return US_ERR_AUTH;
    }
    if (user->reset_token[0] == '\0' || user->reset_expires == 0 ||
        now >= user->reset_expires) {
        return US_ERR_AUTH;
    }
    if (!constant_time_string_equal(user->reset_token, token)) {
        return US_ERR_AUTH;
    }

    if (random_bytes(salt, sizeof(salt)) != 0) {
        return US_ERR_IO;
    }
    bytes_to_hex(salt, sizeof(salt), salt_hex);
    if (derive_password(new_password, salt_hex, hash) != US_OK) {
        return US_ERR_AUTH;
    }

    memcpy(user->salt, salt_hex, sizeof(salt_hex));
    memcpy(user->password_hash, hash, sizeof(hash));
    user->reset_token[0] = '\0';
    user->reset_expires = 0;
    user->failed_attempts = 0;
    user->locked_until = 0;
    return US_OK;
}