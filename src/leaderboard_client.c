/* TCP client for the optional leaderboard server.
 * Command simulation and incident scoring remain local in the 0.51 series;
 * this module only manages the leaderboard session and score reporting. */
#define _POSIX_C_SOURCE 200809L
#include "leaderboard_client.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <poll.h>

static void seterr(char *e, size_t n, const char *s) {
    if (e && n)
        snprintf(e, n, "%s", s ? s : "network error");
}

void lb_client_init(LeaderboardClient *c) {
    memset(c, 0, sizeof(*c));
    c->fd = -1;
    c->port = LB_DEFAULT_PORT;
}
void lb_client_close(LeaderboardClient *c) {
    if (!c)
        return;
    if (c->fd >= 0)
        close(c->fd);
    int keep_port = c->port;
    char spec[96], user[LB_MAX_USERNAME + 1];
    snprintf(spec, sizeof(spec), "%s", c->server_spec);
    snprintf(user, sizeof(user), "%s", c->username);
    lb_client_init(c);
    c->port = keep_port;
    snprintf(c->server_spec, sizeof(c->server_spec), "%s", spec);
    snprintf(c->username, sizeof(c->username), "%s", user);
}

static int waitfd(int fd, short ev, int ms) {
    struct pollfd p = {fd, ev, 0};
    int r;
    do {
        r = poll(&p, 1, ms);
    } while (r < 0 && errno == EINTR);
    return r > 0 && (p.revents & (ev | POLLERR | POLLHUP));
}
/* Keep the UI responsive when a LAN leaderboard is unreachable. */
static int connect_timeout(const char *host, int port, int ms) {
    char ps[16];
    snprintf(ps, sizeof(ps), "%d", port);
    struct addrinfo hints, *res = NULL, *ai;
    memset(&hints, 0, sizeof(hints));
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_family = AF_UNSPEC;
    if (getaddrinfo(host, ps, &hints, &res) != 0)
        return -1;
    int fd = -1;
    for (ai = res; ai; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0)
            continue;
        int fl = fcntl(fd, F_GETFL, 0);
        fcntl(fd, F_SETFL, fl | O_NONBLOCK);
        int rc = connect(fd, ai->ai_addr, ai->ai_addrlen);
        if (rc == 0 || (errno == EINPROGRESS && waitfd(fd, POLLOUT, ms))) {
            int so = 0;
            socklen_t sl = sizeof(so);
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &so, &sl);
            if (so == 0) {
                fcntl(fd, F_SETFL, fl & ~O_NONBLOCK);
                break;
            }
        }
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    return fd;
}

static int sendall(int fd, const char *s) {
    size_t n = strlen(s), o = 0;
    while (o < n) {
        ssize_t w = send(fd, s + o, n - o, MSG_NOSIGNAL);
        if (w < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (w == 0)
            return -1;
        o += (size_t)w;
    }
    return 0;
}

static int recvline(int fd, char *out, size_t cap, int ms) {
    if (!out || cap < 2)
        return -1;
    size_t n = 0;
    while (n + 1 < cap) {
        if (!waitfd(fd, POLLIN, ms))
            return -1;
        char c;
        ssize_t r = recv(fd, &c, 1, 0);
        if (r <= 0)
            return -1;
        if (c == '\n') {
            out[n] = 0;
            return 0;
        }
        if (c != '\r')
            out[n++] = c;
        ms = 120;
    }
    out[n] = 0;
    return 0;
}

static void nonce_hex(char out[17]) {
    uint64_t n = lb_random_u64();
    snprintf(out, 17, "%016llx", (unsigned long long)n);
}
/* Join establishes a short-lived session token and negotiated key. */
int lb_client_join(LeaderboardClient *c,
                   const char *server,
                   const char *username,
                   int score,
                   int challenge,
                   int solved,
                   char *err,
                   size_t errcap) {
    if (!c || !server || !username) {
        seterr(err, errcap, "invalid join request");
        return -1;
    }
    if (!lb_username_valid(username)) {
        seterr(err, errcap, "username must be 1-20 letters, digits, '-' or '_'");
        return -1;
    }
    char host[64];
    int port;
    if (lb_parse_server(server, host, sizeof(host), &port) < 0) {
        seterr(err, errcap, "invalid server address (use host[:port])");
        return -1;
    }
    lb_client_close(c);
    int fd = connect_timeout(host, port, 700);
    if (fd < 0) {
        seterr(err, errcap, "unable to connect to leaderboard server");
        return -1;
    }
    char q[256];
    snprintf(q, sizeof(q), "JOIN %s %d %d %d\n", username, score, challenge, solved);
    if (sendall(fd, q) < 0) {
        close(fd);
        seterr(err, errcap, "failed to send join request");
        return -1;
    }
    char line[512];
    if (recvline(fd, line, sizeof(line), 700) < 0) {
        close(fd);
        seterr(err, errcap, "leaderboard server did not answer");
        return -1;
    }
    if (strncmp(line, "WELCOME ", 8) != 0) {
        close(fd);
        seterr(err, errcap, strncmp(line, "ERR ", 4) == 0 ? line + 4 : "join rejected");
        return -1;
    }
    char token[LB_TOKEN_HEX], salt[LB_SALT_HEX];
    int rank = 0, total = 0;
    if (sscanf(line + 8, "%64s %32s %d %d", token, salt, &rank, &total) != 4) {
        close(fd);
        seterr(err, errcap, "malformed server welcome");
        return -1;
    }
    c->fd = fd;
    c->joined = 1;
    c->port = port;
    c->rank = rank;
    c->total = total;
    snprintf(c->host, sizeof(c->host), "%s", host);
    snprintf(c->server_spec, sizeof(c->server_spec), "%s", server);
    snprintf(c->username, sizeof(c->username), "%s", username);
    snprintf(c->token_hex, sizeof(c->token_hex), "%s", token);
    snprintf(c->salt_hex, sizeof(c->salt_hex), "%s", salt);
    if (lb_derive_key(c->token_hex, c->salt_hex, c->key) < 0) {
        lb_client_close(c);
        seterr(err, errcap, "invalid session key from server");
        return -1;
    }
    seterr(err, errcap, "");
    return 0;
}

/* Progress reports are authenticated, then ranked by the remote server. */
int lb_client_update(
    LeaderboardClient *c, int score, int challenge, int solved, char *err, size_t errcap) {
    if (!c || !c->joined || c->fd < 0) {
        seterr(err, errcap, "not joined");
        return -1;
    }
    char nonce[17], plain[128], cipher[512], mac[65], q[768], line[256];
    nonce_hex(nonce);
    snprintf(plain, sizeof(plain), "score=%d;challenge=%d;solved=%d", score, challenge, solved);
    if (lb_encrypt_payload(c->key, nonce, plain, cipher, sizeof(cipher)) < 0) {
        seterr(err, errcap, "update encode failed");
        return -1;
    }
    lb_update_mac(c->key, nonce, cipher, mac);
    snprintf(q, sizeof(q), "UPDATE %s %s %s\n", nonce, cipher, mac);
    if (sendall(c->fd, q) < 0 || recvline(c->fd, line, sizeof(line), 400) < 0) {
        lb_client_close(c);
        seterr(err, errcap, "leaderboard connection lost");
        return -1;
    }
    if (sscanf(line, "ACK %d %d", &c->rank, &c->total) != 2) {
        seterr(err, errcap, strncmp(line, "ERR ", 4) == 0 ? line + 4 : "update rejected");
        return -1;
    }
    seterr(err, errcap, "");
    return 0;
}
int lb_client_fetch(LeaderboardClient *c, char *err, size_t errcap) {
    if (!c || !c->joined || c->fd < 0) {
        seterr(err, errcap, "not joined");
        return -1;
    }
    char nonce[17], mac[65], q[160], line[512];
    nonce_hex(nonce);
    lb_control_mac(c->key, "LIST", nonce, mac);
    snprintf(q, sizeof(q), "LIST %s %s\n", nonce, mac);
    if (sendall(c->fd, q) < 0 || recvline(c->fd, line, sizeof(line), 500) < 0) {
        lb_client_close(c);
        seterr(err, errcap, "leaderboard connection lost");
        return -1;
    }
    int count = 0;
    if (sscanf(line, "BOARD %d %d %d", &count, &c->rank, &c->total) != 3) {
        seterr(err, errcap, strncmp(line, "ERR ", 4) == 0 ? line + 4 : "bad leaderboard response");
        return -1;
    }
    c->row_count = 0;
    for (;;) {
        if (recvline(c->fd, line, sizeof(line), 350) < 0) {
            lb_client_close(c);
            seterr(err, errcap, "incomplete leaderboard response");
            return -1;
        }
        if (strcmp(line, "END") == 0)
            break;
        if (strncmp(line, "ROW ", 4) == 0 && c->row_count < LB_MAX_ROWS) {
            LeaderboardRow *r = &c->rows[c->row_count];
            char name[LB_MAX_USERNAME + 1];
            if (sscanf(line + 4,
                       "%d %20s %d %d %d %d",
                       &r->rank,
                       name,
                       &r->challenge,
                       &r->solved,
                       &r->score,
                       &r->connected) == 6) {
                snprintf(r->username, sizeof(r->username), "%s", name);
                c->row_count++;
            }
        }
    }
    seterr(err, errcap, "");
    return 0;
}

void lb_client_leave(LeaderboardClient *c) {
    if (!c || c->fd < 0) {
        if (c)
            lb_client_close(c);
        return;
    }
    if (c->joined) {
        char nonce[17], mac[65], q[160];
        nonce_hex(nonce);
        lb_control_mac(c->key, "LEAVE", nonce, mac);
        snprintf(q, sizeof(q), "LEAVE %s %s\n", nonce, mac);
        sendall(c->fd, q);
    }
    lb_client_close(c);
}

int lb_client_tick(LeaderboardClient *c) {
    if (!c || !c->joined || c->fd < 0)
        return 0;
    char b[64];
    ssize_t r = recv(c->fd, b, sizeof(b) - 1, MSG_PEEK | MSG_DONTWAIT);
    if (r == 0) {
        lb_client_close(c);
        return -1;
    }
    if (r > 0) {
        b[r] = 0;
        if (strncmp(b, "BYE", 3) == 0) {
            recv(c->fd, b, sizeof(b), MSG_DONTWAIT);
            lb_client_close(c);
            return -1;
        }
    }
    return 0;
}
