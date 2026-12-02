#include "game.h"
#include "font.h"
#include "term_font.h"
#include "savegame.h"
#include "boot_scene.h"
#include "scenarios.h"
#include "host_model.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdlib.h>
#include <math.h>

#define UI_W 640
#define UI_H 360

static const uint32_t C_BG = 0xFF11151C, C_PANEL = 0xFF252B35, C_PANEL2 = 0xFF303946;
static const uint32_t C_EDGE = 0xFF718096, C_TEXT = 0xFFD6E0E8, C_DIM = 0xFF83909C;
static const uint32_t C_CYAN = 0xFF62D6D6, C_GREEN = 0xFF71D36D, C_AMBER = 0xFFF0B95B;
static const uint32_t C_RED = 0xFFEB5C55, C_BLUE = 0xFF4E86C8, C_BLACK = 0xFF080B10,
                      C_WHITE = 0xFFF5F7FA;
static const uint32_t C_PURPLE = 0xFF9D78C8;
/* Lower-luminance terminal ink keeps the native 11x18 face airy, while
   colored semantic accents make important state legible. */
static const uint32_t C_TERM_TEXT = 0xFFE6EBF0, C_TERM_DIM = 0xFFA4AFBA;

static const char *GLOBAL_COMPLETIONS[] = {"help",
                                           "tutorial",
                                           "history",
                                           "incident",
                                           "campaign",
                                           "next",
                                           "exit",
                                           "quit",
                                           "resolve",
                                           "clear",
                                           "save",
                                           "load",
                                           "join",
                                           "leaderboard",
                                           "leave",
                                           "hostname",
                                           "whoami",
                                           "ssh",
                                           "ping",
                                           "ping gw",
                                           "ping jump-01",
                                           "ping ctrl-01",
                                           "ping ctrl-02",
                                           "ping ctrl-03",
                                           "ping cmp-03",
                                           "ping cmp-07",
                                           "ping cmp-09",
                                           "ping tor-sw-01",
                                           "ip",
                                           "ip addr",
                                           "ip addr show",
                                           "ip addr show bond0",
                                           "ip route",
                                           "ip route show",
                                           "ip link",
                                           "ip link show",
                                           "ip link show bond0",
                                           "ip link set ens3 up",
                                           "ip link set dev ens3 up",
                                           "ip -s",
                                           "ip -s link",
                                           "ip -d",
                                           "ip -d link",
                                           "ip -d link show bond0.214",
                                           "ls",
                                           "ls /etc",
                                           "ls /etc/prometheus",
                                           "ls /var/log",
                                           "ls /var/log/nova",
                                           "tail",
                                           "tail -n 30 /var/log/nova/nova-api.log",
                                           "df",
                                           "df -h",
                                           "du",
                                           "du -sh",
                                           "tcpdump",
                                           "cat",
                                           "cat /proc/net/bonding/bond0",
                                           "cat /etc/prometheus/prometheus.yml",
                                           "cat /etc/prometheus/targets.yml",
                                           "journalctl",
                                           "journalctl -u",
                                           "journalctl --disk-usage",
                                           "systemctl",
                                           "systemctl status",
                                           "systemctl is-active",
                                           "systemctl restart",
                                           "systemctl list-units --type=service",
                                           "which",
                                           "command -v",
                                           "ninja-role",
                                           "juju",
                                           "juju status",
                                           "juju status mysql-innodb-cluster",
                                           "juju show-unit",
                                           "juju show-unit mysql-innodb-cluster/0",
                                           "juju show-unit mysql-innodb-cluster/1",
                                           "juju show-unit mysql-innodb-cluster/2",
                                           "juju run",
                                           "openstack",
                                           "openstack compute service list",
                                           "openstack server",
                                           "openstack server list",
                                           "openstack server show",
                                           "openstack network",
                                           "openstack network list",
                                           "openstack network show",
                                           "openstack port",
                                           "openstack port list",
                                           "openstack port show",
                                           "openstack subnet",
                                           "openstack subnet list",
                                           "openstack subnet show",
                                           "openstack security group",
                                           "openstack security group list",
                                           "openstack security group rule",
                                           "openstack security group rule list",
                                           "openstack resource",
                                           "openstack resource provider",
                                           "openstack resource provider inventory",
                                           "openstack resource provider inventory list",
                                           "openstack volume",
                                           "openstack volume list",
                                           "openstack volume show",
                                           "openstack volume attachment",
                                           "openstack volume attachment list",
                                           "openstack loadbalancer",
                                           "openstack loadbalancer list",
                                           "openstack loadbalancer show",
                                           "openstack loadbalancer amphora",
                                           "openstack loadbalancer amphora list",
                                           "openstack loadbalancer amphora show",
                                           "openstack loadbalancer healthmonitor",
                                           "openstack loadbalancer healthmonitor list",
                                           "openstack loadbalancer healthmonitor show",
                                           "ovs-vsctl",
                                           "ovs-vsctl br-exists",
                                           "ovn-sbctl",
                                           "ovn-sbctl find",
                                           "ovn-appctl",
                                           "rabbitmqctl",
                                           "rabbitmqctl cluster_status",
                                           "rabbitmqctl list_queues",
                                           "journalctl -u rabbitmq-server --since \"13:00\"",
                                           "journalctl -u ceph-osd --since \"13:00\"",
                                           "journalctl -u ovn-controller --since \"13:00\"",
                                           "journalctl -u nova-compute --since \"14:20\"",
                                           "journalctl -u rabbitmq-server --since \"14:20\"",
                                           "journalctl -u ovsdb-server-sb --since \"14:20\"",
                                           "ethtool",
                                           "ethtool -S",
                                           "ceph",
                                           "ceph -s",
                                           "ceph df",
                                           "ceph osd",
                                           "ceph osd df",
                                           "ceph osd df tree",
                                           "lscpu",
                                           "dmesg",
                                           "cat /var/log/kern.log",
                                           "resolvectl",
                                           "resolvectl status",
                                           "resolvectl query",
                                           "resolvectl statistics",
                                           "resolvectl flush-caches",
                                           "dig",
                                           "dig +short",
                                           "host",
                                           "nslookup",
                                           "getent",
                                           "getent hosts",
                                           "tracepath",
                                           "bridge",
                                           "bridge fdb",
                                           "virsh",
                                           "virsh domstate",
                                           "virsh list",
                                           "ss",
                                           "ss -tnp",
                                           "ss -tlnp",
                                           "ss -tulnp",
                                           "ss -lntp",
                                           "openssl",
                                           "openssl x509",
                                           "rbd",
                                           "rbd status",
                                           "rbd lock list",
                                           "devlink",
                                           "devlink health",
                                           "devlink port",
                                           "perf",
                                           "perf top",
                                           "curl",
                                           "hostnamectl",
                                           "timedatectl",
                                           "timedatectl status",
                                           "timedatectl show",
                                           "timedatectl timesync-status",
                                           "timedatectl show-timesync",
                                           "lldpctl",
                                           "switch",
                                           "switch port",
                                           "switch port list",
                                           "switch port show",
                                           "switch port counters"};
static const size_t GLOBAL_COMPLETION_COUNT =
    sizeof(GLOBAL_COMPLETIONS) / sizeof(GLOBAL_COMPLETIONS[0]);
static int completion_allowed_on_host(const GameState *g, const char *candidate);

static void fill(uint32_t *fb, uint32_t c) {
    for (int i = 0; i < UI_W * UI_H; i++)
        fb[i] = c;
}

static void rect(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > UI_W)
        w = UI_W - x;
    if (y + h > UI_H)
        h = UI_H - y;
    if (w <= 0 || h <= 0)
        return;
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++)
            fb[yy * UI_W + xx] = c;
}

static void line(uint32_t *fb, int x0, int y0, int x1, int y1, uint32_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1,
        err = dx + dy;
    while (1) {
        if (x0 >= 0 && y0 >= 0 && x0 < UI_W && y0 < UI_H)
            fb[y0 * UI_W + x0] = c;
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static void box(uint32_t *fb, int x, int y, int w, int h, uint32_t body) {
    rect(fb, x, y, w, h, body);
    rect(fb, x, y, w, 1, C_EDGE);
    rect(fb, x, y, 1, h, C_EDGE);
    rect(fb, x, y + h - 1, w, 1, C_BLACK);
    rect(fb, x + w - 1, y, 1, h, C_BLACK);
}

static void led(uint32_t *fb, int x, int y, uint32_t c, int on) {
    rect(fb, x, y, 4, 3, on ? c : C_BLACK);
    if (on)
        rect(fb, x + 1, y, 2, 1, C_WHITE);
}

static void push(GameState *g, const char *s) {
    if (!s || !*s)
        return;
    if (g->term_count < TERM_LINES) {
        strncpy(g->terminal[g->term_count++], s, TERM_COLS - 1);
        g->terminal[g->term_count - 1][TERM_COLS - 1] = 0;
    } else {
        for (int i = 1; i < TERM_LINES; i++)
            strcpy(g->terminal[i - 1], g->terminal[i]);
        strncpy(g->terminal[TERM_LINES - 1], s, TERM_COLS - 1);
        g->terminal[TERM_LINES - 1][TERM_COLS - 1] = 0;
    }
}

static int starts_ci(const char *s, const char *prefix) {
    while (*prefix) {
        if (!*s || toupper((unsigned char)*s) != toupper((unsigned char)*prefix))
            return 0;
        s++;
        prefix++;
    }
    return 1;
}

static int equal_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == 0 && *b == 0;
}

static int contains_ci(const char *hay, const char *needle) {
    if (!needle || !*needle)
        return 1;
    size_t n = strlen(needle);
    for (const char *h = hay; *h; h++) {
        size_t i = 0;
        while (i < n && h[i] && toupper((unsigned char)h[i]) == toupper((unsigned char)needle[i]))
            i++;
        if (i == n)
            return 1;
    }
    return 0;
}
static void award(GameState *g, uint32_t bit, int pts) {
    if (!(g->clues & bit)) {
        g->clues |= bit;
        g->score += pts;
    }
}

static void flash(GameState *g, const char *s) {
    strncpy(g->flash_message, s, sizeof(g->flash_message) - 1);
    g->flash_message[sizeof(g->flash_message) - 1] = 0;
    g->flash_message_ms = 2400;
}

void game_system_message(GameState *g, const char *s) {
    push(g, s);
}

void game_flash(GameState *g, const char *s) {
    flash(g, s);
}

static const ScenarioInfo *scenario_info(const GameState *g) {return scenario_get(g->scenario);
}

static const char *chapter_name(int scenario) {
    if (scenario <= 5)
        return "FOUNDATIONS";
    if (scenario <= 11)
        return "NETWORK";
    if (scenario <= 24)
        return "NEUTRON / OVN / OVS";
    if (scenario <= 37)
        return "CONTROL PLANE";
    if (scenario <= 45)
        return "STORAGE / SERVICES";
    if (scenario <= 50)
        return "HARDWARE / OFFLOAD";
    return "FINAL SHIFT";
}

/* The terminal is an incident console, not an unspecified magic shell.  Each
   scenario has an explicit initial attachment so players know where commands
   execute. SSH can temporarily move to another host. */
static const char *SCENARIO_HOSTS[CAMPAIGN_SCENARIOS] = {
    "APP-01",  "APP-02",  "APP-03",  "CTRL-02", "CTRL-01",  "CTRL-03", "CMP-03",  "CMP-07",
    "APP-09",  "CMP-03",  "CMP-09",  "CMP-09",  "BATCH-02", "WEB-04",  "CTRL-02", "APP-16",
    "WEB-03",  "CMP-08",  "CMP-11",  "CMP-12",  "JUMP-01",  "CTRL-02", "CTRL-01", "CMP-14",
    "CMP-14",  "JUMP-01", "JUMP-01", "CMP-07",  "CMP-07",   "JUMP-01", "CTRL-02", "CTRL-02",
    "CTRL-02", "CTRL-02", "CTRL-02", "JUMP-01", "CTRL-01",  "CTRL-01", "JUMP-01", "CEPH-01",
    "CEPH-01", "CEPH-01", "CEPH-01", "CTRL-02", "CTRL-02",  "APP-46",  "CMP-15",  "CMP-09",
    "CMP-09",  "CMP-09",  "JUMP-01", "JUMP-01", "CTRL-02",  "JUMP-01", "CMP-07",  "JUMP-01"};

/* Visual focus is deliberately distinct from terminal attachment. The console
   may start on a jump/controller host while the failing component lives on a
   compute, guest, switch, or storage node. Empty entries mean there is no
   honest single-node focus and the subsystem status alone should carry the
   degradation signal. */
static const char *SCENARIO_FOCUS_HOSTS[CAMPAIGN_SCENARIOS] = {
    "APP-01",  "APP-02",  "APP-03",  "CTRL-02", "CTRL-01", "CTRL-03",   "CMP-04",  "CMP-05",
    "APP-09",  "CMP-03",  "CMP-09",  "CMP-09",  "CMP-05",  "WEB-04",    "",        "APP-16",
    "WEB-03",  "CMP-08",  "CMP-11",  "CMP-12",  "",        "CTRL-02",   "CTRL-03", "CMP-14",
    "CMP-14",  "",        "CMP-06",  "CMP-10",  "",        "",          "CTRL-02", "CTRL-02",
    "CTRL-02", "",        "CTRL-02", "",        "CTRL-01", "CTRL-01",   "",        "CEPH-01",
    "CEPH-01", "CEPH-01", "CEPH-01", "",        "",        "APP-46",    "CMP-15",  "CMP-09",
    "CMP-09",  "CMP-09",  "",        "CMP-09",  "CTRL-02", "TOR-SW-01", "CMP-07",  "CMP-09"};

static const char *scenario_focus_host(const GameState *g) {
    if (g->scenario < 0 || g->scenario >= CAMPAIGN_SCENARIOS)
        return "";
    return SCENARIO_FOCUS_HOSTS[g->scenario] ? SCENARIO_FOCUS_HOSTS[g->scenario] : "";
}

/* Guest workloads are rendered beneath their hosting compute rather than as
   peers on the physical fabric.  This keeps the NOC diagram honest about the
   OpenStack hierarchy: TOR -> compute -> VM.  The mapping is scenario data
   for now; later it can come from the simulated Nova placement state. */
static int is_guest_host(const char *h) {
    return starts_ci(h, "APP-") || starts_ci(h, "WEB-") || starts_ci(h, "BATCH-") ||
           starts_ci(h, "PROBE-");
}

static const char *scenario_guest_compute(const GameState *g) {
    if (!g)
        return "CMP-07";
    switch (g->scenario) {
    case 8:
        return "CMP-09"; /* APP-09 */
    case 16:
        return "CMP-07"; /* WEB-03 after migration */
    default:
        return "CMP-07";
    }
}

static int is_jump_host(const char *h) {
    return equal_ci(h, "JUMP-01") || equal_ci(h, "OPS-JUMP");
}

static int scenario_requires_openstack(int scenario) {
    const ScenarioInfo *sc = scenario_get(scenario);
    if (!sc)
        return 0;
    for (int i = 0; i < 5; i++) {
        const EvidenceRule *e = &sc->evidence[i];
        if (!e->completion)
            break;
        if (equal_ci(e->completion, "openstack") || starts_ci(e->completion, "openstack "))
            return 1;
    }
    return 0;
}

static const char *scenario_console_host(int scenario) {
    if (scenario >= 0 && scenario < CAMPAIGN_SCENARIOS && scenario_requires_openstack(scenario))
        return "JUMP-01";
    const char *h =
        (scenario >= 0 && scenario < CAMPAIGN_SCENARIOS) ? SCENARIO_HOSTS[scenario] : "JUMP-01";
    return (h && equal_ci(h, "OPS-JUMP")) ? "JUMP-01" : h;
}

/* SSH is restricted to hosts that actually exist in the simulated campaign.
   Controllers are intentionally fixed to CTRL-01..03.  Compute/guest/storage
   hosts are discovered from the scenario attachment/focus tables, so adding a
   future scenario host automatically makes it reachable without accepting
   arbitrary prefix-shaped names such as CMP-999 or CTRL-01111. */
static int campaign_host_exists(const char *h) {
    if (!h || !*h)
        return 0;
    if (equal_ci(h, "JUMP-01") || equal_ci(h, "CTRL-01") || equal_ci(h, "CTRL-02") ||
        equal_ci(h, "CTRL-03") || equal_ci(h, "TOR-SW-01") || equal_ci(h, "PROBE-01") ||
        equal_ci(h, "WEB-51"))
        return 1;
    for (int i = 0; i < CAMPAIGN_SCENARIOS; i++) {
        const char *a = SCENARIO_HOSTS[i], *f = SCENARIO_FOCUS_HOSTS[i];
        if (a && *a && equal_ci(h, a))
            return 1;
        if (f && *f && equal_ci(h, f))
            return 1;
    }
    return 0;
}

static void known_host_add(const char *h, const char **out, size_t cap, size_t *n) {
    if (!h || !*h || *n >= cap)
        return;
    if (!campaign_host_exists(h))
        return;
    for (size_t i = 0; i < *n; i++)
        if (equal_ci(out[i], h))
            return;
    out[(*n)++] = h;
}

static size_t campaign_known_hosts(const char **out, size_t cap) {
    size_t n = 0;
    known_host_add("JUMP-01", out, cap, &n);
    known_host_add("CTRL-01", out, cap, &n);
    known_host_add("CTRL-02", out, cap, &n);
    known_host_add("CTRL-03", out, cap, &n);
    known_host_add("TOR-SW-01", out, cap, &n);
    known_host_add("PROBE-01", out, cap, &n);
    known_host_add("WEB-51", out, cap, &n);
    for (int i = 0; i < CAMPAIGN_SCENARIOS; i++) {
        known_host_add(SCENARIO_HOSTS[i], out, cap, &n);
        known_host_add(SCENARIO_FOCUS_HOSTS[i], out, cap, &n);
    }
    return n;
}

static void reset_session_context(GameState *g) {
    const char *h = scenario_console_host(g->scenario);
    snprintf(g->home_host, sizeof(g->home_host), "%s", h);
    snprintf(g->session_host, sizeof(g->session_host), "%s", h);
    g->ssh_depth = 0;
}

void game_ensure_session_context(GameState *g) {
    if (g->ssh_depth < 0)
        g->ssh_depth = 0;
    /* Save-game compatibility and role migration: OpenStack-aware incidents
       now originate on JUMP-01. Preserve an active remote SSH destination,
       but make EXIT return to the management jump host. */
    if (equal_ci(g->home_host, "OPS-JUMP"))
        snprintf(g->home_host, sizeof(g->home_host), "JUMP-01");
    if (equal_ci(g->session_host, "OPS-JUMP"))
        snprintf(g->session_host, sizeof(g->session_host), "JUMP-01");
    if (scenario_requires_openstack(g->scenario)) {
        snprintf(g->home_host, sizeof(g->home_host), "JUMP-01");
        if (!g->ssh_depth)
            snprintf(g->session_host, sizeof(g->session_host), "JUMP-01");
    } else {
        if (!g->home_host[0] || !campaign_host_exists(g->home_host)) {
            reset_session_context(g);
            return;
        }
        if (!g->session_host[0] || !campaign_host_exists(g->session_host)) {
            snprintf(g->session_host, sizeof(g->session_host), "%s", g->home_host);
            g->ssh_depth = 0;
        }
    }
    /* Old saves could contain an impossible SSH destination from the loose
       prefix-era validator. Never resurrect that imaginary node. */
    if (!campaign_host_exists(g->session_host)) {
        snprintf(g->session_host, sizeof(g->session_host), "%s", g->home_host);
        g->ssh_depth = 0;
    }
    /* A session cannot meaningfully be SSH'd to its own incident console.
       Normalize stale v0.38 save state that could leave JUMP-01 marked SSH. */
    if (equal_ci(g->session_host, g->home_host))
        g->ssh_depth = 0;
    /* v0.38 could award INC-0036 RECOVERY ACTION through the authored
       evidence fallback while failing to update the stateful recovery flag.
       If that clue is already earned, preserve the operator's work and require
       only a fresh post-recovery juju status before resolve. */
    if (g->scenario == 35 && (g->clues & CLUE_C) && !(g->sim_flags & SIM_MYSQL_RECOVERED)) {
        g->sim_flags |= SIM_MYSQL_RECOVERED;
        g->sim_flags &= ~SIM_MYSQL_VALIDATED;
    }
}

static void announce_scenario(GameState *g, int clear_terminal) {
    const ScenarioInfo *s = scenario_info(g);
    if (clear_terminal)
        g->term_count = 0;
    reset_session_context(g);
    push(g,"NINJA SRE SHELL 0.51 - TYPE HELP");
    char msg[TERM_COLS];
    snprintf(msg, sizeof(msg), "%s ACTIVE: %.68s", s->id, s->title);
    push(g, msg);
    snprintf(msg,
             sizeof(msg),
             "CONSOLE ATTACHED TO %s - COMMANDS RUN HERE UNLESS YOU SSH",
             g->session_host);
    push(g, msg);
    if (is_jump_host(g->session_host)) {
        push(g, "JUMP-01: OPENSTACK CLI READY (CLOUD=REGION-ONE)");
        push(g, "USE SSH FOR HOST-LOCAL CONTROLLER/COMPUTE/STORAGE DIAGNOSTICS");
    }
    g->pending_sfx = SFX_INCIDENT;
}

void game_init(GameState *g) {
    memset(g, 0, sizeof(*g));
    g->score = 0;
    g->scenario = 0;
    g->history_cursor = -1;
    g->tutorial_seen = 0;
    g->tutorial_open = 0;
    g->tutorial_page = 0;
    snprintf(g->lb_server, sizeof(g->lb_server), "127.0.0.1:4747");
    announce_scenario(g, 0);
}

void game_show_tutorial(GameState *g) {
    if (g) {
        g->tutorial_page = 0;
        g->tutorial_open = 1;
    }
}

void game_dismiss_tutorial(GameState *g) {
    if (g) {
        g->tutorial_open = 0;
        g->tutorial_page = 0;
        g->tutorial_seen = 1;
    }
}

void game_tutorial_page_change(GameState *g, int direction) {
    if (!g || !g->tutorial_open)
        return;
    /* Three pages: fundamentals -> leaderboard -> switch troubleshooting. */
    if (direction > 0 && g->tutorial_page < 1)
        g->tutorial_page++;
    else if (direction < 0 && g->tutorial_page > 0)
        g->tutorial_page--;
}

void game_tick(GameState *g, double dt) {
    g->elapsed += dt;
    if (g->flash_message_ms > 0) {
        g->flash_message_ms -= (int)(dt * 1000);
        if (g->flash_message_ms < 0)
            g->flash_message_ms = 0;
    }
    if (g->celebration_ms > 0) {
        g->celebration_ms -= (int)(dt * 1000);
        if (g->celebration_ms < 0)
            g->celebration_ms = 0;
    }
}

static void history_stop_browsing(GameState *g) {
    g->history_cursor = -1;
    g->history_draft[0] = 0;
}

static void history_clear(GameState *g) {
    g->history_count = 0;
    g->history_cursor = -1;
    g->history_draft[0] = 0;
    memset(g->history, 0, sizeof(g->history));
    memset(g->history_host, 0, sizeof(g->history_host));
}

static int history_entry_on_current_host(const GameState *g, int idx) {
    return idx >= 0 && idx < g->history_count && g->history_host[idx][0] &&
           equal_ci(g->history_host[idx], g->session_host);
}

static int history_prev_index(const GameState *g, int before) {
    int i = before;
    if (i > g->history_count)
        i = g->history_count;
    for (i = i - 1; i >= 0; i--)
        if (history_entry_on_current_host(g, i))
            return i;
    return -1;
}

static int history_next_index(const GameState *g, int after) {
    for (int i = after + 1; i < g->history_count; i++)
        if (history_entry_on_current_host(g, i))
            return i;
    return -1;
}

void game_char(GameState *g, char c) {
    if (c >= 32 && c < 127 && g->input_len < TERM_COLS - 2) {
        if (g->history_cursor >= 0)
            history_stop_browsing(g);
        g->input[g->input_len++] = c;
        g->input[g->input_len] = 0;
    }
}

void game_backspace(GameState *g) {
    if (g->input_len > 0) {
        if (g->history_cursor >= 0)
            history_stop_browsing(g);
        g->input[--g->input_len] = 0;
    }
}

void game_clear_terminal(GameState *g) {
    g->term_count = 0;
}

static void history_set_input(GameState *g, const char *s) {
    snprintf(g->input, sizeof(g->input), "%s", s ? s : "");
    g->input_len = (int)strlen(g->input);
}

void game_history_prev(GameState *g) {
    int idx;
    if (g->history_cursor < 0) {
        snprintf(g->history_draft, sizeof(g->history_draft), "%s", g->input);
        idx = history_prev_index(g, g->history_count);
    } else
        idx = history_prev_index(g, g->history_cursor);
    if (idx < 0) {
        g->pending_sfx = SFX_TERMINAL_BELL;
        return;
    }
    g->history_cursor = idx;
    history_set_input(g, g->history[idx]);
}

void game_history_next(GameState *g) {
    if (g->history_cursor < 0) {
        g->pending_sfx = SFX_TERMINAL_BELL;
        return;
    }
    int idx = history_next_index(g, g->history_cursor);
    if (idx >= 0) {
        g->history_cursor = idx;
        history_set_input(g, g->history[idx]);
    } else {
        g->history_cursor = -1;
        history_set_input(g, g->history_draft);
        g->history_draft[0] = 0;
    }
}

static void history_add(GameState *g, const char *cmd) {
    if (!cmd || !*cmd)
        return;
    int last = history_prev_index(g, g->history_count);
    if (last >= 0 && equal_ci(g->history[last], cmd)) {
        history_stop_browsing(g);
        return;
    }
    if (g->history_count < COMMAND_HISTORY) {
        int i = g->history_count++;
        snprintf(g->history[i], TERM_COLS, "%s", cmd);
        snprintf(g->history_host[i], sizeof(g->history_host[i]), "%s", g->session_host);
    } else {
        for (int i = 1; i < COMMAND_HISTORY; i++) {
            memcpy(g->history[i - 1], g->history[i], TERM_COLS);
            memcpy(g->history_host[i - 1], g->history_host[i], sizeof(g->history_host[i - 1]));
        }
        snprintf(g->history[COMMAND_HISTORY - 1], TERM_COLS, "%s", cmd);
        snprintf(g->history_host[COMMAND_HISTORY - 1],
                 sizeof(g->history_host[COMMAND_HISTORY - 1]),
                 "%s",
                 g->session_host);
    }
    history_stop_browsing(g);
}
SoundEvent game_take_sfx(GameState *g) {
    SoundEvent e = g->pending_sfx;
    g->pending_sfx = SFX_NONE;
    return e;
}

void game_tab_complete(GameState *g) {
    const char *pool[192];
    size_t pooln = 0;
    for (size_t i = 0; i < GLOBAL_COMPLETION_COUNT && pooln < 192; i++) {
        if (!completion_allowed_on_host(g, GLOBAL_COMPLETIONS[i]))
            continue;
        /* In the DNS incident, "resolv..." should naturally complete to the
           real Linux tool instead of being held ambiguous by the game's
           similarly named RESOLVE command. Typing RESOLVE explicitly still
           works normally. */
        if (g->scenario == 2 && starts_ci(g->input, "resolv") && !equal_ci(g->input, "resolve") &&
            equal_ci(GLOBAL_COMPLETIONS[i], "resolve"))
            continue;
        pool[pooln++] = GLOBAL_COMPLETIONS[i];
    }
    const char *scenario_pool[24];
    size_t sn = scenario_collect_completions(g->scenario, scenario_pool, 24);
    for (size_t i = 0; i < sn && pooln < 192; i++) {
        if (!completion_allowed_on_host(g, scenario_pool[i]))
            continue;
        pool[pooln++] = scenario_pool[i];
    }
    /* SSH completion is generated from the same canonical campaign host
       inventory used by connection validation. This prevents autocomplete
       from teaching nonexistent nodes and automatically includes scenario
       computes such as CMP-10/CMP-15 when they are actually present. */
    char ssh_dyn[64][64];
    size_t ssh_dynn = 0;
    const char *known_hosts[64];
    size_t known_n = campaign_known_hosts(known_hosts, 64);
    for (size_t i = 0; i < known_n && ssh_dynn < 64 && pooln < 192; i++) {
        snprintf(ssh_dyn[ssh_dynn], sizeof(ssh_dyn[ssh_dynn]), "ssh %s", known_hosts[i]);
        for (char *q = ssh_dyn[ssh_dynn] + 4; *q; q++)
            *q = (char)tolower((unsigned char)*q);
        pool[pooln++] = ssh_dyn[ssh_dynn++];
    }

    /* Service-aware completion comes from the current host's actual unit
       inventory, not from a global magic list. */
    char dyn[48][96];
    size_t dynn = 0;
    const char *services[20];
    size_t svcn = host_services(g->session_host, services, 20);
    for (size_t i = 0; i < svcn && dynn + 3 < 48 && pooln + 3 < 192; i++) {
        snprintf(dyn[dynn], sizeof(dyn[dynn]), "journalctl -u %s", services[i]);
        pool[pooln++] = dyn[dynn++];
        snprintf(dyn[dynn], sizeof(dyn[dynn]), "systemctl status %s", services[i]);
        pool[pooln++] = dyn[dynn++];
        snprintf(dyn[dynn], sizeof(dyn[dynn]), "systemctl is-active %s", services[i]);
        pool[pooln++] = dyn[dynn++];
    }
    const char *matches[64];
    int count = 0;
    for (size_t i = 0; i < pooln && count < 64; i++)
        if (starts_ci(pool[i], g->input))
            matches[count++] = pool[i];
    if (count == 0) {
        g->pending_sfx = SFX_TERMINAL_BELL;
        flash(g, "NO COMPLETION");
        return;
    }
    size_t prefix = (size_t)g->input_len, common = strlen(matches[0]);
    for (int i = 1; i < count; i++) {
        size_t j = 0, n = strlen(matches[i]);
        if (n < common)
            common = n;
        while (j < common &&
               toupper((unsigned char)matches[0][j]) == toupper((unsigned char)matches[i][j]))
            j++;
        common = j;
    }
    if (common > prefix) {
        if (common >= TERM_COLS - 1)
            common = TERM_COLS - 2;
        memcpy(g->input, matches[0], common);
        g->input[common] = 0;
        g->input_len = (int)common;
        int exact = 0;
        for (size_t i = 0; i < pooln; i++)
            if (equal_ci(pool[i], g->input)) {
                exact = 1;
                break;
            }
        if (exact && g->input_len < TERM_COLS - 2 && g->input[g->input_len - 1] != ' ') {
            g->input[g->input_len++] = ' ';
            g->input[g->input_len] = 0;
        }
        return;
    }
    int exact = 0, has_child = 0;
    for (int i = 0; i < count; i++) {
        if (equal_ci(matches[i], g->input))
            exact = 1;
        if (strlen(matches[i]) > prefix)
            has_child = 1;
    }
    if (exact && has_child && g->input_len < TERM_COLS - 2 &&
        (g->input_len == 0 || g->input[g->input_len - 1] != ' ')) {
        g->input[g->input_len++] = ' ';
        g->input[g->input_len] = 0;
        return;
    }
    char out[TERM_COLS] = "COMPLETIONS:";
    size_t olen = strlen(out);
    char seen[24][32];
    int nseen = 0;
    for (int i = 0; i < count; i++) {
        const char *r = matches[i] + prefix;
        while (*r == ' ')
            r++;
        if (!*r)
            continue;
        char tok[32];
        size_t n = 0;
        while (r[n] && r[n] != ' ' && n < sizeof(tok) - 1) {
            tok[n] = r[n];
            n++;
        }
        tok[n] = 0;
        int dup = 0;
        for (int j = 0; j < nseen; j++)
            if (equal_ci(seen[j], tok)) {
                dup = 1;
                break;
            }
        if (dup)
            continue;
        if (nseen < 24) {
            snprintf(seen[nseen], sizeof(seen[nseen]), "%s", tok);
            nseen++;
        }
        size_t need = strlen(tok) + 2;
        if (olen + need >= sizeof(out))
            break;
        out[olen++] = ' ';
        strcpy(out + olen, tok);
        olen += strlen(tok);
    }
    push(g, out);
    g->pending_sfx = SFX_TERMINAL_BELL;
}

static void normalize_command(const char *src, char *dst, size_t cap) {
    /* Trim and collapse whitespace so normal shell-like spacing works. */
    while (*src && isspace((unsigned char)*src))
        src++;
    size_t o = 0;
    int pending_space = 0;
    while (*src && o + 1 < cap) {
        unsigned char c = (unsigned char)*src++;
        if (isspace(c)) {
            pending_space = (o > 0);
            continue;
        }
        if (pending_space && o + 1 < cap)
            dst[o++] = ' ';
        pending_space = 0;
        dst[o++] = (char)c;
    }
    dst[o] = 0;
}

static void canonicalize_command(const char *src, char *dst, size_t cap) {
    char tmp[TERM_COLS];
    normalize_command(src, tmp, sizeof(tmp));
    /* A few common iproute2 abbreviations should behave as they do on Linux. */
    if (equal_ci(tmp, "ip a"))
        snprintf(dst, cap, "ip addr");
    else if (starts_ci(tmp, "ip a "))
        snprintf(dst, cap, "ip addr %.80s", tmp + 5);
    else if (equal_ci(tmp, "ip r"))
        snprintf(dst, cap, "ip route");
    else if (starts_ci(tmp, "ip r "))
        snprintf(dst, cap, "ip route %.79s", tmp + 5);
    else if (equal_ci(tmp, "ip l"))
        snprintf(dst, cap, "ip link");
    else if (starts_ci(tmp, "ip l "))
        snprintf(dst, cap, "ip link %.80s", tmp + 5);
    else
        snprintf(dst, cap, "%s", tmp);
}

static int last_token(const char *cmd, char *out, size_t cap) {
    if (!cmd || !*cmd || cap < 2)
        return 0;
    const char *p = cmd + strlen(cmd);
    while (p > cmd && isspace((unsigned char)p[-1]))
        p--;
    const char *end = p;
    while (p > cmd && !isspace((unsigned char)p[-1]))
        p--;
    size_t n = (size_t)(end - p);
    if (n == 0)
        return 0;
    if (n >= cap)
        n = cap - 1;
    memcpy(out, p, n);
    out[n] = 0;
    return 1;
}

static int first_token(const char *cmd, char *out, size_t cap) {
    if (!cmd || !*cmd || cap < 2)
        return 0;
    while (*cmd && isspace((unsigned char)*cmd))
        cmd++;
    size_t n = 0;
    while (cmd[n] && !isspace((unsigned char)cmd[n]) && n + 1 < cap) {
        out[n] = cmd[n];
        n++;
    }
    out[n] = 0;
    return n > 0;
}

static int command_unit(const char *cmd, const char *tool, char *out, size_t cap) {
    if (!cmd || !tool || !out || cap < 2)
        return 0;
    out[0] = 0;
    const char *p = cmd + strlen(tool);
    while (*p && isspace((unsigned char)*p))
        p++;
    if (equal_ci(tool, "journalctl")) {
        while (*p) {
            if ((p[0] == '-' && p[1] == 'u' && (p[2] == 0 || isspace((unsigned char)p[2])))) {
                p += 2;
                while (*p && isspace((unsigned char)*p))
                    p++;
                break;
            }
            while (*p && !isspace((unsigned char)*p))
                p++;
            while (*p && isspace((unsigned char)*p))
                p++;
        }
    } else if (equal_ci(tool, "systemctl")) {
        if (starts_ci(p, "status "))
            p += 7;
        else if (starts_ci(p, "restart "))
            p += 8;
        else if (starts_ci(p, "start "))
            p += 6;
        else if (starts_ci(p, "stop "))
            p += 5;
        else if (starts_ci(p, "is-active "))
            p += 10;
        else
            return 0;
        while (*p && isspace((unsigned char)*p))
            p++;
    } else
        return 0;
    if (!*p)
        return 0;
    size_t n = 0;
    while (p[n] && !isspace((unsigned char)p[n]) && p[n] != '|' && n + 1 < cap) {
        out[n] = p[n];
        n++;
    }
    out[n] = 0;
    return n > 0;
}

static int tool_is_game_command(const char *tool) {
    return equal_ci(tool, "help") || equal_ci(tool, "history") || equal_ci(tool, "incident") ||
           equal_ci(tool, "campaign") || equal_ci(tool, "next") || equal_ci(tool, "exit") ||
           equal_ci(tool, "quit") || equal_ci(tool, "resolve") || equal_ci(tool, "clear") ||
           equal_ci(tool, "save") || equal_ci(tool, "load") || equal_ci(tool, "tutorial") ||
           equal_ci(tool, "join") || equal_ci(tool, "leaderboard") || equal_ci(tool, "leave");
}

static int completion_allowed_on_host(const GameState *g, const char *candidate) {
    char tool[48];
    if (!first_token(candidate, tool, sizeof(tool)))
        return 1;
    if (tool_is_game_command(tool))
        return 1;
    if (equal_ci(tool, "ssh"))
        return 1;
    if ((starts_ci(candidate, "cat /etc/prometheus/") ||
         starts_ci(candidate, "ls /etc/prometheus")) &&
        (g->scenario != 50 || !is_jump_host(g->session_host)))
        return 0;
    /* Log paths are local to CTRL-02. Do not give away the request ID via
       autocomplete before the failed Nova API request has been discovered. */
    if ((starts_ci(candidate, "tail -n 30 /var/log/nova/") ||
         starts_ci(candidate, "ls /var/log/nova") ||
         starts_ci(candidate, "grep req-7a91 /var/log/nova/")) &&
        (g->scenario != 52 || !equal_ci(g->session_host, "CTRL-02")))
        return 0;
    if (g->scenario == 52 && starts_ci(candidate, "grep req-7a91 /var/log/nova/") &&
        !(g->clues & CLUE_A))
        return 0;
    if (!host_tool_available(g->session_host, tool, candidate))
        return 0;
    char unit[64];
    if (command_unit(candidate, tool, unit, sizeof(unit)) && unit[0] &&
        !host_service_available(g->session_host, unit))
        return 0;
    return 1;
}

static void push_role_summary(GameState *g) {
    char m[TERM_COLS];
    HostRole r = host_role(g->session_host);
    snprintf(m, sizeof(m), "HOST: %s   ROLE: %s", g->session_host, host_role_label(r));
    push(g, m);
    const char *tools[20];
    size_t tn = host_tools(g->session_host, tools, 20);
    snprintf(m, sizeof(m), "LOCAL TOOLS:");
    size_t o = strlen(m);
    for (size_t i = 0; i < tn; i++) {
        size_t need = strlen(tools[i]) + 2;
        if (o + need >= sizeof(m))
            break;
        m[o++] = ' ';
        strcpy(m + o, tools[i]);
        o += strlen(tools[i]);
    }
    push(g, m);
    const char *svc[20];
    size_t sn = host_services(g->session_host, svc, 20);
    if (sn) {
        snprintf(m, sizeof(m), "SERVICES:");
        o = strlen(m);
        for (size_t i = 0; i < sn; i++) {
            size_t need = strlen(svc[i]) + 2;
            if (o + need >= sizeof(m))
                break;
            m[o++] = ' ';
            strcpy(m + o, svc[i]);
            o += strlen(svc[i]);
        }
        push(g, m);
    }
}

static int context_guard(GameState *g, const char *cmd) {
    char tool[48];
    if (!first_token(cmd, tool, sizeof(tool)))
        return 0;
    if (tool_is_game_command(tool) || equal_ci(tool, "ssh"))
        return 0;
    if (!host_tool_available(g->session_host, tool, cmd)) {
        char m[TERM_COLS];
        snprintf(m, sizeof(m), "%s: COMMAND NOT FOUND ON %s", tool, g->session_host);
        push(g, m);
        if (equal_ci(tool, "openstack"))
            push(g, "OPENSTACK CLI/CREDENTIALS ARE AVAILABLE ON JUMP-01.");
        else if (equal_ci(tool, "juju"))
            push(g, "JUJU CLI/CONTROLLER CREDENTIALS ARE AVAILABLE ON JUMP-01.");
        else if (equal_ci(tool, "ovn-nbctl") || equal_ci(tool, "ovn-sbctl") ||
                 equal_ci(tool, "ovn-trace"))
            push(g, "OVN CENTRAL CLIENTS ARE AVAILABLE ON CTRL-* NODES.");
        else if (equal_ci(tool, "rabbitmqctl"))
            push(g, "RABBITMQ ADMIN CLI IS AVAILABLE ON CTRL-* NODES.");
        else if (equal_ci(tool, "virsh") || equal_ci(tool, "ovs-vsctl") ||
                 equal_ci(tool, "ovs-ofctl") || equal_ci(tool, "ovs-appctl"))
            push(g, "THIS IS A COMPUTE-LOCAL TOOL; SSH TO THE RELEVANT CMP-* HOST.");
        else if (equal_ci(tool, "ceph") || equal_ci(tool, "rbd"))
            push(g, "CEPH/RBD ADMIN TOOLS ARE AVAILABLE ON CEPH-* STORAGE NODES.");
        else if (equal_ci(tool, "switch"))
            push(g, "SWITCH CLI IS AVAILABLE ON TOR-SW-01. USE: ssh tor-sw-01");
        g->pending_sfx = SFX_TERMINAL_BELL;
        return 1;
    }
    char unit[64];
    if (command_unit(cmd, tool, unit, sizeof(unit)) &&
        !host_service_available(g->session_host, unit)) {
        char m[TERM_COLS];
        if (equal_ci(tool, "journalctl")) {
            push(g, "-- NO ENTRIES --");
            snprintf(
                m, sizeof(m), "UNIT %.48s.SERVICE IS NOT INSTALLED ON %s.", unit, g->session_host);
            push(g, m);
        } else {
            snprintf(m,
                     sizeof(m),
                     "UNIT %.48s.SERVICE COULD NOT BE FOUND ON %s.",
                     unit,
                     g->session_host);
            push(g, m);
        }
        g->pending_sfx = SFX_TERMINAL_BELL;
        return 1;
    }
    return 0;
}

static int parse_ipv4(const char *s, unsigned *a, unsigned *b, unsigned *c, unsigned *d) {
    unsigned aa, bb, cc, dd;
    char tail;
    if (sscanf(s, "%u.%u.%u.%u%c", &aa, &bb, &cc, &dd, &tail) != 4)
        return 0;
    if (aa > 255 || bb > 255 || cc > 255 || dd > 255)
        return 0;
    if (a)
        *a = aa;
    if (b)
        *b = bb;
    if (c)
        *c = cc;
    if (d)
        *d = dd;
    return 1;
}

static int is_external_ipv4(const char *s) {
    unsigned a, b, c, d;
    if (!parse_ipv4(s, &a, &b, &c, &d))
        return 0;
    (void)d;
    /* Do not treat private, loopback, link-local, multicast, documentation,
       benchmarking, or otherwise non-Internet ranges as an external probe. */
    if (a == 0 || a == 10 || a == 127 || a >= 224)
        return 0;
    if (a == 100 && b >= 64 && b <= 127)
        return 0;
    if (a == 169 && b == 254)
        return 0;
    if (a == 172 && b >= 16 && b <= 31)
        return 0;
    if (a == 192 && b == 168)
        return 0;
    if (a == 198 && (b == 18 || b == 19))
        return 0;
    if (a == 192 && b == 0 && c == 2)
        return 0;
    if (a == 198 && b == 51 && c == 100)
        return 0;
    if (a == 203 && b == 0 && c == 113)
        return 0;
    return 1;
}

static int generic_ping(GameState *g, const char *cmd) {
    if (equal_ci(cmd, "ping")) {
        push(g, "USAGE: ping [-c count] <host-or-address>");
        push(g,
             "KNOWN NOC TARGETS: JUMP-01 CTRL-01 CTRL-02 CTRL-03 CMP-03 CMP-07 CMP-09 TOR-SW-01");
        return 1;
    }
    if (!starts_ci(cmd, "ping "))
        return 0;
    char target[48];
    if (!last_token(cmd, target, sizeof(target)))
        return 0;
    struct Host {
        const char *name, *ip;
        int ms10;
    } hosts[] = {{"JUMP-01", "10.0.0.10", 3},
                 {"CTRL-01", "10.0.0.11", 3},
                 {"CTRL-02", "10.0.0.12", 4},
                 {"CTRL-03", "10.0.0.13", 4},
                 {"CMP-03", "10.0.0.23", 5},
                 {"CMP-07", "10.0.0.28", 5},
                 {"CMP-09", "10.0.0.29", 6},
                 {"TOR-SW-01", "10.0.0.2", 2},
                 {NULL, NULL, 0}};
    for (int i = 0; hosts[i].name; i++)
        if (equal_ci(target, hosts[i].name) || equal_ci(target, hosts[i].ip)) {
            char a[TERM_COLS], b[TERM_COLS];
            snprintf(a, sizeof(a), "PING %s (%s): 56 DATA BYTES", hosts[i].name, hosts[i].ip);
            snprintf(b,
                     sizeof(b),
                     "64 BYTES FROM %s: ICMP_SEQ=1 TTL=64 TIME=0.%d MS",
                     hosts[i].ip,
                     hosts[i].ms10);
            push(g, a);
            push(g, b);
            return 1;
        }
    /* Keep arbitrary probes useful: valid ping syntax is not treated as a bad command. */
    char a[TERM_COLS];
    snprintf(a, sizeof(a), "PING: %.32s: NAME OR SERVICE NOT KNOWN IN SIMULATED REGION", target);
    push(g, a);
    return 1;
}

/* These commands model changing conditions inside the virtual infrastructure.
 * They must never be forwarded to the player's real operating system. */
static int scenario_stateful_command(GameState *g, const char *cmd) {
    /* Stateful scenario handlers are normally tied to the incident console.
       INC-0036 is a Juju workflow that is valid whenever the actual session
       host is JUMP-01; context_guard() already rejects juju elsewhere.  Keep
       it reachable even if an older save incorrectly marked JUMP-01 as an
       SSH session. */
    if (g->ssh_depth && g->scenario != 6 && g->scenario != 7 && g->scenario != 35 &&
        g->scenario != 36)
        return 0;

    /* INC-0033: either the RabbitMQ data path or the root filesystem view is
       a valid way to confirm the disk alarm. The incident models /var/lib/
       rabbitmq on the root filesystem, so `df -h /` is equally legitimate. */
    if (g->scenario == 32 && equal_ci(cmd, "df -h /")) {
        push(g, "FILESYSTEM      SIZE  USED AVAIL USE% MOUNTED ON");
        push(g, "/DEV/VDA2        20G 19.7G  300M  99% /");
        int already = (g->clues & CLUE_B) != 0;
        award(g, CLUE_B, 150);
        if (!already)
            flash(g, "DISK PRESSURE CONFIRMED +150");
        return 1;
    }

    /* INC-0036: complete MySQL InnoDB Cluster outage. Juju is the source of
       truth and is intentionally available only from JUMP-01. Status exposes
       the same inaccessible-cluster message on all three units but awards only
       the cluster-state clue. JUJU SHOW-UNIT is the explicit leader-confirmation
       step: /0 reports leader true, while /1 and /2 report false. Recovery is
       accepted only when the action targets that confirmed leader unit. A
       second status check validates ACTIVE health before RESOLVE is accepted. */
    if (g->scenario == 35) {
        int recovered = (g->sim_flags & SIM_MYSQL_RECOVERED) != 0;
        if ((equal_ci(cmd, "juju status") || starts_ci(cmd, "juju status ")) &&
            (equal_ci(cmd, "juju status") || contains_ci(cmd, "mysql-innodb-cluster"))) {
            push(g, "UNIT                      WORKLOAD  MESSAGE");
            if (recovered) {
                push(g, "MYSQL-INNODB-CLUSTER/0*   ACTIVE    CLUSTER ONLINE - PRIMARY R/W");
                push(g, "MYSQL-INNODB-CLUSTER/1    ACTIVE    CLUSTER ONLINE - SECONDARY R/O");
                push(g, "MYSQL-INNODB-CLUSTER/2    ACTIVE    CLUSTER ONLINE - SECONDARY R/O");
                g->sim_flags |= SIM_MYSQL_VALIDATED;
                flash(g, "MYSQL CLUSTER HEALTH VALIDATED");
            } else {
                push(g,"MYSQL-INNODB-CLUSTER/0*   BLOCKED   CLUSTER IS INACCESSIBLE FROM THIS INSTANCE. PLEASE CHECK LOGS FOR DETAILS.");
                push(g,"MYSQL-INNODB-CLUSTER/1    BLOCKED   CLUSTER IS INACCESSIBLE FROM THIS INSTANCE. PLEASE CHECK LOGS FOR DETAILS.");
                push(g,"MYSQL-INNODB-CLUSTER/2    BLOCKED   CLUSTER IS INACCESSIBLE FROM THIS INSTANCE. PLEASE CHECK LOGS FOR DETAILS.");
                int a = (g->clues & CLUE_A) != 0;
                award(g, CLUE_A, 100);
                if (!a)
                    flash(g, "MYSQL CLUSTER OUTAGE CONFIRMED +100");
            }
            return 1;
        }
        if (starts_ci(cmd, "juju show-unit ")) {
            char unit_arg[64] = {0};
            const char *arg = cmd + strlen("juju show-unit ");
            sscanf(arg, "%63s", unit_arg);
            const char *unit = NULL;
            int leader = 0;
            if (equal_ci(unit_arg, "mysql-innodb-cluster/0")) {
                unit = "MYSQL-INNODB-CLUSTER/0";
                leader = 1;
            } else if (equal_ci(unit_arg, "mysql-innodb-cluster/1"))
                unit = "MYSQL-INNODB-CLUSTER/1";
            else if (equal_ci(unit_arg, "mysql-innodb-cluster/2"))
                unit = "MYSQL-INNODB-CLUSTER/2";
            if (!unit) {
                push(g, "ERROR: UNIT NOT FOUND IN APPLICATION MYSQL-INNODB-CLUSTER");
                return 1;
            }
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%s:", unit);
            push(g, m);
            push(g, leader ? "  LEADER: TRUE" : "  LEADER: FALSE");
            push(g, recovered ? "  WORKLOAD-STATUS: ACTIVE" : "  WORKLOAD-STATUS: BLOCKED");
            push(g, recovered ? "  AGENT-STATUS: IDLE" : "  AGENT-STATUS: IDLE");
            if (leader) {
                int already = (g->clues & CLUE_B) != 0;
                award(g, CLUE_B, 150);
                if (!already)
                    flash(g, "JUJU LEADER IDENTIFIED +150");
            }
            return 1;
        }
        if ((starts_ci(cmd, "juju run ") || starts_ci(cmd, "juju run-action ")) &&
            contains_ci(cmd, "reboot-cluster-from-complete-outage")) {
            if ((g->clues & (CLUE_A | CLUE_B)) != (CLUE_A | CLUE_B)) {
                push(g,"ACTION NOT RUN: CONFIRM CLUSTER STATE WITH JUJU STATUS AND LEADER WITH JUJU SHOW-UNIT FIRST.");
                return 1;
            }
            if (!contains_ci(cmd, "mysql-innodb-cluster/0")) {
                push(
                    g,
                    "ERROR: REBOOT-CLUSTER-FROM-COMPLETE-OUTAGE MUST TARGET THE JUJU LEADER UNIT.");
                push(g, "CURRENT LEADER: MYSQL-INNODB-CLUSTER/0");
                g->pending_sfx = SFX_TERMINAL_BELL;
                return 1;
            }
            if (recovered) {
                push(g, "ACTION NOT RUN: MYSQL INNODB CLUSTER IS ALREADY ONLINE.");
                return 1;
            }
            push(g,
                 "RUNNING ACTION REBOOT-CLUSTER-FROM-COMPLETE-OUTAGE ON MYSQL-INNODB-CLUSTER/0...");
            push(g, "ACTION COMPLETED SUCCESSFULLY: CLUSTER PRIMARY RESTORED; PEERS REJOINING.");
            g->sim_flags |= SIM_MYSQL_RECOVERED;
            g->sim_flags &= ~SIM_MYSQL_VALIDATED;
            int already = (g->clues & CLUE_C) != 0;
            award(g, CLUE_C, 250);
            if (!already)
                flash(g, "MYSQL CLUSTER RECOVERY STARTED +250");
            return 1;
        }
        if (equal_ci(cmd, "juju run") || equal_ci(cmd, "juju run-action")) {
            push(g, "USAGE: juju run <unit> <action>");
            return 1;
        }
    }

    if (g->scenario == 44 && equal_ci(cmd, "openstack loadbalancer member list pool-web")) {
        push(g, "ID        NAME    ADDRESS      PROTOCOL_PORT  OPERATING_STATUS");
        push(g, "A40DAB5C  WEB-01  10.70.0.11   80             ERROR");
        push(g, "260523A3  WEB-02  10.70.0.12   80             ONLINE");
        int already = (g->clues & CLUE_A) != 0;
        award(g, CLUE_A, 100);
        if (!already)
            flash(g, "MEMBER MARKED DOWN +100");
        return 1;
    }

    /* INC-0045: backend member addresses are discovered from the Octavia
       member list. Both backend health URLs are valid exploratory probes: the
       failed WEB-01 member redirects /healthz and proves the monitor mismatch,
       while healthy WEB-02 returns the expected 200 for comparison. */
    if (g->scenario == 44 && starts_ci(cmd, "curl ") && contains_ci(cmd, "/healthz")) {
        if (contains_ci(cmd, "10.70.0.11")) {
            push(g, "HTTP/1.1 301 MOVED PERMANENTLY");
            push(g, "LOCATION: /HEALTHZ/");
            int already = (g->clues & CLUE_C) != 0;
            award(g, CLUE_C, 250);
            if (!already)
                flash(g, "EXPECTED-CODE MISMATCH +250");
            return 1;
        }
        if (contains_ci(cmd, "10.70.0.12")) {
            push(g, "HTTP/1.1 200 OK");
            push(g, "CONTENT-TYPE: TEXT/PLAIN  BODY: OK");
            return 1;
        }
    }

    /* INC-0037: Fernet key mismatch after rotation. Diagnostics are local to
       the controller being inspected. A single sha256sum cannot prove a
       cross-controller mismatch; the clue is awarded only after the player
       has inspected both a synchronized controller (CTRL-01/02) and the
       stale controller (CTRL-03). Apache logs expose InvalidToken without
       requiring a magic grep, while grep remains a valid narrowing step. */
    if (g->scenario == 36) {
        if (equal_ci(cmd, "sha256sum /etc/keystone/fernet-keys/*")) {
            if (equal_ci(g->session_host, "CTRL-03")) {
                push(g, "D4D4D4D4  /ETC/KEYSTONE/FERNET-KEYS/0");
                push(g, "BBBBBBBB  /ETC/KEYSTONE/FERNET-KEYS/1");
                push(g, "CCCCCCCC  /ETC/KEYSTONE/FERNET-KEYS/2");
                g->sim_flags |= SIM_FERNET_BAD_SEEN;
            } else if (equal_ci(g->session_host, "CTRL-01") ||
                       equal_ci(g->session_host, "CTRL-02")) {
                push(g, "AAAAAAAA  /ETC/KEYSTONE/FERNET-KEYS/0");
                push(g, "BBBBBBBB  /ETC/KEYSTONE/FERNET-KEYS/1");
                push(g, "CCCCCCCC  /ETC/KEYSTONE/FERNET-KEYS/2");
                g->sim_flags |= SIM_FERNET_GOOD_SEEN;
            } else {
                push(g, "SHA256SUM: /ETC/KEYSTONE/FERNET-KEYS/*: NO SUCH FILE OR DIRECTORY");
                return 1;
            }
            if ((g->sim_flags & (SIM_FERNET_GOOD_SEEN | SIM_FERNET_BAD_SEEN)) ==
                (SIM_FERNET_GOOD_SEEN | SIM_FERNET_BAD_SEEN)) {
                int already = (g->clues & CLUE_A) != 0;
                award(g, CLUE_A, 100);
                if (!already)
                    flash(g, "CROSS-CONTROLLER KEY MISMATCH FOUND +100");
            } else {
                push(
                    g,
                    "LOCAL KEY HASHES CAPTURED; COMPARE THE SAME KEY INDEX ON ANOTHER CONTROLLER.");
            }
            return 1;
        }
        if (equal_ci(cmd, "ls -l /etc/keystone/fernet-keys") ||
            equal_ci(cmd, "ls -l /etc/keystone/fernet-keys/")) {
            push(g, "TOTAL 12");
            push(g, "-RW------- 1 KEYSTONE KEYSTONE 44 OCT 04 01:42 0");
            push(g, "-RW------- 1 KEYSTONE KEYSTONE 44 OCT 03 01:42 1");
            push(g, "-RW------- 1 KEYSTONE KEYSTONE 44 OCT 02 01:42 2");
            int already = (g->clues & CLUE_B) != 0;
            award(g, CLUE_B, 150);
            if (!already)
                flash(g, "RECENT FERNET ROTATION CONFIRMED +150");
            return 1;
        }
        if (starts_ci(cmd, "journalctl -u apache2")) {
            int filtered = contains_ci(cmd, "grep") && contains_ci(cmd, "invalidtoken");
            if (!filtered) {
                push(g,"OCT 04 02:03:18 CTRL APACHE2[2141]: KEYSTONE WSGI REQUEST POST /V3/AUTH/TOKENS -> 401");
                push(g,"OCT 04 02:03:18 CTRL KEYSTONE[2141]: WARNING KEYSTONE.TOKEN.PROVIDERS InvalidToken");
                push(g,
                     "OCT 04 02:03:18 CTRL KEYSTONE[2141]: TOKEN SIGNED WITH UNKNOWN KEY INDEX 0");
                push(g, "OCT 04 02:03:19 CTRL APACHE2[2141]: KEYSTONE TOKEN VALIDATION FAILED");
            } else {
                push(g, "KEYSTONE.TOKEN.PROVIDERS InvalidToken");
                push(g, "TOKEN SIGNED WITH UNKNOWN KEY INDEX 0");
            }
            int already = (g->clues & CLUE_C) != 0;
            award(g, CLUE_C, 250);
            if (!already)
                flash(g, "TOKEN VALIDATION FAILURE EXPLAINED +250");
            return 1;
        }
    }

    /* Challenge 3 / INC-0003: DNS diagnostics are semantic rather than
       literal. Any public-IP reachability probe can establish that L3 works,
       and any syntactically reasonable DNS lookup can demonstrate the broken
       resolver. The player never has to guess API.INTERNAL or 8.8.8.8. */
    if (g->scenario == 2) {
        if (equal_ci(cmd, "resolvectl") || equal_ci(cmd, "resolvectl status")) {
            push(g, "GLOBAL");
            push(g, "       PROTOCOLS: -LLMNR -MDNS -DNSOVER TLS DNSSEC=NO/UNSUPPORTED");
            push(g, "RESOLV.CONF MODE: STUB");
            push(g, "CURRENT DNS SERVER: 10.99.99.99");
            push(g, "       DNS SERVERS: 10.99.99.99");
            int already = (g->clues & CLUE_B) != 0;
            award(g, CLUE_B, 150);
            if (!already)
                flash(g, "BAD RESOLVER FOUND +150");
            return 1;
        }
        if (equal_ci(cmd, "resolvectl query")) {
            push(g, "USAGE: resolvectl query HOSTNAME|ADDRESS...");
            return 1;
        }
        if (starts_ci(cmd, "resolvectl query ")) {
            char name[64];
            last_token(cmd, name, sizeof(name));
            char line[TERM_COLS];
            snprintf(line, sizeof(line), "%.42s: RESOLVE FAILED: NAME SERVERS UNREACHABLE", name);
            push(g, line);
            push(g, "DNS SERVER: 10.99.99.99:53 (TIMEOUT)");
            int already = (g->clues & CLUE_C) != 0;
            award(g, CLUE_C, 250);
            if (!already)
                flash(g, "DNS FAILURE CONFIRMED +250");
            return 1;
        }
        if (equal_ci(cmd, "dig") || starts_ci(cmd, "dig ") || starts_ci(cmd, "host ") ||
            starts_ci(cmd, "nslookup ") || starts_ci(cmd, "getent hosts ")) {
            char name[64] = ".";
            if (!equal_ci(cmd, "dig"))
                last_token(cmd, name, sizeof(name));
            if (starts_ci(cmd, "getent hosts ")) {
                char line[TERM_COLS];
                snprintf(line,
                         sizeof(line),
                         "GETENT: %.55s: TEMPORARY FAILURE IN NAME RESOLUTION",
                         name);
                push(g, line);
            } else if (starts_ci(cmd, "host ")) {
                char line[TERM_COLS];
                snprintf(line,
                         sizeof(line),
                         "HOST %.55s: CONNECTION TIMED OUT; NO SERVERS COULD BE REACHED",
                         name);
                push(g, line);
            } else if (starts_ci(cmd, "nslookup ")) {
                push(g, ";; CONNECTION TIMED OUT; NO SERVERS COULD BE REACHED");
                push(g, "SERVER: 10.99.99.99#53");
            } else {
                char line[TERM_COLS];
                snprintf(line, sizeof(line), "; <<>> DIG <<>> %.55s", name);
                push(g, line);
                push(g, ";; CONNECTION TIMED OUT; NO SERVERS COULD BE REACHED");
                push(g, ";; SERVER: 10.99.99.99#53");
            }
            int already = (g->clues & CLUE_C) != 0;
            award(g, CLUE_C, 250);
            if (!already)
                flash(g, "DNS FAILURE CONFIRMED +250");
            return 1;
        }
        if (equal_ci(cmd, "ping")) {
            push(g, "USAGE: ping [-c count] <host-or-address>");
            return 1;
        }
        if (starts_ci(cmd, "ping ")) {
            char target[64];
            if (last_token(cmd, target, sizeof(target))) {
                if (is_external_ipv4(target)) {
                    char line[TERM_COLS];
                    snprintf(line,
                             sizeof(line),
                             "64 BYTES FROM %.40s: ICMP_SEQ=1 TTL=117 TIME=12.1 MS",
                             target);
                    push(g, line);
                    push(g, "DIRECT IP CONNECTIVITY IS HEALTHY");
                    int already = (g->clues & CLUE_A) != 0;
                    award(g, CLUE_A, 100);
                    if (!already)
                        flash(g, "IP PATH VERIFIED +100");
                    return 1;
                }
                /* A hostname ping is also a perfectly valid way to discover
                   that name resolution is the broken layer. */
                if (strchr(target, '.') && !parse_ipv4(target, NULL, NULL, NULL, NULL)) {
                    char line[TERM_COLS];
                    snprintf(line,
                             sizeof(line),
                             "PING: %.55s: TEMPORARY FAILURE IN NAME RESOLUTION",
                             target);
                    push(g, line);
                    int already = (g->clues & CLUE_C) != 0;
                    award(g, CLUE_C, 250);
                    if (!already)
                        flash(g, "DNS FAILURE CONFIRMED +250");
                    return 1;
                }
            }
        }
        return 0;
    }

    /* Challenge 2: APP-02 really starts with ENS3 administratively down.
       Diagnostic output, remediation and validation all read the same state. */
    if (g->scenario == 1) {
        int up = (g->sim_flags & SIM_IFACE_UP) != 0;
        int dhcp = (g->sim_flags & SIM_IFACE_DHCP) != 0;
        if (equal_ci(cmd, "ip link") || equal_ci(cmd, "ip link show") ||
            equal_ci(cmd, "ip link show ens3")) {
            push(g, "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536 STATE UNKNOWN");
            if (up)
                push(g, "2: ENS3: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU 1500 STATE UP");
            else
                push(g, "2: ENS3: <BROADCAST,MULTICAST> MTU 1500 STATE DOWN");
            push(g, "    LINK/ETHER FA:16:3E:21:19:01 BRD FF:FF:FF:FF:FF:FF");
            int already = (g->clues & CLUE_A) != 0;
            award(g, CLUE_A, 100);
            if (!already)
                flash(g, "LINK STATE FOUND +100");
            return 1;
        }
        if (equal_ci(cmd, "ip addr") || equal_ci(cmd, "ip addr show") ||
            equal_ci(cmd, "ip addr show ens3")) {
            push(g, "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536  INET 127.0.0.1/8");
            if (dhcp) {
                push(g, "2: ENS3: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU 1500  INET 10.0.2.55/24");
                push(g, "    VALID_LFT 3598SEC PREFERRED_LFT 3598SEC");
            } else {
                push(g,
                     up ? "2: ENS3: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU 1500"
                        : "2: ENS3: <BROADCAST,MULTICAST> MTU 1500 STATE DOWN");
                push(g, "    NO INET ADDRESS");
            }
            int already = (g->clues & CLUE_B) != 0;
            award(g, CLUE_B, 150);
            if (!already)
                flash(g, dhcp ? "ADDRESS STATE VERIFIED +150" : "NO ADDRESS CONFIRMED +150");
            return 1;
        }
        if (equal_ci(cmd, "ip route") || equal_ci(cmd, "ip route show")) {
            if (dhcp) {
                push(g, "DEFAULT VIA 10.0.2.1 DEV ENS3 PROTO DHCP SRC 10.0.2.55");
                push(g, "10.0.2.0/24 DEV ENS3 PROTO KERNEL SCOPE LINK SRC 10.0.2.55");
            } else
                push(g, "<NO IPV4 ROUTES ON ENS3>");
            return 1;
        }
        if (starts_ci(cmd, "ip link set ")) {
            int wants_up = contains_ci(cmd, " up");
            int wants_down = contains_ci(cmd, " down");
            int ens3 = contains_ci(cmd, " ens3");
            if (!ens3) {
                char dev[48] = {0};
                last_token(cmd, dev, sizeof(dev));
                char m[TERM_COLS];
                snprintf(m, sizeof(m), "CANNOT FIND DEVICE \"%.24s\"", dev[0] ? dev : "UNKNOWN");
                push(g, m);
                return 1;
            }
            if (!wants_up && !wants_down) {
                push(g, "USAGE: ip link set [dev] ens3 { up | down }");
                return 1;
            }
            if (wants_down) {
                g->sim_flags &= ~(SIM_IFACE_UP | SIM_IFACE_DHCP | SIM_IFACE_VALIDATED);
                flash(g, "ENS3 ADMINISTRATIVELY DOWN");
                return 1;
            }
            g->sim_flags |= SIM_IFACE_UP | SIM_IFACE_DHCP;
            g->sim_flags &= ~SIM_IFACE_VALIDATED;
            push(g, "SYSTEMD-NETWORKD: ENS3: GAINED CARRIER");
            push(g, "SYSTEMD-NETWORKD: ENS3: DHCPV4 ADDRESS 10.0.2.55/24 VIA 10.0.2.1");
            flash(g, "ENS3 UP - DHCP LEASE ACQUIRED");
            return 1;
        }
        if (starts_ci(cmd, "ping ")) {
            char target[48];
            if (last_token(cmd, target, sizeof(target))) {
                int valid_target = equal_ci(target, "10.0.2.1") || is_external_ipv4(target);
                if (valid_target) {
                    if (dhcp) {
                        char line[TERM_COLS];
                        snprintf(line,
                                 sizeof(line),
                                 "64 BYTES FROM %.32s: ICMP_SEQ=1 TTL=64 TIME=0.8 MS",
                                 target);
                        push(g, line);
                        push(g, "APP-02 NETWORK PATH VERIFIED");
                        g->sim_flags |= SIM_IFACE_VALIDATED;
                        flash(g, "NETWORK PATH VALIDATED");
                    } else {
                        push(g, "PING: CONNECT: NETWORK IS UNREACHABLE");
                    }
                    return 1;
                }
            }
        }
        return 0;
    }

    /* Challenge 7 / INC-0007: host-local networking must follow the SSH
       context. The incident console starts on JUMP-01 because the scenario needs
       the OpenStack CLI; the host-local fault is on CMP-04. Once the player SSHs to CMP-04, ordinary Linux discovery must
       reveal the real bond and VLAN subinterface instead of the generic
       MGMT0 fallback. Conversely, host-local evidence must not leak while
       still attached to JUMP-01. */
    if (g->scenario == 6) {
        int on_cmp04 = equal_ci(g->session_host, "CMP-04");
        int ip_addr =
            (equal_ci(cmd, "ip addr") || equal_ci(cmd, "ip addr show") ||
             equal_ci(cmd, "ip addr show bond0") || equal_ci(cmd, "ip addr show bond0.214"));
        int ip_link =
            (equal_ci(cmd, "ip link") || equal_ci(cmd, "ip link show") ||
             equal_ci(cmd, "ip link show bond0") || equal_ci(cmd, "ip link show bond0.214"));
        int vlan_detail =
            equal_ci(cmd, "ip -d link show bond0.214") || equal_ci(cmd, "ip -d link bond0.214");
        int bond_detail = equal_ci(cmd, "cat /proc/net/bonding/bond0");
        int vlan_capture =
            (starts_ci(cmd, "tcpdump ") && contains_ci(cmd, "bond0") && contains_ci(cmd, "vlan"));

        if (ip_addr) {
            if (!on_cmp04)
                return 0; /* generic profile is correct for CMP-03 */
            push(g, "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536  INET 127.0.0.1/8");
            push(g, "2: ENO1: <BROADCAST,MULTICAST,SLAVE,UP,LOWER_UP> MTU 9000 MASTER BOND0");
            push(g, "3: ENO2: <BROADCAST,MULTICAST,SLAVE,UP,LOWER_UP> MTU 9000 MASTER BOND0");
            push(g,
                 "4: BOND0: <BROADCAST,MULTICAST,MASTER,UP,LOWER_UP> MTU 9000  INET 10.0.0.24/24");
            push(g, "5: BOND0.214@BOND0: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU 9000");
            return 1;
        }
        if (ip_link) {
            if (!on_cmp04)
                return 0;
            push(g,
                 "2: ENO1: <BROADCAST,MULTICAST,SLAVE,UP,LOWER_UP> MTU 9000 MASTER BOND0 STATE UP");
            push(g,
                 "3: ENO2: <BROADCAST,MULTICAST,SLAVE,UP,LOWER_UP> MTU 9000 MASTER BOND0 STATE UP");
            push(g, "4: BOND0: <BROADCAST,MULTICAST,MASTER,UP,LOWER_UP> MTU 9000 STATE UP");
            push(g, "5: BOND0.214@BOND0: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU 9000 STATE UP");
            return 1;
        }
        if (vlan_detail) {
            if (!on_cmp04) {
                push(g, "DEVICE \"BOND0.214\" DOES NOT EXIST ON THIS HOST");
                return 1;
            }
            push(g, "5: BOND0.214@BOND0: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU 9000");
            push(g, "    VLAN PROTOCOL 802.1Q ID 241 <REORDER_HDR>");
            int already = (g->clues & CLUE_B) != 0;
            award(g, CLUE_B, 150);
            if (!already)
                flash(g, "HOST VLAN MISMATCH +150");
            return 1;
        }
        if (bond_detail) {
            if (!on_cmp04) {
                push(g, "CAT: /PROC/NET/BONDING/BOND0: NO SUCH FILE OR DIRECTORY");
                return 1;
            }
            push(g, "ETHERNET CHANNEL BONDING DRIVER: V5.15");
            push(g, "BONDING MODE: IEEE 802.3AD DYNAMIC LINK AGGREGATION");
            push(g, "MII STATUS: UP   ACTIVE AGGREGATOR: 1");
            push(g, "SLAVE INTERFACE: ENO1   MII STATUS: UP   SPEED: 100000 MBPS");
            push(g, "SLAVE INTERFACE: ENO2   MII STATUS: UP   SPEED: 100000 MBPS");
            return 1;
        }
        if (vlan_capture) {
            if (!on_cmp04) {
                push(g, "TCPDUMP: BOND0: NO SUCH DEVICE EXISTS");
                return 1;
            }
            push(g, "LISTENING ON BOND0, LINK-TYPE EN10MB (ETHERNET)");
            push(g, "02:41:18 VLAN 241, ARP, REQUEST WHO-HAS 172.20.214.1 TELL 172.20.214.55");
            push(g, "EXPECTED PROVIDER VLAN IS 214");
            int already = (g->clues & CLUE_C) != 0;
            award(g, CLUE_C, 250);
            if (!already)
                flash(g, "WIRE TAG CONFIRMS MISMATCH +250");
            return 1;
        }
    }

    /* Challenge 8 / INC-0008: semantic MTU probing.  The network name is
       discoverable on JUMP-01; host-local MTU/path probes belong on CMP-05.
       Any host in 10.31.0.0/24 (or `gw`) is a valid destination and any
       requested payload larger than 1500 demonstrates the local ceiling. */
    if (g->scenario == 7) {
        int on_cmp05 = equal_ci(g->session_host, "CMP-05");
        int bond = (equal_ci(cmd, "ip link show bond0") || equal_ci(cmd, "ip link bond0") ||
                    equal_ci(cmd, "ip link show dev bond0"));
        if (bond) {
            if (!on_cmp05) {
                push(g, "DEVICE BOND0 IS NOT PRESENT ON THIS HOST; CHECK THE AFFECTED COMPUTE.");
                return 1;
            }
            push(g, "4: BOND0: <BROADCAST,MULTICAST,MASTER,UP,LOWER_UP> MTU 1500 STATE UP");
            push(g, "    LINK/ETHER 02:00:00:05:00:01  QLEN 1000");
            int already = (g->clues & CLUE_B) != 0;
            award(g, CLUE_B, 150);
            if (!already)
                flash(g, "UPLINK MTU MISMATCH +150");
            return 1;
        }
        if (equal_ci(cmd, "ping")) {
            push(g, "USAGE: ping [-M do] [-s bytes] <gw|10.31.0.x>");
            return 1;
        }
        if (starts_ci(cmd, "ping ")) {
            char target[64];
            if (!last_token(cmd, target, sizeof(target)))
                return 0;
            unsigned aa = 0, bb = 0, cc = 0, dd = 0;
            int same_subnet =
                equal_ci(target, "gw") || (parse_ipv4(target, &aa, &bb, &cc, &dd) && aa == 10 &&
                                           bb == 30 && cc == 0 && dd >= 1 && dd <= 254);
            if (!same_subnet)
                return 0;
            if (!on_cmp05) {
                push(g,
                     "PING: TENANT PATH IS NOT ROUTED FROM THIS MANAGEMENT HOST; SSH TO CMP-05.");
                return 1;
            }
            int size = 56;
            const char *sp = cmd;
            while ((sp = strstr(sp, "-s")) != NULL) {
                if ((sp == cmd || isspace((unsigned char)sp[-1])) &&
                    isspace((unsigned char)sp[2])) {
                    const char *n = sp + 2;
                    while (*n && isspace((unsigned char)*n))
                        n++;
                    if (isdigit((unsigned char)*n)) {
                        size = atoi(n);
                        break;
                    }
                }
                sp += 2;
            }
            const char *ip = equal_ci(target, "gw") ? "10.31.0.1" : target;
            if (size > 1500) {
                char a1[TERM_COLS];
                snprintf(
                    a1, sizeof(a1), "PING %.32s: MESSAGE TOO LONG, MTU=1500 (SIZE=%d)", ip, size);
                push(g, a1);
                push(g, "0 RECEIVED; LARGE PACKET CANNOT LEAVE BOND0 WITHOUT FRAGMENTATION");
                int already = (g->clues & CLUE_C) != 0;
                award(g, CLUE_C, 250);
                if (!already)
                    flash(g, "PMTU FAILURE CONFIRMED +250");
            } else {
                char a1[TERM_COLS];
                snprintf(a1, sizeof(a1), "64 BYTES FROM %s: ICMP_SEQ=1 TTL=64 TIME=0.7 MS", ip);
                push(g, a1);
                push(g, "SMALL PACKET PATH IS HEALTHY");
            }
            return 1;
        }
    }

    if (g->scenario != 0)
        return 0;

    /* Challenge 1 is the first stateful remediation pilot.  The initial route
       really changes when the player uses iproute2, and later probes see the
       changed state. */
    if (equal_ci(cmd, "ip route") || equal_ci(cmd, "ip route show")) {
        if (g->sim_flags & SIM_ROUTE_FIXED)
            push(g, "DEFAULT VIA 10.10.20.1 DEV ENS3");
        else if (!(g->sim_flags & SIM_ROUTE_DEFAULT_REMOVED))
            push(g, "DEFAULT VIA 10.10.31.1 DEV ENS3");
        push(g, "10.10.20.0/24 DEV ENS3 SRC 10.10.20.55");
        int already = (g->clues & CLUE_B) != 0;
        award(g, CLUE_B, 150);
        if (!already)
            flash(g,
                  (g->sim_flags & SIM_ROUTE_FIXED) ? "ROUTING TABLE VERIFIED +150"
                                                   : "SUSPICIOUS DEFAULT ROUTE +150");
        return 1;
    }
    if (starts_ci(cmd, "ip route del default") || starts_ci(cmd, "ip route delete default")) {
        if ((g->sim_flags & SIM_ROUTE_DEFAULT_REMOVED))
            push(g, "RTNETLINK ANSWERS: NO SUCH PROCESS");
        else {
            g->sim_flags |= SIM_ROUTE_DEFAULT_REMOVED;
            g->sim_flags &= ~(SIM_ROUTE_FIXED | SIM_ROUTE_VALIDATED);
            flash(g, "DEFAULT ROUTE REMOVED");
        }
        return 1;
    }
    if (starts_ci(cmd, "ip route replace default")) {
        if (contains_ci(cmd, "via 10.10.20.1") && contains_ci(cmd, "dev ens3")) {
            g->sim_flags |= SIM_ROUTE_FIXED;
            g->sim_flags &= ~(SIM_ROUTE_DEFAULT_REMOVED | SIM_ROUTE_VALIDATED);
            award(g, CLUE_B, 150);
            flash(g, "DEFAULT ROUTE UPDATED");
        } else
            push(g, "ERROR: EXPECTED 'IP ROUTE REPLACE DEFAULT VIA <GATEWAY> DEV <INTERFACE>'");
        return 1;
    }
    if (starts_ci(cmd, "ip route add default")) {
        if (!(contains_ci(cmd, "via 10.10.20.1") && contains_ci(cmd, "dev ens3"))) {
            push(g, "ERROR: EXPECTED 'IP ROUTE ADD DEFAULT VIA <GATEWAY> DEV <INTERFACE>'");
            return 1;
        }
        if (!(g->sim_flags & SIM_ROUTE_DEFAULT_REMOVED) && !(g->sim_flags & SIM_ROUTE_FIXED)) {
            push(g, "RTNETLINK ANSWERS: FILE EXISTS");
            push(g, "HINT: DELETE THE OLD DEFAULT OR USE 'IP ROUTE REPLACE'.");
            return 1;
        }
        g->sim_flags |= SIM_ROUTE_FIXED;
        g->sim_flags &= ~(SIM_ROUTE_DEFAULT_REMOVED | SIM_ROUTE_VALIDATED);
        award(g, CLUE_B, 150);
        flash(g, "DEFAULT ROUTE ADDED");
        return 1;
    }
    if (starts_ci(cmd, "ping ")) {
        char target[48];
        if (last_token(cmd, target, sizeof(target)) && is_external_ipv4(target)) {
            if (g->sim_flags & SIM_ROUTE_FIXED) {
                char line[TERM_COLS];
                snprintf(line,
                         sizeof(line),
                         "64 BYTES FROM %.32s: ICMP_SEQ=1 TTL=117 TIME=11.8 MS",
                         target);
                push(g, line);
                push(g, "EXTERNAL CONNECTIVITY RESTORED");
                int already = (g->clues & CLUE_C) != 0;
                g->sim_flags |= SIM_ROUTE_VALIDATED;
                award(g, CLUE_C, 250);
                if (!already)
                    flash(g, "REPAIRED PATH VALIDATED +250");
            } else {
                push(g, "FROM 10.10.20.55 ICMP_SEQ=1 DESTINATION HOST UNREACHABLE");
                push(g, "EXTERNAL PATH STILL FAILS");
            }
            return 1;
        }
    }
    return 0;
}

/* Compact UUID-like identifiers keep OpenStack table output realistic without
   consuming most of the 96-column terminal. They are deterministic per
   resource type/name so the same object keeps the same short ID whenever it
   appears in discovery output. */
static uint32_t short_uuid_hash(const char *kind, const char *name) {
    uint32_t h = 2166136261u;
    const char *parts[2] = {kind ? kind : "", name ? name : ""};
    for (int part = 0; part < 2; part++) {
        for (const unsigned char *p = (const unsigned char *)parts[part]; *p; p++) {
            unsigned char c = (unsigned char)tolower(*p);
            h ^= c;
            h *= 16777619u;
        }
        h ^= ':';
        h *= 16777619u;
    }
    /* Avoid visually uninteresting all-zero-ish prefixes. */
    h ^= 0x5a17c3e9u;
    return h;
}

static void short_uuid_for(const char *kind, const char *name, char out[9]) {
    snprintf(out, 9, "%08x", short_uuid_hash(kind, name));
}

/* OpenStack discovery behaves like an operator workflow: list first, then
   show. Derive object names from the active scenario's authored SHOW command
   so every SHOW-driven incident automatically gets a matching LIST path. */
static int
scenario_object_after_prefix(const GameState *g, const char *prefix, char *out, size_t cap) {
    const ScenarioInfo *sc = scenario_info(g);
    size_t n = strlen(prefix);
    for (size_t i = 0; i < 5; i++) {
        const char *c = sc->evidence[i].completion;
        if (!c)
            break;
        if (starts_ci(c, prefix) && c[n]) {
            snprintf(out, cap, "%s", c + n);
            return 1;
        }
    }
    return 0;
}

/* Server discovery is slightly broader than SHOW discovery. Operators often
   need `openstack server list` before they know the instance name used by a
   migration/action command. Mine every server object from authored
   `openstack server ... <server>` commands so migration/action incidents stay
   discoverable without magic prior knowledge. */
static size_t scenario_server_objects(const GameState *g, char out[][64], size_t cap) {
    const ScenarioInfo *sc = scenario_info(g);
    size_t n = 0;
    for (size_t i = 0; i < 5; i++) {
        const char *c = sc->evidence[i].completion;
        if (!c)
            break;
        if (!starts_ci(c, "openstack server "))
            continue;
        char tok[64] = {0};
        if (!last_token(c, tok, sizeof(tok)))
            continue;
        if (equal_ci(tok, "server") || equal_ci(tok, "list") || equal_ci(tok, "show") ||
            equal_ci(tok, "migration"))
            continue;
        int dup = 0;
        for (size_t j = 0; j < n; j++)
            if (equal_ci(out[j], tok)) {
                dup = 1;
                break;
            }
        if (!dup && n < cap)
            snprintf(out[n++], 64, "%s", tok);
    }
    return n;
}

static int openstack_discovery_list(GameState *g, const char *cmd) {
    char obj[64] = {0}, id[9];
    /* The Updated At column is the last Nova service heartbeat, not the
       exact moment the compute died.  In the final incident its 14:20 value
       deliberately corroborates the timestamp in the ticket. */
    if (equal_ci(cmd, "openstack compute service list")) {
        push(g, "HOST     BINARY        STATUS   STATE  UPDATED AT");
        push(g, "CMP-03   nova-compute  enabled  up     14:28");
        push(g, "CMP-07   nova-compute  enabled  up     14:28");
        push(g,
             g->scenario == 55 ? "CMP-09   nova-compute  enabled  down   14:20"
                               : "CMP-09   nova-compute  enabled  up     14:28");
        push(g, "CMP-15   nova-compute  enabled  up     14:28");
        return 1;
    }
    if (equal_ci(cmd, "openstack network list")) {
        scenario_object_after_prefix(g, "openstack network show ", obj, sizeof(obj));
        push(g, "ID        NAME                 STATUS");
        short_uuid_for("network", "internal", id);
        {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%s  %-20s ACTIVE", id, "internal");
            push(g, m);
        }
        if (obj[0]) {
            char m[TERM_COLS];
            short_uuid_for("network", obj, id);
            snprintf(m, sizeof(m), "%s  %-20s ACTIVE", id, obj);
            push(g, m);
        }
        short_uuid_for("network", "public", id);
        {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%s  %-20s ACTIVE", id, "public");
            push(g, m);
        }
        return 1;
    }
    if (equal_ci(cmd, "openstack port list")) {
        scenario_object_after_prefix(g, "openstack port show ", obj, sizeof(obj));
        push(g, "ID        NAME                 STATUS");
        if (obj[0]) {
            char m[TERM_COLS];
            short_uuid_for("port", obj, id);
            snprintf(
                m, sizeof(m), "%s  %-20s %s", id, obj, (g->scenario == 12 ? "DOWN" : "ACTIVE"));
            push(g, m);
        }
        short_uuid_for("port", "management-port", id);
        {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%s  %-20s ACTIVE", id, "management-port");
            push(g, m);
        }
        return 1;
    }
    if (equal_ci(cmd, "openstack subnet list")) {
        scenario_object_after_prefix(g, "openstack subnet show ", obj, sizeof(obj));
        push(g, "ID        NAME                 CIDR");
        if (obj[0]) {
            char m[TERM_COLS];
            short_uuid_for("subnet", obj, id);
            snprintf(m, sizeof(m), "%s  %-20s 10.50.0.0/24", id, obj);
            push(g, m);
        }
        short_uuid_for("subnet", "management", id);
        {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%s  %-20s 10.0.0.0/24", id, "management");
            push(g, m);
        }
        return 1;
    }
    if (equal_ci(cmd, "openstack server list")) {
        char servers[5][64];
        size_t server_n = scenario_server_objects(g, servers, 5);
        push(g, "ID        NAME                 STATUS");
        for (size_t i = 0; i < server_n; i++) {
            char m[TERM_COLS];
            short_uuid_for("server", servers[i], id);
            snprintf(m,
                     sizeof(m),
                     "%s  %-20s %s",
                     id,
                     servers[i],
                     (contains_ci(servers[i], "build") ? "BUILD" : "ACTIVE"));
            push(g, m);
        }
        short_uuid_for("server", "ops-canary", id);
        {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%s  %-20s ACTIVE", id, "ops-canary");
            push(g, m);
        }
        return 1;
    }
    if (equal_ci(cmd, "openstack volume list")) {
        scenario_object_after_prefix(g, "openstack volume show ", obj, sizeof(obj));
        push(g, "ID        NAME                 STATUS");
        if (obj[0]) {
            char m[TERM_COLS];
            short_uuid_for("volume", obj, id);
            snprintf(m, sizeof(m), "%s  %-20s available", id, obj);
            push(g, m);
        }
        short_uuid_for("volume", "scratch", id);
        {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%s  %-20s available", id, "scratch");
            push(g, m);
        }
        return 1;
    }
    if (equal_ci(cmd, "openstack security group list")) {
        if (!scenario_object_after_prefix(g, "openstack security group show ", obj, sizeof(obj)))
            scenario_object_after_prefix(
                g, "openstack security group rule list ", obj, sizeof(obj));
        push(g, "ID        NAME                 DESCRIPTION");
        if (obj[0]) {
            char m[TERM_COLS];
            short_uuid_for("security-group", obj, id);
            snprintf(m, sizeof(m), "%s  %-20s application security group", id, obj);
            push(g, m);
        }
        short_uuid_for("security-group", "default", id);
        {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%s  %-20s default security group", id, "default");
            push(g, m);
        }
        return 1;
    }
    if (equal_ci(cmd, "openstack loadbalancer list")) {
        scenario_object_after_prefix(g, "openstack loadbalancer show ", obj, sizeof(obj));
        push(g, "ID        NAME                 PROVISIONING  OPERATING");
        if (obj[0]) {
            char m[TERM_COLS];
            const char *operating = (g->scenario == 44) ? "DEGRADED" : "ERROR";
            short_uuid_for("loadbalancer", obj, id);
            snprintf(m, sizeof(m), "%s  %-20s ACTIVE         %s", id, obj, operating);
            push(g, m);
        }
        return 1;
    }
    if (equal_ci(cmd, "openstack loadbalancer healthmonitor list")) {
        scenario_object_after_prefix(
            g, "openstack loadbalancer healthmonitor show ", obj, sizeof(obj));
        push(g, "ID        NAME                 TYPE  DELAY  TIMEOUT");
        if (obj[0]) {
            char m[TERM_COLS];
            short_uuid_for("healthmonitor", obj, id);
            snprintf(m, sizeof(m), "%s  %-20s HTTP  5      3", id, obj);
            push(g, m);
        }
        return 1;
    }
    return 0;
}

/* Discover interface names that the current scenario explicitly talks about.
   The early POC used a generic MGMT0 fallback for broad `ip a` / `ip link`
   probes.  That is misleading once an incident names a real device such as
   enp129s0f0, ens4, bond0, or a VLAN subinterface.  Build a lightweight
   host-local inventory from the authored evidence instead. */
static int is_iface_token(const char *t) {
    if (!t || !*t)
        return 0;
    return starts_ci(t, "enp") || starts_ci(t, "ens") || starts_ci(t, "eno") ||
           starts_ci(t, "bond") || starts_ci(t, "pf");
}

static void iface_token_add(char out[][24], size_t *n, size_t cap, const char *tok) {
    if (!tok || !*tok || !is_iface_token(tok) || *n >= cap)
        return;
    for (size_t i = 0; i < *n; i++)
        if (equal_ci(out[i], tok))
            return;
    snprintf(out[*n], 24, "%.23s", tok);
    for (char *q = out[*n]; *q; q++)
        *q = (char)toupper((unsigned char)*q);
    (*n)++;
}

static void collect_iface_tokens(const char *text, char out[][24], size_t *n, size_t cap) {
    if (!text)
        return;
    char tok[32];
    size_t ti = 0;
    for (const char *p = text;; p++) {
        unsigned char c = (unsigned char)*p;
        int keep = (isalnum(c) || c == '.' || c == '_' || c == '-');
        if (keep && ti + 1 < sizeof(tok))
            tok[ti++] = (char)c;
        else {
            if (ti) {
                tok[ti] = 0;
                iface_token_add(out, n, cap, tok);
                ti = 0;
            }
            if (!c)
                break;
        }
    }
}

static size_t scenario_interface_names(const GameState *g, char out[][24], size_t cap) {
    const ScenarioInfo *sc = scenario_info(g);
    size_t n = 0;
    if (!sc || cap == 0)
        return 0;
    for (int i = 0; i < 5; i++) {
        const EvidenceRule *e = &sc->evidence[i];
        if (!e->completion)
            break;
        /* Switch CLI ports such as eth1/22 are not Linux interfaces on the
           current node, so do not mine interface names from switch commands. */
        if (starts_ci(e->completion, "switch "))
            continue;
        if (starts_ci(e->completion, "ip ") || starts_ci(e->completion, "ethtool") ||
            starts_ci(e->completion, "tcpdump ") || starts_ci(e->completion, "bridge ") ||
            starts_ci(e->completion, "devlink ") ||
            starts_ci(e->completion, "cat /proc/net/bonding/")) {
            collect_iface_tokens(e->completion, out, &n, cap);
            collect_iface_tokens(e->match, out, &n, cap);
            /* Outputs can reveal a parent device (e.g. bond0) that is not in
               the typed command. Only mine them for host-local evidence. */
            collect_iface_tokens(e->out1, out, &n, cap);
            collect_iface_tokens(e->out2, out, &n, cap);
        }
    }
    return n;
}

static int scenario_iface_absent(const GameState *g, const char *iface) {
    const ScenarioInfo *sc = scenario_info(g);
    if (!sc)
        return 0;
    for (int i = 0; i < 5; i++) {
        const EvidenceRule *e = &sc->evidence[i];
        if (!e->completion)
            break;
        if (!contains_ci(e->completion, iface) && !contains_ci(e->match, iface))
            continue;
        /* A representor explicitly described as NO MATCH / NONE is absent;
           do not make a broad `ip a` magically create it. */
        if ((e->out1 &&
             (contains_ci(e->out1, "NO MATCH") || contains_ci(e->out1, "NOT PRESENT"))) ||
            (e->out2 && (contains_ci(e->out2, "NO MATCH") || contains_ci(e->out2, "NETDEV: NONE"))))
            return 1;
    }
    return 0;
}

static int scenario_interface_view(GameState *g, const char *cmd) {
    int want_addr = equal_ci(cmd, "ip addr") || equal_ci(cmd, "ip addr show");
    int want_link = equal_ci(cmd, "ip link") || equal_ci(cmd, "ip link show");
    if (!want_addr && !want_link)
        return 0;
    const char *focus = scenario_focus_host(g);
    /* Only claim a scenario-specific inventory when we are actually on the
       affected host. Otherwise the generic management-host profile is safer. */
    if (!focus || !*focus || !equal_ci(g->session_host, focus))
        return 0;
    char ifaces[10][24];
    size_t n = scenario_interface_names(g, ifaces, 10);
    if (!n)
        return 0;
    push(g,
         want_addr ? "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536  INET 127.0.0.1/8"
                   : "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536 STATE UNKNOWN");
    int idx = 2, shown = 0;
    for (size_t i = 0; i < n; i++) {
        if (scenario_iface_absent(g, ifaces[i]))
            continue;
        int mtu = (starts_ci(ifaces[i], "ENS") ? 1500 : 9000);
        /* A scenario that explicitly reports an MTU for this interface wins. */
        const ScenarioInfo *sc = scenario_info(g);
        for (int eidx = 0; eidx < 5; eidx++) {
            const EvidenceRule *e = &sc->evidence[eidx];
            if (!e->completion)
                break;
            if (!contains_ci(e->completion, ifaces[i]) && !contains_ci(e->match, ifaces[i]))
                continue;
            if ((e->out1 && contains_ci(e->out1, "MTU 1500")) ||
                (e->out2 && contains_ci(e->out2, "MTU 1500")))
                mtu = 1500;
            if ((e->out1 && contains_ci(e->out1, "MTU 9000")) ||
                (e->out2 && contains_ci(e->out2, "MTU 9000")))
                mtu = 9000;
        }
        char line[TERM_COLS];
        if (strchr(ifaces[i], '.'))
            snprintf(line,
                     sizeof(line),
                     "%d: %.23s@BOND0: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU %d STATE UP",
                     idx++,
                     ifaces[i],
                     mtu);
        else if (starts_ci(ifaces[i], "BOND"))
            snprintf(line,
                     sizeof(line),
                     "%d: %.23s: <BROADCAST,MULTICAST,MASTER,UP,LOWER_UP> MTU %d STATE UP",
                     idx++,
                     ifaces[i],
                     mtu);
        else
            snprintf(line,
                     sizeof(line),
                     "%d: %.23s: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU %d STATE UP",
                     idx++,
                     ifaces[i],
                     mtu);
        push(g, line);
        shown++;
        if (want_addr) {
            char mac[TERM_COLS];
            snprintf(mac,
                     sizeof(mac),
                     "    LINK/ETHER 02:00:%02X:%02X:%02X:%02X",
                     (g->scenario + 1) & 255,
                     (int)i & 255,
                     0x10 + (int)i,
                     0x20 + (int)i);
            push(g, mac);
        }
    }
    return shown > 0;
}

static int generic_ss(GameState *g, const char *cmd) {
    if (!equal_ci(cmd, "ss") && !starts_ci(cmd, "ss "))
        return 0;

    /* Parse compact/split short-option groups semantically. The simulator does
       not care about option ordering (-tnp == -ntp), but -l still means
       listening sockets only, so it must not magically reveal established or
       SYN-SENT connections. Unknown non-option arguments are tolerated like
       normal ss filter expressions. */
    int listen_only = 0, tcp = 0, udp = 0, saw_proto = 0;
    const char *p = cmd + 2;
    while (*p) {
        while (*p && isspace((unsigned char)*p))
            p++;
        if (!*p || *p == '|')
            break;
        if (*p == '-') {
            p++;
            if (*p == '-') {
                while (*p && !isspace((unsigned char)*p))
                    p++;
                continue;
            }
            while (*p && !isspace((unsigned char)*p)) {
                char c = (char)tolower((unsigned char)*p++);
                if (c == 'l')
                    listen_only = 1;
                else if (c == 't') {
                    tcp = 1;
                    saw_proto = 1;
                } else if (c == 'u') {
                    udp = 1;
                    saw_proto = 1;
                }
            }
        } else
            while (*p && !isspace((unsigned char)*p))
                p++;
    }
    if (!saw_proto) {
        tcp = 1;
        udp = 1;
    }

    push(g, "NETID STATE    RECV-Q SEND-Q LOCAL ADDRESS:PORT      PEER ADDRESS:PORT       PROCESS");
    if (g->scenario == 28 && tcp && !listen_only) {
        push(g,"TCP   SYN-SENT 0      1      10.0.0.27:40218         10.0.0.28:49152         USERS:((QEMU-KVM))");
        int already = (g->clues & CLUE_C) != 0;
        award(g, CLUE_C, 250);
        if (!already)
            flash(g, "TRANSPORT PATH CONFIRMED +250");
        return 1;
    }
    if (g->scenario == 33 && tcp && !listen_only) {
        push(g,"TCP   ESTAB    0      0      10.0.0.27:43812         10.0.0.11:5672          USERS:((NOVA-COMPUTE))");
        push(g,"TCP   SYN-SENT 0      1      10.0.0.27:43814         10.0.0.12:5672          USERS:((NOVA-COMPUTE))");
        push(g,"TCP   ESTAB    0      0      10.0.0.27:43816         10.0.0.13:5672          USERS:((NOVA-COMPUTE))");
        int already = (g->clues & CLUE_C) != 0;
        award(g, CLUE_C, 250);
        if (!already)
            flash(g, "CLIENT IMPACT MAPPED +250");
        return 1;
    }
    if (listen_only) {
        if (tcp)
            push(g,"TCP   LISTEN   0      128    0.0.0.0:22              0.0.0.0:*               USERS:((SSHD))");
        if (udp)
            push(g,"UDP   UNCONN   0      0      127.0.0.53:53           0.0.0.0:*               USERS:((SYSTEMD-RESOLVE))");
    } else {
        if (tcp)
            push(g,"TCP   ESTAB    0      0      10.0.0.100:22           10.0.0.10:51622         USERS:((SSHD))");
        if (udp)
            push(g,"UDP   UNCONN   0      0      127.0.0.53:53           0.0.0.0:*               USERS:((SYSTEMD-RESOLVE))");
    }
    return 1;
}

/* Small, host-local virtual filesystem. /etc discovery works on every Linux
   node; Prometheus is installed only on the monitoring jump host in INC-0051.
   `ls` does not award evidence, and neither fabricated files nor arbitrary
   `cat` paths are automatically accepted. */
static int virtual_ls(GameState *g, const char *cmd) {
    if (!equal_ci(cmd, "ls") && !starts_ci(cmd, "ls "))
        return 0;
    /* Preserve authored evidence such as `ls -l /etc/keystone/fernet-keys/`. */
    if (starts_ci(cmd, "ls -") && !equal_ci(cmd, "ls -a") && !equal_ci(cmd, "ls -l") &&
        !equal_ci(cmd, "ls -l /etc") && !equal_ci(cmd, "ls -l /") &&
        !equal_ci(cmd, "ls -l /var/log"))
        return 0;
    const char *path = equal_ci(cmd, "ls") ? "." : cmd + 3;
    if (equal_ci(path, "-a") || equal_ci(path, "-l") || equal_ci(path, ".")) {
        push(g, "README.txt  logs  scripts");
        return 1;
    }
    if (equal_ci(path, "/") || equal_ci(path, "-l /")) {
        push(g, "bin  boot  dev  etc  home  lib  opt  proc  run  snap  sys  tmp  usr  var");
        return 1;
    }
    if (equal_ci(path, "/etc") || equal_ci(path, "/etc/") || equal_ci(path, "-l /etc")) {
        push(g, "apt  cron.d  hosts  netplan  resolv.conf  ssh  systemd");
        if (g->scenario == 50 && is_jump_host(g->session_host))
            push(g, "prometheus");
        return 1;
    }
    /* INC-0053: use ordinary directory exploration to find the Nova API
       logs, without pretending the same files exist on every remote host. */
    if (equal_ci(path, "/var/log") || equal_ci(path, "/var/log/") ||
        equal_ci(path, "-l /var/log")) {
        push(g, "apt  auth.log  dpkg.log  journal  kern.log  syslog");
        if (g->scenario == 52 && host_role(g->session_host) == HOST_ROLE_CONTROL)
            push(g, "nova");
        return 1;
    }
    if (equal_ci(path, "/var/log/nova") || equal_ci(path, "/var/log/nova/")) {
        if (g->scenario == 52 && host_role(g->session_host) == HOST_ROLE_CONTROL)
            push(g, "nova-api.log  nova-conductor.log");
        else
            push(g, "ls: cannot access '/var/log/nova': No such file or directory");
        return 1;
    }
    if (starts_ci(path, "/var/log/nova/")) {
        if (g->scenario == 52 && host_role(g->session_host) == HOST_ROLE_CONTROL &&
            (equal_ci(path, "/var/log/nova/nova-api.log") ||
             equal_ci(path, "/var/log/nova/nova-conductor.log")))
            push(g, path + 14);
        else
            push(g, "ls: cannot access path: No such file or directory");
        return 1;
    }
    if (equal_ci(path, "/etc/prometheus") || equal_ci(path, "/etc/prometheus/")) {
        if (g->scenario == 50 && is_jump_host(g->session_host))
            push(g, "prometheus.yml  targets.yml");
        else
            push(g, "ls: cannot access '/etc/prometheus': No such file or directory");
        return 1;
    }
    if (starts_ci(path, "/etc/prometheus/")) {
        if (g->scenario == 50 && is_jump_host(g->session_host) &&
            (equal_ci(path, "/etc/prometheus/prometheus.yml") ||
             equal_ci(path, "/etc/prometheus/targets.yml")))
            push(g, path + 16); /* basename: /etc/prometheus/ is 16 characters */
        else
            push(g, "ls: cannot access path: No such file or directory");
        return 1;
    }
    push(g, "ls: cannot access path: No such file or directory");
    return 1;
}

/* INC-0051 requires real investigative context: Prometheus configuration on
   JUMP-01, tenant ICMP from PROBE-01, and source-compute capture on CMP-07.
   This runs BEFORE static evidence matching so a wrong-host probe never scores. */
static int incident51_command(GameState *g, const char *cmd) {
    if (g->scenario != 50)
        return 0;
    if (equal_ci(cmd, "cat /etc/prometheus/prometheus.yml") ||
        equal_ci(cmd, "cat /etc/prometheus/targets.yml") ||
        equal_ci(cmd, "cat /etc/cloudops/checks.yaml")) {
        if (!is_jump_host(g->session_host)) {
            push(g, "cat: monitoring configuration is not installed on this host.");
            push(g, "Prometheus configuration is managed on JUMP-01.");
            return 1;
        }
        if (equal_ci(cmd, "cat /etc/cloudops/checks.yaml")) {
            push(g, "cat: /etc/cloudops/checks.yaml: No such file or directory");
            return 1;
        }
        if (equal_ci(cmd, "cat /etc/prometheus/targets.yml")) {
            push(g, "# Tenant probe inventory; NOT an active Prometheus scrape job");
            push(g, "tenant_network: tenant-prod");
            push(g, "probe: { host: PROBE-01, ip: 10.80.0.10 }");
            push(g, "destination: { server: WEB-51, ip: 10.80.0.20 }");
            return 1;
        }
        push(g, "global: { scrape_interval: 15s }");
        push(g, "scrape_configs:");
        push(g, "  - job_name: openstack-api");
        push(g, "    static_configs:");
        push(g, "      - targets: ['nova.internal:8774', 'neutron.internal:9696']");
        push(g, "# NO USER-PATH PROBE CONFIGURED");
        int already = (g->clues & CLUE_A) != 0;
        award(g, CLUE_A, 100);
        if (!already)
            flash(g, "MONITORS ARE API-ONLY +100");
        return 1;
    }
    if (equal_ci(cmd, "openstack server list")) {
        push(g, "ID        NAME       STATUS  NETWORKS");
        push(g, "49C05101  PROBE-01   ACTIVE  tenant-prod=10.80.0.10");
        push(g, "49C05102  WEB-51     ACTIVE  tenant-prod=10.80.0.20");
        return 1;
    }
    if (starts_ci(cmd, "openstack server show ")) {
        char server[48];
        last_token(cmd, server, sizeof(server));
        if (equal_ci(server, "probe-01") || equal_ci(server, "49c05101")) {
            push(g, "name: PROBE-01   status: ACTIVE");
            push(g, "addresses: tenant-prod=10.80.0.10");
            push(g, "OS-EXT-SRV-ATTR:host: CMP-07");
        } else if (equal_ci(server, "web-51") || equal_ci(server, "49c05102")) {
            push(g, "name: WEB-51     status: ACTIVE");
            push(g, "addresses: tenant-prod=10.80.0.20");
            push(g, "OS-EXT-SRV-ATTR:host: CMP-09");
        } else
            push(g, "ERROR: No server with that name or ID exists.");
        return 1;
    }
    if ((equal_ci(cmd, "ip addr") || equal_ci(cmd, "ip addr show")) &&
        (equal_ci(g->session_host, "PROBE-01") || equal_ci(g->session_host, "WEB-51"))) {
        push(g, "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536  INET 127.0.0.1/8");
        push(g,
             equal_ci(g->session_host, "PROBE-01")
                 ? "2: ENS3: <UP,LOWER_UP> MTU 1450  INET 10.80.0.10/24"
                 : "2: ENS3: <UP,LOWER_UP> MTU 1450  INET 10.80.0.20/24");
        return 1;
    }
    if ((equal_ci(cmd, "ip link") || equal_ci(cmd, "ip link show") || equal_ci(cmd, "ip addr") ||
         equal_ci(cmd, "ip addr show")) &&
        equal_ci(g->session_host, "CMP-07")) {
        push(g, "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536 STATE UNKNOWN");
        push(g, "2: BOND0: <BROADCAST,MULTICAST,MASTER,UP,LOWER_UP> MTU 9000 STATE UP");
        push(g, "3: BR-INT: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU 9000 STATE UP");
        return 1;
    }
    if (starts_ci(cmd, "ping ")) {
        char ip[48];
        last_token(cmd, ip, sizeof(ip));
        if (equal_ci(ip, "10.80.0.20") || equal_ci(ip, "web-51")) {
            if (!equal_ci(g->session_host, "PROBE-01")) {
                push(g, "PING: THIS HOST IS NOT THE TENANT-PROD SOURCE PROBE.");
                push(g, "RUN THE USER-PATH TEST FROM PROBE-01 (SEE /etc/prometheus/targets.yml).");
            } else {
                push(g, "PING 10.80.0.20 (10.80.0.20): 56 DATA BYTES");
                push(g, "3 PACKETS TRANSMITTED, 0 RECEIVED, 100% PACKET LOSS");
                push(g, "VM HEALTH DASHBOARD STILL GREEN");
                int already = (g->clues & CLUE_B) != 0;
                award(g, CLUE_B, 150);
                if (!already)
                    flash(g, "USER PATH FAILS +150");
            }
            return 1;
        }
    }
    if (starts_ci(cmd, "tcpdump ") && contains_ci(cmd, "6081")) {
        if (!equal_ci(g->session_host, "CMP-07")) {
            push(g, "NO RELEVANT SOURCE-TUNNEL CAPTURE ON THIS NODE.");
            push(g, "DISCOVER THE PROBE COMPUTE WITH: openstack server show probe-01");
        } else if ((contains_ci(cmd, "-ni bond0") || contains_ci(cmd, "-i bond0") ||
                    contains_ci(cmd, "-i BOND0")) &&
                   contains_ci(cmd, "udp") && contains_ci(cmd, "port 6081")) {
            push(g, "CMP-07 -> CMP-09: UDP 6081 GENEVE PACKETS LEAVE CMP-07");
            push(g, "NO RETURN GENEVE TRAFFIC FROM CMP-09");
            int already = (g->clues & CLUE_C) != 0;
            award(g, CLUE_C, 250);
            if (!already)
                flash(g, "DATA-PLANE FAILURE FOUND +250");
        } else {
            push(g, "NO RELEVANT GENEVE FRAMES ON THIS INTERFACE/FILTER.");
            push(g, "USE 'ip link show' TO FIND THE SOURCE UNDERLAY INTERFACE.");
        }
        return 1;
    }
    return 0;
}

static int generic_command(GameState *g, const char *cmd) {
    if (equal_ci(cmd, "ninja-role")) {
        push_role_summary(g);
        return 1;
    }
    /* INC-0028: once Nova identifies COMPUTE-10, the operator must be able to
       discover the libvirt domain name instead of being expected to know
       `instance-000009` in advance. */
    if (g->scenario == 27 && (equal_ci(cmd, "virsh list") || equal_ci(cmd, "virsh list --all"))) {
        push(g, " ID   NAME                 STATE");
        if (equal_ci(g->session_host, "CMP-10")) {
            push(g, " 9    instance-000009      paused");
            push(g, " 12   instance-000012      running");
        } else {
            push(g, " -    <NO APP-09 DOMAIN ON THIS COMPUTE>");
        }
        return 1;
    }
    if (equal_ci(cmd, "systemctl list-units") ||
        equal_ci(cmd, "systemctl list-units --type=service") ||
        equal_ci(cmd, "systemctl list-units --type service")) {
        const char *svc[20];
        size_t n = host_services(g->session_host, svc, 20);
        push(g, "UNIT                               LOAD   ACTIVE SUB     DESCRIPTION");
        for (size_t i = 0; i < n; i++) {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%-34s loaded active running simulated service", svc[i]);
            push(g, m);
        }
        if (!n)
            push(g, "NO SYSTEMD SERVICE INVENTORY ON THIS NODE.");
        return 1;
    }
    if (starts_ci(cmd, "systemctl status ") || starts_ci(cmd, "systemctl is-active ") ||
        starts_ci(cmd, "systemctl restart ") || starts_ci(cmd, "systemctl start ") ||
        starts_ci(cmd, "systemctl stop ")) {
        char unit[64], tool[32];
        first_token(cmd, tool, sizeof(tool));
        if (command_unit(cmd, tool, unit, sizeof(unit)) &&
            host_service_available(g->session_host, unit)) {
            char m[TERM_COLS];
            if (starts_ci(cmd, "systemctl is-active "))
                push(g, "active");
            else if (starts_ci(cmd, "systemctl restart ") || starts_ci(cmd, "systemctl start ") ||
                     starts_ci(cmd, "systemctl stop ")) {
                snprintf(m,
                         sizeof(m),
                         "SYSTEMD ACTION ACCEPTED FOR %.48s.SERVICE ON %.23s",
                         unit,
                         g->session_host);
                push(g, m);
            } else {
                snprintf(m, sizeof(m), "● %s.service - simulated service", unit);
                push(g, m);
                push(g, "   Loaded: loaded (/lib/systemd/system/...; enabled)");
                push(g, "   Active: active (running)");
            }
            return 1;
        }
    }
    if (equal_ci(cmd, "systemctl")) {
        push(g, "USAGE: systemctl {status|is-active|restart|list-units} [UNIT]");
        return 1;
    }
    if (starts_ci(cmd, "which ") || starts_ci(cmd, "command -v ")) {
        char tool[48];
        if (!last_token(cmd, tool, sizeof(tool)))
            return 0;
        if (host_tool_available(g->session_host, tool, tool)) {
            const char *base = host_tool_path(tool);
            char m[TERM_COLS];
            if (base) {
                if (base[strlen(base) - 1] == '/')
                    snprintf(m, sizeof(m), "%s%s", base, tool);
                else
                    snprintf(m, sizeof(m), "%s", base);
                push(g, m);
            } else {
                snprintf(m, sizeof(m), "/usr/bin/%s", tool);
                push(g, m);
            }
        } else if (starts_ci(cmd, "which ")) {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "%s NOT FOUND IN PATH ON %s", tool, g->session_host);
            push(g, m);
        }
        return 1;
    }
    if (equal_ci(cmd, "journalctl")) {
        push(g, "-- JOURNAL BEGINS AT BOOT --");
        push(g, "USE: journalctl -u <unit>   OR systemctl list-units --type=service");
        return 1;
    }
    if (starts_ci(cmd, "journalctl -u ")) {
        char unit[64], tool[32];
        first_token(cmd, tool, sizeof(tool));
        if (command_unit(cmd, tool, unit, sizeof(unit)) &&
            host_service_available(g->session_host, unit)) {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "-- LOGS FOR %.48s.SERVICE ON %.23s --", unit, g->session_host);
            push(g, m);
            push(g, "NO INCIDENT-SPECIFIC ENTRIES MATCH THIS QUERY.");
            return 1;
        }
    }
    /* A few intentionally undocumented sysadmin Easter eggs. Keep them out of
       HELP and completion so they are actually discoveries. */
    if (equal_ci(cmd, "sudo make me a sandwich")) {
        push(g, "OKAY. SANDWICH REQUEST SCHEDULED ON HOST WITH TRAIT CUSTOM_TOASTER.");
        flash(g, "+1 OPERATOR MORALE");
        return 1;
    }
    if (equal_ci(cmd, "xyzzy")) {
        push(g, "A HIDDEN CHASSIS APPEARS IN SOUTHBOUND FOR 300 MS, THEN VANISHES.");
        push(g, "YOU DECIDE NOT TO FILE A BUG.");
        return 1;
    }
    if (equal_ci(cmd, "cat /etc/motd")) {
        push(g, "*** CLOUD OPS ***  TRUST, BUT VERIFY THE DATA PLANE.");
        push(g, "TODAY'S TIP: GREEN DASHBOARDS DO NOT GUARANTEE HAPPY PACKETS.");
        return 1;
    }
    if (equal_ci(cmd, "rm -rf /") || equal_ci(cmd, "sudo rm -rf /")) {
        push(g, "OPERATION BLOCKED BY CHANGE CONTROL. NICE TRY.");
        g->pending_sfx = SFX_TERMINAL_BELL;
        return 1;
    }
    if (equal_ci(cmd, "ping 127.0.0.1") || equal_ci(cmd, "ping localhost")) {
        push(g, "64 BYTES FROM 127.0.0.1: ICMP_SEQ=1 TTL=64 TIME=0.03 MS");
        push(g, "LOOPBACK IS FINE. THE CLOUD MAY STILL BE ON FIRE.");
        return 1;
    }
    if (generic_ping(g, cmd))
        return 1;
    if (scenario_interface_view(g, cmd))
        return 1;
    if (equal_ci(cmd, "ip")) {
        push(g, "USAGE: ip { addr | route | link } [show ...]");
        return 1;
    }
    if (equal_ci(cmd, "ip addr") || equal_ci(cmd, "ip addr show")) {
        /* Scenario evidence may be more specific; this is a safe fallback. */
        push(g, "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536");
        push(g, "2: MGMT0: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU 1500  INET 10.0.0.100/24");
        return 1;
    }
    if (equal_ci(cmd, "ip route") || equal_ci(cmd, "ip route show")) {
        push(g, "DEFAULT VIA 10.0.0.1 DEV MGMT0");
        push(g, "10.0.0.0/24 DEV MGMT0 PROTO KERNEL SCOPE LINK SRC 10.0.0.100");
        return 1;
    }
    if (equal_ci(cmd, "ip link") || equal_ci(cmd, "ip link show")) {
        push(g, "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536 STATE UNKNOWN");
        push(g, "2: MGMT0: <BROADCAST,MULTICAST,UP,LOWER_UP> MTU 1500 STATE UP");
        return 1;
    }
    if (openstack_discovery_list(g, cmd))
        return 1;
    if (equal_ci(cmd, "juju")) {
        push(g, "USAGE: juju status [application] | juju run <unit> <action>");
        return 1;
    }
    if (equal_ci(cmd, "openstack")) {
        push(g, "USAGE: openstack <service> <action> [arguments]");
        push(g, "TRY TAB COMPLETION FOR OBJECTS AVAILABLE IN THE CURRENT INCIDENT.");
        return 1;
    }
    if (equal_ci(cmd, "ovs-vsctl")) {
        push(g, "USAGE: ovs-vsctl [options] <command>");
        return 1;
    }
    if (equal_ci(cmd, "ovn-sbctl")) {
        push(g, "USAGE: ovn-sbctl [options] <command>");
        return 1;
    }
    if (equal_ci(cmd, "rabbitmqctl")) {
        push(g, "USAGE: rabbitmqctl <command> [arguments]");
        return 1;
    }
    if (equal_ci(cmd, "ceph")) {
        push(g, "USAGE: ceph <command> [options]");
        return 1;
    }
    return 0;
}

static void show_incident(GameState *g) {
    const ScenarioInfo *s = scenario_info(g);
    push(g, s->incident1);
    push(g, s->incident2);
    g->pending_sfx = SFX_INCIDENT;
}

static int required_clues_found(const GameState *g) {
    const ScenarioInfo *s = scenario_info(g);
    return (g->clues & s->required_clues) == s->required_clues;
}

/* Resolution is a state transition, not a generic shell command. Check the
 * incident's required evidence and update score/progress only once. */
static void resolve_current(GameState *g) {
    const ScenarioInfo *s = scenario_info(g);
    /* A successful resolve is idempotent. Players may retry failed resolve
       attempts while investigating, but an incident that has already been
       resolved must never award points or re-arm the success celebration. */
    if (g->solved) {
        char msg[TERM_COLS];
        snprintf(msg,
                 sizeof(msg),
                 "%s IS ALREADY RESOLVED. TYPE NEXT (OR PRESS ENTER) TO CONTINUE.",
                 s->id);
        push(g, msg);
        return;
    }
    if (!required_clues_found(g)) {
        push(g, "RESOLUTION REJECTED: INSUFFICIENT EVIDENCE. KEEP INVESTIGATING.");
        g->score = (g->score >= 100) ? g->score - 100 : 0;
        flash(g, "GUESSING PENALTY -100");
        return;
    }
    if (g->scenario == 0 && !(g->sim_flags & SIM_ROUTE_FIXED)) {
        push(g, "ROOT CAUSE IDENTIFIED, BUT THE BAD DEFAULT ROUTE IS STILL ACTIVE.");
        push(g, "APPLY A REAL IPROUTE2 FIX, VALIDATE EXTERNAL CONNECTIVITY, THEN RESOLVE.");
        flash(g, "REMEDIATION REQUIRED");
        return;
    }
    if (g->scenario == 0 && !(g->sim_flags & SIM_ROUTE_VALIDATED)) {
        push(g, "ROUTE IS REPAIRED, BUT USER-FACING CONNECTIVITY HAS NOT BEEN VALIDATED.");
        push(g, "PING ANY EXTERNAL IP OF YOUR CHOICE, THEN RESOLVE.");
        flash(g, "VALIDATION REQUIRED");
        return;
    }
    if (g->scenario == 1 && !(g->sim_flags & SIM_IFACE_UP)) {
        push(g, "ROOT CAUSE IDENTIFIED, BUT ENS3 IS STILL ADMINISTRATIVELY DOWN.");
        push(g, "BRING THE DISCOVERED INTERFACE UP, THEN VERIFY ADDRESSING AND CONNECTIVITY.");
        flash(g, "REMEDIATION REQUIRED");
        return;
    }
    if (g->scenario == 1 && !(g->sim_flags & SIM_IFACE_DHCP)) {
        push(g, "ENS3 IS UP, BUT APP-02 STILL HAS NO DHCP ADDRESS.");
        push(g, "VERIFY NETWORKD/DHCP STATE BEFORE DECLARING THE INCIDENT RESOLVED.");
        flash(g, "ADDRESS REQUIRED");
        return;
    }
    if (g->scenario == 1 && !(g->sim_flags & SIM_IFACE_VALIDATED)) {
        push(g, "ENS3 HAS AN ADDRESS, BUT CONNECTIVITY HAS NOT BEEN VALIDATED.");
        push(g, "PING THE DISCOVERED GATEWAY OR ANY EXTERNAL IP, THEN RESOLVE.");
        flash(g, "VALIDATION REQUIRED");
        return;
    }
    if (g->scenario == 35 && !(g->sim_flags & SIM_MYSQL_RECOVERED)) {
        push(g, "ROOT CAUSE IDENTIFIED, BUT THE MYSQL INNODB CLUSTER IS STILL IN COMPLETE OUTAGE.");
        push(g, "RUN REBOOT-CLUSTER-FROM-COMPLETE-OUTAGE ON THE JUJU LEADER UNIT.");
        flash(g, "RECOVERY ACTION REQUIRED");
        return;
    }
    if (g->scenario == 35 && !(g->sim_flags & SIM_MYSQL_VALIDATED)) {
        push(g, "RECOVERY ACTION COMPLETED, BUT CLUSTER HEALTH HAS NOT BEEN VALIDATED.");
        push(g, "RUN JUJU STATUS MYSQL-INNODB-CLUSTER AND CONFIRM ALL THREE UNITS ARE ACTIVE.");
        flash(g, "VALIDATION REQUIRED");
        return;
    }
    char a[TERM_COLS], b[TERM_COLS];
    snprintf(a, sizeof(a), "REMEDIATION: %.79s", s->remediation);
    snprintf(b, sizeof(b), "VALIDATION: %.80s", s->validation);
    push(g, a);
    push(g, b);
    g->solved = 1;
    g->score += 500;
    g->celebration_ms = 1800;
    g->pending_sfx = SFX_SUCCESS;
    if (g->lb_connected)
        g->lb_action = LB_ACTION_UPDATE;
    char msg[TERM_COLS];
    snprintf(msg, sizeof(msg), "%s RESOLVED. ROOT CAUSE: %.55s. +500", s->id, s->root_cause);
    push(g, msg);
    flash(g, "INCIDENT RESOLVED");
}

static void advance_scenario(GameState *g) {
    if (!g->solved) {
        push(g, "CURRENT INCIDENT IS NOT RESOLVED YET.");
        g->pending_sfx = SFX_TERMINAL_BELL;
        return;
    }
    if (g->scenario + 1 >= CAMPAIGN_SCENARIOS) {
        g->campaign_complete = 1;
        g->solved = 0;
        g->clues = 0;
        g->term_count = 0;
        history_clear(g);
        push(g, "SHIFT COMPLETE - ALL CAMPAIGN INCIDENTS RESOLVED");
        push(g, "TYPE EXIT TO LOG OFF, OR LOAD TO REVISIT YOUR SAVED SESSION");
        flash(g, "CAMPAIGN COMPLETE");
        return;
    }
    g->scenario++;
    g->solved = 0;
    g->clues = 0;
    g->sim_flags = 0;
    g->input_len = 0;
    g->input[0] = 0;
    history_clear(g);
    announce_scenario(g, 1);
    flash(g, "NEW INCIDENT RECEIVED");
}

/* INC-0048: make the suspect physical port discoverable from the compute
   NIC's LLDP neighbor before requiring a switch-side counter inspection.
   Read-only discovery never awards points; the correct peer counters do. */
static int incident48_topology_command(GameState *g, const char *cmd) {
    if (g->scenario != 47)
        return 0;
    if (equal_ci(cmd, "lldpctl") || starts_ci(cmd, "lldpctl ")) {
        if (!equal_ci(g->session_host, "CMP-09")) {
            push(g, "NO INCIDENT-RELATED LLDP NEIGHBOR ON THIS HOST. CHECK CMP-09.");
        } else if (equal_ci(cmd, "lldpctl") || equal_ci(cmd, "lldpctl enp1s0f0")) {
            push(g, "INTERFACE: ENP1S0F0  LINK: UP  SPEED: 100GB/S");
            push(g, "LLDP NEIGHBOR: TOR-SW-01  PORT ID: ETH1/31");
            push(g, "NEIGHBOR PORT DESCRIPTION: CMP-09 ENP1S0F0");
        } else {
            push(g, "LLDPCTL: NO NEIGHBOR DATA FOR THAT INTERFACE ON CMP-09.");
        }
        return 1;
    }
    if (equal_ci(cmd, "switch") || equal_ci(cmd, "switch port")) {
        push(g, "USAGE: switch port {list | show <port> | counters <port>}");
        return 1;
    }
    if (equal_ci(cmd, "switch port list")) {
        push(g, "PORT     ADMIN  OPER  SPEED  NEIGHBOR   NEIGHBOR INTERFACE");
        push(g, "ETH1/29  UP     UP    100G   CMP-07     ENP129S0F0");
        push(g, "ETH1/31  UP     UP    100G   CMP-09     ENP1S0F0");
        push(g, "ETH1/33  UP     UP    100G   CMP-15     ENP129S0F0");
        return 1;
    }
    if (starts_ci(cmd, "switch port show ")) {
        if (equal_ci(cmd, "switch port show eth1/31")) {
            push(g, "PORT ETH1/31: LINK UP  SPEED 100G  FEC RS-FEC");
            push(g, "DESCRIPTION: CMP-09 / ENP1S0F0  MODULE: QSFP28");
        } else if (equal_ci(cmd, "switch port show eth1/29") ||
                   equal_ci(cmd, "switch port show eth1/33")) {
            push(g, "PORT: LINK UP  SPEED 100G  FEC RS-FEC  MODULE: QSFP28");
            push(g, "HEALTH: OK  NO PHY ALARMS");
        } else
            push(g, "SWITCH: PORT NOT FOUND. TRY: switch port list");
        return 1;
    }
    if (equal_ci(cmd, "switch port show")) {
        push(g, "USAGE: switch port show <port>   (USE: switch port list)");
        return 1;
    }
    if (equal_ci(cmd, "switch port counters") || starts_ci(cmd, "switch port counters ")) {
        /* Permit the scenario evidence rule only for the discovered, exact
           port. Prefix matching must not score on eth1/310 or wrong ports. */
        if (equal_ci(cmd, "switch port counters eth1/31"))
            return 0;
        if (equal_ci(cmd, "switch port counters eth1/29") ||
            equal_ci(cmd, "switch port counters eth1/33")) {
            push(g, "CRC ERRORS: 0");
            push(g, "FEC UNCORRECTABLE: 0");
        } else
            push(g, "SWITCH: PORT NOT FOUND OR MISSING. TRY: switch port list");
        return 1;
    }
    return 0;
}

/* INC-0052: accept either the kernel ring buffer or its syslog mirror,
   but only on the compute that reports the NIC watchdog fault.  Keep this
   independent of the broad evidence substring matcher: otherwise a dmesg
   invocation on an unrelated controller would receive the same NIC clue. */
static int incident52_kernel_command(GameState *g, const char *cmd) {
    if (g->scenario != 51)
        return 0;
    int ring = equal_ci(cmd, "dmesg") || equal_ci(cmd, "dmesg -T") ||
               starts_ci(cmd, "dmesg | tail") || starts_ci(cmd, "dmesg | grep ");
    int logfile = equal_ci(cmd, "cat /var/log/kern.log") ||
                  starts_ci(cmd, "cat /var/log/kern.log | tail") ||
                  starts_ci(cmd, "cat /var/log/kern.log | grep ");
    if (!ring && !logfile)
        return 0;
    /* Simulate grep filtering: arbitrary nonmatching terms must not become
       an alternate magic way of collecting the NIC watchdog evidence. */
    if (contains_ci(cmd, "| grep") && !contains_ci(cmd, "mlx5") && !contains_ci(cmd, "watchdog") &&
        !contains_ci(cmd, "timeout") && !contains_ci(cmd, "tx cq") && !contains_ci(cmd, "netdev")) {
        push(g, "NO MATCHING KERNEL LOG ENTRIES.");
        return 1;
    }
    if (!equal_ci(g->session_host, "CMP-09")) {
        push(g, "NO COMPUTE-09 NIC WATCHDOG EVENTS IN THIS HOST'S KERNEL LOG.");
        push(g, "KERNEL LOGS ARE HOST-LOCAL; INSPECT THE AFFECTED COMPUTE.");
        return 1;
    }
    push(g, "MLX5_CORE: HEALTH ERROR: TX CQ TIMEOUT");
    push(g, "NETDEV WATCHDOG: TRANSMIT QUEUE 7 TIMED OUT");
    int already = (g->clues & CLUE_D) != 0;
    award(g, CLUE_D, 275);
    if (!already)
        flash(g, "MULTI-FAULT ROOT CAUSE +275");
    return 1;
}

/* INC-0053: a traceable Nova API -> RabbitMQ investigation. Players start
   on CTRL-02 and discover /var/log/nova through ls /var/log. An API timeout
   reveals req-7a91; correlating that ID with the absence of conductor log
   entries points to RabbitMQ, where the queue has no active consumers.
   The Ceph scrub warning is optional and is reported only from CEPH-01. */
static int incident53_command(GameState *g, const char *cmd) {
    if (g->scenario != 52)
        return 0;
    const int correct_ctrl = equal_ci(g->session_host, "CTRL-02");
    const int api_log =
        (equal_ci(cmd, "tail -n 30 /var/log/nova/nova-api.log") ||
         equal_ci(cmd, "tail /var/log/nova/nova-api.log") ||
         equal_ci(cmd, "cat /var/log/nova/nova-api.log") ||
         equal_ci(cmd, "journalctl -u nova-api -n 30") || equal_ci(cmd, "journalctl -u nova-api"));
    if (api_log) {
        if (!correct_ctrl) {
            push(g, "NO MATCHING NOVA API TIMEOUT ON THIS HOST; CHECK THE AFFECTED CONTROLLER.");
            return 1;
        }
        push(g, "nova-api.log: ERROR [req-7a91] POST /servers TIMED OUT AFTER 60S");
        push(g, "nova-api.log: INFO [req-7a91] DISPATCHED RPC TO NOVA-CONDUCTOR");
        push(g, "nova-api.log: ERROR [req-7a91] MessagingTimeout: NO RPC REPLY");
        int already = (g->clues & CLUE_A) != 0;
        award(g, CLUE_A, 100);
        if (!already)
            flash(g, "FAILED API REQUEST FOUND +100");
        return 1;
    }
    if (equal_ci(cmd, "tail -n 30 /var/log/nova/nova-conductor.log") ||
        equal_ci(cmd, "cat /var/log/nova/nova-conductor.log")) {
        push(g,
             correct_ctrl
                 ? "nova-conductor.log: SERVICE STARTED; NO REQUESTS PROCESSED IN LAST 10 MIN"
                 : "NO MATCHING CONDUCTOR LOG ON THIS HOST.");
        return 1;
    }
    if (starts_ci(cmd, "grep ") && contains_ci(cmd, "/var/log/nova/")) {
        if (!correct_ctrl) {
            push(g, "grep: no matching request logs on this host.");
            return 1;
        }
        if (!contains_ci(cmd, "req-7a91")) {
            push(g, "NO MATCHING REQUEST ID IN NOVA LOGS.");
            return 1;
        }
        if (!contains_ci(cmd, "/var/log/nova/*.log")) {
            push(g, "SEARCH BOTH API AND CONDUCTOR LOGS: grep <request-id> /var/log/nova/*.log");
            return 1;
        }
        if (!(g->clues & CLUE_A)) {
            push(g, "DISCOVER THE FAILED REQUEST ID IN nova-api.log BEFORE TRACING IT.");
            return 1;
        }
        push(g, "nova-api.log: [req-7a91] POST /servers; RPC SENT TO NOVA-CONDUCTOR");
        push(g, "nova-api.log: [req-7a91] MessagingTimeout AFTER 60S");
        push(g, "nova-conductor.log: NO ENTRY FOR req-7a91 (RPC NOT CONSUMED)");
        int already = (g->clues & CLUE_B) != 0;
        award(g, CLUE_B, 200);
        if (!already)
            flash(g, "REQUEST PATH TRACED +200");
        return 1;
    }
    if (equal_ci(cmd, "rabbitmqctl list_queues")) {
        if (!correct_ctrl) {
            push(g, "CHECK RABBITMQ QUEUES ON CTRL-02 FOR THE AFFECTED REQUEST.");
            return 1;
        }
        push(g, "QUEUE NAMES:");
        push(g, "nova-conductor.q  nova-scheduler.q  notifications.q");
        push(g, "FOR CONSUMER HEALTH: rabbitmqctl list_queues name consumers messages_ready");
        return 1;
    }
    if (starts_ci(cmd, "rabbitmqctl list_queues ")) {
        if (!correct_ctrl) {
            push(g, "NO INCIDENT-RELATED RPC QUEUE ON THIS CONTROLLER.");
            return 1;
        }
        if (!equal_ci(cmd, "rabbitmqctl list_queues name consumers messages_ready")) {
            push(g, "USAGE: rabbitmqctl list_queues name consumers messages_ready");
            return 1;
        }
        push(g, "NAME                CONSUMERS  MESSAGES_READY");
        push(g, "nova-conductor.q     0          311");
        push(g, "nova-scheduler.q     2          0");
        push(g, "notifications.q      1          0");
        int already = (g->clues & CLUE_C) != 0;
        award(g, CLUE_C, 300);
        if (!already)
            flash(g, "MISSING RPC CONSUMERS FOUND +300");
        return 1;
    }
    if (equal_ci(cmd, "ceph -s")) {
        if (!equal_ci(g->session_host, "CEPH-01")) {
            push(g, "CEPH STATUS IS AVAILABLE FROM THE STORAGE HOST CEPH-01.");
            return 1;
        }
        push(g, "CLUSTER: HEALTH_WARN - 1 OSD REPORTS SLOW SCRUB OPERATIONS");
        push(g, "OSDS: 12 UP / 12 IN; CLIENT IO HEALTHY; PG 7.2 SCRUB DELAYED");
        push(g, "NO CORRELATION WITH NOVA API REQUEST req-7a91 OR RABBITMQ CONSUMERS");
        return 1; /* Decoy context, no mandatory evidence or points. */
    }
    /* Don't let arbitrary log invocations replay unrelated static evidence. */
    if ((starts_ci(cmd, "tail ") || starts_ci(cmd, "cat ")) && contains_ci(cmd, "/var/log/nova/")) {
        push(g, "NO SUCH INCIDENT LOG FILE OR NO MATCHING REQUEST ON THIS HOST.");
        return 1;
    }
    return 0;
}

/* INC-0054: correlate faults across distinct Linux hosts before probing
   the switch.  All data is discoverable: the incident gives the 13:00 log
   window, LLDP reveals TOR-SW-01, and port list reveals the uplink.  No
   invented cloudops command or undiscoverable uplink alias is accepted. */
static int incident54_command(GameState *g, const char *cmd) {
    if (g->scenario != 53)
        return 0;
    const uint32_t logs = SIM_CASCADE_RMQ_LOG | SIM_CASCADE_CEPH_LOG | SIM_CASCADE_OVN_LOG;
    if (starts_ci(cmd, "journalctl -u ")) {
        int kind = 0;
        if (starts_ci(cmd, "journalctl -u rabbitmq-server"))
            kind = 1;
        else if (starts_ci(cmd, "journalctl -u ceph-osd"))
            kind = 2;
        else if (starts_ci(cmd, "journalctl -u ovn-controller"))
            kind = 3;
        if (kind) {
            const char *correct = kind == 1 ? "CTRL-02" : kind == 2 ? "CEPH-01" : "CMP-07";
            if (!equal_ci(g->session_host, correct)) {
                push(g, "NO RELEVANT SERVICE EVENTS ON THIS HOST; CHECK THE AFFECTED NODE.");
                return 1;
            }
            if (!contains_ci(cmd, "--since \"13:00\"") && !contains_ci(cmd, "--since 13:00")) {
                push(g,"JOURNAL HAS MANY ENTRIES. NARROW TO THE INCIDENT WINDOW WITH --since \"13:00\".");
                return 1;
            }
            if (kind == 1) {
                push(g, "13:03:01 RABBITMQ PEER CONNECTION LOST: CTRL-03");
                push(g, "13:03:08 RABBITMQ RECONNECTING TO CLUSTER PEERS");
                g->sim_flags |= SIM_CASCADE_RMQ_LOG;
            } else if (kind == 2) {
                push(g, "13:03:12 CEPH-OSD HEARTBEAT TIMEOUT");
                push(g, "13:03:18 CEPH SLOW OPS: NETWORK COMMUNICATION DEGRADED");
                g->sim_flags |= SIM_CASCADE_CEPH_LOG;
            } else {
                push(g, "13:04:02 OVN-CONTROLLER: SOUTHBOUND DB CONNECTION LOST");
                push(g, "13:04:10 OVN-CONTROLLER: RECONNECTING TO SBDB");
                g->sim_flags |= SIM_CASCADE_OVN_LOG;
            }
            if ((g->sim_flags & logs) == logs) {
                int already = (g->clues & CLUE_A) != 0;
                award(g, CLUE_A, 150);
                if (!already)
                    flash(g, "COMMON TIMELINE FOUND +150");
            } else
                push(g, "COMPARE THE 13:00+ EVENTS ON CTRL-02, CEPH-01 AND CMP-07.");
            return 1;
        }
    }
    if (equal_ci(cmd, "lldpctl") || starts_ci(cmd, "lldpctl ")) {
        if (!equal_ci(g->session_host, "CMP-07") && !equal_ci(g->session_host, "CEPH-01")) {
            push(g,"NO RELEVANT LLDP TOPOLOGY FROM THIS HOST. TRY AN AFFECTED COMPUTE OR STORAGE NODE.");
        } else if (!equal_ci(cmd, "lldpctl") && !equal_ci(cmd, "lldpctl bond0") &&
                   !equal_ci(cmd, "lldpctl enp129s0f0")) {
            push(g, "LLDPCTL: NO NEIGHBOR FOR THAT INTERFACE. TRY lldpctl.");
        } else if (equal_ci(g->session_host, "CMP-07")) {
            push(g, "INTERFACE: ENP129S0F0  LLDP NEIGHBOR: TOR-SW-01");
            push(g, "PORT ID: ETH1/47  PORT DESCRIPTION: CMP-07 DATA/FABRIC");
        } else {
            push(g, "INTERFACE: ENP129S0F0  LLDP NEIGHBOR: TOR-SW-01");
            push(g, "PORT ID: ETH1/48  PORT DESCRIPTION: CEPH-01 STORAGE/FABRIC");
        }
        return 1;
    }
    if (equal_ci(cmd, "switch") || equal_ci(cmd, "switch port")) {
        push(g, "USAGE: switch port {list | counters <port> | show <port>}");
        return 1;
    }
    if (equal_ci(cmd, "switch port list")) {
        push(g, "PORT     OPER      NEIGHBOR  PURPOSE");
        push(g, "ETH1/47  UP        CMP-07    COMPUTE OVERLAY");
        push(g, "ETH1/48  UP        CEPH-01   STORAGE");
        push(g, "ETH1/49  FLAPPING  AGG-01    SHARED AGGREGATION UPLINK");
        push(g, "ETH1/50  DOWN      AGG-01    REDUNDANT AGGREGATION UPLINK");
        return 1;
    }
    if (equal_ci(cmd, "switch port counters") || starts_ci(cmd, "switch port counters ")) {
        if (equal_ci(cmd, "switch port counters eth1/49")) {
            push(g, "PORT ETH1/49  CRC ERRORS: 192831  RX DROPS: 88211");
            push(g, "LINK FLAPS: 17  LAST FLAP: 13:02:51");
            int already = (g->clues & CLUE_B) != 0;
            award(g, CLUE_B, 200);
            if (!already)
                flash(g, "SHARED FABRIC FAULT +200");
        } else if (equal_ci(cmd, "switch port counters eth1/47") ||
                   equal_ci(cmd, "switch port counters eth1/48") ||
                   equal_ci(cmd, "switch port counters eth1/50")) {
            push(g, "PORT COUNTERS: CRC ERRORS 0  RX DROPS 0  LINK FLAPS 0");
        } else
            push(g, "SWITCH: NO SUCH PORT. USE: switch port list");
        return 1;
    }
    if (equal_ci(cmd, "switch port show") || starts_ci(cmd, "switch port show ")) {
        if (equal_ci(cmd, "switch port show eth1/49")) {
            push(g, "PORT ETH1/49  NEIGHBOR AGG-01  MODE: TRUNK  OPER: FLAPPING");
            push(g, "TRUNK VLANS: 120 CONTROL, 130 STORAGE, 140 OVERLAY");
            push(g, "REDUNDANCY: SECONDARY UPLINK ETH1/50 IS DOWN");
            int already = (g->clues & CLUE_C) != 0;
            award(g, CLUE_C, 300);
            if (!already)
                flash(g, "CASCADE EXPLAINED +300");
        } else if (equal_ci(cmd, "switch port show eth1/50")) {
            push(g, "PORT ETH1/50  NEIGHBOR AGG-01  OPER: DOWN  ROLE: SECONDARY UPLINK");
        } else if (equal_ci(cmd, "switch port show eth1/47") ||
                   equal_ci(cmd, "switch port show eth1/48")) {
            push(g, "PORT UP  MODE: ACCESS/TRUNK  NEIGHBOR LINK HEALTHY");
        } else
            push(g, "SWITCH: NO SUCH PORT. USE: switch port list");
        return 1;
    }
    if (equal_ci(cmd, "cloudops timeline --last 10m") || starts_ci(cmd, "cloudops deps ") ||
        starts_ci(cmd, "cloudops timeline")) {
        push(g, "CLOUDOPS IS NOT A DIAGNOSTIC SHORTCUT FOR THIS INCIDENT.");
        push(g,"CORRELATE JOURNALCTL ON SERVICE HOSTS; DISCOVER THE TOR UPLINK USING LLDP AND SWITCH PORT LIST.");
        return 1;
    }
    return 0;
}

/* INC-0056: final multi-fault incident. No opaque cloudops shortcut, no
   guessed NIC, and no cross-host evidence. Timed event logs from the three
   distinct nodes are necessary for correlation; the service inventory gives
   the compute identity and its last heartbeat to the player. */
static int incident56_command(GameState *g, const char *cmd) {
    if (g->scenario != 55)
        return 0;
    const uint32_t needed = SIM_FINAL_NOVA_LOG | SIM_FINAL_RMQ_LOG | SIM_FINAL_SB_LOG;
    if (starts_ci(cmd, "cloudops")) {
        push(g, "cloudops: command not found. USE NATIVE OPENSTACK AND LINUX DIAGNOSTICS.");
        return 1;
    }
    if (equal_ci(cmd, "juju status")) {
        if (!is_jump_host(g->session_host)) {
            push(g, "JUJU CLIENT AND CREDENTIALS ARE AVAILABLE ON JUMP-01.");
            return 1;
        }
        push(g, "APPLICATION       UNIT/HOST              WORKLOAD");
        push(g, "rabbitmq-server   rabbitmq-server/1 CTRL-02 degraded");
        push(g, "ovn-central       ovn-central/0     CTRL-01 degraded");
        push(g, "nova-compute      nova-compute/9    CMP-09  blocked");
        return 1;
    }
    if (equal_ci(cmd, "ip link show") || equal_ci(cmd, "ip link")) {
        if (!equal_ci(g->session_host, "CMP-09"))
            return 0;
        push(g, "1: LO: <LOOPBACK,UP,LOWER_UP> MTU 65536 STATE UNKNOWN");
        push(g, "2: BOND0: <MASTER,UP,LOWER_UP> MTU 9000 STATE UP");
        push(g, "3: ENP129S0F0: <SLAVE,UP,LOWER_UP> MASTER BOND0");
        push(g, "4: ENP129S0F1: <SLAVE,UP> MASTER BOND0  NO-CARRIER");
        return 1;
    }
    if (equal_ci(cmd, "cat /proc/net/bonding/bond0")) {
        if (!equal_ci(g->session_host, "CMP-09")) {
            push(g, "cat: /proc/net/bonding/bond0: No such file or directory");
            return 1;
        }
        push(g, "BONDING MODE: IEEE 802.3AD  MII STATUS: UP");
        push(g, "SLAVE INTERFACE: ENP129S0F0  MII STATUS: UP");
        push(g, "SLAVE INTERFACE: ENP129S0F1  MII STATUS: DOWN");
        push(g, "LINK FAILURE COUNT: 23  LAST LINK EVENT: 14:20");
        return 1;
    }
    if (equal_ci(cmd, "ethtool -S enp129s0f1")) {
        if (!equal_ci(g->session_host, "CMP-09")) {
            push(g, "ETHTOOL: LOCAL NIC NOT PRESENT. CHECK OPENSTACK COMPUTE SERVICE INVENTORY.");
            return 1;
        }
        push(g, "NIC ENP129S0F1  RX_CRC_ERRORS: 99102");
        push(g, "LINK_DOWN_EVENTS_PHY: 23  LAST EVENT: 14:20");
        int already = (g->clues & CLUE_C) != 0;
        award(g, CLUE_C, 225);
        if (!already)
            flash(g, "FABRIC NIC FAILURE +225");
        return 1;
    }
    if (starts_ci(cmd, "ethtool -S ")) {
        push(g, "RX_CRC_ERRORS: 0  LINK_DOWN_EVENTS_PHY: 0");
        return 1;
    }
    if (equal_ci(cmd, "rabbitmqctl cluster_status")) {
        if (!equal_ci(g->session_host, "CTRL-02")) {
            push(g, "LOCAL VIEW IS NOT THE DEGRADED RABBITMQ SERVICE. CHECK JUJU STATUS.");
            return 1;
        }
        push(g, "RABBITMQ CLUSTER: CTRL-03 DOWN; QUORUM QUEUE DEGRADED");
        push(g, "NOVA RPC LATENCY > 90S  PEER LOSS SINCE 14:20");
        int already = (g->clues & CLUE_A) != 0;
        award(g, CLUE_A, 150);
        if (!already)
            flash(g, "CONTROL PLANE FAILURE +150");
        return 1;
    }
    if (equal_ci(cmd, "ovn-appctl -t ovsdb-server coverage/show")) {
        if (!equal_ci(g->session_host, "CTRL-01")) {
            push(g, "NO AFFECTED SOUTHBOUND DATABASE ON THIS HOST. CHECK JUJU STATUS.");
            return 1;
        }
        push(g, "SBDB TRANSACTION RATE: 142K/S  TRIGGER BACKLOG GROWING");
        push(g, "SBDB WRITE PRESSURE SINCE 14:20");
        int already = (g->clues & CLUE_B) != 0;
        award(g, CLUE_B, 175);
        if (!already)
            flash(g, "OVN PRESSURE FOUND +175");
        return 1;
    }
    if (starts_ci(cmd, "journalctl -u ")) {
        int kind = 0;
        if (starts_ci(cmd, "journalctl -u nova-compute"))
            kind = 1;
        else if (starts_ci(cmd, "journalctl -u rabbitmq-server"))
            kind = 2;
        else if (starts_ci(cmd, "journalctl -u ovsdb-server-sb"))
            kind = 3;
        if (kind) {
            const char *correct = kind == 1 ? "CMP-09" : kind == 2 ? "CTRL-02" : "CTRL-01";
            if (!equal_ci(g->session_host, correct)) {
                push(g, "NO INCIDENT EVENTS FOR THIS SERVICE ON THIS HOST.");
                return 1;
            }
            if (!contains_ci(cmd, "--since \"14:20\"") && !contains_ci(cmd, "--since 14:20")) {
                push(g, "USE --since \"14:20\" TO FILTER THE INCIDENT TIME WINDOW.");
                return 1;
            }
            if (kind == 1) {
                push(g, "14:20:04 NOVA-COMPUTE RPC RETRY; VM MIGRATION DEST UNREACHABLE");
                push(g, "14:20:08 BOND0 ENP129S0F1 LINK FLAPPING; CRC BURST");
                g->sim_flags |= SIM_FINAL_NOVA_LOG;
            } else if (kind == 2) {
                push(g, "14:20:14 RABBITMQ: CTRL-03 LOST QUORUM QUEUE MEMBER");
                push(g, "14:20:19 RPC TIMEOUTS FROM CONTROL PLANE");
                g->sim_flags |= SIM_FINAL_RMQ_LOG;
            } else {
                push(g, "14:20:21 OVN SBDB: TRANSACTION BACKLOG GROWING");
                push(g, "14:20:27 SBDB TRIGGER ACTIVITY EXCEEDS NORMAL BASELINE");
                g->sim_flags |= SIM_FINAL_SB_LOG;
            }
            if ((g->sim_flags & needed) == needed) {
                int already = (g->clues & CLUE_D) != 0;
                award(g, CLUE_D, 300);
                if (!already)
                    flash(g, "FAILURE DOMAINS CORRELATED +300");
            } else
                push(g, "COMPARE 14:20+ LOGS ON CMP-09, CTRL-02 AND CTRL-01.");
            return 1;
        }
    }
    return 0;
}

/* Match a diagnostic response and award only previously uncollected evidence. */
static void execute_evidence(GameState *g, const char *cmd) {
    if (context_guard(g, cmd))
        return;
    if (scenario_stateful_command(g, cmd))
        return;
    if (generic_ss(g, cmd))
        return;
    if (incident48_topology_command(g, cmd))
        return;
    if (incident51_command(g, cmd))
        return;
    if (incident52_kernel_command(g, cmd))
        return;
    if (incident53_command(g, cmd))
        return;
    if (incident54_command(g, cmd))
        return;
    if (incident56_command(g, cmd))
        return;
    if (virtual_ls(g, cmd))
        return;
    /* INC-0051 awards exclusively in its host-aware handler; never fall back
       to legacy substring matching for an invented host/command variation. */
    const EvidenceRule *e = (g->scenario == 50 || g->scenario == 52 || g->scenario == 55)
                                ? NULL
                                : scenario_match_evidence(g->scenario, cmd);
    /* No shortcut to INC-0052's kernel clue through DMESG substring matching. */
    if (g->scenario == 51 && e && e->clue == CLUE_D)
        e = NULL;
    if (e) {
        push(g, e->out1);
        push(g, e->out2);
        int already = (g->clues & e->clue) != 0;
        award(g, e->clue, e->points);
        if (!already && e->flash)
            flash(g, e->flash);
        return;
    }
    if (generic_command(g, cmd))
        return;
    push(g, "COMMAND NOT FOUND IN THE SIMULATED SHELL. TYPE HELP OR USE TAB.");
    g->pending_sfx = SFX_TERMINAL_BELL;
}

static void execute(GameState *g, const char *cmd) {
    char clean[TERM_COLS];
    canonicalize_command(cmd, clean, sizeof(clean));
    cmd = clean;
    char linebuf[TERM_COLS];
    snprintf(linebuf, sizeof(linebuf), "$ %.92s", cmd);
    push(g, linebuf);
    if (cmd[0] == 0)
        return;
    if (equal_ci(cmd, "HELP")) {
        const ScenarioInfo *s = scenario_info(g);
        push(g,"COMMANDS: INCIDENT, CAMPAIGN, HISTORY, TUTORIAL, RESOLVE, NEXT, JOIN, LEADERBOARD, LEAVE, SAVE, LOAD, CLEAR, EXIT");
        char h[TERM_COLS];
        snprintf(h, sizeof(h), "TOOLS: %.85s", s->help_tools);
        push(g, h);
        snprintf(h,
                 sizeof(h),
                 "SESSION: %s%s",
                 g->session_host,
                 g->ssh_depth ? " (SSH)" : " (INCIDENT CONSOLE)");
        push(g, h);
        push(g,"SHELL: HOSTNAME, WHOAMI, NINJA-ROLE, SSH <HOST>; EXIT LEAVES SSH BEFORE EXITING GAME.");
        push(g, "TOOLS/SERVICES ARE NODE-AWARE; TRY NINJA-ROLE OR SYSTEMCTL LIST-UNITS.");
        push(g, "NORMAL TOOL SYNTAX/OPTIONS ARE ACCEPTED; NON-CLUE PROBES DO NOT COST SCORE.");
        if (scenario_requires_openstack(g->scenario))
            push(g, "WORKFLOW: OPENSTACK CLI ON JUMP-01; SSH TO NODES FOR HOST-LOCAL DIAGNOSTICS.");
        if (g->scenario == 0)
            push(g, "VALIDATION: USE ANY EXTERNAL IP; THERE IS NO MAGIC PING TARGET.");
        if (g->scenario == 1)
            push(g,"APP-02: DISCOVER THE INTERFACE; FIX ITS STATE; THEN VALIDATE GATEWAY/EXTERNAL REACHABILITY.");
        if (g->scenario == 2)
            push(g, "DNS TESTS: USE ANY EXTERNAL IP AND ANY DNS NAME; THERE ARE NO MAGIC TARGETS.");
        if (g->scenario == 47)
            push(g,"PHY WORKFLOW: CHECK NIC ERRORS AND LLDPCTL ON CMP-09, THEN SSH TOR-SW-01 FOR SWITCH PORT LIST/COUNTERS.");
        if (g->scenario == 50)
            push(g,"MONITORING WORKFLOW: ls /etc, INSPECT PROMETHEUS, THEN TEST USER PATH; OPENSTACK SHOWS VM PLACEMENT.");
        if (g->scenario == 52)
            push(g,"NOVA WORKFLOW: ls /var/log, INSPECT NOVA API LOGS; TRACE REQUEST ID; CHECK RABBITMQ. CEPH IS OPTIONAL.");
        if (g->scenario == 53)
            push(g,"CASCADE: CORRELATE SERVICE LOGS SINCE 13:00 ON CTRL/CEPH/CMP; LLDP ON COMPUTE, SWITCH CLI ON TOR.");
        if (g->scenario == 55)
            push(g,"FINAL: OPENSTACK COMPUTE SERVICE LIST FOR LAST HEARTBEAT; JUJU STATUS FOR CONTROL HOSTS; CORRELATE 14:20 LOGS.");
        push(g, "KEYS: UP/DOWN HISTORY  TAB COMPLETE  CTRL+L CLEAR  F5 SAVE  F9 LOAD");
    } else if (equal_ci(cmd, "TUTORIAL")) {
        game_show_tutorial(g);
    } else if (equal_ci(cmd, "JOIN")) {
        g->lb_popup = LB_UI_JOIN;
        g->lb_join_field = 0;
        g->lb_message[0] = 0;
        if (!g->lb_server[0])
            snprintf(g->lb_server, sizeof(g->lb_server), "127.0.0.1:4747");
    } else if (starts_ci(cmd, "JOIN ")) {
        char spec[96] = {0}, user[21] = {0};
        if (sscanf(cmd + 5, "%95s %20s", spec, user) == 2) {
            snprintf(g->lb_server, sizeof(g->lb_server), "%s", spec);
            snprintf(g->lb_username, sizeof(g->lb_username), "%s", user);
            g->lb_action = LB_ACTION_JOIN;
            snprintf(g->lb_message, sizeof(g->lb_message), "CONNECTING TO %.55s...", spec);
        } else
            push(g, "USAGE: join [server[:port] username]   OR TYPE join FOR THE POPUP");
    } else if (equal_ci(cmd, "LEADERBOARD")) {
        if (g->lb_connected) {
            g->lb_popup = LB_UI_BOARD;
            g->lb_action = LB_ACTION_FETCH;
            snprintf(g->lb_message, sizeof(g->lb_message), "REFRESHING LEADERBOARD...");
        } else
            push(g, "LEADERBOARD: NOT JOINED. TYPE join TO CONNECT.");
    } else if (equal_ci(cmd, "LEAVE")) {
        if (g->lb_connected) {
            g->lb_action = LB_ACTION_LEAVE;
            push(g, "LEADERBOARD: LEAVING SESSION BOARD...");
        } else
            push(g, "LEADERBOARD: NOT JOINED.");
    } else if (equal_ci(cmd, "HOSTNAME") || equal_ci(cmd, "HOSTNAME -S")) {
        push(g, g->session_host);
    } else if (equal_ci(cmd, "HOSTNAME -F")) {
        char m[TERM_COLS];
        snprintf(m, sizeof(m), "%s.REGION-ONE.INTERNAL", g->session_host);
        push(g, m);
    } else if (equal_ci(cmd, "WHOAMI")) {
        push(g, is_jump_host(g->session_host) ? "cloudops" : (g->ssh_depth ? "ops" : "root"));
    } else if (equal_ci(cmd, "SSH")) {
        push(g, "USAGE: ssh <host>   EXAMPLE: ssh cmp-07");
    } else if (starts_ci(cmd, "SSH ")) {
        char target[48];
        last_token(cmd, target, sizeof(target));
        char *at = strrchr(target, '@');
        const char *host = at ? at + 1 : target;
        if (!campaign_host_exists(host)) {
            char m[TERM_COLS];
            snprintf(m,
                     sizeof(m),
                     "SSH: COULD NOT RESOLVE HOSTNAME %.32s: NAME OR SERVICE NOT KNOWN",
                     host);
            push(g, m);
            g->pending_sfx = SFX_TERMINAL_BELL;
        } else {
            const char *dest = equal_ci(host, "OPS-JUMP") ? "JUMP-01" : host;
            snprintf(g->session_host, sizeof(g->session_host), "%.23s", dest);
            for (char *q = g->session_host; *q; q++)
                *q = (char)toupper((unsigned char)*q);
            g->ssh_depth = !equal_ci(g->session_host, g->home_host);
            char m[TERM_COLS];
            snprintf(m,
                     sizeof(m),
                     "CONNECTED TO %s. TYPE EXIT TO RETURN TO %s.",
                     g->session_host,
                     g->home_host);
            push(g, m);
            flash(g, "SSH SESSION OPEN");
        }
    } else if (equal_ci(cmd, "EXIT") || equal_ci(cmd, "QUIT")) {
        if (g->ssh_depth) {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "CONNECTION TO %s CLOSED.", g->session_host);
            push(g, m);
            snprintf(g->session_host, sizeof(g->session_host), "%s", g->home_host);
            g->ssh_depth = 0;
            flash(g, "RETURNED TO INCIDENT CONSOLE");
        } else {
            push(g, "SAVING SHIFT STATE... LOGGING OFF.");
            g->exit_requested = 1;
        }
    } else if (equal_ci(cmd, "SAVE")) {
        char path[1024], err[160] = {0};
        if (savegame_default_path(path, sizeof(path)) == 0 &&
            savegame_save(g, path, err, sizeof(err)) == 0) {
            push(g, "PROGRESS SAVED.");
            flash(g, "SAVE COMPLETE");
        } else {
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "SAVE FAILED: %.70s", err[0] ? err : "INVALID SAVE PATH");
            push(g, m);
            flash(g, "SAVE FAILED");
        }
    } else if (equal_ci(cmd, "LOAD")) {
        char path[1024], err[160] = {0};
        GameState loaded;
        if (savegame_default_path(path, sizeof(path)) != 0) {
            push(g, "LOAD FAILED: INVALID SAVE PATH");
            flash(g, "LOAD FAILED");
        } else {
            int rc = savegame_load(&loaded, path, err, sizeof(err));
            if (rc == 1) {
                *g = loaded;
                g->exit_requested = 0;
                push(g, "SESSION RESTORED FROM SAVE GAME.");
                flash(g, "PROGRESS RESTORED");
            } else if (rc == 0) {
                push(g, "NO SAVE GAME FOUND.");
                flash(g, "NO SAVE FOUND");
            } else {
                char m[TERM_COLS];
                snprintf(m, sizeof(m), "LOAD FAILED: %.70s", err);
                push(g, m);
                flash(g, "LOAD FAILED");
            }
        }
    } else if (equal_ci(cmd, "CLEAR"))
        game_clear_terminal(g);
    else if (equal_ci(cmd, "HISTORY")) {
        int matches = 0;
        for (int i = 0; i < g->history_count; i++)
            if (history_entry_on_current_host(g, i))
                matches++;
        if (matches == 0)
            push(g, "COMMAND HISTORY IS EMPTY FOR THIS NODE.");
        else {
            char title[TERM_COLS];
            snprintf(title, sizeof(title), "COMMAND HISTORY FOR %s:", g->session_host);
            push(g, title);
            int skip = matches > 8 ? matches - 8 : 0, local_no = 0;
            for (int i = 0; i < g->history_count; i++) {
                if (!history_entry_on_current_host(g, i))
                    continue;
                local_no++;
                if (local_no <= skip)
                    continue;
                char h[TERM_COLS];
                snprintf(h, sizeof(h), "%3d  %.80s", local_no, g->history[i]);
                push(g, h);
            }
        }
    } else if (equal_ci(cmd, "CAMPAIGN")) {
        const ScenarioInfo *s = scenario_info(g);
        char a[TERM_COLS], b[TERM_COLS], c[TERM_COLS];
        snprintf(a, sizeof(a), "CHAPTER: %s", chapter_name(g->scenario));
        snprintf(b, sizeof(b), "PROGRESS: CHALLENGE %d OF %d", g->scenario + 1, CAMPAIGN_SCENARIOS);
        snprintf(c, sizeof(c), "CURRENT: %s - %.62s", s->id, s->short_title);
        push(g, a);
        push(g, b);
        push(g, c);
    } else if (equal_ci(cmd, "NEXT"))
        advance_scenario(g);
    else if (equal_ci(cmd, "INCIDENT"))
        show_incident(g);
    else if (equal_ci(cmd, "RESOLVE"))
        resolve_current(g);
    else if (g->campaign_complete)
        push(g, "CAMPAIGN COMPLETE. TYPE EXIT TO LOG OFF.");
    else
        execute_evidence(g, cmd);
}

void game_enter(GameState *g) {
    char cmd[TERM_COLS];
    strcpy(cmd, g->input);
    g->input_len = 0;
    g->input[0] = 0;
    char clean[TERM_COLS];
    normalize_command(cmd, clean, sizeof(clean));
    if (clean[0] == 0 && g->solved) {
        history_stop_browsing(g);
        advance_scenario(g);
        return;
    }
    if (clean[0])
        history_add(g, clean);
    else
        history_stop_browsing(g);
    execute(g, cmd);
}

static void draw_node(uint32_t *fb, int x, int y, const char *name, int warn, double t) {
    box(fb, x, y, 70, 27, warn ? 0xFF3A3232 : C_PANEL2);
    draw_text(fb, UI_W, UI_H, x + 5, y + 4, name, C_TEXT, 1);
    int phase = ((int)(t * 8) + (x / 7)) & 3;
    led(fb, x + 6, y + 17, C_GREEN, phase != 0);
    led(fb, x + 14, y + 17, warn ? C_AMBER : C_CYAN, phase == 1 || phase == 2);
    rect(fb, x + 55, y + 17, 8, 2, C_BLACK);
    rect(fb, x + 55, y + 17, (int)(6 + 2 * sin(t * 2 + x)), 2, warn ? C_AMBER : C_BLUE);
}

static void draw_guest_node(uint32_t *fb, int x, int y, const char *name, int warn, double t) {
    box(fb, x, y, 70, 18, warn ? 0xFF4A3131 : 0xFF202A34);
    draw_text(fb, UI_W, UI_H, x + 4, y + 4, name, warn ? C_AMBER : C_TEXT, 1);
    draw_text(fb, UI_W, UI_H, x + 54, y + 4, "VM", C_CYAN, 1);
    int phase = ((int)(t * 7) + (x / 5)) & 3;
    led(fb, x + 45, y + 7, warn ? C_AMBER : C_GREEN, phase != 0);
}

static void packet(uint32_t *fb, int x0, int y0, int x1, int y1, double phase, uint32_t c) {
    phase -= floor(phase);
    int x = (int)(x0 + (x1 - x0) * phase), y = (int)(y0 + (y1 - y0) * phase);
    rect(fb, x - 2, y - 2, 4, 4, c);
    rect(fb, x - 1, y - 1, 2, 2, C_WHITE);
}

/* The upper NOC view is intentionally compressed vertically in campaign 0.9.
   The topology keeps the same width/readability while giving the terminal
   roughly 25% more screen area. */
static void draw_topology(GameState *g, uint32_t *fb) {
    const ScenarioInfo *s = scenario_info(g);
    int bad = !g->solved;
    const char *focus = scenario_focus_host(g);
    int warn_ctrl01 = bad && equal_ci(focus, "CTRL-01");
    int warn_ctrl02 = bad && equal_ci(focus, "CTRL-02");
    int warn_ctrl03 = bad && equal_ci(focus, "CTRL-03");
    int warn_switch = bad && equal_ci(focus, "TOR-SW-01");

    /* Physical hosts stay on the fabric row. Guest workloads are children of
       a compute node and are drawn below it, never as peers of a hypervisor. */
    const char *lower0 = "CMP-03", *lower1 = "CMP-07", *lower2 = "CMP-09";
    int guest_focus = is_guest_host(focus);
    const char *guest_name = guest_focus ? focus : NULL;
    const char *guest_parent = guest_focus ? scenario_guest_compute(g) : NULL;
    int focus_is_compute = starts_ci(focus, "CMP-") || starts_ci(focus, "CEPH-");
    if (guest_focus) {
        if (!equal_ci(guest_parent, lower0) && !equal_ci(guest_parent, lower1) &&
            !equal_ci(guest_parent, lower2))
            lower1 = guest_parent;
    } else if (focus_is_compute && !equal_ci(focus, lower0) && !equal_ci(focus, lower1) &&
               !equal_ci(focus, lower2)) {
        lower1 = focus;
    }

    int warn_lower0 = bad && equal_ci(focus, lower0);
    int warn_lower1 = bad && equal_ci(focus, lower1);
    int warn_lower2 = bad && equal_ci(focus, lower2);
    int fabric_bad =
        bad && (s->visual == VIS_VLAN || s->visual == VIS_MTU || s->visual == VIS_NIC ||
                s->visual == VIS_NEUTRON || s->visual == VIS_OVN_BINDING || s->visual == VIS_MULTI);
    int control_bad =
        bad && (s->visual == VIS_RABBIT || s->visual == VIS_OVN_SB || s->visual == VIS_NOVA ||
                s->visual == VIS_CEPH || s->visual == VIS_CINDER || s->visual == VIS_MULTI);
    int ox = 158, oy = 26, w = 474, h = 162;
    box(fb, ox, oy, w, h, 0xFF1A2028);
    draw_text(fb, UI_W, UI_H, ox + 8, oy + 6, "DATACENTER / REGION ONE", C_CYAN, 1);
    draw_node(fb, 183, 47, "CTRL-01", warn_ctrl01, g->elapsed);
    draw_node(fb, 275, 47, "CTRL-02", warn_ctrl02, g->elapsed);
    draw_node(fb, 367, 47, "CTRL-03", warn_ctrl03, g->elapsed);
    box(fb, 292, 86, 108, 28, warn_switch ? 0xFF3A3232 : 0xFF243341);
    draw_text(fb, UI_W, UI_H, 307, 92, "TOR-SW-01", warn_switch ? C_AMBER : C_TEXT, 1);
    for (int i = 0; i < 6; i++)
        led(fb,
            302 + i * 14,
            104,
            (fabric_bad && i == 4) ? C_AMBER : C_GREEN,
            (((int)(g->elapsed * 15) + i * 3) & 3) != 0);

    int lower_y = guest_focus ? 121 : 132;
    draw_node(fb, 177, lower_y, lower0, warn_lower0, g->elapsed);
    draw_node(fb, 285, lower_y, lower1, warn_lower1, g->elapsed);
    draw_node(fb, 393, lower_y, lower2, warn_lower2, g->elapsed);
    line(fb, 218, 74, 330, 86, C_DIM);
    line(fb, 310, 74, 345, 86, C_DIM);
    line(fb, 402, 74, 360, 86, C_DIM);
    line(fb, 314, 114, 212, lower_y, C_DIM);
    line(fb, 346, 114, 320, lower_y, C_DIM);
    line(fb, 378, 114, 428, lower_y, C_DIM);
    double p = fmod(g->elapsed * .33, 1.0);
    if (!warn_lower1)
        packet(fb, 346, 114, 320, lower_y, p, C_CYAN);
    else if (p < .70)
        packet(fb, 346, 114, 320, lower_y, p / .70, C_AMBER);
    else
        draw_text(fb, UI_W, UI_H, 317, lower_y - 6, "X", C_RED, 1);
    if (!warn_lower2)
        packet(fb, 378, 114, 428, lower_y, fmod(p + .45, 1.0), C_GREEN);
    else if (p < .68)
        packet(fb, 378, 114, 428, lower_y, p / .68, C_AMBER);
    else
        draw_text(fb, UI_W, UI_H, 423, lower_y - 6, "X", C_RED, 1);
    if (!warn_lower0)
        packet(fb, 314, 114, 212, lower_y, fmod(p + .2, 1.0), C_GREEN);
    else if (p < .72)
        packet(fb, 314, 114, 212, lower_y, p / .72, C_AMBER);
    else
        draw_text(fb, UI_W, UI_H, 210, lower_y - 6, "X", C_RED, 1);

    if (guest_focus) {
        int gx = 285;
        if (equal_ci(guest_parent, lower0))
            gx = 177;
        else if (equal_ci(guest_parent, lower2))
            gx = 393;
        int guest_y = 158;
        line(fb, gx + 35, lower_y + 27, gx + 35, guest_y, C_DIM);
        /* The VM can be degraded while its hypervisor remains healthy. */
        draw_guest_node(fb, gx, guest_y, guest_name, bad, g->elapsed);
    }

    draw_text(fb, UI_W, UI_H, 495, 48, "FABRIC", C_DIM, 1);
    draw_text(fb,
              UI_W,
              UI_H,
              495,
              59,
              fabric_bad ? "DEGRADED" : "HEALTHY",
              fabric_bad ? C_AMBER : C_GREEN,
              1);
    draw_text(fb, UI_W, UI_H, 495, 81, "CONTROL", C_DIM, 1);
    draw_text(fb,
              UI_W,
              UI_H,
              495,
              92,
              control_bad ? "DEGRADED" : "CONNECTED",
              control_bad ? C_RED : C_GREEN,
              1);
    draw_text(fb, UI_W, UI_H, 495, 114, "INCIDENT", C_DIM, 1);
    draw_text(
        fb, UI_W, UI_H, 495, 125, g->solved ? "CLOSED" : "ACTIVE", g->solved ? C_GREEN : C_RED, 1);
}

static void draw_sidebar(GameState *g, uint32_t *fb) {
    const ScenarioInfo *s = scenario_info(g);
    box(fb, 6, 26, 146, 162, C_PANEL);
    draw_text(fb, UI_W, UI_H, 14, 34, "INCIDENT QUEUE", C_TEXT, 1);
    rect(fb, 12, 49, 134, 29, g->solved ? 0xFF25392C : 0xFF493131);
    draw_text(fb, UI_W, UI_H, 17, 53, s->id, g->solved ? C_GREEN : C_RED, 1);
    draw_text(fb,
              UI_W,
              UI_H,
              80,
              53,
              g->solved ? "CLOSED" : s->severity,
              g->solved ? C_GREEN : C_AMBER,
              1);
    draw_text(fb, UI_W, UI_H, 17, 65,s->short_title, C_TEXT, 1);
    draw_text(fb, UI_W, UI_H, 14, 84, "CLUES", C_CYAN, 1);
    const char *names[4] = {s->clue_a, s->clue_b, s->clue_c, s->clue_d};
    uint32_t bits[4] = {CLUE_A, CLUE_B, CLUE_C, CLUE_D};
    int yy = 97;
    for (int i = 0; i < 4; i++) {
        if (!names[i])
            continue;
        char q[48];
        snprintf(q, sizeof(q), "[%c] %s", (g->clues & bits[i]) ? 'X' : ' ', names[i]);
        draw_text(fb, UI_W, UI_H, 18, yy, q, (g->clues & bits[i]) ? C_GREEN : C_DIM, 1);
        yy += 10;
    }
    char score[64];
    snprintf(score, sizeof(score), "SCORE %04d", g->score);
    draw_text(fb, UI_W, UI_H, 14, 138, score, C_AMBER, 1);
    char level[64];
    snprintf(level,
             sizeof(level),
             "CHALLENGE %d/%d",
             g->scenario + 1,CAMPAIGN_SCENARIOS);
    draw_text(fb, UI_W, UI_H, 14, 149, level, C_PURPLE, 1);
    draw_text(fb, UI_W, UI_H, 14, 160, "RISK", C_DIM, 1);
    int risk = g->solved ? 1 : s->risk;
    for (int i = 0; i < 5; i++)
        rect(fb, 43 + i * 16, 160, 12, 5, i < risk ? (risk > 3 ? C_RED : C_AMBER) : C_BLACK);
    draw_text(fb,
              UI_W,
              UI_H,
              14,
              176,"F1 HELP  F5 SAVE",
              C_DIM,
              1);
}

static int find_ci_offset(const char *hay, const char *needle, int from) {
    if (!hay || !needle || !*needle)
        return -1;
    size_t hlen = strlen(hay), nlen = strlen(needle);
    if (from < 0)
        from = 0;
    for (size_t i = (size_t)from; i + nlen <= hlen; i++) {
        size_t j = 0;
        while (j < nlen && toupper((unsigned char)hay[i + j]) == toupper((unsigned char)needle[j]))
            j++;
        if (j == nlen)
            return (int)i;
    }
    return -1;
}

static const char *terminal_session_ip(const GameState *g) {
    const char *h = g->session_host;
    if (equal_ci(h, "JUMP-01") || equal_ci(h, "OPS-JUMP"))
        return "10.0.0.10";
    if (equal_ci(h, "APP-01"))
        return "10.10.20.55";
    if (equal_ci(h, "APP-02"))
        return (g->sim_flags & SIM_IFACE_DHCP) ? "10.0.2.55" : "NO IPV4";
    if (equal_ci(h, "CTRL-01"))
        return "10.0.0.11";
    if (equal_ci(h, "CTRL-02"))
        return "10.0.0.12";
    if (equal_ci(h, "CTRL-03"))
        return "10.0.0.13";
    if (equal_ci(h, "CMP-03"))
        return "10.0.0.23";
    if (equal_ci(h, "CMP-07"))
        return "10.0.0.28";
    if (equal_ci(h, "CMP-09"))
        return "10.0.0.29";
    return NULL;
}

static void native_rect(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > FB_W)
        w = FB_W - x;
    if (y + h > FB_H)
        h = FB_H - y;
    if (w <= 0 || h <= 0)
        return;
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++)
            fb[yy * FB_W + xx] = c;
}

static void native_box(uint32_t *fb, int x, int y, int w, int h, uint32_t body) {
    native_rect(fb, x, y, w, h, body);
    native_rect(fb, x, y, w, 2, C_EDGE);
    native_rect(fb, x, y, 2, h, C_EDGE);
    native_rect(fb, x, y + h - 2, w, 2, C_BLACK);
    native_rect(fb, x + w - 2, y, 2, h, C_BLACK);
}

static void upscale_ui2x(const uint32_t *src, uint32_t *dst) {
    for (int y = 0; y < UI_H; y++)
        for (int x = 0; x < UI_W; x++) {
            uint32_t c = src[y * UI_W + x];
            int dx = x * 2, dy = y * 2;
            dst[dy * FB_W + dx] = c;
            dst[dy * FB_W + dx + 1] = c;
            dst[(dy + 1) * FB_W + dx] = c;
            dst[(dy + 1) * FB_W + dx + 1] = c;
        }
}

static int semantic_ident_char(unsigned char c) {
    return isalnum(c) || c == '_' || c == '-';
}

/* Overlay only complete semantic tokens/phrases.  This deliberately avoids
   substring accidents such as SUCCESS in SUCCESSFULLY, ACTIVE in INACTIVE,
   CONNECTED in DISCONNECTED, or HEALTHY in UNHEALTHY. */
static void terminal_overlay_semantic_native(
    uint32_t *fb, int x, int y, const char *line, const char *term, uint32_t color) {
    int from = 0, pos;
    char tmp[TERM_COLS];
    size_t n = strlen(term);
    if (n == 0 || n >= sizeof(tmp))
        return;
    memcpy(tmp, term, n);
    tmp[n] = 0;
    while ((pos = find_ci_offset(line, term, from)) >= 0) {
        int before_ok = (pos == 0) || !semantic_ident_char((unsigned char)line[pos - 1]);
        unsigned char after = (unsigned char)line[pos + (int)n];
        int after_ok = (after == 0) || !semantic_ident_char(after);
        if (before_ok && after_ok)
            term_draw_text(fb, FB_W, FB_H, x + pos * TERM_FONT_CELL_W, y, tmp, color);
        from = pos + (int)n;
    }
}

/* Kept separate because technology names are intentionally highlighted when
   embedded in command/service identifiers (for example neutron-ovn-metadata-agent). */
static void terminal_overlay_tech_native(
    uint32_t *fb, int x, int y, const char *line, const char *word, uint32_t color) {
    int from = 0, pos;
    char tmp[TERM_COLS];
    size_t n = strlen(word);
    if (n >= sizeof(tmp))
        return;
    memcpy(tmp, word, n);
    tmp[n] = 0;
    while ((pos = find_ci_offset(line, word, from)) >= 0) {
        term_draw_text(fb, FB_W, FB_H, x + pos * TERM_FONT_CELL_W, y, tmp, color);
        from = pos + (int)n;
    }
}

static int semantic_term_matches_at(const char *line, const char *term, int pos) {
    size_t n = strlen(term);
    size_t ll = strlen(line);
    if (pos < 0 || (size_t)pos + n > ll)
        return 0;
    if (strncasecmp(line + pos, term, n) != 0)
        return 0;
    if (pos > 0 && semantic_ident_char((unsigned char)line[pos - 1]))
        return 0;
    if ((size_t)pos + n < ll && semantic_ident_char((unsigned char)line[pos + n]))
        return 0;
    return 1;
}

int game_semantic_color_selftest(void) {
    /* Positive exact-token cases. */
    if (!semantic_term_matches_at("STATUS SUCCESS", "SUCCESS", 7))
        return 0;
    if (!semantic_term_matches_at("STATE: ACTIVE", "ACTIVE", 7))
        return 0;
    /* Collision cases that must never inherit the positive token color. */
    if (semantic_term_matches_at("MODULES SUCCESSFULLY", "SUCCESS", 8))
        return 0;
    if (semantic_term_matches_at("STATE INACTIVE", "ACTIVE", 8))
        return 0;
    if (semantic_term_matches_at("LINK DISCONNECTED", "CONNECTED", 8))
        return 0;
    if (semantic_term_matches_at("BACKEND UNHEALTHY", "HEALTHY", 10))
        return 0;
    /* Negative phrases are matched as complete phrases. */
    if (!semantic_term_matches_at("STATE NOT ACTIVE", "NOT ACTIVE", 6))
        return 0;
    if (!semantic_term_matches_at("DB: NO QUORUM", "NO QUORUM", 4))
        return 0;
    return 1;
}

static void draw_terminal_line_native(uint32_t *fb, int x, int y, const char *line) {
    if (starts_ci(line, "$ ")) {
        term_draw_text(fb, FB_W, FB_H, x, y, "$ ", C_GREEN);
        term_draw_text(fb, FB_W, FB_H, x + 2 * TERM_FONT_CELL_W, y, line + 2, C_CYAN);
        return;
    }
    uint32_t base = C_TERM_TEXT;
    if (starts_ci(line, "COMPLETIONS:") || starts_ci(line, "USAGE:") ||
        starts_ci(line, "KNOWN NOC TARGETS:"))
        base = C_TERM_DIM;
    term_draw_text(fb, FB_W, FB_H, x, y, line, base);
    static const char *bad_phrase[] = {
        "NOT ACTIVE", "NO QUORUM", "CONNECTION REFUSED", "TIMED OUT", "NOT FOUND", "NO ROUTE"};
    static const char *bad[] = {"DOWN",
                                "FAILED",
                                "FAILURE",
                                "ERROR",
                                "REJECTED",
                                "LOST",
                                "DEGRADED",
                                "UNREACHABLE",
                                "TIMEOUT",
                                "FULL",
                                "INACTIVE",
                                "DISCONNECTED",
                                "UNHEALTHY"};
    static const char *warn[] = {"WARNING", "WARN", "PARTIAL", "PENDING"};
    static const char *good_phrase[] = {"GAINED CARRIER"};
    static const char *good[] = {"UP",
                                 "RUNNING",
                                 "ACTIVE",
                                 "CONNECTED",
                                 "HEALTHY",
                                 "RESTORED",
                                 "RESOLVED",
                                 "SUCCESS",
                                 "OK",
                                 "PASS"};
    static const char *tech[] = {"SYSTEMD-NETWORKD",
                                 "OPENSTACK",
                                 "OVN",
                                 "OVS",
                                 "RABBITMQ",
                                 "CEPH",
                                 "LIBVIRT",
                                 "NOVA",
                                 "NEUTRON"};
    for (size_t i = 0; i < sizeof(tech) / sizeof(tech[0]); i++)
        terminal_overlay_tech_native(fb, x, y, line, tech[i], C_CYAN);
    /* Draw positive state first, then warning/error states so a negative phrase
       such as NOT ACTIVE always wins over the inner positive token ACTIVE. */
    for (size_t i = 0; i < sizeof(good_phrase) / sizeof(good_phrase[0]); i++)
        terminal_overlay_semantic_native(fb, x, y, line, good_phrase[i], C_GREEN);
    for (size_t i = 0; i < sizeof(good) / sizeof(good[0]); i++)
        terminal_overlay_semantic_native(fb, x, y, line, good[i], C_GREEN);
    for (size_t i = 0; i < sizeof(warn) / sizeof(warn[0]); i++)
        terminal_overlay_semantic_native(fb, x, y, line, warn[i], C_AMBER);
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
        terminal_overlay_semantic_native(fb, x, y, line, bad[i], C_RED);
    for (size_t i = 0; i < sizeof(bad_phrase) / sizeof(bad_phrase[0]); i++)
        terminal_overlay_semantic_native(fb, x, y, line, bad_phrase[i], C_RED);
}

static void draw_terminal_native(GameState *g, uint32_t *fb) {
    const int x = 12, y = 386, w = 1252, h = 322;
    const int header_h = 30, body_y = 424, prompt_y = 682, line_step = TERM_FONT_LINE_H;
    const int visible = (prompt_y - body_y - 8) / line_step;
    native_box(fb, x, y, w, h, C_BLACK);
    native_rect(fb, x + 2, y + 2, w - 4, header_h - 2, C_PANEL2);

    const char *ip = terminal_session_ip(g);
    char title[112];
    if (ip)
        snprintf(title,
                 sizeof(title),
                 "TERMINAL // %s: %s (%s)",
                 g->ssh_depth ? "SSH" : "ATTACHED",
                 g->session_host[0] ? g->session_host : "JUMP-01",
                 ip);
    else
        snprintf(title,
                 sizeof(title),
                 "TERMINAL // %s: %s",
                 g->ssh_depth ? "SSH" : "ATTACHED",
                 g->session_host[0] ? g->session_host : "JUMP-01");
    draw_text(fb, FB_W, FB_H, 26, 396, title, C_CYAN, 2);

    char hint[160];
    if (g->lb_connected)
        snprintf(hint,
                 sizeof(hint),
                 "LB: JOINED | RANK #%d/%d | %s",
                 g->lb_rank,
                 g->lb_total,
                 g->lb_server[0] ? g->lb_server : "SESSION");
    else
        snprintf(hint, sizeof(hint), "LB: OFFLINE | JOIN TO CONNECT");
    int hx = x + w - 18 - term_text_width(hint);
    if (hx < 720)
        hx = 720;
    term_draw_text(fb, FB_W, FB_H, hx, 394, hint, g->lb_connected ? C_GREEN : C_TERM_DIM);

    /* Terminal body intentionally has no scanline cuts: typography wins. */
    int start = g->term_count > visible ? g->term_count - visible : 0, yy = body_y;
    for (int i = start; i < g->term_count; i++, yy += line_step)
        draw_terminal_line_native(fb, 26, yy, g->terminal[i]);

    const char *shell_user =
        is_jump_host(g->session_host) ? "cloudops" : (g->ssh_depth ? "ops" : "root");
    char shell[64];
    snprintf(shell,
             sizeof(shell),
             "%s@%s:~%c ",
             shell_user,
             g->session_host[0] ? g->session_host : "JUMP-01",
             is_jump_host(g->session_host) || g->ssh_depth ? '$' : '#');
    term_draw_text(fb, FB_W, FB_H, 26, prompt_y, shell, C_GREEN);
    int input_x = 26 + term_text_width(shell);
    term_draw_text(fb, FB_W, FB_H, input_x, prompt_y, g->input, C_CYAN);
    if (((int)(g->elapsed * 2) & 1) == 0) {
        int cx = input_x + term_text_width(g->input);
        if (cx < x + w - 10)
            native_rect(fb, cx, prompt_y + 1, 2, TERM_FONT_CELL_H, C_GREEN);
    }
}

static void tutorial_dim_background(uint32_t *fb);
static void tutorial_border(uint32_t *fb, int x, int y, int w, int h, uint32_t c);
static void lb_trophy(uint32_t *fb, int x, int y, uint32_t c) {
    native_rect(fb, x + 4, y, 14, 4, c);
    native_rect(fb, x + 2, y + 3, 18, 6, c);
    native_rect(fb, x, y + 4, 4, 7, c);
    native_rect(fb, x + 18, y + 4, 4, 7, c);
    native_rect(fb, x + 6, y + 9, 10, 5, c);
    native_rect(fb, x + 9, y + 14, 4, 5, c);
    native_rect(fb, x + 5, y + 19, 12, 3, c);
}

static void draw_join_modal(GameState *g, uint32_t *fb) {
    tutorial_dim_background(fb);
    int x = 320, y = 160, w = 640, h = 400;
    native_rect(fb, x, y, w, h, 0xFF061019u);
    tutorial_border(fb, x, y, w, h, 0xFF20D6E8u);
    native_rect(fb, x + 8, y + 8, w - 16, 2, 0xFF15576Au);
    const char *a = "JOIN", *b = " LEADERBOARD";
    int tw = term_text_width(a) + term_text_width(b), tx = x + (w - tw) / 2;
    term_draw_text(fb, FB_W, FB_H, tx, y + 28, a, C_AMBER);
    term_draw_text(fb, FB_W, FB_H, tx + term_text_width(a), y + 28, b, C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x + 196, y + 52, "OPTIONAL SESSION BOARD", C_DIM);
    native_rect(fb, x + 24, y + 82, w - 48, 2, 0xFF176779u);
    term_draw_text(fb, FB_W, FB_H, x + 52, y + 112, "SERVER:", C_TERM_TEXT);
    native_rect(fb, x + 160, y + 101, 420, 34, 0xFF0D2030u);
    tutorial_border(fb, x + 160, y + 101, 420, 34, g->lb_join_field == 0 ? C_AMBER : 0xFF4E9CCFu);
    term_draw_text(fb, FB_W, FB_H, x + 174, y + 110, g->lb_server, C_CYAN);
    term_draw_text(fb, FB_W, FB_H, x + 52, y + 162, "USERNAME:", C_TERM_TEXT);
    native_rect(fb, x + 160, y + 151, 420, 34, 0xFF0D2030u);
    tutorial_border(fb, x + 160, y + 151, 420, 34, g->lb_join_field == 1 ? C_AMBER : 0xFF4E9CCFu);
    term_draw_text(fb, FB_W, FB_H, x + 174, y + 160, g->lb_username, C_CYAN);
    char p[96];
    snprintf(p,
             sizeof(p),
             "CURRENT PROGRESS: %d / %d",
             g->scenario + 1,CAMPAIGN_SCENARIOS);
    term_draw_text(fb, FB_W, FB_H, x + 54, y + 218, p, C_PURPLE);
    snprintf(p, sizeof(p), "CURRENT SCORE:    %d", g->score);
    term_draw_text(fb, FB_W, FB_H, x + 54, y + 242, p, C_AMBER);
    term_draw_text(fb,
                   FB_W,
                   FB_H,
                   x + 54,
                   y + 282,
                   "Joining publishes your current progress immediately.",
                   C_TERM_TEXT);
    term_draw_text(fb,
                   FB_W,
                   FB_H,
                   x + 54,
                   y + 304,
                   "Future successful resolves post updates automatically.",
                   C_TERM_TEXT);
    if (g->lb_message[0])
        term_draw_text(fb,
                       FB_W,
                       FB_H,
                       x + 54,
                       y + 332,
                       g->lb_message,
                       contains_ci(g->lb_message, "ERROR") ? C_RED : C_GREEN);
    native_rect(fb, x + 82, y + 352, 210, 32, 0xFF2A2508u);
    tutorial_border(fb, x + 82, y + 352, 210, 32, C_AMBER);
    term_draw_text(fb, FB_W, FB_H, x + 109, y + 360, "[ ENTER : JOIN ]", C_AMBER);
    native_rect(fb, x + 348, y + 352, 210, 32, 0xFF0D2030u);
    tutorial_border(fb, x + 348, y + 352, 210, 32, 0xFF4E9CCFu);
    term_draw_text(fb, FB_W, FB_H, x + 373, y + 360, "[ ESC : CANCEL ]", C_CYAN);
}

static void draw_board_modal(GameState *g, uint32_t *fb) {
    tutorial_dim_background(fb);
    int x = 290, y = 130, w = 700, h = 470;
    native_rect(fb, x, y, w, h, 0xFF061019u);
    tutorial_border(fb, x, y, w, h, 0xFF20D6E8u);
    native_rect(fb, x + 8, y + 8, w - 16, 2, 0xFF15576Au);
    const char *a = "NINJA SRE", *b = " LEADERBOARD";
    int tw = term_text_width(a) + term_text_width(b), tx = x + (w - tw) / 2;
    term_draw_text(fb, FB_W, FB_H, tx, y + 28, a, C_AMBER);
    term_draw_text(fb, FB_W, FB_H, tx + term_text_width(a), y + 28, b, C_TERM_TEXT);
    native_rect(fb, x + 24, y + 66, w - 48, 2, 0xFF176779u);
    term_draw_text(fb, FB_W, FB_H, x + 42, y + 84, "RANK", C_CYAN);
    term_draw_text(fb, FB_W, FB_H, x + 150, y + 84, "PLAYER", C_CYAN);
    term_draw_text(fb, FB_W, FB_H, x + 390, y + 84, "PROGRESS", C_CYAN);
    term_draw_text(fb, FB_W, FB_H, x + 550, y + 84, "SCORE", C_CYAN);
    int rows = g->lb_row_count < 8 ? g->lb_row_count : 8;
    for (int i = 0; i < rows; i++) {
        GameLeaderboardRow *r = &g->lb_rows[i];
        int yy = y + 112 + i * 38;
        uint32_t bg = (i & 1) ? 0xFF0A1520u : 0xFF0D1B27u;
        if (!strcasecmp(r->username, g->lb_username))
            bg = 0xFF103242u;
        native_rect(fb, x + 30, yy - 5, w - 60, 34, bg);
        if (r->rank == 1)
            lb_trophy(fb, x + 42, yy - 2, C_AMBER);
        char z[64];
        snprintf(z, sizeof(z), "%d", r->rank);
        term_draw_text(fb, FB_W, FB_H, x + 88, yy, z, r->rank == 1 ? C_AMBER : C_TERM_TEXT);
        term_draw_text(fb,
                       FB_W,
                       FB_H,
                       x + 150,
                       yy,
                       r->username,
                       !strcasecmp(r->username, g->lb_username) ? C_CYAN : C_TERM_TEXT);
        snprintf(z,
                 sizeof(z),"%d/56",
                 r->challenge);
        term_draw_text(fb,
                       FB_W,
                       FB_H,
                       x + 410,
                       yy,
                       z,
                       r->challenge >=56? C_GREEN
                           : C_TERM_TEXT);
        snprintf(z, sizeof(z), "%d", r->score);
        term_draw_text(fb, FB_W, FB_H, x + 550, yy, z, r->rank <= 3 ? C_AMBER : C_TERM_TEXT);
    }
    native_rect(fb, x + 24, y + 420, w - 48, 2, 0xFF176779u);
    char st[128];
    snprintf(st,
             sizeof(st),
             "SESSION BOARD - RANK #%d/%d - RESETS WHEN SERVER EXITS",
             g->lb_rank,
             g->lb_total);
    int sx = x + (w - term_text_width(st)) / 2;
    term_draw_text(fb, FB_W, FB_H, sx, y + 430, st, C_DIM);
    native_rect(fb, x + 114, y + 448, 210, 30, 0xFF2A2508u);
    tutorial_border(fb, x + 114, y + 448, 210, 30, C_AMBER);
    term_draw_text(fb, FB_W, FB_H, x + 149, y + 455, "[ R : REFRESH ]", C_AMBER);
    native_rect(fb, x + 376, y + 448, 210, 30, 0xFF0D2030u);
    tutorial_border(fb, x + 376, y + 448, 210, 30, 0xFF4E9CCFu);
    term_draw_text(fb, FB_W, FB_H, x + 408, y + 455, "[ ESC : CLOSE ]", C_CYAN);
}

static void draw_leaderboard_modal(GameState *g, uint32_t *fb) {
    if (g->lb_popup == LB_UI_JOIN)
        draw_join_modal(g, fb);
    else if (g->lb_popup == LB_UI_BOARD)
        draw_board_modal(g, fb);
}
LeaderboardAction game_take_leaderboard_action(GameState *g) {
    if (!g)
        return LB_ACTION_NONE;
    LeaderboardAction a = (LeaderboardAction)g->lb_action;
    g->lb_action = LB_ACTION_NONE;
    return a;
}

void game_leaderboard_sync(
    GameState *g, int connected, int rank, int total, const char *server, const char *user) {
    if (!g)
        return;
    g->lb_connected = connected;
    g->lb_rank = rank;
    g->lb_total = total;
    if (server && *server)
        snprintf(g->lb_server, sizeof(g->lb_server), "%s", server);
    if (user && *user)
        snprintf(g->lb_username, sizeof(g->lb_username), "%s", user);
}

void game_leaderboard_join_result(GameState *g, int ok, const char *m, int rank, int total) {
    if (!g)
        return;
    if (ok) {
        g->lb_connected = 1;
        g->lb_rank = rank;
        g->lb_total = total;
        g->lb_popup = LB_UI_NONE;
        char z[TERM_COLS];
        snprintf(
            z, sizeof(z), "LEADERBOARD: JOINED AS %s - RANK #%d/%d", g->lb_username, rank, total);
        push(g, z);
        flash(g, "LEADERBOARD JOINED");
    } else {
        g->lb_connected = 0;
        snprintf(g->lb_message, sizeof(g->lb_message), "ERROR: %.80s", m ? m : "JOIN FAILED");
        g->pending_sfx = SFX_TERMINAL_BELL;
    }
}

void game_leaderboard_board(
    GameState *g, const GameLeaderboardRow *r, int n, int rank, int total, const char *m) {
    if (!g)
        return;
    if (n > GAME_LB_ROWS)
        n = GAME_LB_ROWS;
    if (n < 0)
        n = 0;
    for (int i = 0; i < n; i++)
        g->lb_rows[i] = r[i];
    g->lb_row_count = n;
    g->lb_rank = rank;
    g->lb_total = total;
    if (m)
        snprintf(g->lb_message, sizeof(g->lb_message), "%.95s", m);
}

void game_leaderboard_lost(GameState *g, const char *m) {
    if (!g)
        return;
    g->lb_connected = 0;
    g->lb_rank = g->lb_total = 0;
    g->lb_row_count = 0;
    if (g->lb_popup == LB_UI_BOARD)
        g->lb_popup = LB_UI_NONE;
    char z[TERM_COLS];
    snprintf(z, sizeof(z), "LEADERBOARD: %s", m ? m : "SERVER DISCONNECTED");
    push(g, z);
    flash(g, "LEADERBOARD OFFLINE");
}

void game_leaderboard_popup_char(GameState *g, char c) {
    if (!g || g->lb_popup != LB_UI_JOIN || c < 32 || c > 126)
        return;
    char *d = g->lb_join_field ? g->lb_username : g->lb_server;
    size_t cap = g->lb_join_field ? sizeof(g->lb_username) : sizeof(g->lb_server), n = strlen(d);
    if (n + 1 < cap) {
        d[n] = c;
        d[n + 1] = 0;
    }
}

void game_leaderboard_popup_backspace(GameState *g) {
    if (!g || g->lb_popup != LB_UI_JOIN)
        return;
    char *d = g->lb_join_field ? g->lb_username : g->lb_server;
    size_t n = strlen(d);
    if (n)
        d[n - 1] = 0;
}

void game_leaderboard_popup_tab(GameState *g) {
    if (g && g->lb_popup == LB_UI_JOIN)
        g->lb_join_field = !g->lb_join_field;
}

void game_leaderboard_popup_enter(GameState *g) {
    if (!g)
        return;
    if (g->lb_popup == LB_UI_JOIN) {
        if (!g->lb_server[0] || !g->lb_username[0]) {
            snprintf(
                g->lb_message, sizeof(g->lb_message), "ERROR: SERVER AND USERNAME ARE REQUIRED");
            return;
        }
        g->lb_action = LB_ACTION_JOIN;
        snprintf(g->lb_message, sizeof(g->lb_message), "CONNECTING...");
    } else if (g->lb_popup == LB_UI_BOARD)
        g->lb_action = LB_ACTION_FETCH;
}

void game_leaderboard_popup_close(GameState *g) {
    if (g)
        g->lb_popup = LB_UI_NONE;
}

static void game_render_legacy(GameState *g, uint32_t *fb) {
    fill(fb, C_BG);
    for (int y = 0; y < UI_H; y += 2)
        rect(fb, 0, y, UI_W, 1, 0xFF10141B);
    rect(fb, 0, 0, UI_W, 20, C_PANEL2);
    char hdr[96];
    snprintf(hdr,
             sizeof(hdr),
             "CLOUD OPERATIONS SYSTEM // %s",chapter_name(g->scenario));
    draw_text(fb, UI_W, UI_H, 8, 6, hdr, C_WHITE, 1);
    char top[64];
    snprintf(top,
             sizeof(top),
             "CH %d/%d  SCORE %04d",
             g->scenario + 1,CAMPAIGN_SCENARIOS,
             g->score);
    draw_text(fb, UI_W, UI_H, 498, 6, top, C_AMBER, 1);
    draw_sidebar(g, fb);
    draw_topology(g, fb);
    if (g->flash_message_ms > 0) {
        int tw = text_width(g->flash_message, 1) + 20, x = (UI_W - tw) / 2;
        box(fb, x, 169, tw, 16, 0xFF493C25);
        draw_text(fb, UI_W, UI_H, x + 10, 174, g->flash_message, C_AMBER, 1);
    }
    if (g->solved) {
        const ScenarioInfo *s = scenario_info(g);
        /* Wrap incident root causes inside the success popup. Previously the
           description was rendered as an unlimited single line, overrunning
           the popup and painting over the right-hand topology/status panel. */
        const int pop_x = 160, pop_w = 320, max_chars = (pop_w - 32) / 6;
        char rows[3][64] = {{0}};
        int lines = 0;
        const char *p = s->root_cause;
        while (*p && lines < 3) {
            size_t n = strlen(p);
            /* If a semicolon separates cause and unrelated context, keep
               those clauses on distinct lines when they both fit. */
            const char *sep = strchr(p, ';');
            if (sep && (size_t)(sep - p + 1) <= (size_t)max_chars && sep[1])
                n = (size_t)(sep - p + 1);
            else if (n > (size_t)max_chars) {
                n = (size_t)max_chars;
                while (n > 0 && p[n] != ' ')
                    n--;
                if (n == 0)
                    n = (size_t)max_chars;
            }
            memcpy(rows[lines], p, n);
            rows[lines][n] = 0;
            p += n;
            while (*p == ' ')
                p++;
            lines++;
        }
        /* The current campaign's longest root cause fits in two rows.
           The third row accommodates future descriptions without clipping. */
        const int pop_h = lines > 2 ? 91 : 80;
        box(fb, pop_x, 60, pop_w, pop_h, 0xFF20352A);
        draw_text(fb, UI_W, UI_H, 218, 71, "INCIDENT RESOLVED", C_GREEN, 2);
        /* Center each wrapped line independently, so short and long root
           causes are balanced in the popup at every incident. */
        for (int i = 0; i < lines; i++) {
            int row_x = pop_x + (pop_w - text_width(rows[i], 1)) / 2;
            draw_text(fb, UI_W, UI_H, row_x, 94 + i * 10, rows[i], C_TEXT, 1);
        }
        const char *next =
            (g->scenario + 1 <CAMPAIGN_SCENARIOS)
                ? "PRESS ENTER FOR NEXT INCIDENT"
                : "PRESS ENTER FOR SHIFT SUMMARY";
        int next_x = pop_x + (pop_w - text_width(next, 1)) / 2;
        draw_text(fb, UI_W, UI_H, next_x, lines > 2 ? 136 : 126, next, C_DIM, 1);
    }
    if (g->campaign_complete) {
        box(fb, 180, 52, 286, 98, 0xFF202D3B);
        draw_text(fb, UI_W, UI_H, 224, 64, "SHIFT COMPLETE", C_CYAN, 2);
        char done[80];
        snprintf(done,
                 sizeof(done),"ALL %d CAMPAIGN INCIDENTS RESOLVED",CAMPAIGN_SCENARIOS);
        draw_text(fb, UI_W, UI_H,202, 92, done, C_GREEN, 1);
        char ss[64];
        snprintf(ss, sizeof(ss), "FINAL SCORE: %d", g->score);
        draw_text(fb, UI_W, UI_H, 264, 110, ss, C_AMBER, 1);
        draw_text(fb, UI_W, UI_H, 224, 129, "TYPE EXIT TO LOG OFF", C_DIM, 1);
    }
}

static uint32_t confetti_hash(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static void draw_confetti(GameState *g, uint32_t *fb) {
    if (g->celebration_ms <= 0)
        return;
    const uint32_t colors[] = {C_CYAN, C_GREEN, C_AMBER, C_RED, C_PURPLE, C_WHITE, C_BLUE};
    double t = (1800.0 - (double)g->celebration_ms) / 1000.0;
    for (int i = 0; i < 48; i++) {
        uint32_t h = confetti_hash((uint32_t)(i + 1) * 2654435761u ^
                                   (uint32_t)(g->scenario + 1) * 2246822519u);
        double delay = (double)((h >> 20) & 0xFF) / 900.0;
        double a = t - delay;
        if (a < 0.0)
            continue;
        double vx = ((int)((h >> 8) & 0x1FF) - 256) * 1.35;
        double vy = -250.0 - (double)((h >> 17) & 0x7F);
        double grav = 520.0;
        int x = (int)(FB_W / 2 + vx * a);
        int y = (int)(300.0 + vy * a + 0.5 * grav * a * a);
        if (x < -8 || x >= FB_W + 8 || y < -12 || y >= FB_H + 12)
            continue;
        int ww = ((h >> 4) & 1) ? 6 : 4, hh = ((h >> 5) & 1) ? 8 : 5;
        native_rect(fb, x, y, ww, hh, colors[h % 7]);
        if (((h >> 6) & 3) == 0)
            native_rect(fb, x + 1, y + 1, ww > 2 ? ww - 2 : 1, 1, C_WHITE);
    }
}

static void tutorial_dim_background(uint32_t *fb) {
    for (int i = 0; i < FB_W * FB_H; i++) {
        uint32_t c = fb[i];
        uint32_t r = ((c >> 16) & 0xFFu) * 36u / 100u;
        uint32_t g = ((c >> 8) & 0xFFu) * 36u / 100u;
        uint32_t b = (c & 0xFFu) * 42u / 100u;
        fb[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
}

static void tutorial_border(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    native_rect(fb, x, y, w, 3, c);
    native_rect(fb, x, y + h - 3, w, 3, c);
    native_rect(fb, x, y, 3, h, c);
    native_rect(fb, x + w - 3, y, 3, h, c);
}

static void tutorial_section(uint32_t *fb, int x, int y, int w, int h, const char *title) {
    native_rect(fb, x, y, w, h, 0xFF09131Cu);
    tutorial_border(fb, x, y, w, h, 0xFF1EB6C9u);
    term_draw_text(fb, FB_W, FB_H, x + 16, y + 11, title, C_CYAN);
}

static void tutorial_key(uint32_t *fb, int x, int y, const char *key, const char *desc) {
    int kw = term_text_width(key) + 18;
    native_rect(fb, x, y - 3, kw, 24, 0xFF10283Au);
    tutorial_border(fb, x, y - 3, kw, 24, 0xFF4EAAC4u);
    term_draw_text(fb, FB_W, FB_H, x + 9, y, key, C_WHITE);
    term_draw_text(fb, FB_W, FB_H, x + kw + 18, y, desc, C_TERM_TEXT);
}

/* Two-page tutorial: fundamentals (including switch locality) and leaderboard. */
static void tutorial_frame(uint32_t *fb, int page) {
    tutorial_dim_background(fb);
    const int x = 60, y = 8, w = 1160, h = 704;
    native_rect(fb, x, y, w, h, 0xFF061019u);
    tutorial_border(fb, x, y, w, h, 0xFF20D6E8u);
    native_rect(fb, x + 7, y + 7, w - 14, 2, 0xFF15576Au);

    const char *title_a = page == 0 ? "WELCOME TO" : "NINJA SRE";
    const char *title_b = page == 0 ? "NINJA SRE" :"LEADERBOARD";
    const int title_gap = 36;
    const int title_w = text_width(title_a, 3) + title_gap + text_width(title_b, 3);
    const int title_x = x + (w - title_w) / 2;
    draw_text(fb, FB_W, FB_H, title_x, y + 25, title_a, C_AMBER, 3);
    draw_text(
        fb, FB_W, FB_H, title_x + text_width(title_a, 3) + title_gap, y + 25, title_b, C_WHITE, 3);
    const char *subtitle =
        page == 0 ? "CLOUD INCIDENT SIMULATOR" :"OPTIONAL LIVE SESSION BOARD";
    draw_text(fb, FB_W, FB_H, x + (w - text_width(subtitle, 2)) / 2, y + 62, subtitle, C_TEXT, 2);
    native_rect(fb, x + 24, y + 91, w - 48, 2, 0xFF176779u);
    char indicator[16];
    snprintf(indicator, sizeof(indicator), "%d / 2", page + 1);
    term_draw_text(fb, FB_W, FB_H, x + w - 86, y + 104, indicator, C_DIM);
    if (page == 0) {
        term_draw_text(fb,
                       FB_W,
                       FB_H,
                       x + 28,
                       y + 104,
                       "You are the on-call SRE. Investigate each incident, find the root cause,",
                       C_TERM_TEXT);
        term_draw_text(fb,
                       FB_W,
                       FB_H,
                       x + 28,
                       y + 122,
                       "apply the fix, and verify that the service works.",
                       C_TERM_TEXT);
    } else if (page == 1) {
        term_draw_text(
            fb,
            FB_W,
            FB_H,
            x + 28,
            y + 104,"Compete with other on-call SREs while you solve the 56-incident campaign.",
            C_TERM_TEXT);
        term_draw_text(
            fb,
            FB_W,
            FB_H,
            x + 28,
            y + 122,"Leaderboard participation is optional. Incidents and scoring work offline.",
            C_TERM_TEXT);
    }
}

static void
tutorial_footer_button(uint32_t *fb, int x, int y, const char *label, uint32_t fg, uint32_t bg) {
    int bw = term_text_width(label) + 32;
    native_rect(fb, x, y - 5, bw, 28, bg);
    tutorial_border(fb, x, y - 5, bw, 28, fg);
    term_draw_text(fb, FB_W, FB_H, x + 16, y, label, fg);
}

static void tutorial_footer(uint32_t *fb, const GameState *g, int page) {
    const int y = 681, gap = 18;
    const char *left = page == 1 ? "[ LEFT : BASICS ]" : NULL;
    const char *primary =
        g->tutorial_seen ? "[ ENTER : RETURN TO SHIFT ]" : "[ ENTER : START SHIFT ]";
    const char *close = "[ ESC : CLOSE ]";
    const char *right = page == 0 ?"[ RIGHT : LEADERBOARD ]": NULL;
    int count = 2 + (left != NULL) + (right != NULL);
    int total = (count - 1) * gap + term_text_width(primary) + 32 + term_text_width(close) + 32;
    if (left)
        total += term_text_width(left) + 32;
    if (right)
        total += term_text_width(right) + 32;
    int x = 60 + (1160 - total) / 2;
    if (left) {
        tutorial_footer_button(fb, x, y, left, C_GREEN, 0xFF102E1Bu);
        x += term_text_width(left) + 32 + gap;
    }
    tutorial_footer_button(fb, x, y, primary, C_AMBER, 0xFF2A2508u);
    x += term_text_width(primary) + 32 + gap;
    tutorial_footer_button(fb, x, y, close, C_CYAN, 0xFF0D2030u);
    x += term_text_width(close) + 32 + gap;
    if (right)
        tutorial_footer_button(fb, x, y, right, C_GREEN, 0xFF102E1Bu);
}

static void draw_tutorial_basics(GameState *g, uint32_t *fb) {
    const int x = 60, y = 8;
    tutorial_frame(fb, 0);
    /* Top row. */
    tutorial_section(fb, x + 18, y + 151, 528, 218, "1. GETTING AROUND");
    tutorial_key(fb, x + 42, y + 190, "TAB", "Complete commands, hosts and objects");
    tutorial_key(fb, x + 42, y + 224, "UP/DOWN", "Browse command history");
    tutorial_key(fb, x + 42, y + 258, "CTRL+L", "Clear the terminal");
    tutorial_key(fb, x + 42, y + 292, "help", "Show available game commands");
    tutorial_key(fb, x + 42, y + 326, "tutorial", "Show this guide again at any time");

    tutorial_section(fb, x + 562, y + 151, 580, 218, "2. THINK ABOUT WHERE YOU ARE");
    term_draw_text(
        fb, FB_W, FB_H, x + 586, y + 190, "Not every command works on every machine.", C_AMBER);
    term_draw_text(fb, FB_W, FB_H, x + 586, y + 214, "JUMP-01", C_GREEN);
    term_draw_text(
        fb, FB_W, FB_H, x + 686, y + 214, "OpenStack CLI + Juju / cloud-level admin", C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x + 586, y + 236, "CTRL-*", C_GREEN);
    term_draw_text(
        fb, FB_W, FB_H, x + 686, y + 236, "OVN DBs, APIs, RabbitMQ, control services", C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x + 586, y + 250, "CMP-*", C_GREEN);
    term_draw_text(fb, FB_W, FB_H, x + 686, y + 250, "OVS, NICs, LLDP, libvirt, logs", C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x + 586, y + 269, "STORAGE", C_GREEN);
    term_draw_text(
        fb, FB_W, FB_H, x + 686, y + 269, "Ceph / RBD and storage services", C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x + 586, y + 288, "APP/WEB/BATCH", C_GREEN);
    term_draw_text(fb, FB_W, FB_H, x + 728, y + 288, "Commands inside guest VM", C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x + 586, y + 307, "TOR-SW-*", C_GREEN);
    term_draw_text(fb, FB_W, FB_H, x + 686, y + 307, "Switch port / FDB commands", C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x + 586, y + 326, "ssh <hostname>", C_CYAN);
    term_draw_text(fb, FB_W, FB_H, x + 736, y + 326, "connect to another node", C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x + 586, y + 344, "exit", C_CYAN);
    term_draw_text(fb, FB_W, FB_H, x + 646, y + 344, "return to the previous node", C_TERM_TEXT);

    /* Middle row. */
    tutorial_section(fb, x + 18, y + 382, 648, 185, "3. SOLVING INCIDENTS");
    term_draw_text(fb,
                   FB_W,
                   FB_H,
                   x + 42,
                   y + 420,
                   "Explore freely - diagnostic commands are not penalized.",
                   C_TERM_TEXT);
    term_draw_text(
        fb, FB_W, FB_H, x + 42, y + 444, "Evidence should lead you to the fault;", C_AMBER);
    term_draw_text(fb, FB_W, FB_H, x + 42, y + 462, "don't guess a magic command string.", C_AMBER);
    tutorial_key(fb, x + 42, y + 490, "resolve", "Declare the incident fixed and verify your work");
    tutorial_key(fb, x + 42, y + 517, "next", "Continue to the next incident when ready");
    term_draw_text(fb,
                   FB_W,
                   FB_H,
                   x + 42,
                   y + 547,
                   "Validate the service after remediation before resolve.",
                   C_TERM_TEXT);

    tutorial_section(fb, x + 682, y + 382, 460, 185, "4. USEFUL COMMANDS");
    tutorial_key(fb, x + 706, y + 420, "history", "Terminal history");
    tutorial_key(fb, x + 706, y + 452, "campaign", "Campaign progress");
    tutorial_key(fb, x + 706, y + 484, "save/load", "Save / restore shift");
    tutorial_key(fb, x + 706, y + 516, "ninja-role", "Node role / tools / services");

    /* Service and physical-switch locality: no need for a third tutorial page. */
    tutorial_section(
        fb, x + 18, y + 580, 1124, 68, "5. SERVICES AND SWITCH COMMANDS ARE HOST-LOCAL");
    term_draw_text(fb,
                   FB_W,
                   FB_H,
                   x + 42,
                   y + 612,"journalctl / systemctl: use the host that runs the service. Switch CLI: use the ToR, not the compute.",
                   C_TERM_TEXT);
    term_draw_text(fb,
                   FB_W,
                   FB_H,
                   x + 42,
                   y + 628,"On CMP-*: lldpctl finds the peer / port  ->  ssh <tor-host>  ->  switch port counters <port>",
                   C_GREEN);

    tutorial_footer(fb, g, 0);
}

static void draw_tutorial_leaderboard(GameState *g, uint32_t *fb) {
    const int x = 60, y = 8;
    tutorial_frame(fb, 1);

    tutorial_section(fb, x + 18, y + 151, 528, 218, "1. START A LEADERBOARD SERVER");
    tutorial_key(fb, x + 42, y + 190, "./ninja-sre-leaderboard", "Run outside the game");
    term_draw_text(
        fb, FB_W, FB_H, x + 42, y + 234, "Default: TCP port 4747 (LAN accessible)", C_AMBER);
    term_draw_text(
        fb, FB_W, FB_H, x + 42, y + 265,"Other players join using the server IP.", C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x + 42, y +295,"Keep the server running during a match.", C_TERM_TEXT);
    term_draw_text(fb, FB_W, FB_H, x +42,
                   y +335,"NO SERVER? SINGLE-PLAYER STILL WORKS.",C_GREEN);

    tutorial_section(fb,x+562,y+151,580,218,"2. CONNECT FROM THE GAME TERMINAL");
    tutorial_key(fb,x+586,y+190,"join","Open the graphical join popup");
    tutorial_key(fb,x+586,y+224,"join IP:4747 USER","Connect directly");
    tutorial_key(fb,x+586,y+258,"TAB","Switch SERVER / USERNAME fields");
    tutorial_key(fb,x+586,y+292,"ENTER","Join from the popup");
    tutorial_key(fb,x+586,y+326,"ESC","Cancel the popup");

    tutorial_section(fb,x+18,y+382,648,185,"3. VIEW RANKINGS AND LEAVE");
    tutorial_key(fb,x+42,y+420,"leaderboard","View the live rankings");
    tutorial_key(fb,x+42,y+456,"R","Refresh while the board is open");
    tutorial_key(fb,x+42,y+492,"leave","Disconnect; continue playing offline");
    term_draw_text(fb,FB_W,FB_H,x+42,y+536,"Terminal header: LB: OFFLINE or connected rank.",C_DIM);

    tutorial_section(fb,x+682,y+382,460,185,"4. AUTOMATIC SCORE UPDATES");
    term_draw_text(fb,FB_W,FB_H,x+706,y+420,"Joining posts your current score",C_TERM_TEXT);
    term_draw_text(fb,FB_W,FB_H,x+706,y+440,"and campaign progress immediately.",C_TERM_TEXT);
    term_draw_text(fb,FB_W,FB_H,x+706,y+475,"Each first successful resolve",C_GREEN);
    term_draw_text(fb,FB_W,FB_H,x+706,y+495,"posts an automatic update.",C_GREEN);
    term_draw_text(fb,FB_W,FB_H,x+706,y+536,"Repeated resolve earns no bonus.",C_AMBER);

    tutorial_section(fb,x+18,y+580,1124,68,"5. SESSION-ONLY RANKINGS");
    term_draw_text(fb,FB_W,FB_H,x+42,y+612,"When the server exits, rankings reset and clients disconnect; local campaign saves stay intact.",
                   C_TERM_TEXT);
    tutorial_footer(fb, g, 1);
}

static void draw_tutorial_modal(GameState *g, uint32_t *fb) {
    if (g->tutorial_page == 1)
        draw_tutorial_leaderboard(g, fb);
    else
        draw_tutorial_basics(g, fb);
}

void game_render(GameState *g, uint32_t *fb) {
    static uint32_t low[UI_W * UI_H];
    game_render_legacy(g, low);
    upscale_ui2x(low, fb);
    draw_terminal_native(g, fb);
    draw_confetti(g, fb);
    if (g->tutorial_open)
        draw_tutorial_modal(g, fb);
    else if (g->lb_popup)
        draw_leaderboard_modal(g, fb);
}

void game_render_boot(double t, uint32_t *fb) {
    boot_scene_render(fb, t);
}
