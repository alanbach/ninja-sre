/* Ephemeral LAN leaderboard. No persistent database or custom YAML campaigns
 * are used in 0.51; the scenario-serving engine is introduced in 0.60. */
#define _POSIX_C_SOURCE 200809L
#include "leaderboard_proto.h"
#include "term_font.h"
#include "sdl2_min.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define W 1280
#define H 720
#define MAX_CLIENTS 32
#define MAX_PLAYERS 32
#define MAX_EVENTS 10
#define C_BG 0xFF071019u
#define C_PANEL 0xFF0B1722u
#define C_PANEL2 0xFF111F2Du
#define C_EDGE 0xFF20D6E8u
#define C_CYAN 0xFF62D6D6u
#define C_GREEN 0xFF71D36Du
#define C_AMBER 0xFFF0B95Bu
#define C_RED 0xFFEB5C55u
#define C_PURPLE 0xFF9D78C8u
#define C_TEXT 0xFFE6EBF0u
#define C_DIM 0xFFA4AFBAu
#define C_BLACK 0xFF02070Bu

/* Each player keeps ranking state and credentials until the server exits. */
typedef struct {
    int used, connected, fd;
    char username[LB_MAX_USERNAME + 1];
    char token[LB_TOKEN_HEX], salt[LB_SALT_HEX];
    uint8_t key[32];
    int score, challenge, solved;
    unsigned long join_seq;
    time_t last_update;
} Player;
typedef struct {
    int fd, player, used;
    char buf[2048];
    size_t have;
} Client;
typedef struct {
    char text[128];
} EventLine;
typedef struct {
    int listen_fd, port;
    char bind_addr[64];
    Player p[MAX_PLAYERS];
    Client c[MAX_CLIENTS];
    EventLine events[MAX_EVENTS];
    int event_count;
    unsigned long seq, updates;
    time_t started;
} Server;

static void frect(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > W)
        w = W - x;
    if (y + h > H)
        h = H - y;
    if (w <= 0 || h <= 0)
        return;
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++)
            fb[yy * W + xx] = c;
}

static void border(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    frect(fb, x, y, w, 2, c);
    frect(fb, x, y + h - 2, w, 2, c);
    frect(fb, x, y, 2, h, c);
    frect(fb, x + w - 2, y, 2, h, c);
}

static void text(uint32_t *fb, int x, int y, const char *s, uint32_t c) {
    term_draw_text(fb, W, H, x, y, s, c);
}

static void trophy(uint32_t *fb, int x, int y, uint32_t c) {
    frect(fb, x + 4, y, 14, 4, c);
    frect(fb, x + 2, y + 3, 18, 6, c);
    frect(fb, x, y + 4, 4, 7, c);
    frect(fb, x + 18, y + 4, 4, 7, c);
    frect(fb, x + 6, y + 9, 10, 5, c);
    frect(fb, x + 9, y + 14, 4, 5, c);
    frect(fb, x + 5, y + 19, 12, 3, c);
}

static int write_ppm(const char *path, uint32_t *fb) {
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; i++) {
        unsigned char rgb[3] = {
            (unsigned char)(fb[i] >> 16), (unsigned char)(fb[i] >> 8), (unsigned char)fb[i]};
        fwrite(rgb, 1, 3, f);
    }
    return fclose(f);
}

static void add_event(Server *s, const char *msg) {
    if (s->event_count < MAX_EVENTS)
        s->event_count++;
    for (int i = s->event_count - 1; i > 0; i--)
        s->events[i] = s->events[i - 1];
    snprintf(s->events[0].text, sizeof(s->events[0].text), "%s", msg);
}

static int cmp_player(const void *aa, const void *bb, void *ctx) {
    Server *s = ctx;
    int a = *(const int *)aa, b = *(const int *)bb;
    const Player *x = &s->p[a], *y = &s->p[b];
    if (x->score != y->score)
        return y->score - x->score;
    if (x->solved != y->solved)
        return y->solved - x->solved;
    if (x->challenge != y->challenge)
        return y->challenge - x->challenge;
    return x->join_seq < y->join_seq ? -1 : (x->join_seq > y->join_seq);
}

/* Stable ranking: score, then solved count, then progress, then join order. */
static int sorted(Server *s, int out[MAX_PLAYERS]) {
    int n = 0;
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (s->p[i].used)
            out[n++] = i; /* tiny n: stable insertion sort */
    for (int i = 1; i < n; i++) {
        int v = out[i], j = i - 1;
        while (j >= 0) {
            int a = v, b = out[j];
            int c = cmp_player(&a, &b, s);
            if (c >= 0)
                break;
            out[j + 1] = out[j];
            j--;
        }
        out[j + 1] = v;
    }
    return n;
}

static int rank_of(Server *s, int pi) {
    int idx[MAX_PLAYERS], n = sorted(s, idx);
    for (int i = 0; i < n; i++)
        if (idx[i] == pi)
            return i + 1;
    return 0;
}

static int players_total(Server *s) {
    int n = 0;
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (s->p[i].used)
            n++;
    return n;
}

static int connected_total(Server *s) {
    int n = 0;
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (s->p[i].used && s->p[i].connected)
            n++;
    return n;
}

static int sendall(int fd, const char *p) {
    size_t n = strlen(p), o = 0;
    while (o < n) {
        ssize_t w = send(fd, p + o, n - o, MSG_NOSIGNAL);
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

static void close_client(Server *s, int ci) {
    Client *c = &s->c[ci];
    if (!c->used)
        return;
    if (c->player >= 0 && c->player < MAX_PLAYERS && s->p[c->player].used) {
        s->p[c->player].connected = 0;
        s->p[c->player].fd = -1;
    }
    if (c->fd >= 0)
        close(c->fd);
    memset(c, 0, sizeof(*c));
    c->fd = -1;
    c->player = -1;
}

static int find_player(Server *s, const char *u) {
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (s->p[i].used && !strcmp(s->p[i].username, u))
            return i;
    return -1;
}

static int alloc_player(Server *s) {
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (!s->p[i].used)
            return i;
    return -1;
}

static int alloc_client(Server *s) {
    for (int i = 0; i < MAX_CLIENTS; i++)
        if (!s->c[i].used)
            return i;
    return -1;
}

static void new_credentials(Player *p) {
    uint8_t t[LB_TOKEN_BYTES], sa[LB_SALT_BYTES];
    lb_random_bytes(t, sizeof(t));
    lb_random_bytes(sa, sizeof(sa));
    lb_hex_encode(t, sizeof(t), p->token, sizeof(p->token));
    lb_hex_encode(sa, sizeof(sa), p->salt, sizeof(p->salt));
    lb_derive_key(p->token, p->salt, p->key);
}

static int sane_state(int score, int ch, int solved) {
    return score >= 0 && score <= 9999999 && ch >= 1 && ch <= 56 && solved >= 0 && solved <= 56;
}
static void handle_join(Server *s, int ci, char *args) {
    char user[LB_MAX_USERNAME + 1];
    int score, ch, solved;
    if (sscanf(args, "%20s %d %d %d", user, &score, &ch, &solved) != 4 ||
        !lb_username_valid(user) || !sane_state(score, ch, solved)) {
        sendall(s->c[ci].fd, "ERR invalid join request\n");
        return;
    }
    int pi = find_player(s, user);
    if (pi >= 0 && s->p[pi].connected) {
        sendall(s->c[ci].fd, "ERR username already joined\n");
        return;
    }
    if (pi < 0)
        pi = alloc_player(s);
    if (pi < 0) {
        sendall(s->c[ci].fd, "ERR leaderboard full\n");
        return;
    }
    Player *p = &s->p[pi];
    if (!p->used) {
        memset(p, 0, sizeof(*p));
        p->used = 1;
        p->join_seq = ++s->seq;
        snprintf(p->username, sizeof(p->username), "%s", user);
    }
    p->score = score;
    p->challenge = ch;
    p->solved = solved;
    p->connected = 1;
    p->fd = s->c[ci].fd;
    p->last_update = time(NULL);
    new_credentials(p);
    s->c[ci].player = pi;
    char out[256];
    snprintf(out,
                 sizeof(out),
                 "WELCOME %s %s %d %d\n",
                 p->token,
                 p->salt,
                 rank_of(s, pi),
                 players_total(s));
    sendall(s->c[ci].fd, out);
    char ev[128];
    snprintf(ev,
             sizeof(ev), "%s JOINED  CH %d/56  SCORE %d",
             p->username,
             p->challenge,
             p->score);
    add_event(s, ev);
}

static int auth_control(Player *p, const char *verb, const char *nonce, const char *mac) {
    char want[65];
    lb_control_mac(p->key, verb, nonce, want);
    return lb_secure_hex_equal(want, mac);
}
/* Validate the authenticated progress update before changing the ranking. */
static void handle_update(Server *s, int ci, char *args) {
    int pi = s->c[ci].player;
    if (pi < 0) {
        sendall(s->c[ci].fd, "ERR join first\n");
        return;
    }
    Player *p = &s->p[pi];
    char nonce[32], cipher[1024], mac[80];
    if (sscanf(args, "%31s %1023s %79s", nonce, cipher, mac) != 3) {
        sendall(s->c[ci].fd, "ERR malformed update\n");
        return;
    }
    char want[65];
    lb_update_mac(p->key, nonce, cipher, want);
    if (!lb_secure_hex_equal(want, mac)) {
        sendall(s->c[ci].fd, "ERR authentication failed\n");
        return;
    }
    char plain[256];
    if (lb_decrypt_payload(p->key, nonce, cipher, plain, sizeof(plain)) < 0) {
        sendall(s->c[ci].fd, "ERR decode failed\n");
        return;
    }
    int score = 0, ch = 0, solved = 0;
    if (sscanf(plain, "score=%d;challenge=%d;solved=%d", &score, &ch, &solved) != 3 ||
        !sane_state(score, ch, solved)) {
        sendall(s->c[ci].fd, "ERR invalid progress\n");
        return;
    }
    p->score = score;
    p->challenge = ch;
    p->solved = solved;
    p->last_update = time(NULL);
    s->updates++;
    char out[96];
    snprintf(out, sizeof(out), "ACK %d %d\n", rank_of(s, pi), players_total(s));
    sendall(s->c[ci].fd, out);
    char ev[128];
    snprintf(ev, sizeof(ev), "UPDATE: %s  CH %d/56  SCORE %d", p->username, p->challenge, p->score);
    add_event(s, ev);
}

static void handle_list(Server *s, int ci, char *args) {
    int pi = s->c[ci].player;
    if (pi < 0) {
        sendall(s->c[ci].fd, "ERR join first\n");
        return;
    }
    Player *p = &s->p[pi];
    char nonce[32], mac[80];
    if (sscanf(args, "%31s %79s", nonce, mac) != 2 || !auth_control(p, "LIST", nonce, mac)) {
        sendall(s->c[ci].fd, "ERR authentication failed\n");
        return;
    }
    int idx[MAX_PLAYERS], n = sorted(s, idx);
    char out[256];
    snprintf(out, sizeof(out), "BOARD %d %d %d\n", n, rank_of(s, pi), n);
    sendall(s->c[ci].fd, out);
    for (int i = 0; i < n; i++) {
        Player *q = &s->p[idx[i]];
        snprintf(out,
                 sizeof(out),
                 "ROW %d %s %d %d %d %d\n",
                 i + 1,
                 q->username,
                 q->challenge,
                 q->solved,
                 q->score,
                 q->connected);
        sendall(s->c[ci].fd, out);
    }
    sendall(s->c[ci].fd, "END\n");
}

static void handle_leave(Server *s, int ci, char *args) {
    int pi = s->c[ci].player;
    if (pi < 0) {
        close_client(s, ci);
        return;
    }
    Player *p = &s->p[pi];
    char nonce[32], mac[80];
    if (sscanf(args, "%31s %79s", nonce, mac) == 2 && auth_control(p, "LEAVE", nonce, mac)) {
        char ev[128];
        snprintf(ev, sizeof(ev), "%s LEFT", p->username);
        add_event(s, ev);
        sendall(s->c[ci].fd, "BYE\n");
    }
    close_client(s, ci);
}
/* Dispatch only the protocol's supported verbs; no client data is executed. */
static void handle_line(Server *s, int ci, char *line) {
    if (!strncmp(line, "JOIN ", 5))
        handle_join(s, ci, line + 5);
    else if (!strncmp(line, "UPDATE ", 7))
        handle_update(s, ci, line + 7);
    else if (!strncmp(line, "LIST ", 5))
        handle_list(s, ci, line + 5);
    else if (!strncmp(line, "LEAVE ", 6))
        handle_leave(s, ci, line + 6);
    else
        sendall(s->c[ci].fd, "ERR unknown command\n");
}

static int make_listener(const char *bindaddr, int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    if (!bindaddr || !strcmp(bindaddr, "0.0.0.0"))
        a.sin_addr.s_addr = INADDR_ANY;
    else if (inet_pton(AF_INET, bindaddr, &a.sin_addr) != 1) {
        close(fd);
        return -1;
    }
    if (bind(fd, (struct sockaddr *)&a, sizeof(a)) < 0 || listen(fd, 32) < 0) {
        close(fd);
        return -1;
    }
    int fl = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    return fd;
}
static void server_tick(Server *s) {
    for (;;) {
        struct sockaddr_in a;
        socklen_t al = sizeof(a);
        int fd = accept(s->listen_fd, (struct sockaddr *)&a, &al);
        if (fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            else
                break;
        }
        int ci = alloc_client(s);
        if (ci < 0) {
            sendall(fd, "ERR server full\n");
            close(fd);
            continue;
        }
        int fl = fcntl(fd, F_GETFL, 0);
        fcntl(fd, F_SETFL, fl | O_NONBLOCK);
        Client *c = &s->c[ci];
        memset(c, 0, sizeof(*c));
        c->used = 1;
        c->fd = fd;
        c->player = -1;
    }
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Client *c = &s->c[i];
        if (!c->used)
            continue;
        for (;;) {
            char tmp[512];
            ssize_t n = recv(c->fd, tmp, sizeof(tmp), MSG_DONTWAIT);
            if (n == 0) {
                close_client(s, i);
                break;
            }
            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK)
                    break;
                if (errno == EINTR)
                    continue;
                close_client(s, i);
                break;
            }
            for (ssize_t k = 0; k < n; k++) {
                char ch = tmp[k];
                if (ch == '\n') {
                    c->buf[c->have] = 0;
                    handle_line(s, i, c->buf);
                    c->have = 0;
                    if (!c->used)
                        break;
                } else if (ch != '\r' && c->have + 1 < sizeof(c->buf))
                    c->buf[c->have++] = ch;
            }
            if (!c->used)
                break;
        }
    }
}

static void shutdown_clients(Server *s) {
    for (int i = 0; i < MAX_CLIENTS; i++)
        if (s->c[i].used) {
            sendall(s->c[i].fd, "BYE SERVER_EXIT\n");
            close_client(s, i);
        }
}

static void progress_bar(uint32_t *fb, int x, int y, int w, int solved) {
    frect(fb, x, y, w, 12, C_BLACK);
    border(fb, x, y, w, 12, 0xFF35506Au);
    int inner = w - 4, fill = (inner * solved) /56;
    if (fill > 0)
        frect(fb, x + 2, y + 2, fill, 8, C_AMBER);
}

static void render(Server *s, uint32_t *fb) {
    for (int i = 0; i < W * H; i++)
        fb[i] = C_BG;
    frect(fb, 0, 0, W, 50, 0xFF101C28u);
    border(fb, 8, 8, W - 16, H - 16, C_EDGE);
    text(fb, 26, 18, "NINJA SRE", C_TEXT);
    text(fb, 136, 18,"LEADERBOARD SERVER", C_AMBER);
    text(fb,
         870,
         18,"SESSION BOARD // NO PERSISTENT DATABASE",
         C_DIM);
    int idx[MAX_PLAYERS], n = sorted(s, idx);
    char b[128];
    snprintf(b,
             sizeof(b),"GLOBAL LEADERBOARD // LIVE PLAYERS    %d CONNECTED",
             connected_total(s));
    text(fb, 30, 72, b, C_CYAN);
    border(fb, 22, 62, 886, 468, C_EDGE);
    frect(fb, 34, 108, 860, 30, C_PANEL2);
    text(fb, 52, 115, "RANK", C_DIM);
    text(fb, 150, 115, "PLAYER", C_DIM);
    text(fb, 340, 115, "PROGRESS", C_DIM);
    text(fb, 650, 115, "SCORE", C_DIM);
    text(fb, 770, 115, "STATE", C_DIM);
    int rows = n < 10 ? n : 10;
    for (int r = 0; r < rows; r++) {
        Player *p = &s->p[idx[r]];
        int y = 145 + r * 36;
        frect(fb, 34, y, 860, 34, (r & 1) ? 0xFF0B1620u : 0xFF0E1B27u);
        if (r == 0)
            frect(fb, 34, y, 860, 34, 0xFF2A2115u);
        if (r == 0)
            trophy(fb, 48, y + 5, C_AMBER);
        snprintf(b, sizeof(b), "%d", r + 1);
        text(fb, 86, y + 8, b, r == 0 ? C_AMBER : C_TEXT);
        text(fb, 150, y + 8, p->username, r == 0 ? C_AMBER : C_TEXT);
        snprintf(
            b, sizeof(b),"CH %d/56", p->challenge);
        text(fb, 340, y + 8, b, C_TEXT);
        progress_bar(
            fb, 440, y + 10, 130, p->solved);
        snprintf(b, sizeof(b), "%d", p->score);
        text(fb, 650, y + 8, b, C_AMBER);
        text(fb, 770, y + 8, p->connected ? "ONLINE" : "LEFT", p->connected ? C_GREEN : C_DIM);
    }
    border(fb, 926, 62, 332, 236, C_EDGE);
    text(fb, 946, 78, "SERVER STATUS", C_CYAN);
    snprintf(b, sizeof(b), "LISTEN  %s:%d", s->bind_addr, s->port);
    text(fb, 946, 112, b, C_TEXT);
    snprintf(b, sizeof(b), "PLAYERS %d", players_total(s));
    text(fb, 946, 140, b, C_TEXT);
    snprintf(b, sizeof(b), "ONLINE  %d", connected_total(s));
    text(fb, 946, 168, b, C_GREEN);
    snprintf(b, sizeof(b), "UPDATES %lu", s->updates);
    text(fb, 946, 196, b, C_TEXT);
    time_t now = time(NULL);
    long up = (long)(now - s->started);
    snprintf(b, sizeof(b), "UPTIME  %02ld:%02ld:%02ld", up / 3600, (up / 60) % 60, up % 60);
    text(fb, 946, 224, b, C_TEXT);
    text(fb, 946, 258, "EXITING RESETS THE BOARD", C_AMBER);
    text(fb, 946, 278, "AND DISCONNECTS CLIENTS", C_DIM);
    border(fb, 926, 316, 332, 214, C_EDGE);
    text(fb, 946, 332, "CONNECTED PLAYERS", C_CYAN);
    int yy = 364, shown = 0;
    for (int i = 0; i < n && shown < 7; i++) {
        Player *p = &s->p[idx[i]];
        if (!p->connected)
            continue;
        frect(fb, 946, yy + 5, 7, 7, C_GREEN);
        text(fb, 966, yy, p->username, C_TEXT);
        snprintf(
            b, sizeof(b),"CH %d/56", p->challenge);
        text(fb, 1110, yy, b, C_DIM);
        yy += 22;
        shown++;
    }
    if (shown == 0)
        text(fb, 946, 364, "NO CLIENTS CONNECTED", C_DIM);
    border(fb, 22, 548, 1236, 146, C_EDGE);
    text(fb, 40, 564, "RECENT EVENTS", C_CYAN);
    text(fb, 930, 564, "ESC/Q QUIT | R CLEAR EVENTS", C_DIM);
    for (int i = 0; i < s->event_count && i < 5; i++)
        text(fb, 48, 594 + i * 20, s->events[i].text, i == 0 ? C_GREEN : C_TEXT);
}

static void sample(Server *s) {
    const char *names[] = {"ninja-ops",
                           "cloudtech",
                           "sretry",
                           "nightpager",
                           "devops",
                           "packetcat",
                           "linuxlori",
                           "tuxtrek",
                           "incident_iva",
                           "rootcause_ray"};
    int ch[] = {56, 54, 51, 37, 36, 34, 28, 22, 16, 12};
    int sc[] = {61200, 58800, 55200, 38400, 37200, 35100, 28800, 22400, 16100, 11800};
    for (int i = 0; i < 10; i++) {
        Player *p = &s->p[i];
        p->used = 1;
        p->connected = i < 8;
        p->fd = -1;
        snprintf(p->username, sizeof(p->username), "%s", names[i]);
        p->challenge = ch[i];
        p->solved = ch[i];
        p->score = sc[i];
        p->join_seq = i + 1;
        p->last_update = time(NULL) - i * 180;
    }
    s->seq = 10;
    s->updates = 486;
    add_event(s, "nightpager JOINED  CH 37/56  SCORE 38400");
    add_event(s, "UPDATE: cloudtech  CH 54/56  SCORE 58800");
    add_event(s, "ninja-ops JOINED  CH 56/56  SCORE 61200");
}

static void usage(void) {
    puts("Ninja SRE Leaderboard Server 0.51\nUsage: ninja-sre-leaderboard [options]\n  --bind ADDRESS   IPv4 listen address (default 0.0.0.0)\n  --port PORT      TCP port (default 4747)\n  --headless       Run without SDL UI\n  --dump-frame F   Render a populated 1280x720 server UI preview\n  --self-test      Run protocol/crypto self-test\n  -h, --help       Show this help");
}

static int selftest(void) {
    uint8_t k[32];
    for (int i = 0; i < 32; i++)
        k[i] = (uint8_t)i;
    char c[256], p[128], m1[65], m2[65];
    if (lb_encrypt_payload(k, "0123456789abcdef", "score=123;challenge=7;solved=6", c, sizeof(c)) <
        0)
        return 1;
    if (lb_decrypt_payload(k, "0123456789abcdef", c, p, sizeof(p)) < 0 ||
        strcmp(p, "score=123;challenge=7;solved=6"))
        return 1;
    lb_update_mac(k, "0123456789abcdef", c, m1);
    lb_update_mac(k, "0123456789abcdef", c, m2);
    if (!lb_secure_hex_equal(m1, m2))
        return 1;
    puts("leaderboard-self-test: PASS");
    return 0;
}

int main(int argc, char **argv) {
    Server s;
    memset(&s, 0, sizeof(s));
    s.listen_fd = -1;
    s.port = LB_DEFAULT_PORT;
    snprintf(s.bind_addr, sizeof(s.bind_addr), "0.0.0.0");
    s.started = time(NULL);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        s.c[i].fd = -1;
        s.c[i].player = -1;
    }
    int headless = 0;
    const char *dump= NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            usage();
            return 0;
        } else if (!strcmp(argv[i], "--self-test"))
            return selftest();
        else if (!strcmp(argv[i], "--headless"))
            headless = 1;
        else if (!strcmp(argv[i], "--port") && i + 1 < argc) {
            s.port = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--bind") && i + 1 < argc) {
            snprintf(s.bind_addr, sizeof(s.bind_addr), "%s", argv[++i]);
        } else if (!strcmp(argv[i], "--dump-frame") && i + 1 < argc) {
            dump = argv[++i];
        } else {
            fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 2;
        }
    }
    if (dump) {
        uint32_t *fb = calloc(W * H, sizeof(uint32_t));
        if (!fb)
            return 1;
        sample(&s);
        render(&s, fb);
        int rc = write_ppm(dump, fb);
        free(fb);
        return rc != 0;
    }
    s.listen_fd = make_listener(s.bind_addr, s.port);
    if (s.listen_fd < 0) {
        perror("leaderboard listen");
        return 1;
    }
    printf("Ninja SRE leaderboard listening on %s:%d (ephemeral session board)\n",
           s.bind_addr,
           s.port);
    fflush(stdout);
    if (headless) {
        struct timespec ts = {0, 16000000L};
        for (;;) {
            server_tick(&s);
            nanosleep(&ts, NULL);
        }
        return 0;
    }
    SDL_SetHint("SDL_RENDER_SCALE_QUALITY", "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        close(s.listen_fd);
        return 1;
    }
    SDL_Window *w = SDL_CreateWindow("Ninja SRE Leaderboard Server",
                                     (int)SDL_WINDOWPOS_CENTERED,
                                     (int)SDL_WINDOWPOS_CENTERED,
                                     W,
                                     H,
                                     SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer *r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    SDL_Texture *t =
        SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, W, H);
    uint32_t *fb = calloc(W * H, sizeof(uint32_t));
    if (!w || !r || !t || !fb) {
        fprintf(stderr, "leaderboard UI init failed\n");
        return 1;
    }
    SDL_RenderSetLogicalSize(r, W, H);
    int run = 1;
    while (run) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT)
                run = 0;
            else if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_ESCAPE || k == 'q' || k == 'Q')
                    run = 0;
                else if (k == 'r' || k == 'R')
                    s.event_count = 0;
            }
        }
        server_tick(&s);
        render(&s, fb);
        SDL_UpdateTexture(t, NULL, fb, W * 4);
        SDL_RenderClear(r);
        SDL_RenderCopy(r, t, NULL, NULL);
        SDL_RenderPresent(r);
        SDL_Delay(16);
    }
    shutdown_clients(&s);
    close(s.listen_fd);
    free(fb);
    SDL_DestroyTexture(t);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_Quit();
    return 0;
}
