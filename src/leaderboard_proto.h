#ifndef LEADERBOARD_PROTO_H
#define LEADERBOARD_PROTO_H
#include <stddef.h>
#include <stdint.h>

#define LB_DEFAULT_PORT 4747
#define LB_TOKEN_BYTES 32
#define LB_SALT_BYTES 16
#define LB_HASH_BYTES 32
#define LB_TOKEN_HEX (LB_TOKEN_BYTES * 2 + 1)
#define LB_SALT_HEX (LB_SALT_BYTES * 2 + 1)
#define LB_HASH_HEX (LB_HASH_BYTES * 2 + 1)
#define LB_MAX_USERNAME 20
#define LB_MAX_ROWS 32

int lb_random_bytes(uint8_t *out, size_t n);
void lb_hex_encode(const uint8_t *in, size_t n, char *out, size_t outcap);
int lb_hex_decode(const char *hex, uint8_t *out, size_t outcap, size_t *outlen);
void lb_sha256(const uint8_t *data, size_t n, uint8_t out[32]);
void lb_hmac_sha256(
    const uint8_t *key, size_t keylen, const uint8_t *data, size_t n, uint8_t out[32]);
int lb_derive_key(const char *token_hex, const char *salt_hex, uint8_t out[32]);
int lb_encrypt_payload(
    const uint8_t key[32], const char *nonce_hex, const char *plain, char *cipher_hex, size_t cap);
int lb_decrypt_payload(
    const uint8_t key[32], const char *nonce_hex, const char *cipher_hex, char *plain, size_t cap);
void lb_update_mac(const uint8_t key[32],
                   const char *nonce_hex,
                   const char *cipher_hex,
                   char out_hex[65]);
void lb_control_mac(const uint8_t key[32],
                    const char *verb,
                    const char *nonce_hex,
                    char out_hex[65]);
int lb_secure_hex_equal(const char *a, const char *b);
int lb_parse_server(const char *spec, char *host, size_t hostcap, int *port);
int lb_username_valid(const char *s);
uint64_t lb_random_u64(void);

#endif
