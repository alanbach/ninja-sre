#define _POSIX_C_SOURCE 200809L
#include "savegame.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static void seterr(char *err, size_t n, const char *msg) {
    if (err && n) {
        snprintf(err, n, "%s", msg ? msg : "unknown error");
    }
}

static int mkdir_p(const char *path) {
    char tmp[1024];
    size_t n = strlen(path);
    if (n == 0 || n >= sizeof(tmp))
        return -1;
    memcpy(tmp, path, n + 1);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(tmp, 0755) < 0 && errno != EEXIST)
                return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) < 0 && errno != EEXIST)
        return -1;
    return 0;
}

static int ensure_parent(const char *path) {
    char tmp[1024];
    size_t n = strlen(path);
    if (n == 0 || n >= sizeof(tmp))
        return -1;
    memcpy(tmp, path, n + 1);
    char *slash = strrchr(tmp, '/');
    if (!slash)
        return 0;
    if (slash == tmp) {
        return 0;
    }
    *slash = 0;
    return mkdir_p(tmp);
}

int savegame_default_path(char *out, size_t out_len) {
    const char *state = getenv("XDG_STATE_HOME");
    const char *home = getenv("HOME");
    int n;
    if (state && *state)
        n = snprintf(out, out_len, "%s/cloudops-sre-game/savegame.ini", state);
    else if (home && *home)
        n = snprintf(out, out_len, "%s/.local/state/cloudops-sre-game/savegame.ini", home);
    else
        n = snprintf(out, out_len, "./cloudops-savegame.ini");
    return n > 0 && (size_t)n < out_len ? 0 : -1;
}

int savegame_exists(const char *path) {
    struct stat st;
    return path && stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static void write_escaped(FILE *f, const char *key, const char *s) {
    fprintf(f, "%s=", key);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '\\')
            fputs("\\\\", f);
        else if (c == '\n')
            fputs("\\n", f);
        else if (c == '\r')
            fputs("\\r", f);
        else if (c == '\t')
            fputs("\\t", f);
        else if (c < ' ' || c == 127)
            fprintf(f, "\\x%02X", c);
        else
            fputc(c, f);
    }
    fputc('\n', f);
}

static int hexval(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static void unescape(char *dst, size_t cap, const char *src) {
    size_t di = 0;
    while (*src && di + 1 < cap) {
        if (*src != '\\') {
            dst[di++] = *src++;
            continue;
        }
        src++;
        if (!*src)
            break;
        if (*src == 'n') {
            dst[di++] = '\n';
            src++;
        } else if (*src == 'r') {
            dst[di++] = '\r';
            src++;
        } else if (*src == 't') {
            dst[di++] = '\t';
            src++;
        } else if (*src == '\\') {
            dst[di++] = '\\';
            src++;
        } else if (*src == 'x' && src[1] && src[2]) {
            int a = hexval(src[1]), b = hexval(src[2]);
            if (a >= 0 && b >= 0) {
                dst[di++] = (char)((a << 4) | b);
                src += 3;
            } else
                dst[di++] = *src++;
        } else
            dst[di++] = *src++;
    }
    dst[di] = 0;
}

/* The built-in campaign save is independent of any ephemeral leaderboard. */
int savegame_save(const GameState *g, const char *path, char *err, size_t err_len) {
    if (!g || !path) {
        seterr(err, err_len, "invalid save arguments");
        return -1;
    }
    if (ensure_parent(path) < 0) {
        seterr(err, err_len, "could not create save directory");
        return -1;
    }

    char tmp[1200];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) {
        seterr(err, err_len, "save path too long");
        return -1;
    }
    FILE *f = fopen(tmp, "w");
    if (!f) {
        seterr(err, err_len, strerror(errno));
        return -1;
    }

    fprintf(f, "# Ninja SRE save game\n");
    fprintf(f, "version=%d\n", SAVEGAME_VERSION);
    fprintf(f, "scenario_index=%d\n", g->scenario);
    fprintf(f, "campaign_complete=%d\n", g->campaign_complete ? 1 : 0);
    fprintf(f, "clues=%u\n", g->clues);
    fprintf(f, "score=%d\n", g->score);
    fprintf(f, "solved=%d\n", g->solved ? 1 : 0);
    fprintf(f, "elapsed=%.6f\n", g->elapsed);
    fprintf(f, "sim_flags=%u\n", g->sim_flags);
    fprintf(f, "ssh_depth=%d\n", g->ssh_depth);
    fprintf(f, "tutorial_seen=%d\n", g->tutorial_seen ? 1 : 0);
    fprintf(f, "term_count=%d\n", g->term_count);
    write_escaped(f, "home_host", g->home_host);
    write_escaped(f, "session_host", g->session_host);
    write_escaped(f, "input", g->input);
    fprintf(f, "history_count=%d\n", g->history_count);
    for (int i = 0; i < g->history_count && i < COMMAND_HISTORY; i++) {
        char key[40];
        snprintf(key, sizeof(key), "history_%d", i);
        write_escaped(f, key, g->history[i]);
        snprintf(key, sizeof(key), "history_host_%d", i);
        write_escaped(f, key, g->history_host[i]);
    }
    for (int i = 0; i < g->term_count && i < TERM_LINES; i++) {
        char key[32];
        snprintf(key, sizeof(key), "term_%d", i);
        write_escaped(f, key, g->terminal[i]);
    }
    if (fclose(f) != 0) {
        unlink(tmp);
        seterr(err, err_len, "failed to flush save file");
        return -1;
    }
    if (rename(tmp, path) < 0) {
        unlink(tmp);
        seterr(err, err_len, strerror(errno));
        return -1;
    }
    seterr(err, err_len, "");
    return 0;
}

int savegame_load(GameState *g, const char *path, char *err, size_t err_len) {
    if (!g || !path) {
        seterr(err, err_len, "invalid load arguments");
        return -1;
    }
    FILE *f = fopen(path, "r");
    if (!f) {
        if (errno == ENOENT)
            return 0;
        seterr(err, err_len, strerror(errno));
        return -1;
    }

    GameState n;
    memset(&n, 0, sizeof(n));
    int version = 0, have_version = 0, declared_terms = 0, declared_history = 0;
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = 0;
        if (line[0] == 0 || line[0] == '#')
            continue;
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = 0;
        const char *key = line, *val = eq + 1;
        if (strcmp(key, "version") == 0) {
            version = atoi(val);
            have_version = 1;
        } else if (strcmp(key, "scenario_index") == 0)
            n.scenario = atoi(val);
        else if (strcmp(key, "campaign_complete") == 0)
            n.campaign_complete = atoi(val) ? 1 : 0;
        else if (strcmp(key, "clues") == 0)
            n.clues = (uint32_t)strtoul(val, NULL, 10);
        else if (strcmp(key, "score") == 0)
            n.score = atoi(val);
        else if (strcmp(key, "solved") == 0)
            n.solved = atoi(val) ? 1 : 0;
        else if (strcmp(key, "elapsed") == 0)
            n.elapsed = strtod(val, NULL);
        else if (strcmp(key, "sim_flags") == 0)
            n.sim_flags = (uint32_t)strtoul(val, NULL, 10);
        else if (strcmp(key, "ssh_depth") == 0)
            n.ssh_depth = atoi(val);
        else if (strcmp(key, "tutorial_seen") == 0)
            n.tutorial_seen = atoi(val) ? 1 : 0;
        else if (strcmp(key, "term_count") == 0)
            declared_terms = atoi(val);
        else if (strcmp(key, "home_host") == 0)
            unescape(n.home_host, sizeof(n.home_host), val);
        else if (strcmp(key, "session_host") == 0)
            unescape(n.session_host, sizeof(n.session_host), val);
        else if (strcmp(key, "input") == 0) {
            unescape(n.input, sizeof(n.input), val);
            n.input_len = (int)strlen(n.input);
        } else if (strcmp(key, "history_count") == 0)
            declared_history = atoi(val);
        else if (strncmp(key, "history_host_", 13) == 0) {
            int idx = atoi(key + 13);
            if (idx >= 0 && idx < COMMAND_HISTORY)
                unescape(n.history_host[idx], sizeof(n.history_host[idx]), val);
        } else if (strncmp(key, "history_", 8) == 0) {
            int idx = atoi(key + 8);
            if (idx >= 0 && idx < COMMAND_HISTORY) {
                unescape(n.history[idx], sizeof(n.history[idx]), val);
                if (idx + 1 > n.history_count)
                    n.history_count = idx + 1;
            }
        } else if (strncmp(key, "term_", 5) == 0) {
            int idx = atoi(key + 5);
            if (idx >= 0 && idx < TERM_LINES) {
                unescape(n.terminal[idx], sizeof(n.terminal[idx]), val);
                if (idx + 1 > n.term_count)
                    n.term_count = idx + 1;
            }
        }
    }
    fclose(f);
    if (!have_version ||
        (version != 1 && version != 2 && version != 3 && version != 4 && version != 5 &&
         version != 6 && version != 7 && version != SAVEGAME_VERSION)) {
        seterr(err, err_len, "save version is not compatible with this build");
        return -1;
    }
    /* Save v4 expands the campaign to the full 56-scenario catalog and removes
       the old arcade-style 1000 point starting bonus. Preserve earned points. */
    if (version <= 3) {
        n.score -= 1000;
        if (n.score < 0)
            n.score = 0;
    }
    /* v1 only had Ghost Chassis. v2 had Ghost Chassis, No Quorum, Dying NIC. */
    if (version <= 2) {
        if (n.campaign_complete) {
            n.scenario = 1;
            n.campaign_complete = 0;
            n.solved = 0;
            n.clues = 0;
        } else if (version == 1 || n.scenario == 0)
            n.scenario = 16;
        else if (n.scenario == 1)
            n.scenario = 31;
        else if (n.scenario == 2)
            n.scenario = 10;
    } else if (version == 3) {
        /* Map the 13-scenario MVP slice into the matching positions in the
           canonical 56-challenge campaign. */
        static const int v3_map[13] = {0, 3, 6, 7, 10, 12, 16, 18, 26, 31, 38, 40, 51};
        if (n.campaign_complete) {
            n.scenario = 1;
            n.campaign_complete = 0;
            n.solved = 0;
            n.clues = 0;
        } else if (n.scenario >= 0 && n.scenario < 13) {
            n.scenario = v3_map[n.scenario];
        }
    }
    if (n.scenario < 0 || n.scenario >= CAMPAIGN_SCENARIOS)
        n.scenario = 0;
    n.exit_requested = 0;
    n.tutorial_open = 0;
    if (declared_terms >= 0 && declared_terms < TERM_LINES && declared_terms < n.term_count)
        n.term_count = declared_terms;
    if (n.term_count < 0)
        n.term_count = 0;
    if (n.term_count > TERM_LINES)
        n.term_count = TERM_LINES;
    /* v8 scopes history entries to the node where they were executed. Older
       saves used one global history and cannot be partitioned reliably after
       the fact, so discard that nonessential UI state during migration. */
    if (version < 8) {
        n.history_count = 0;
        declared_history = 0;
        memset(n.history, 0, sizeof(n.history));
        memset(n.history_host, 0, sizeof(n.history_host));
    }
    if (declared_history >= 0 && declared_history < COMMAND_HISTORY &&
        declared_history < n.history_count)
        n.history_count = declared_history;
    if (n.history_count < 0)
        n.history_count = 0;
    if (n.history_count > COMMAND_HISTORY)
        n.history_count = COMMAND_HISTORY;
    n.history_cursor = -1;
    n.history_draft[0] = 0;
    game_ensure_session_context(&n);
    *g = n;
    seterr(err, err_len, "");
    return 1;
}
