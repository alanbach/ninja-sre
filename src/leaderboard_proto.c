#define _POSIX_C_SOURCE 200809L
/* Shared 0.51 leaderboard protocol helpers (hashing, MACs, encoding).
 * This is a trusted-LAN protocol, not a replacement for TLS over the Internet. */
#include "leaderboard_proto.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

/* Compact SHA-256 implementation kept local so the leaderboard protocol does
   not add OpenSSL/libcrypto as a runtime dependency. */
typedef struct {
    uint32_t h[8];
    uint64_t bits;
    uint8_t buf[64];
    size_t used;
} Sha256;
static uint32_t rr(uint32_t x, unsigned n) {
    return (x >> n) | (x << (32 - n));
}

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void put32(uint8_t *p, uint32_t x) {
    p[0] = (uint8_t)(x >> 24);
    p[1] = (uint8_t)(x >> 16);
    p[2] = (uint8_t)(x >> 8);
    p[3] = (uint8_t)x;
}

static const uint32_t K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u,
    0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu,
    0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu,
    0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
    0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
    0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u,
    0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u,
    0xc67178f2u};
static void sh_init(Sha256 *s) {
    static const uint32_t h[8] = {0x6a09e667u,
                                  0xbb67ae85u,
                                  0x3c6ef372u,
                                  0xa54ff53au,
                                  0x510e527fu,
                                  0x9b05688cu,
                                  0x1f83d9abu,
                                  0x5be0cd19u};
    memcpy(s->h, h, sizeof(h));
    s->bits = 0;
    s->used = 0;
}

static void sh_block(Sha256 *s, const uint8_t b[64]) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
        w[i] = be32(b + i * 4);
    for (int i = 16; i < 64; i++) {
        uint32_t a = rr(w[i - 15], 7) ^ rr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t z = rr(w[i - 2], 17) ^ rr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + a + w[i - 7] + z;
    }
    uint32_t a = s->h[0], bb = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4], f = s->h[5],
             g = s->h[6], h = s->h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t s1 = rr(e, 6) ^ rr(e, 11) ^ rr(e, 25), ch = (e & f) ^ ((~e) & g),
                 t1 = h + s1 + ch + K[i] + w[i], s0 = rr(a, 2) ^ rr(a, 13) ^ rr(a, 22),
                 maj = (a & bb) ^ (a & c) ^ (bb & c), t2 = s0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = bb;
        bb = a;
        a = t1 + t2;
    }
    s->h[0] += a;
    s->h[1] += bb;
    s->h[2] += c;
    s->h[3] += d;
    s->h[4] += e;
    s->h[5] += f;
    s->h[6] += g;
    s->h[7] += h;
}

static void sh_update(Sha256 *s, const uint8_t *p, size_t n) {
    s->bits += (uint64_t)n * 8u;
    while (n) {
        size_t take = 64 - s->used;
        if (take > n)
            take = n;
        memcpy(s->buf + s->used, p, take);
        s->used += take;
        p += take;
        n -= take;
        if (s->used == 64) {
            sh_block(s, s->buf);
            s->used = 0;
        }
    }
}

static void sh_final(Sha256 *s, uint8_t out[32]) {
    uint64_t bits = s->bits;
    s->buf[s->used++] = 0x80;
    if (s->used > 56) {
        while (s->used < 64)
            s->buf[s->used++] = 0;
        sh_block(s, s->buf);
        s->used = 0;
    }
    while (s->used < 56)
        s->buf[s->used++] = 0;
    for (int i = 7; i >= 0; i--)
        s->buf[s->used++] = (uint8_t)(bits >> (i * 8));
    sh_block(s, s->buf);
    for (int i = 0; i < 8; i++)
        put32(out + i * 4, s->h[i]);
}

void lb_sha256(const uint8_t *data, size_t n, uint8_t out[32]) {
    Sha256 s;
    sh_init(&s);
    sh_update(&s, data, n);
    sh_final(&s, out);
}

void lb_hmac_sha256(
    const uint8_t *key, size_t keylen, const uint8_t *data, size_t n, uint8_t out[32]) {
    uint8_t k0[64] = {0}, inner[32], ipad[64], opad[64];
    if (keylen > 64)
        lb_sha256(key, keylen, k0);
    else
        memcpy(k0, key, keylen);
    for (int i = 0; i < 64; i++) {
        ipad[i] = (uint8_t)(k0[i] ^ 0x36);
        opad[i] = (uint8_t)(k0[i] ^ 0x5c);
    }
    Sha256 s;
    sh_init(&s);
    sh_update(&s, ipad, 64);
    sh_update(&s, data, n);
    sh_final(&s, inner);
    sh_init(&s);
    sh_update(&s, opad, 64);
    sh_update(&s, inner, 32);
    sh_final(&s, out);
}

int lb_random_bytes(uint8_t *out, size_t n) {
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd >= 0) {
        size_t off = 0;
        while (off < n) {
            ssize_t r = read(fd, out + off, n - off);
            if (r <= 0)
                break;
            off += (size_t)r;
        }
        close(fd);
        if (off == n)
            return 0;
    }
    uint64_t x = ((uint64_t)time(NULL) << 32) ^ (uintptr_t)out ^ (uint64_t)getpid();
    for (size_t i = 0; i < n; i++) {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        out[i] = (uint8_t)x;
    }
    return 0;
}

uint64_t lb_random_u64(void) {
    uint64_t x = 0;
    lb_random_bytes((uint8_t *)&x, sizeof(x));
    return x;
}

void lb_hex_encode(const uint8_t *in, size_t n, char *out, size_t cap) {
    static const char h[] = "0123456789abcdef";
    if (cap == 0)
        return;
    size_t max = (cap - 1) / 2;
    if (n > max)
        n = max;
    for (size_t i = 0; i < n; i++) {
        out[i * 2] = h[in[i] >> 4];
        out[i * 2 + 1] = h[in[i] & 15];
    }
    out[n * 2] = 0;
}

static int hv(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

int lb_hex_decode(const char *hex, uint8_t *out, size_t cap, size_t *outlen) {
    size_t n = strlen(hex);
    if (n & 1)
        return -1;
    size_t bytes = n / 2;
    if (bytes > cap)
        return -1;
    for (size_t i = 0; i < bytes; i++) {
        int a = hv(hex[i * 2]), b = hv(hex[i * 2 + 1]);
        if (a < 0 || b < 0)
            return -1;
        out[i] = (uint8_t)((a << 4) | b);
    }
    if (outlen)
        *outlen = bytes;
    return 0;
}
int lb_derive_key(const char *token_hex, const char *salt_hex, uint8_t out[32]) {
    uint8_t t[LB_TOKEN_BYTES], s[LB_SALT_BYTES], mix[LB_TOKEN_BYTES + LB_SALT_BYTES];
    size_t tn = 0, sn = 0;
    if (lb_hex_decode(token_hex, t, sizeof(t), &tn) < 0 || tn != LB_TOKEN_BYTES)
        return -1;
    if (lb_hex_decode(salt_hex, s, sizeof(s), &sn) < 0 || sn != LB_SALT_BYTES)
        return -1;
    memcpy(mix, t, tn);
    memcpy(mix + tn, s, sn);
    lb_sha256(mix, tn + sn, out);
    return 0;
}
static void stream_block(const uint8_t key[32], const char *nonce, uint32_t ctr, uint8_t out[32]) {
    uint8_t buf[32 + 32 + 4];
    size_t nn = strlen(nonce);
    if (nn > 32)
        nn = 32;
    memcpy(buf, key, 32);
    memset(buf + 32, 0, 32 + 4);
    memcpy(buf + 32, nonce, nn);
    buf[64] = (uint8_t)(ctr >> 24);
    buf[65] = (uint8_t)(ctr >> 16);
    buf[66] = (uint8_t)(ctr >> 8);
    buf[67] = (uint8_t)ctr;
    lb_sha256(buf, sizeof(buf), out);
}

int lb_encrypt_payload(
    const uint8_t key[32], const char *nonce, const char *plain, char *hex, size_t cap) {
    size_t n = strlen(plain);
    if (cap < n * 2 + 1)
        return -1;
    uint8_t *tmp = malloc(n ? n : 1);
    if (!tmp)
        return -1;
    uint8_t ks[32];
    for (size_t i = 0; i < n; i++) {
        if ((i % 32) == 0)
            stream_block(key, nonce, (uint32_t)(i / 32), ks);
        tmp[i] = (uint8_t)plain[i] ^ ks[i % 32];
    }
    lb_hex_encode(tmp, n, hex, cap);
    free(tmp);
    return 0;
}

int lb_decrypt_payload(
    const uint8_t key[32], const char *nonce, const char *hex, char *plain, size_t cap) {
    size_t hn = strlen(hex), n = hn / 2;
    if ((hn & 1) || n + 1 > cap)
        return -1;
    uint8_t *tmp = malloc(n ? n : 1);
    if (!tmp)
        return -1;
    size_t got = 0;
    if (lb_hex_decode(hex, tmp, n, &got) < 0) {
        free(tmp);
        return -1;
    }
    uint8_t ks[32];
    for (size_t i = 0; i < n; i++) {
        if ((i % 32) == 0)
            stream_block(key, nonce, (uint32_t)(i / 32), ks);
        plain[i] = (char)(tmp[i] ^ ks[i % 32]);
    }
    plain[n] = 0;
    free(tmp);
    return 0;
}

void lb_update_mac(const uint8_t key[32], const char *nonce, const char *cipher, char outhex[65]) {
    char buf[2048];
    snprintf(buf, sizeof(buf), "UPDATE:%s:%s", nonce, cipher);
    uint8_t out[32];
    lb_hmac_sha256(key, 32, (const uint8_t *)buf, strlen(buf), out);
    lb_hex_encode(out, 32, outhex, 65);
}

void lb_control_mac(const uint8_t key[32], const char *verb, const char *nonce, char outhex[65]) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s:%s", verb, nonce);
    uint8_t out[32];
    lb_hmac_sha256(key, 32, (const uint8_t *)buf, strlen(buf), out);
    lb_hex_encode(out, 32, outhex, 65);
}
int lb_secure_hex_equal(const char *a, const char *b) {
    size_t na = strlen(a), nb = strlen(b);
    unsigned diff = (unsigned)(na ^ nb);
    size_t n = na < nb ? na : nb;
    for (size_t i = 0; i < n; i++)
        diff |= (unsigned char)a[i] ^ (unsigned char)b[i];
    return diff == 0;
}

int lb_parse_server(const char *spec, char *host, size_t hostcap, int *port) {
    if (!spec || !*spec || !host || hostcap < 2 || !port)
        return -1;
    *port = LB_DEFAULT_PORT;
    if (spec[0] == '[') {
        const char *r = strchr(spec, ']');
        if (!r)
            return -1;
        size_t n = (size_t)(r - spec - 1);
        if (n == 0 || n >= hostcap)
            return -1;
        memcpy(host, spec + 1, n);
        host[n] = 0;
        if (r[1] == ':' && r[2]) {
            int p = atoi(r + 2);
            if (p < 1 || p > 65535)
                return -1;
            *port = p;
        } else if (r[1])
            return -1;
        return 0;
    }
    const char *c = strrchr(spec, ':');
    if (c && strchr(spec, ':') == c) {
        size_t n = (size_t)(c - spec);
        if (n == 0 || n >= hostcap)
            return -1;
        memcpy(host, spec, n);
        host[n] = 0;
        int p = atoi(c + 1);
        if (p < 1 || p > 65535)
            return -1;
        *port = p;
    } else {
        if (strlen(spec) >= hostcap)
            return -1;
        strcpy(host, spec);
    }
    return 0;
}

int lb_username_valid(const char *s) {
    if (!s)
        return 0;
    size_t n = strlen(s);
    if (n < 1 || n > LB_MAX_USERNAME)
        return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (!(isalnum(c) || c == '_' || c == '-'))
            return 0;
    }
    return 1;
}
