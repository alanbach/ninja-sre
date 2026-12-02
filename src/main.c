#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <unistd.h>
#include "game.h"
#include "savegame.h"
#include "scenarios.h"
#include "sdl2_min.h"
#include "host_model.h"
#include "leaderboard_client.h"

#define WIN_W FB_W
#define WIN_H FB_H
#define BOOT_SECONDS 5.9

static double now_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void submit(GameState *g, const char *cmd) {
    for (const char *p = cmd; *p; p++)
        game_char(g, *p);
    game_enter(g);
}

static void selftest_context_for(GameState *g, const char *cmd) {
    const char *dest = NULL;
    if (strncmp(cmd, "openstack", 9) == 0)
        dest = "JUMP-01";
    else if (strncmp(cmd, "ovn-sbctl", 9) == 0 || strncmp(cmd, "ovn-nbctl", 9) == 0 ||
             strncmp(cmd, "ovn-trace", 9) == 0)
        dest = "CTRL-02";
    else if (strncmp(cmd, "rabbitmqctl", 11) == 0)
        dest = "CTRL-02";
    else if (strncmp(cmd, "ceph", 4) == 0 || strncmp(cmd, "rbd", 3) == 0)
        dest = "CEPH-01";
    else if (strncmp(cmd, "switch", 6) == 0)
        dest = "TOR-SW-01";
    else if (strncmp(cmd, "ovs-", 4) == 0 || strncmp(cmd, "virsh", 5) == 0 ||
             strncmp(cmd, "ethtool", 7) == 0 || strncmp(cmd, "devlink", 7) == 0 ||
             strncmp(cmd, "perf", 4) == 0 || strncmp(cmd, "ovn-controller", 14) == 0)
        dest = "CMP-09";
    else if (strncmp(cmd, "ovn-appctl", 10) == 0)
        dest = (strstr(cmd, "ovsdb-server") || strstr(cmd, "ovnnb_db") || strstr(cmd, "ovnsb_db"))
                   ? "CTRL-02"
                   : "CMP-09";
    else if (strncmp(cmd, "journalctl -u ", 14) == 0) {
        const char *unit = cmd + 14;
        char u[64];
        size_t n = 0;
        while (unit[n] && unit[n] != ' ' && unit[n] != '|' && n + 1 < sizeof(u)) {
            u[n] = unit[n];
            n++;
        }
        u[n] = 0;
        const char *candidates[] = {"CTRL-02", "CMP-09", "APP-03", "CEPH-01", "JUMP-01", NULL};
        for (int i = 0; candidates[i]; i++)
            if (host_service_available(candidates[i], u)) {
                dest = candidates[i];
                break;
            }
    }
    if (dest && strcmp(g->session_host, dest) != 0) {
        char ssh[64];
        snprintf(ssh, sizeof(ssh), "ssh %s", dest);
        submit(g, ssh);
    }
}

static int terminal_contains(const GameState *g, const char *needle) {
    for (int i = 0; i < g->term_count; i++)
        if (strstr(g->terminal[i], needle))
            return 1;
    return 0;
}

static int discovery_list_for_show(const char *completion, char *out, size_t cap) {
    if (strncmp(completion, "openstack ", 10) != 0)
        return 0;
    const char *p = strstr(completion, " show ");
    if (!p)
        return 0;
    size_t n = (size_t)(p - completion);
    if (n + 6 >= cap)
        return 0;
    memcpy(out, completion, n);
    out[n] = 0;
    strncat(out, " list", cap - strlen(out) - 1);
    return 1;
}

static void save_now(GameState *g, const char *path, int notify) {
    char err[160] = {0};
    if (savegame_save(g, path, err, sizeof(err)) == 0) {
        if (notify) {
            game_system_message(g, "PROGRESS SAVED.");
            game_flash(g, "SAVE COMPLETE");
        }
    } else if (notify) {
        char msg[TERM_COLS];
        snprintf(msg, sizeof(msg), "SAVE FAILED: %.70s", err);
        game_system_message(g, msg);
        game_flash(g, "SAVE FAILED");
    }
}

static void leaderboard_copy_board(GameState *g, const LeaderboardClient *c) {
    GameLeaderboardRow rows[GAME_LB_ROWS];
    int n = c->row_count < GAME_LB_ROWS ? c->row_count : GAME_LB_ROWS;
    for (int i = 0; i < n; i++) {
        rows[i].rank = c->rows[i].rank;
        snprintf(rows[i].username, sizeof(rows[i].username), "%s", c->rows[i].username);
        rows[i].challenge = c->rows[i].challenge;
        rows[i].solved = c->rows[i].solved;
        rows[i].score = c->rows[i].score;
        rows[i].connected = c->rows[i].connected;
    }
    game_leaderboard_board(g, rows, n, c->rank, c->total, NULL);
}

/* Keep network I/O out of the drawing code; the game requests actions and
 * this adapter reports the result back to the simulated terminal/UI. */
static void leaderboard_process(GameState *g, LeaderboardClient *c) {
    if (c->joined)
        game_leaderboard_sync(g, 1, c->rank, c->total, c->server_spec, c->username);
    if (c->joined && lb_client_tick(c) < 0) {
        game_leaderboard_lost(g, "SERVER EXITED - SESSION BOARD RESET");
        return;
    }
    LeaderboardAction a = game_take_leaderboard_action(g);
    if (a == LB_ACTION_NONE)
        return;
    char err[160] = {0};
    int challenge = g->campaign_complete ? CAMPAIGN_SCENARIOS : g->scenario + 1;
    int solved = g->campaign_complete ? CAMPAIGN_SCENARIOS : g->scenario + (g->solved ? 1 : 0);
    if (a == LB_ACTION_JOIN) {
        if (lb_client_join(c, g->lb_server, g->lb_username, g->score, challenge, solved,
                           err, sizeof(err)) == 0) {
            game_leaderboard_join_result(g, 1, "", c->rank, c->total);
            if (lb_client_fetch(c, err, sizeof(err)) == 0)
                leaderboard_copy_board(g, c);
        } else
            game_leaderboard_join_result(g, 0, err, 0, 0);
    } else if (a == LB_ACTION_FETCH) {
        if (lb_client_fetch(c, err, sizeof(err)) == 0) {
            leaderboard_copy_board(g, c);
            game_leaderboard_sync(g, 1, c->rank, c->total, c->server_spec, c->username);
        } else
            game_leaderboard_lost(g, err[0] ? err : "LEADERBOARD UNREACHABLE");
    } else if (a == LB_ACTION_LEAVE) {
        lb_client_leave(c);
        game_leaderboard_lost(g, "LEFT SESSION BOARD");
    } else if (a == LB_ACTION_UPDATE) {
        if (lb_client_update(c, g->score, challenge, solved, err, sizeof(err)) == 0) {
            game_leaderboard_sync(g, 1, c->rank, c->total, c->server_spec, c->username);
            char m[TERM_COLS];
            snprintf(m, sizeof(m), "LEADERBOARD: UPDATE POSTED (RANK #%d/%d)", c->rank, c->total);
            game_system_message(g, m);
        } else
            game_leaderboard_lost(g, err[0] ? err : "UPDATE FAILED");
    }
}

typedef struct AudioState {
    SDL_AudioDeviceID dev;
    int16_t incident[4410];
    int16_t terminal[2205];
    int16_t success[39690];
    int16_t *intro;
    int intro_samples;
} AudioState;

static void audio_make_tone(int16_t *dst, int n, double hz, double gain) {
    const double rate = 44100.0;
    for (int i = 0; i < n; i++) {
        double env = 1.0 - (double)i / (double)n;
        double v = sin(6.28318530717958647692 * hz * (double)i / rate) * gain * env;
        dst[i] = (int16_t)(v * 32767.0);
    }
}

static double midi_hz(int midi) {
    return 440.0 * pow(2.0, ((double)midi - 69.0) / 12.0);
}

static double tri_wave(double p) {
    return (2.0 / 3.14159265358979323846) * asin(sin(p));
}

/* Rev 0.28 "Boot Ninja" opening theme.
   This is the selected title-screen cue from the Rev 0.28 music audition:
   crunchy A-minor tracker arpeggios, triangle bass, a short arcade lead and
   tiny synthesized kick/snare/hat channels.  It is composed from scratch and
   generated directly into PCM at startup; no external music asset is needed. */
static double square_wave(double p) {
    return sin(p) >= 0.0 ? 1.0 : -1.0;
}

static double note_env(double t, double dur, double attack, double release) {
    if (t < 0.0 || t >= dur)
        return 0.0;
    double a = (attack > 0.0 && t < attack) ? t / attack : 1.0;
    double remain = dur - t;
    double r = (release > 0.0 && remain < release) ? remain / release : 1.0;
    return a < r ? a : r;
}

static void audio_make_intro(int16_t *dst, int n) {
    const double rate = 44100.0, tau = 6.28318530717958647692;
    const double beat = 60.0 / 132.0, arp_step = beat / 6.0;
    static const int chords[4][3] = {
        {57, 60, 64}, /* A3 C4 E4 */
        {53, 57, 60}, /* F3 A3 C4 */
        {55, 59, 62}, /* G3 B3 D4 */
        {52, 55, 59}  /* E3 G3 B3 */
    };
    static const int roots[4] = {45, 41, 43, 40}; /* A2 F2 G2 E2 */
    static const int lead_note[11] = {69, 72, 76, 74, 76, 79, 76, 72, 69, 76, 81};
    static const double lead_at[11] = {
        0.40, 0.75, 1.10, 1.65, 2.00, 2.35, 3.00, 3.40, 3.80, 4.50, 4.90};

    for (int i = 0; i < n; i++) {
        double t = (double)i / rate, v = 0.0;

        /* Two-beat chord bars with a classic six-tick tracker arpeggio. */
        int bar = (int)(t / (beat * 2.0));
        if (bar >= 0 && bar < 4) {
            double within = t - (double)bar * beat * 2.0;
            int ai = (int)(within / arp_step);
            if (ai >= 0 && ai < 12) {
                double nt = within - (double)ai * arp_step;
                double e = note_env(nt, arp_step * 0.92, 0.004, 0.022);
                int midi = chords[bar][ai % 3];
                v += 0.095 * square_wave(tau * midi_hz(midi) * t) * e;
            }

            /* Root bass is retriggered once per beat. */
            int bi = (int)(within / beat);
            if (bi >= 0 && bi < 2) {
                double bt = within - (double)bi * beat;
                double e = note_env(bt, beat * 0.75, 0.008, 0.075);
                v += 0.155 * tri_wave(tau * midi_hz(roots[bar]) * t) * e;
            }
        }

        /* Short title melody -- the "ninja slash" rising motif. */
        for (int j = 0; j < 11; j++) {
            double lt = t - lead_at[j];
            if (lt >= 0.0 && lt < 0.22) {
                double e = note_env(lt, 0.22, 0.008, 0.055);
                double p = tau * midi_hz(lead_note[j]) * t;
                v += 0.145 * (0.86 * square_wave(p) + 0.14 * sin(2.0 * p)) * e;
            }
        }

        /* Four-on-the-floor tracker kick. */
        int beat_i = (int)(t / beat);
        double beat_t = t - (double)beat_i * beat;
        if (beat_t < 0.16) {
            double kf = 42.0 + 120.0 * exp(-8.0 * beat_t);
            v += 0.22 * sin(tau * kf * beat_t) * exp(-18.0 * beat_t);
        }

        /* Odd-beat snare: deterministic noise plus a small pitched body. */
        if ((beat_i & 1) && beat_t < 0.11) {
            uint32_t z = (uint32_t)i * 747796405u + 2891336453u;
            z = ((z >> ((z >> 28) + 4)) ^ z) * 277803737u;
            z = (z >> 22) ^ z;
            double noise = ((double)(z & 65535u) / 32767.5) - 1.0;
            double e = exp(-24.0 * beat_t);
            v += 0.105 * e * (0.72 * noise + 0.28 * sin(tau * 180.0 * beat_t));
        }

        /* Two tiny high-hats per beat. */
        double h1 = beat_t - beat * 0.25, h2 = beat_t - beat * 0.75;
        double ht = (h1 >= 0.0 && h1 < 0.055) ? h1 : ((h2 >= 0.0 && h2 < 0.055) ? h2 : -1.0);
        if (ht >= 0.0) {
            uint32_t z = (uint32_t)(i + 0x9e3779b9u) * 1664525u + 1013904223u;
            z ^= z >> 13;
            z *= 1274126177u;
            z ^= z >> 16;
            double noise = ((double)(z & 65535u) / 32767.5) - 1.0;
            v += 0.045 * noise * exp(-45.0 * ht);
        }

        double total = (double)n / rate, master = 1.0;
        if (t < 0.06)
            master = t / 0.06;
        if (total - t < 0.20)
            master *= (total - t) / 0.20;
        v *= master;
        if (v > 0.90)
            v = 0.90;
        if (v < -0.90)
            v = -0.90;
        dst[i] = (int16_t)(v * 32767.0);
    }
}

static void audio_make_success(int16_t *dst, int n) {
    const double rate = 44100.0, tau = 6.28318530717958647692;
    const double notes[] = {523.251, 659.255, 783.991, 1046.502};
    for (int i = 0; i < n; i++) {
        double t = (double)i / rate, v = 0.0;
        int step = (int)(t / 0.13);
        if (step < 4) {
            double local = t - step * 0.13;
            double env = exp(-4.2 * local);
            double f = notes[step];
            v += (sin(tau * f * t) + 0.22 * sin(tau * 2.0 * f * t)) * 0.22 * env;
        }
        if (t >= 0.50) {
            double local = t - 0.50, env = exp(-2.8 * local);
            v += (sin(tau * 523.251 * t) + 0.72 * sin(tau * 659.255 * t) +
                  0.58 * sin(tau * 783.991 * t)) *
                 0.12 * env;
        }
        if (v > 0.90)
            v = 0.90;
        if (v < -0.90)
            v = -0.90;
        dst[i] = (int16_t)(v * 32767.0);
    }
}

static void audio_init(AudioState *a) {
    memset(a, 0, sizeof(*a));
    SDL_AudioSpec want = {0}, have = {0};
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    a->dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!a->dev)
        return;
    audio_make_tone(a->incident, (int)(sizeof(a->incident) / sizeof(a->incident[0])), 660.0, 0.22);
    audio_make_tone(a->terminal, (int)(sizeof(a->terminal) / sizeof(a->terminal[0])), 880.0, 0.11);
    audio_make_success(a->success, (int)(sizeof(a->success) / sizeof(a->success[0])));
    a->intro_samples = (int)(44100.0 * 6.00);
    a->intro = calloc((size_t)a->intro_samples, sizeof(*a->intro));
    if (a->intro)
        audio_make_intro(a->intro, a->intro_samples);
    SDL_PauseAudioDevice(a->dev, 0);
}

static void audio_play_intro(AudioState *a) {
    if (a->dev && a->intro) {
        SDL_ClearQueuedAudio(a->dev);
        SDL_QueueAudio(a->dev, a->intro, (Uint32)((size_t)a->intro_samples * sizeof(*a->intro)));
    }
}

static void audio_stop(AudioState *a) {
    if (a->dev)
        SDL_ClearQueuedAudio(a->dev);
}

static void audio_shutdown(AudioState *a) {
    if (a->dev)
        SDL_CloseAudioDevice(a->dev);
    free(a->intro);
    a->intro = NULL;
    a->intro_samples = 0;
    a->dev = 0;
}

static void play_pending_sfx(AudioState *a, GameState *g) {
    SoundEvent e = game_take_sfx(g);
    if (e == SFX_NONE)
        return;
    if (a->dev) {
        if (SDL_GetQueuedAudioSize(a->dev) > 44100)
            SDL_ClearQueuedAudio(a->dev);
        if (e == SFX_INCIDENT)
            SDL_QueueAudio(a->dev, a->incident, (Uint32)sizeof(a->incident));
        else if (e == SFX_TERMINAL_BELL)
            SDL_QueueAudio(a->dev, a->terminal, (Uint32)sizeof(a->terminal));
        else if (e == SFX_SUCCESS)
            SDL_QueueAudio(a->dev, a->success, (Uint32)sizeof(a->success));
    } else {
        fputc('\a', stderr);
        fflush(stderr);
    }
}

static void load_now(GameState *g, const char *path, int notify) {
    char err[160] = {0};
    GameState loaded;
    int rc = savegame_load(&loaded, path, err, sizeof(err));
    if (rc == 1) {
        *g = loaded;
        g->exit_requested = 0;
        if (notify) {
            game_system_message(g, "SESSION RESTORED FROM SAVE GAME.");
            game_flash(g, "PROGRESS RESTORED");
        }
    } else if (notify && rc == 0) {
        game_system_message(g, "NO SAVE GAME FOUND.");
        game_flash(g, "NO SAVE FOUND");
    } else if (notify) {
        char msg[TERM_COLS];
        snprintf(msg, sizeof(msg), "LOAD FAILED: %.70s", err);
        game_system_message(g, msg);
        game_flash(g, "LOAD FAILED");
    }
}

static int write_ppm(const char *path, const uint32_t *pixels) {
    FILE *f = fopen(path, "wb");
    if (!f)
        return 1;
    fprintf(f, "P6\n%d %d\n255\n", WIN_W, WIN_H);
    for (int i = 0; i < WIN_W * WIN_H; i++) {
        uint32_t p = pixels[i];
        unsigned char rgb[3] = {
            (unsigned char)(p >> 16), (unsigned char)(p >> 8), (unsigned char)p};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 0;
}

static int self_test(void) {
    const char *save_path = "/tmp/ninja-sre-selftest-save.ini";
    unlink(save_path);
    GameState g;
    game_init(&g);
    if (g.score != 0) {
        fprintf(stderr, "self-test: new game score should be 0, got %d\n", g.score);
        return 1;
    }

    /* Common exploratory commands must behave like a shell, not like hidden quiz answers. */
    GameState probe;
    game_init(&probe);
    int probe_score = probe.score;
    submit(&probe, "ping cmp-07");
    if (probe.score != probe_score || probe.term_count < 3 ||
        !strstr(probe.terminal[probe.term_count - 1], "64 BYTES")) {
        fprintf(stderr, "self-test: generic ping target failed\n");
        return 1;
    }
    submit(&probe, "ping");
    if (probe.score != probe_score ||
        !strstr(probe.terminal[probe.term_count - 2], "USAGE: ping")) {
        fprintf(stderr, "self-test: ping usage failed\n");
        return 1;
    }
    submit(&probe, "ip a");
    if (!(probe.clues & CLUE_A)) {
        fprintf(stderr, "self-test: iproute2 alias failed\n");
        return 1;
    }

    /* A state-changing command must never be swallowed by a broad read-only
       evidence pattern. Challenge 2 handles this through its stateful path,
       so remediation may change state but must not masquerade as read evidence. */
    GameState mutation_probe;
    game_init(&mutation_probe);
    mutation_probe.scenario = 1;
    mutation_probe.clues = 0;
    mutation_probe.score = 0;
    submit(&mutation_probe, "ip link set ens3 up");
    if (mutation_probe.clues != 0 || mutation_probe.score != 0) {
        fprintf(stderr, "self-test: mutating command was misclassified as static evidence\n");
        return 1;
    }

    GameState route_probe;
    game_init(&route_probe);
    submit(&route_probe, "ip route add default 10.10.20.1 via ens3");
    if (route_probe.sim_flags & SIM_ROUTE_FIXED) {
        fprintf(stderr, "self-test: malformed route command changed state\n");
        return 1;
    }
    submit(&route_probe, "ip route add default via 10.10.20.1 dev ens3");
    if (route_probe.sim_flags & SIM_ROUTE_FIXED) {
        fprintf(stderr, "self-test: route add should fail while old default exists\n");
        return 1;
    }
    submit(&route_probe, "ip route replace default via 10.10.20.1 dev ens3");
    if (!(route_probe.sim_flags & SIM_ROUTE_FIXED)) {
        fprintf(stderr, "self-test: route replace failed\n");
        return 1;
    }
    submit(&route_probe, "ping 1.1.1.1");
    if (!(route_probe.sim_flags & SIM_ROUTE_VALIDATED) || !(route_probe.clues & CLUE_C)) {
        fprintf(stderr, "self-test: alternate external IP did not validate route\n");
        return 1;
    }
    game_history_prev(&route_probe);
    if (strcmp(route_probe.input, "ping 1.1.1.1") != 0) {
        fprintf(stderr, "self-test: history previous failed: %s\n", route_probe.input);
        return 1;
    }
    game_history_prev(&route_probe);
    if (strcmp(route_probe.input, "ip route replace default via 10.10.20.1 dev ens3") != 0) {
        fprintf(stderr, "self-test: second history previous failed: %s\n", route_probe.input);
        return 1;
    }
    game_history_next(&route_probe);
    if (strcmp(route_probe.input, "ping 1.1.1.1") != 0) {
        fprintf(stderr, "self-test: history next failed: %s\n", route_probe.input);
        return 1;
    }
    game_history_next(&route_probe);
    if (route_probe.input_len != 0) {
        fprintf(stderr, "self-test: history did not restore draft\n");
        return 1;
    }
    GameState route_probe2;
    game_init(&route_probe2);
    submit(&route_probe2, "ip route replace default via 10.10.20.1 dev ens3");
    submit(&route_probe2, "ping 9.9.9.9");
    if (!(route_probe2.sim_flags & SIM_ROUTE_VALIDATED)) {
        fprintf(stderr, "self-test: 9.9.9.9 did not validate route\n");
        return 1;
    }
    GameState route_private;
    game_init(&route_private);
    submit(&route_private, "ip route replace default via 10.10.20.1 dev ens3");
    submit(&route_private, "ping 10.10.20.77");
    if (route_private.sim_flags & SIM_ROUTE_VALIDATED) {
        fprintf(stderr, "self-test: private target incorrectly validated external path\n");
        return 1;
    }

    GameState iface_probe;
    game_init(&iface_probe);
    iface_probe.scenario = 1;
    game_ensure_session_context(&iface_probe);
    submit(&iface_probe, "ip link");
    submit(&iface_probe, "ip addr");
    if ((iface_probe.clues & (CLUE_A | CLUE_B)) != (CLUE_A | CLUE_B)) {
        fprintf(stderr, "self-test: challenge 2 generic ip probes did not reveal ENS3 state\n");
        return 1;
    }
    submit(&iface_probe, "ip link set mgmt0 down");
    if (iface_probe.sim_flags & SIM_IFACE_UP) {
        fprintf(stderr, "self-test: nonexistent interface changed challenge 2 state\n");
        return 1;
    }
    submit(&iface_probe, "ip link set dev ens3 up");
    if ((iface_probe.sim_flags & (SIM_IFACE_UP | SIM_IFACE_DHCP)) !=
        (SIM_IFACE_UP | SIM_IFACE_DHCP)) {
        fprintf(stderr, "self-test: challenge 2 interface remediation failed\n");
        return 1;
    }
    submit(&iface_probe, "ping 1.1.1.1");
    if (!(iface_probe.sim_flags & SIM_IFACE_VALIDATED)) {
        fprintf(stderr, "self-test: challenge 2 path validation failed\n");
        return 1;
    }

    submit(&route_probe, "ssh cmp-07");
    if (!route_probe.ssh_depth || strcmp(route_probe.session_host, "CMP-07") != 0) {
        fprintf(stderr, "self-test: ssh session failed\n");
        return 1;
    }
    submit(&route_probe, "exit");
    if (route_probe.ssh_depth || strcmp(route_probe.session_host, "APP-01") != 0 ||
        route_probe.exit_requested) {
        fprintf(stderr, "self-test: ssh exit did not return to incident console\n");
        return 1;
    }

    /* Rev 0.33: SSH targets must be real campaign nodes, never arbitrary
       prefix-shaped hostnames. CTRL is limited to 01/02/03 and computes must
       actually appear in the scenario inventory. */
    GameState ssh_probe;
    game_init(&ssh_probe);
    snprintf(ssh_probe.home_host, sizeof(ssh_probe.home_host), "JUMP-01");
    snprintf(ssh_probe.session_host, sizeof(ssh_probe.session_host), "JUMP-01");
    ssh_probe.term_count = 0;
    ssh_probe.ssh_depth = 0;
    submit(&ssh_probe, "ssh ctrl-01111");
    if (ssh_probe.ssh_depth || strcmp(ssh_probe.session_host, "JUMP-01") != 0 ||
        !terminal_contains(&ssh_probe, "COULD NOT RESOLVE HOSTNAME")) {
        fprintf(stderr, "self-test: imaginary controller accepted\n");
        return 1;
    }
    submit(&ssh_probe, "ssh ctrl-04");
    if (ssh_probe.ssh_depth || strcmp(ssh_probe.session_host, "JUMP-01") != 0) {
        fprintf(stderr, "self-test: CTRL-04 accepted\n");
        return 1;
    }
    submit(&ssh_probe, "ssh cmp-13");
    if (ssh_probe.ssh_depth || strcmp(ssh_probe.session_host, "JUMP-01") != 0) {
        fprintf(stderr, "self-test: undefined compute accepted\n");
        return 1;
    }
    submit(&ssh_probe, "ssh cmp-15");
    if (!ssh_probe.ssh_depth || strcmp(ssh_probe.session_host, "CMP-15") != 0) {
        fprintf(stderr, "self-test: defined campaign compute rejected\n");
        return 1;
    }
    submit(&ssh_probe, "exit");
    ssh_probe.input_len = 0;
    ssh_probe.input[0] = 0;
    strcpy(ssh_probe.input, "ssh cmp-15");
    ssh_probe.input_len = (int)strlen(ssh_probe.input);
    game_tab_complete(&ssh_probe);
    if (strncmp(ssh_probe.input, "ssh cmp-15", 10) != 0) {
        fprintf(stderr, "self-test: known host SSH completion missing: %s\n", ssh_probe.input);
        return 1;
    }

    /* Rev 0.35: command history is shell/node-local. Commands typed on a
       controller must not appear while browsing JUMP-01 history, and each
       node's history becomes available again when returning to that node. */
    GameState hist_probe;
    game_init(&hist_probe);
    hist_probe.scenario = 27;
    hist_probe.term_count = 0;
    hist_probe.home_host[0] = 0;
    hist_probe.session_host[0] = 0;
    game_ensure_session_context(&hist_probe);
    submit(&hist_probe, "openstack server list");
    submit(&hist_probe, "ssh ctrl-01");
    submit(&hist_probe, "ovn-sbctl");
    hist_probe.input_len = 0;
    hist_probe.input[0] = 0;
    game_history_prev(&hist_probe);
    if (strcmp(hist_probe.input, "ovn-sbctl") != 0) {
        fprintf(
            stderr, "self-test: CTRL-01 history did not stay node-local: %s\n", hist_probe.input);
        return 1;
    }
    hist_probe.input_len = 0;
    hist_probe.input[0] = 0;
    hist_probe.history_cursor = -1;
    hist_probe.history_draft[0] = 0;
    submit(&hist_probe, "exit");
    hist_probe.input_len = 0;
    hist_probe.input[0] = 0;
    game_history_prev(&hist_probe);
    if (strcmp(hist_probe.input, "ssh ctrl-01") != 0) {
        fprintf(
            stderr, "self-test: JUMP-01 history leaked remote commands: %s\n", hist_probe.input);
        return 1;
    }
    hist_probe.input_len = 0;
    hist_probe.input[0] = 0;
    hist_probe.history_cursor = -1;
    hist_probe.history_draft[0] = 0;
    submit(&hist_probe, "ssh ctrl-01");
    hist_probe.input_len = 0;
    hist_probe.input[0] = 0;
    game_history_prev(&hist_probe);
    if (strcmp(hist_probe.input, "exit") != 0) {
        fprintf(stderr,
                "self-test: CTRL-01 history was not restored after reconnect: %s\n",
                hist_probe.input);
        return 1;
    }

    /* Rev 0.35: semantic terminal colors are token/phrase aware. Positive
       words must not bleed into grammatical forms or negative states. */
    if (!game_semantic_color_selftest()) {
        fprintf(stderr, "self-test: semantic color token/phrase regression\n");
        return 1;
    }

    /* Rev 0.29: the first-run tutorial is a persistent graphical modal and
       remains available from the shell through `tutorial`. */
    GameState tutorial_probe;
    game_init(&tutorial_probe);
    if (tutorial_probe.tutorial_seen || tutorial_probe.tutorial_open) {
        fprintf(stderr, "self-test: tutorial initial flags invalid\n");
        return 1;
    }
    game_show_tutorial(&tutorial_probe);
    if (!tutorial_probe.tutorial_open) {
        fprintf(stderr, "self-test: tutorial did not open\n");
        return 1;
    }
    game_tutorial_page_change(&tutorial_probe, -1);
    if (tutorial_probe.tutorial_page != 0) {
        fprintf(stderr, "self-test: tutorial moved before first page\n");
        return 1;
    }
    game_tutorial_page_change(&tutorial_probe, 1);
    if (tutorial_probe.tutorial_page != 1) {
        fprintf(stderr, "self-test: tutorial failed to advance to leaderboard\n");
        return 1;
    }
    game_tutorial_page_change(&tutorial_probe, 1);
    if (tutorial_probe.tutorial_page != 1) {
        fprintf(stderr, "self-test: tutorial advanced past last page\n");
        return 1;
    }
    game_tutorial_page_change(&tutorial_probe, -1);
    if (tutorial_probe.tutorial_page != 0) {
        fprintf(stderr, "self-test: tutorial failed to return to basics\n");
        return 1;
    }
    game_tutorial_page_change(&tutorial_probe, 1);
    game_tutorial_page_change(&tutorial_probe, 1);
    game_dismiss_tutorial(&tutorial_probe);
    if (tutorial_probe.tutorial_open || !tutorial_probe.tutorial_seen ||
        tutorial_probe.tutorial_page != 0) {
        fprintf(stderr, "self-test: tutorial dismissal state invalid\n");
        return 1;
    }
    game_tutorial_page_change(&tutorial_probe, 1);
    if (tutorial_probe.tutorial_page != 0) {
        fprintf(stderr, "self-test: tutorial page changed while modal closed\n");
        return 1;
    }
    submit(&tutorial_probe, "tutorial");
    if (!tutorial_probe.tutorial_open || tutorial_probe.tutorial_page != 0) {
        fprintf(stderr, "self-test: tutorial command did not reopen on basics page\n");
        return 1;
    }
    game_dismiss_tutorial(&tutorial_probe);

    /* Round-trip an early campaign state. */
    const ScenarioInfo *s0 = scenario_get(0);
    submit(&g, s0->evidence[0].completion);
    submit(&g, s0->evidence[1].completion);
    g.tutorial_seen = 1;
    char err[160] = {0};
    if (savegame_save(&g, save_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "self-test: save failed: %s\n", err);
        return 1;
    }
    GameState restored;
    if (savegame_load(&restored, save_path, err, sizeof(err)) != 1) {
        fprintf(stderr, "self-test: load failed: %s\n", err);
        return 1;
    }
    unlink(save_path);
    if (restored.clues != g.clues || restored.score != g.score ||
        restored.term_count != g.term_count || restored.scenario != 0 || !restored.tutorial_seen) {
        fprintf(stderr, "self-test: save roundtrip mismatch\n");
        return 1;
    }
    if (restored.history_count != g.history_count || restored.history_count < 2) {
        fprintf(stderr, "self-test: history did not survive save/load\n");
        return 1;
    }
    if (strcmp(restored.history_host[0], g.history_host[0]) != 0) {
        fprintf(stderr, "self-test: history host context did not survive save/load\n");
        return 1;
    }
    g = restored;

    strcpy(g.input, "openstack p");
    g.input_len = (int)strlen(g.input);
    game_tab_complete(&g);
    if (strncmp(g.input, "openstack p", 11) != 0) {
        fprintf(stderr, "self-test: tab completion failed: %s\n", g.input);
        return 1;
    }
    game_clear_terminal(&g);
    if (g.term_count != 0) {
        fprintf(stderr, "self-test: clear terminal failed\n");
        return 1;
    }
    g.input_len = 0;
    g.input[0] = 0;

    /* DNS incident must not require magic targets and RESOLVECTL should be
       easy to discover despite the similarly named game RESOLVE command. */
    GameState dns_probe;
    game_init(&dns_probe);
    dns_probe.scenario = 2;
    dns_probe.clues = 0;
    dns_probe.score = 0;
    dns_probe.term_count = 0;
    snprintf(dns_probe.home_host, sizeof(dns_probe.home_host), "APP-03");
    snprintf(dns_probe.session_host, sizeof(dns_probe.session_host), "APP-03");
    submit(&dns_probe, "ping 9.9.9.9");
    submit(&dns_probe, "resolvectl status");
    submit(&dns_probe, "dig example.net");
    if ((dns_probe.clues & (CLUE_A | CLUE_B | CLUE_C)) != (CLUE_A | CLUE_B | CLUE_C)) {
        fprintf(stderr, "self-test: generic DNS evidence failed clues=0x%x\n", dns_probe.clues);
        return 1;
    }
    dns_probe.input_len = 0;
    dns_probe.input[0] = 0;
    strcpy(dns_probe.input, "resolvec");
    dns_probe.input_len = (int)strlen(dns_probe.input);
    game_tab_complete(&dns_probe);
    if (strncmp(dns_probe.input, "resolvectl", 10) != 0) {
        fprintf(stderr, "self-test: resolvectl completion failed: %s\n", dns_probe.input);
        return 1;
    }
    submit(&dns_probe, "sudo make me a sandwich");
    submit(&dns_probe, "cat /etc/motd");

    /* INC-0006: timedatectl should be discoverable all the way to useful subcommands. */
    GameState time_probe;
    game_init(&time_probe);
    time_probe.scenario = 5;
    time_probe.term_count = 0;
    snprintf(time_probe.home_host, sizeof(time_probe.home_host), "CTRL-03");
    snprintf(time_probe.session_host, sizeof(time_probe.session_host), "CTRL-03");
    strcpy(time_probe.input, "timed");
    time_probe.input_len = (int)strlen(time_probe.input);
    game_tab_complete(&time_probe);
    if (strncmp(time_probe.input, "timedatectl", 11) != 0) {
        fprintf(stderr, "self-test: timedatectl completion failed: %s\n", time_probe.input);
        return 1;
    }
    time_probe.input_len = 0;
    time_probe.input[0] = 0;
    strcpy(time_probe.input, "timedatectl t");
    time_probe.input_len = (int)strlen(time_probe.input);
    game_tab_complete(&time_probe);
    if (strncmp(time_probe.input, "timedatectl timesync-status", 25) != 0) {
        fprintf(
            stderr, "self-test: timedatectl timesync completion failed: %s\n", time_probe.input);
        return 1;
    }

    /* Rev 0.28: tools and systemd units are node/role aware. */
    GameState role_probe;
    game_init(&role_probe);
    role_probe.scenario = 15;
    role_probe.term_count = 0;
    role_probe.clues = 0;
    role_probe.score = 0;
    snprintf(role_probe.home_host, sizeof(role_probe.home_host), "JUMP-01");
    snprintf(role_probe.session_host, sizeof(role_probe.session_host), "JUMP-01");
    role_probe.ssh_depth = 0;
    submit(&role_probe, "openstack server list");
    if (terminal_contains(&role_probe, "COMMAND NOT FOUND ON JUMP-01")) {
        fprintf(stderr, "self-test: OpenStack CLI missing from jump host\n");
        return 1;
    }
    submit(&role_probe, "ssh cmp-07");
    submit(&role_probe, "openstack server list");
    if (!terminal_contains(&role_probe, "OPENSTACK CLI/CREDENTIALS ARE AVAILABLE ON JUMP-01")) {
        fprintf(stderr, "self-test: OpenStack CLI incorrectly available on compute\n");
        return 1;
    }
    submit(&role_probe, "ovn-sbctl show");
    if (!terminal_contains(&role_probe, "OVN CENTRAL CLIENTS ARE AVAILABLE ON CTRL-* NODES")) {
        fprintf(stderr, "self-test: ovn-sbctl incorrectly available on compute\n");
        return 1;
    }
    submit(&role_probe, "ssh ctrl-02");
    submit(&role_probe, "ovn-sbctl");
    if (!terminal_contains(&role_probe, "USAGE: ovn-sbctl")) {
        fprintf(stderr, "self-test: ovn-sbctl unavailable on controller\n");
        return 1;
    }
    uint32_t before_meta = role_probe.clues;
    submit(&role_probe, "journalctl -u neutron-ovn-metadata-agent");
    if (role_probe.clues != before_meta ||
        !terminal_contains(&role_probe, "IS NOT INSTALLED ON CTRL-02")) {
        fprintf(stderr, "self-test: metadata-agent journal leaked onto controller\n");
        return 1;
    }
    role_probe.input_len = 0;
    role_probe.input[0] = 0;
    strcpy(role_probe.input, "journalctl -u neutron-ovn");
    role_probe.input_len = (int)strlen(role_probe.input);
    game_tab_complete(&role_probe);
    if (strstr(role_probe.input, "metadata-agent")) {
        fprintf(stderr, "self-test: controller autocomplete exposed compute-only metadata agent\n");
        return 1;
    }
    role_probe.input_len = 0;
    role_probe.input[0] = 0;
    submit(&role_probe, "ssh cmp-07");
    role_probe.input_len = 0;
    role_probe.input[0] = 0;
    strcpy(role_probe.input, "journalctl -u neutron-ovn");
    role_probe.input_len = (int)strlen(role_probe.input);
    game_tab_complete(&role_probe);
    if (!strstr(role_probe.input, "neutron-ovn-metadata-agent")) {
        fprintf(stderr,
                "self-test: compute autocomplete missing metadata agent: %s\n",
                role_probe.input);
        return 1;
    }
    role_probe.input_len = 0;
    role_probe.input[0] = 0;
    submit(&role_probe, "systemctl list-units --type=service");
    if (!terminal_contains(&role_probe, "neutron-ovn-metadata-agent")) {
        fprintf(stderr, "self-test: compute service inventory missing metadata agent\n");
        return 1;
    }
    before_meta = role_probe.clues;
    submit(&role_probe, "journalctl -u neutron-ovn-metadata-agent");
    if (!(role_probe.clues & CLUE_C) || role_probe.clues == before_meta) {
        fprintf(stderr, "self-test: metadata-agent evidence unavailable on compute\n");
        return 1;
    }

    /* Every authored OpenStack SHOW must have a corresponding LIST discovery path. */
    for (int dsi = 0; dsi < CAMPAIGN_SCENARIOS; dsi++) {
        const ScenarioInfo *dsc = scenario_get(dsi);
        for (size_t dei = 0; dei < 5; dei++) {
            const EvidenceRule *de = &dsc->evidence[dei];
            if (!de->completion)
                break;
            char listcmd[96];
            if (!discovery_list_for_show(de->completion, listcmd, sizeof(listcmd)))
                continue;
            GameState dp;
            game_init(&dp);
            dp.scenario = dsi;
            dp.term_count = 0;
            dp.home_host[0] = 0;
            dp.session_host[0] = 0;
            game_ensure_session_context(&dp);
            submit(&dp, listcmd);
            if (terminal_contains(&dp, "COMMAND NOT FOUND")) {
                fprintf(stderr,
                        "self-test: missing discovery list for %s (%s)\n",
                        de->completion,
                        listcmd);
                return 1;
            }
        }
    }
    GameState sg_probe;
    game_init(&sg_probe);
    sg_probe.scenario = 13;
    sg_probe.term_count = 0;
    sg_probe.home_host[0] = 0;
    sg_probe.session_host[0] = 0;
    game_ensure_session_context(&sg_probe);
    submit(&sg_probe, "openstack security group list");
    submit(&sg_probe, "openstack port list");
    if (!terminal_contains(&sg_probe, "web-sg") || !terminal_contains(&sg_probe, "web-04-port")) {
        fprintf(stderr, "self-test: INC-0014 list discovery failed\n");
        return 1;
    }

    /* Rev 0.35 scenario discoverability polish. */
    if (strcmp(scenario_get(24)->short_title, "OFFLOAD NOT OFFLOADING") != 0) {
        fprintf(stderr, "self-test: INC-0025 short title regression\n");
        return 1;
    }
    if (strcmp(scenario_get(27)->clue_b, "LIBVIRT VM STATE") != 0) {
        fprintf(stderr, "self-test: INC-0028 clue label regression\n");
        return 1;
    }
    GameState vm28;
    game_init(&vm28);
    vm28.scenario = 27;
    vm28.term_count = 0;
    vm28.home_host[0] = 0;
    vm28.session_host[0] = 0;
    game_ensure_session_context(&vm28);
    submit(&vm28, "openstack server list");
    if (!terminal_contains(&vm28, "app-09")) {
        fprintf(stderr, "self-test: INC-0028 server discovery missing app-09\n");
        return 1;
    }
    submit(&vm28, "openstack server show app-09");
    submit(&vm28, "ssh cmp-10");
    submit(&vm28, "virsh list");
    if (!terminal_contains(&vm28, "instance-000009")) {
        fprintf(stderr, "self-test: INC-0028 virsh list did not reveal libvirt domain\n");
        return 1;
    }
    submit(&vm28, "virsh domstate instance-000009");
    if (!(vm28.clues & CLUE_B)) {
        fprintf(stderr,
                "self-test: INC-0028 discovered domain did not lead to VM state evidence\n");
        return 1;
    }
    GameState mig29;
    game_init(&mig29);
    mig29.scenario = 28;
    mig29.term_count = 0;
    mig29.home_host[0] = 0;
    mig29.session_host[0] = 0;
    game_ensure_session_context(&mig29);
    submit(&mig29, "openstack server list");
    if (!terminal_contains(&mig29, "app-10")) {
        fprintf(stderr, "self-test: INC-0029 server list did not discover app-10\n");
        return 1;
    }

    /* Rev 0.44: OpenStack discovery uses compact UUID prefixes, and
       INC-0044 exposes the Amphora management address through an explicit
       amphora show step before the player is expected to ping it. */
    GameState uuid8;
    game_init(&uuid8);
    uuid8.scenario = 7;
    uuid8.clues = 0;
    uuid8.term_count = 0;
    uuid8.home_host[0] = 0;
    uuid8.session_host[0] = 0;
    game_ensure_session_context(&uuid8);
    submit(&uuid8, "openstack network list");
    if (!terminal_contains(&uuid8, "5d7f6b8a") || terminal_contains(&uuid8, "net-focus")) {
        fprintf(stderr, "self-test: OpenStack network list did not use compact UUID IDs\n");
        return 1;
    }
    submit(&uuid8, "openstack network show tenant-net");
    if (!terminal_contains(&uuid8, "5D7F6B8A")) {
        fprintf(stderr, "self-test: OpenStack list/show UUID identity mismatch\n");
        return 1;
    }

    GameState amph44;
    game_init(&amph44);
    amph44.scenario = 43;
    amph44.clues = 0;
    amph44.score = 0;
    amph44.term_count = 0;
    amph44.home_host[0] = 0;
    amph44.session_host[0] = 0;
    game_ensure_session_context(&amph44);
    submit(&amph44, "openstack loadbalancer show lb-web");
    submit(&amph44, "openstack loadbalancer amphora list --loadbalancer lb-web");
    if (!terminal_contains(&amph44, "8C3D40E4") || terminal_contains(&amph44, "AMP-12")) {
        fprintf(stderr, "self-test: INC-0044 amphora list did not expose compact UUID\n");
        return 1;
    }
    if (amph44.clues & CLUE_C) {
        fprintf(stderr,
                "self-test: INC-0044 MGMT clue awarded before management IP/path discovery\n");
        return 1;
    }
    submit(&amph44, "openstack loadbalancer amphora show 8c3d40e4");
    if (!terminal_contains(&amph44, "LB_NETWORK_IP: 192.168.50.12")) {
        fprintf(stderr, "self-test: INC-0044 amphora show did not reveal management IP\n");
        return 1;
    }
    submit(&amph44, "ping 192.168.50.12");
    if ((amph44.clues & (CLUE_A | CLUE_B | CLUE_C)) != (CLUE_A | CLUE_B | CLUE_C)) {
        fprintf(stderr,
                "self-test: INC-0044 discoverable management-path flow incomplete clues=0x%x\n",
                amph44.clues);
        return 1;
    }

    /* Rev 0.44: INC-0045 parent load balancer must be discoverable before
       the player is expected to know the pool/member/monitor objects. */
    GameState lb45;
    game_init(&lb45);
    lb45.scenario = 44;
    lb45.clues = 0;
    lb45.score = 0;
    lb45.term_count = 0;
    lb45.home_host[0] = 0;
    lb45.session_host[0] = 0;
    game_ensure_session_context(&lb45);
    submit(&lb45, "openstack loadbalancer list");
    if (!terminal_contains(&lb45, "lb-web") || !terminal_contains(&lb45, "DEGRADED")) {
        fprintf(stderr, "self-test: INC-0045 loadbalancer list did not discover lb-web\n");
        return 1;
    }
    submit(&lb45, "openstack loadbalancer show lb-web");
    if (!terminal_contains(&lb45, "POOLS: POOL-WEB")) {
        fprintf(stderr, "self-test: INC-0045 loadbalancer show did not reveal pool-web\n");
        return 1;
    }
    submit(&lb45, "openstack loadbalancer member list pool-web");
    if (!terminal_contains(&lb45, "10.70.0.11") || !terminal_contains(&lb45, "10.70.0.12") ||
        !terminal_contains(&lb45, "PROTOCOL_PORT")) {
        fprintf(
            stderr,
            "self-test: INC-0045 member list did not expose backend address/port discovery data\n");
        return 1;
    }
    submit(&lb45, "curl -i http://10.70.0.12/healthz");
    if (!terminal_contains(&lb45, "HTTP/1.1 200 OK") || (lb45.clues & CLUE_C)) {
        fprintf(stderr,
                "self-test: INC-0045 healthy backend comparison did not behave as expected\n");
        return 1;
    }
    submit(&lb45, "openstack loadbalancer healthmonitor show hm-web");
    submit(&lb45, "curl -i http://10.70.0.11/healthz");
    if ((lb45.clues & (CLUE_A | CLUE_B | CLUE_C)) != (CLUE_A | CLUE_B | CLUE_C)) {
        fprintf(
            stderr, "self-test: INC-0045 discoverable LB flow incomplete clues=0x%x\n", lb45.clues);
        return 1;
    }

    /* Rev 0.42: Ceph/RBD administration is storage-node local. INC-0040
       starts on JUMP-01 for the OpenStack query, then RBD evidence must be
       gathered from CEPH-01 rather than a controller. */
    GameState rbd40;
    game_init(&rbd40);
    rbd40.scenario = 39;
    rbd40.clues = 0;
    rbd40.score = 0;
    rbd40.term_count = 0;
    rbd40.home_host[0] = 0;
    rbd40.session_host[0] = 0;
    game_ensure_session_context(&rbd40);
    if (strcmp(rbd40.session_host, "JUMP-01") != 0) {
        fprintf(stderr, "self-test: INC-0040 did not start on JUMP-01\n");
        return 1;
    }
    submit(&rbd40, "openstack volume show vol-44");
    submit(&rbd40, "ssh ctrl-02");
    submit(&rbd40, "rbd status volumes/volume-44");
    if (!terminal_contains(&rbd40, "CEPH/RBD ADMIN TOOLS ARE AVAILABLE ON CEPH-* STORAGE NODES")) {
        fprintf(stderr, "self-test: RBD incorrectly available on controller\n");
        return 1;
    }
    submit(&rbd40, "ssh ceph-01");
    submit(&rbd40, "rbd status volumes/volume-44");
    submit(&rbd40, "rbd lock list volumes/volume-44");
    if ((rbd40.clues & (CLUE_A | CLUE_B | CLUE_C)) != (CLUE_A | CLUE_B | CLUE_C)) {
        fprintf(stderr,
                "self-test: INC-0040 RBD evidence unavailable on CEPH-01 clues=0x%x\n",
                rbd40.clues);
        return 1;
    }
    rbd40.input_len = 0;
    rbd40.input[0] = 0;
    strcpy(rbd40.input, "rbd ");
    rbd40.input_len = (int)strlen(rbd40.input);
    game_tab_complete(&rbd40);
    if (!strstr(rbd40.input, "rbd")) {
        fprintf(stderr, "self-test: CEPH-01 autocomplete lost RBD commands\n");
        return 1;
    }

    /* INC-0008 accepts semantic large-packet probes: any in-subnet target and any size >1500. */
    GameState mtu_probe;
    game_init(&mtu_probe);
    mtu_probe.scenario = 7;
    mtu_probe.clues = 0;
    mtu_probe.score = 0;
    mtu_probe.term_count = 0;
    mtu_probe.home_host[0] = 0;
    mtu_probe.session_host[0] = 0;
    game_ensure_session_context(&mtu_probe);
    submit(&mtu_probe, "openstack network list");
    if (!terminal_contains(&mtu_probe, "tenant-net")) {
        fprintf(stderr, "self-test: INC-0008 network list did not discover tenant-net\n");
        return 1;
    }
    submit(&mtu_probe, "openstack network show tenant-net");
    submit(&mtu_probe, "ssh cmp-05");
    submit(&mtu_probe, "ip link show bond0");
    submit(&mtu_probe, "ping -M do -s 1601 gw");
    if ((mtu_probe.clues & (CLUE_A | CLUE_B | CLUE_C)) != (CLUE_A | CLUE_B | CLUE_C)) {
        fprintf(stderr,
                "self-test: INC-0008 gw/1601 semantic MTU probe failed clues=0x%x\n",
                mtu_probe.clues);
        return 1;
    }
    GameState mtu_probe2;
    game_init(&mtu_probe2);
    mtu_probe2.scenario = 7;
    mtu_probe2.clues = 0;
    mtu_probe2.term_count = 0;
    mtu_probe2.home_host[0] = 0;
    mtu_probe2.session_host[0] = 0;
    game_ensure_session_context(&mtu_probe2);
    submit(&mtu_probe2, "ssh cmp-05");
    submit(&mtu_probe2, "ping -M do -s 2048 10.31.0.44");
    if (!(mtu_probe2.clues & CLUE_C)) {
        fprintf(stderr, "self-test: INC-0008 arbitrary subnet IP/large size not accepted\n");
        return 1;
    }

    /* Rev 0.40: RabbitMQ disk pressure can be confirmed from the root
       filesystem as well as the RabbitMQ data path. */
    GameState disk_probe;
    game_init(&disk_probe);
    disk_probe.scenario = 32;
    disk_probe.clues = 0;
    disk_probe.score = 0;
    disk_probe.term_count = 0;
    disk_probe.home_host[0] = 0;
    disk_probe.session_host[0] = 0;
    game_ensure_session_context(&disk_probe);
    submit(&disk_probe, "df -h /");
    if (!(disk_probe.clues & CLUE_B) || !terminal_contains(&disk_probe, "99% /")) {
        fprintf(stderr, "self-test: INC-0033 df -h / was not accepted\n");
        return 1;
    }

    /* ss option ordering/combinations are semantic. The authored clues only
       care that ss is inspecting the relevant TCP port, not about one magic
       ordering of -t/-l/-u/-n/-p flags. */
    GameState ss_mig;
    game_init(&ss_mig);
    ss_mig.scenario = 28;
    ss_mig.clues = 0;
    ss_mig.term_count = 0;
    snprintf(ss_mig.home_host, sizeof(ss_mig.home_host), "CMP-07");
    snprintf(ss_mig.session_host, sizeof(ss_mig.session_host), "CMP-07");
    submit(&ss_mig, "ss -tlnp | grep 49152");
    if (terminal_contains(&ss_mig, "COMMAND NOT FOUND")) {
        fprintf(stderr, "self-test: ss -tlnp valid option combination was rejected\n");
        return 1;
    }
    submit(&ss_mig, "ss -ntp | grep 49152");
    if (!(ss_mig.clues & CLUE_C)) {
        fprintf(stderr, "self-test: ss -ntp did not expose migration-port evidence\n");
        return 1;
    }
    GameState ss_rmq;
    game_init(&ss_rmq);
    ss_rmq.scenario = 33;
    ss_rmq.clues = 0;
    ss_rmq.term_count = 0;
    snprintf(ss_rmq.home_host, sizeof(ss_rmq.home_host), "CTRL-02");
    snprintf(ss_rmq.session_host, sizeof(ss_rmq.session_host), "CTRL-02");
    submit(&ss_rmq, "ss -tulnp | grep 5672");
    if (terminal_contains(&ss_rmq, "COMMAND NOT FOUND")) {
        fprintf(stderr, "self-test: ss -tulnp valid option combination was rejected\n");
        return 1;
    }
    submit(&ss_rmq, "ss -tnp | grep 5672");
    if (!(ss_rmq.clues & CLUE_C)) {
        fprintf(stderr, "self-test: ss -tnp did not expose RabbitMQ-port evidence\n");
        return 1;
    }

    /* INC-0036 is a stateful Juju/MySQL complete-outage workflow. Status must
       show all three units inaccessible without crediting the leader clue;
       show-unit /1 and /2 report leader false while /0 explicitly confirms the
       leader. Wrong-unit recovery is rejected, leader recovery changes state,
       and a fresh status validates the restored cluster before RESOLVE. */
    GameState mysql_probe;
    game_init(&mysql_probe);
    mysql_probe.scenario = 35;
    mysql_probe.clues = 0;
    mysql_probe.score = 0;
    mysql_probe.term_count = 0;
    mysql_probe.home_host[0] = 0;
    mysql_probe.session_host[0] = 0;
    game_ensure_session_context(&mysql_probe);
    if (strcmp(mysql_probe.session_host, "JUMP-01") != 0) {
        fprintf(stderr, "self-test: INC-0036 did not start on JUMP-01\n");
        return 1;
    }
    submit(&mysql_probe, "juju status mysql-innodb-cluster");
    int inaccessible = 0;
    for (int i = 0; i < mysql_probe.term_count; i++)
        if (strstr(mysql_probe.terminal[i], "CLUSTER IS INACCESSIBLE FROM THIS INSTANCE"))
            inaccessible++;
    if (inaccessible != 3 || !(mysql_probe.clues & CLUE_A) || (mysql_probe.clues & CLUE_B)) {
        fprintf(stderr,
                "self-test: INC-0036 status should expose outage only (count=%d clues=0x%x)\n",
                inaccessible,
                mysql_probe.clues);
        return 1;
    }
    submit(&mysql_probe, "juju show-unit mysql-innodb-cluster/1");
    if (!terminal_contains(&mysql_probe, "LEADER: FALSE") || (mysql_probe.clues & CLUE_B)) {
        fprintf(stderr, "self-test: INC-0036 unit /1 did not report leader false cleanly\n");
        return 1;
    }
    submit(&mysql_probe, "juju show-unit mysql-innodb-cluster/2");
    if (!terminal_contains(&mysql_probe, "MYSQL-INNODB-CLUSTER/2:") ||
        !terminal_contains(&mysql_probe, "LEADER: FALSE") || (mysql_probe.clues & CLUE_B)) {
        fprintf(stderr, "self-test: INC-0036 unit /2 did not report leader false cleanly\n");
        return 1;
    }
    submit(&mysql_probe, "juju show-unit mysql-innodb-cluster/10");
    if (!terminal_contains(&mysql_probe, "UNIT NOT FOUND") || (mysql_probe.clues & CLUE_B)) {
        fprintf(stderr, "self-test: INC-0036 invalid unit was not rejected cleanly\n");
        return 1;
    }
    submit(&mysql_probe, "juju show-unit mysql-innodb-cluster/0");
    if (!terminal_contains(&mysql_probe, "LEADER: TRUE") || !(mysql_probe.clues & CLUE_B)) {
        fprintf(stderr, "self-test: INC-0036 unit /0 did not identify/credit leader\n");
        return 1;
    }
    submit(&mysql_probe, "juju run mysql-innodb-cluster/1 reboot-cluster-from-complete-outage");
    if (mysql_probe.sim_flags & SIM_MYSQL_RECOVERED) {
        fprintf(stderr, "self-test: INC-0036 recovery incorrectly allowed on non-leader\n");
        return 1;
    }
    submit(&mysql_probe, "juju run mysql-innodb-cluster/0 reboot-cluster-from-complete-outage");
    if (!(mysql_probe.sim_flags & SIM_MYSQL_RECOVERED) || !(mysql_probe.clues & CLUE_C)) {
        fprintf(stderr, "self-test: INC-0036 leader recovery did not change state\n");
        return 1;
    }
    submit(&mysql_probe, "resolve");
    if (mysql_probe.solved) {
        fprintf(stderr, "self-test: INC-0036 resolved without post-recovery validation\n");
        return 1;
    }
    submit(&mysql_probe, "juju status mysql-innodb-cluster");
    if (!(mysql_probe.sim_flags & SIM_MYSQL_VALIDATED) ||
        !terminal_contains(&mysql_probe, "CLUSTER ONLINE")) {
        fprintf(stderr, "self-test: INC-0036 post-recovery status did not validate health\n");
        return 1;
    }
    submit(&mysql_probe, "resolve");
    if (!mysql_probe.solved) {
        fprintf(stderr, "self-test: INC-0036 did not resolve after leader recovery + validation\n");
        return 1;
    }

    /* Regression for the v0.40 bug seen in real play: stale save/session state
       could mark JUMP-01 as an SSH destination. Stateful Juju commands must
       still work there, and session normalization must collapse SSH-to-self. */
    GameState mysql_stale;
    game_init(&mysql_stale);
    mysql_stale.scenario = 35;
    mysql_stale.clues = 0;
    mysql_stale.score = 0;
    mysql_stale.term_count = 0;
    snprintf(mysql_stale.home_host, sizeof(mysql_stale.home_host), "JUMP-01");
    snprintf(mysql_stale.session_host, sizeof(mysql_stale.session_host), "JUMP-01");
    mysql_stale.ssh_depth = 1;
    game_ensure_session_context(&mysql_stale);
    if (mysql_stale.ssh_depth) {
        fprintf(stderr, "self-test: INC-0036 stale SSH-to-self state was not normalized\n");
        return 1;
    }
    submit(&mysql_stale, "juju status mysql-innodb-cluster");
    submit(&mysql_stale, "juju show-unit mysql-innodb-cluster/1");
    submit(&mysql_stale, "juju show-unit mysql-innodb-cluster/2");
    if (!terminal_contains(&mysql_stale, "MYSQL-INNODB-CLUSTER/1:") ||
        !terminal_contains(&mysql_stale, "MYSQL-INNODB-CLUSTER/2:") ||
        terminal_contains(&mysql_stale, "COMMAND NOT FOUND")) {
        fprintf(stderr,
                "self-test: INC-0036 /1 or /2 failed in normalized stale-session regression\n");
        return 1;
    }

    /* Rev 0.40 INC-0037: Fernet diagnosis is local and discoverable. The
       unfiltered Apache journal must expose InvalidToken; recent key age is
       discovered with ls rather than a meaningless fernet_rotate --help;
       and the mismatch clue requires comparing controllers. */
    GameState fernet;
    game_init(&fernet);
    fernet.scenario = 36;
    fernet.clues = 0;
    fernet.score = 0;
    fernet.term_count = 0;
    snprintf(fernet.home_host, sizeof(fernet.home_host), "CTRL-01");
    snprintf(fernet.session_host, sizeof(fernet.session_host), "CTRL-01");
    fernet.ssh_depth = 0;
    submit(&fernet, "journalctl -u apache2");
    if (!(fernet.clues & CLUE_C) || !terminal_contains(&fernet, "InvalidToken") ||
        !terminal_contains(&fernet, "UNKNOWN KEY INDEX 0")) {
        fprintf(stderr,
                "self-test: INC-0037 unfiltered apache2 journal did not expose InvalidToken\n");
        return 1;
    }
    submit(&fernet, "ls -l /etc/keystone/fernet-keys/");
    if (!(fernet.clues & CLUE_B) || !terminal_contains(&fernet, "OCT 04 01:42 0")) {
        fprintf(stderr, "self-test: INC-0037 key age discovery failed\n");
        return 1;
    }
    submit(&fernet, "sha256sum /etc/keystone/fernet-keys/*");
    if (fernet.clues & CLUE_A) {
        fprintf(stderr,
                "self-test: INC-0037 mismatch credited without cross-controller comparison\n");
        return 1;
    }
    submit(&fernet, "ssh ctrl-03");
    submit(&fernet, "sha256sum /etc/keystone/fernet-keys/*");
    if (!(fernet.clues & CLUE_A) || !terminal_contains(&fernet, "D4D4D4D4")) {
        fprintf(stderr,
                "self-test: INC-0037 cross-controller Fernet mismatch was not discovered\n");
        return 1;
    }
    submit(&fernet, "journalctl -u apache2 | grep InvalidToken");
    if (!terminal_contains(&fernet, "KEYSTONE.TOKEN.PROVIDERS InvalidToken")) {
        fprintf(stderr, "self-test: INC-0037 grep narrowing stopped working\n");
        return 1;
    }

    /* INC-0055: the operator-facing OVN journal reports the requested
       northd-version mismatch, not an unrelated encapsulation error. */
    {
        const ScenarioInfo *upgrade = scenario_get(54);
        if (strcmp(upgrade->evidence[2].out1, "OVN NORTHD VERSION MISMATCH") != 0) {
            fprintf(stderr, "self-test: INC-0055 journal error text regression\n");
            return 1;
        }
        GameState probe;
        game_init(&probe);
        probe.scenario = 54;
        probe.term_count = 0;
        probe.home_host[0] = 0;
        probe.session_host[0] = 0;
        game_ensure_session_context(&probe);
        submit(&probe, "ssh cmp-07");
        submit(&probe, "journalctl -u ovn-controller");
        if (!terminal_contains(&probe, "OVN NORTHD VERSION MISMATCH") ||
            terminal_contains(&probe, "UNSUPPORTED ENCAP OPTION FROM PEER")) {
            fprintf(stderr, "self-test: INC-0055 journal text is not updated\n");
            return 1;
        }
    }

    /* Any scenario that names a specific Linux interface must expose that
       device in broad host-local discovery on the affected host. This prevents
       the old MGMT0 fallback from contradicting ethtool/ip evidence. */
    struct DevProbe {
        int scenario;
        const char *host;
        const char *dev;
    } dev_probes[] = {{10, "CMP-09", "ENP129S0F0"}, /* INC-0011 */
                      {11, "CMP-09", "ENP129S0F0"}, /* INC-0012 */
                      {46, "CMP-15", "ENP129S0F0"}, /* INC-0047 */
                      {47, "CMP-09", "ENP1S0F0"},   /* INC-0048 */
                      {48, "CMP-09", "ENP129S0F0"}, /* INC-0049 */
                      {51, "CMP-09", "ENP129S0F0"}, /* INC-0052 */
                      {-1, NULL, NULL}};
    for (int dpi = 0; dev_probes[dpi].scenario >= 0; dpi++) {
        GameState dp;
        game_init(&dp);
        dp.scenario = dev_probes[dpi].scenario;
        dp.term_count = 0;
        snprintf(dp.home_host, sizeof(dp.home_host), "%s", dev_probes[dpi].host);
        snprintf(dp.session_host, sizeof(dp.session_host), "%s", dev_probes[dpi].host);
        dp.ssh_depth = 0;
        submit(&dp, "ip a");
        if (!terminal_contains(&dp, dev_probes[dpi].dev) || terminal_contains(&dp, "MGMT0")) {
            fprintf(stderr,
                    "self-test: scenario %d host %s did not expose %s in ip a\n",
                    dev_probes[dpi].scenario + 1,
                    dev_probes[dpi].host,
                    dev_probes[dpi].dev);
            return 1;
        }
    }

    /* INC-0048: compute LLDP and switch port inventory must lead to the
       correct peer port. Arbitrary or prefix-matching ports earn no clue. */
    GameState optic48;
    game_init(&optic48);
    optic48.scenario = 47;
    optic48.clues = 0;
    optic48.score = 0;
    optic48.term_count = 0;
    optic48.home_host[0] = 0;
    optic48.session_host[0] = 0;
    game_ensure_session_context(&optic48);
    if (strcmp(optic48.session_host, "CMP-09") != 0) {
        fprintf(stderr, "self-test: INC-0048 did not start on CMP-09\n");
        return 1;
    }
    submit(&optic48, "switch port counters eth1/31");
    if ((optic48.clues & CLUE_C) || !terminal_contains(&optic48, "SWITCH CLI IS AVAILABLE")) {
        fprintf(stderr, "self-test: INC-0048 switch CLI not properly host-guarded\n");
        return 1;
    }
    optic48.term_count = 0;
    submit(&optic48, "lldpctl enp1s0f0");
    if (!terminal_contains(&optic48, "TOR-SW-01") || !terminal_contains(&optic48, "ETH1/31") ||
        optic48.clues) {
        fprintf(stderr,
                "self-test: INC-0048 LLDP didn't discover peer port without crediting clue\n");
        return 1;
    }
    submit(&optic48, "ssh tor-sw-01");
    optic48.term_count = 0;
    submit(&optic48, "switch port list");
    if (!terminal_contains(&optic48, "CMP-09") || !terminal_contains(&optic48, "ETH1/31") ||
        optic48.clues) {
        fprintf(stderr, "self-test: INC-0048 switch inventory didn't identify compute port\n");
        return 1;
    }
    submit(&optic48, "switch port show eth1/31");
    if (!terminal_contains(&optic48, "CMP-09 / ENP1S0F0") || optic48.clues) {
        fprintf(stderr, "self-test: INC-0048 switch port show missing or prematurely scoring\n");
        return 1;
    }
    submit(&optic48, "switch port counters eth1/29");
    if (!terminal_contains(&optic48, "CRC ERRORS: 0") || optic48.clues) {
        fprintf(stderr, "self-test: INC-0048 wrong healthy port incorrectly credited\n");
        return 1;
    }
    submit(&optic48, "switch port counters eth1/310");
    if (!terminal_contains(&optic48, "PORT NOT FOUND") || optic48.clues) {
        fprintf(stderr, "self-test: INC-0048 prefix port incorrectly credited\n");
        return 1;
    }
    submit(&optic48, "switch port counters eth1/31");
    if (!(optic48.clues & CLUE_C) || !terminal_contains(&optic48, "CRC ERRORS: 87990")) {
        fprintf(stderr, "self-test: INC-0048 correct port did not return and credit peer errors\n");
        return 1;
    }
    int score48 = optic48.score;
    submit(&optic48, "switch port counters eth1/31");
    if (optic48.score != score48) {
        fprintf(stderr, "self-test: INC-0048 repeated peer inspection double-scored\n");
        return 1;
    }

    /* INC-0007 must expose CMP-04's bond only after moving to that host. */
    GameState vlan_probe;
    game_init(&vlan_probe);
    vlan_probe.scenario = 6;
    vlan_probe.clues = 0;
    vlan_probe.score = 0;
    vlan_probe.term_count = 0;
    vlan_probe.home_host[0] = 0;
    vlan_probe.session_host[0] = 0;
    vlan_probe.ssh_depth = 0;
    game_ensure_session_context(&vlan_probe);
    if (strcmp(vlan_probe.home_host, "JUMP-01") != 0 ||
        strcmp(vlan_probe.session_host, "JUMP-01") != 0) {
        fprintf(stderr, "self-test: OpenStack incident did not start on JUMP-01\n");
        return 1;
    }
    submit(&vlan_probe, "openstack network list");
    if (!terminal_contains(&vlan_probe, "prod-vlan")) {
        fprintf(stderr, "self-test: INC-0007 network list did not discover prod-vlan\n");
        return 1;
    }
    submit(&vlan_probe, "openstack network show prod-vlan");
    if (!(vlan_probe.clues & CLUE_A)) {
        fprintf(stderr, "self-test: OpenStack CLI unavailable on JUMP-01\n");
        return 1;
    }
    submit(&vlan_probe, "ssh cmp-04");
    submit(&vlan_probe, "ip a");
    int saw_bond = 0;
    for (int i = 0; i < vlan_probe.term_count; i++)
        if (strstr(vlan_probe.terminal[i], "BOND0.214@BOND0"))
            saw_bond = 1;
    if (!saw_bond) {
        fprintf(stderr, "self-test: CMP-04 ip addr did not expose bond/VLAN topology\n");
        return 1;
    }
    int before_remote_openstack = vlan_probe.term_count;
    submit(&vlan_probe, "openstack network show prod-vlan");
    if (vlan_probe.term_count <= before_remote_openstack ||
        !terminal_contains(&vlan_probe, "OPENSTACK CLI/CREDENTIALS ARE AVAILABLE ON JUMP-01")) {
        fprintf(stderr, "self-test: remote OpenStack CLI did not report JUMP-01 placement\n");
        return 1;
    }
    submit(&vlan_probe, "ip -d link show bond0.214");
    submit(&vlan_probe, "tcpdump -eni bond0 vlan");
    if ((vlan_probe.clues & (CLUE_B | CLUE_C)) != (CLUE_B | CLUE_C)) {
        fprintf(stderr,
                "self-test: CMP-04 host-local VLAN evidence failed clues=0x%x\n",
                vlan_probe.clues);
        return 1;
    }

    /* INC-0051: discovery starts at /etc on JUMP-01, not a magic path;
       probing from the wrong host or interface must not award evidence. */
    GameState mon51;
    game_init(&mon51);
    mon51.scenario = 50;
    mon51.clues = 0;
    mon51.score = 0;
    mon51.term_count = 0;
    mon51.home_host[0] = 0;
    mon51.session_host[0] = 0;
    game_ensure_session_context(&mon51);
    if (strcmp(mon51.session_host, "JUMP-01") != 0) {
        fprintf(stderr, "self-test: INC-0051 console not on JUMP-01\n");
        return 1;
    }
    submit(&mon51, "ls /etc");
    if (!terminal_contains(&mon51, "prometheus") || mon51.clues) {
        fprintf(stderr, "self-test: INC-0051 /etc discovery failed\n");
        return 1;
    }
    submit(&mon51, "ls /etc/");
    submit(&mon51, "ls /etc/prometheus");
    if (!terminal_contains(&mon51, "targets.yml")) {
        fprintf(stderr, "self-test: INC-0051 Prometheus inventory not discoverable\n");
        return 1;
    }
    submit(&mon51, "ls /etc/not-a-real-directory");
    if (!terminal_contains(&mon51, "No such file")) {
        fprintf(stderr, "self-test: INC-0051 nonexistent dir accepted\n");
        return 1;
    }
    submit(&mon51, "cat /etc/cloudops/checks.yaml");
    if (mon51.clues) {
        fprintf(stderr, "self-test: legacy CloudOps path credited\n");
        return 1;
    }
    submit(&mon51, "cat /etc/prometheus/targets.yml");
    if (!terminal_contains(&mon51, "PROBE-01") || !terminal_contains(&mon51, "10.80.0.20") ||
        mon51.clues) {
        fprintf(stderr, "self-test: INC-0051 inventory/score invalid\n");
        return 1;
    }
    submit(&mon51, "ping 10.80.0.20");
    submit(&mon51, "tcpdump -ni bond0 udp port 6081");
    if (mon51.clues) {
        fprintf(stderr, "self-test: INC-0051 wrong-host command credited\n");
        return 1;
    }
    submit(&mon51, "openstack server list");
    if (!terminal_contains(&mon51, "WEB-51") || !terminal_contains(&mon51, "PROBE-01")) {
        fprintf(stderr, "self-test: INC-0051 server list incomplete\n");
        return 1;
    }
    submit(&mon51, "openstack server show probe-01");
    if (!terminal_contains(&mon51, "CMP-07")) {
        fprintf(stderr, "self-test: INC-0051 placement not discoverable\n");
        return 1;
    }
    submit(&mon51, "ssh cmp-07");
    submit(&mon51, "ls /etc/prometheus");
    if (!terminal_contains(&mon51, "No such file")) {
        fprintf(stderr, "self-test: INC-0051 Prometheus leaked to compute\n");
        return 1;
    }
    submit(&mon51, "cat /etc/prometheus/prometheus.yml");
    submit(&mon51, "ping 10.80.0.20");
    submit(&mon51, "tcpdump -ni bond1 udp port 6081");
    if (mon51.clues) {
        fprintf(stderr, "self-test: INC-0051 compute/wrong NIC credited\n");
        return 1;
    }
    submit(&mon51, "ip link show");
    if (!terminal_contains(&mon51, "BOND0")) {
        fprintf(stderr, "self-test: INC-0051 underlay NIC not discoverable\n");
        return 1;
    }
    submit(&mon51, "tcpdump -ni bond0 udp port 6081");
    if (mon51.clues != CLUE_C || mon51.score != 250) {
        fprintf(stderr, "self-test: INC-0051 capture not scored correctly\n");
        return 1;
    }
    submit(&mon51, "ssh probe-01");
    submit(&mon51, "ip addr show");
    if (!terminal_contains(&mon51, "10.80.0.10/24")) {
        fprintf(stderr, "self-test: INC-0051 probe address missing\n");
        return 1;
    }
    submit(&mon51, "ping -c 3 10.80.0.20");
    if (mon51.clues != (CLUE_B | CLUE_C) || mon51.score != 400) {
        fprintf(stderr, "self-test: INC-0051 tenant ping not scored\n");
        return 1;
    }
    submit(&mon51, "ping 10.80.0.20");
    if (mon51.score != 400) {
        fprintf(stderr, "self-test: INC-0051 ping double credited\n");
        return 1;
    }
    submit(&mon51, "ssh jump-01");
    submit(&mon51, "cat /etc/prometheus/prometheus.yml");
    if (mon51.clues != (CLUE_A | CLUE_B | CLUE_C) || mon51.score != 500) {
        fprintf(stderr, "self-test: INC-0051 monitoring not scored\n");
        return 1;
    }
    submit(&mon51, "resolve");
    if (!mon51.solved) {
        fprintf(stderr, "self-test: INC-0051 full discovery path did not resolve\n");
        return 1;
    }

    /* INC-0045/0052: short titles fit the incident UI. INC-0052 permits
       reading kernel events through either dmesg or /var/log/kern.log, with
       host-local enforcement and idempotent evidence scoring. */
    if (strcmp(scenario_get(44)->short_title, "HEALTHY BUT NOT") != 0 ||
        strcmp(scenario_get(51)->short_title, "TWO PROBLEMS 1 TICKET") != 0) {
        fprintf(stderr, "self-test: INC-0045/0052 compact titles regressed\n");
        return 1;
    }
    GameState kern52;
    game_init(&kern52);
    kern52.scenario = 51;
    kern52.term_count = 0;
    kern52.clues = 0;
    kern52.score = 0;
    kern52.home_host[0] = 0;
    kern52.session_host[0] = 0;
    game_ensure_session_context(&kern52);
    submit(&kern52, "dmesg");
    submit(&kern52, "cat /var/log/kern.log");
    if ((kern52.clues & CLUE_D) || kern52.score != 0 ||
        !terminal_contains(&kern52, "KERNEL LOGS ARE HOST-LOCAL")) {
        fprintf(stderr, "self-test: INC-0052 kernel evidence leaked from initial host\n");
        return 1;
    }
    submit(&kern52, "ssh cmp-09");
    submit(&kern52, "cat /var/log/kern.log");
    if (!(kern52.clues & CLUE_D) || kern52.score != 275 ||
        !terminal_contains(&kern52, "NETDEV WATCHDOG")) {
        fprintf(stderr, "self-test: INC-0052 kern.log did not reveal kernel clue\n");
        return 1;
    }
    submit(&kern52, "dmesg | grep impossible-pattern");
    if (kern52.score != 275 || !terminal_contains(&kern52, "NO MATCHING")) {
        fprintf(stderr, "self-test: INC-0052 unrelated grep matched NIC evidence\n");
        return 1;
    }
    submit(&kern52, "dmesg");
    if (kern52.score != 275) {
        fprintf(stderr, "self-test: INC-0052 dmesg double-counted kernel clue\n");
        return 1;
    }
    GameState ring52;
    game_init(&ring52);
    ring52.scenario = 51;
    ring52.term_count = 0;
    ring52.home_host[0] = 0;
    ring52.session_host[0] = 0;
    game_ensure_session_context(&ring52);
    submit(&ring52, "ssh cmp-09");
    submit(&ring52, "dmesg");
    if (!(ring52.clues & CLUE_D) || ring52.score != 275) {
        fprintf(stderr, "self-test: INC-0052 dmesg alone did not reveal kernel clue\n");
        return 1;
    }

    /* v0.49 INC-0053: the request ID must be discoverable through host-local
       Nova API logs; Ceph is only a decoy and must never earn a required clue.
       The traced request/queue evidence is host-specific and idempotent. */
    GameState red53;
    game_init(&red53);
    red53.scenario = 52;
    red53.term_count = 0;
    red53.clues = 0;
    red53.score = 0;
    red53.home_host[0] = 0;
    red53.session_host[0] = 0;
    game_ensure_session_context(&red53);
    if (strcmp(red53.session_host, "CTRL-02") != 0 ||
        strcmp(scenario_get(52)->short_title, "THE RED HERRING") != 0) {
        fprintf(stderr, "self-test: INC-0053 starting console/title wrong\n");
        return 1;
    }
    submit(&red53, "ls /var/log");
    if (!terminal_contains(&red53, "nova") || red53.clues) {
        fprintf(stderr, "self-test: INC-0053 /var/log discovery failed\n");
        return 1;
    }
    submit(&red53, "ls /var/log/nova");
    if (!terminal_contains(&red53, "nova-api.log") ||
        !terminal_contains(&red53, "nova-conductor.log")) {
        fprintf(stderr, "self-test: INC-0053 Nova logs undiscoverable\n");
        return 1;
    }
    /* Even Tab must not supply an undiscovered request ID. */
    snprintf(red53.input, sizeof(red53.input), "grep req-");
    red53.input_len = (int)strlen(red53.input);
    game_tab_complete(&red53);
    if (strcmp(red53.input, "grep req-") != 0) {
        fprintf(stderr, "self-test: INC-0053 autocomplete spoiled hidden request ID\n");
        return 1;
    }
    red53.input[0] = 0;
    red53.input_len = 0;
    submit(&red53, "grep req-7a91 /var/log/nova/*.log");
    if (red53.clues || red53.score ||
        !terminal_contains(&red53, "DISCOVER THE FAILED REQUEST ID")) {
        fprintf(stderr, "self-test: INC-0053 request ID can be traced before discovery\n");
        return 1;
    }
    submit(&red53, "cat /var/log/nova/does-not-exist.log");
    if (red53.clues || !terminal_contains(&red53, "NO SUCH INCIDENT LOG")) {
        fprintf(stderr, "self-test: INC-0053 imaginary file accepted\n");
        return 1;
    }
    submit(&red53, "ssh ctrl-01");
    submit(&red53, "tail -n 30 /var/log/nova/nova-api.log");
    submit(&red53, "rabbitmqctl list_queues name consumers messages_ready");
    if (red53.clues || red53.score || !terminal_contains(&red53, "NO MATCHING NOVA API TIMEOUT")) {
        fprintf(stderr, "self-test: INC-0053 other controller scored evidence\n");
        return 1;
    }
    submit(&red53, "ssh ctrl-02");
    submit(&red53, "tail -n 30 /var/log/nova/nova-api.log");
    if (red53.clues != CLUE_A || red53.score != 100 || !terminal_contains(&red53, "req-7a91")) {
        fprintf(stderr, "self-test: INC-0053 API timeout/request ID not awarded\n");
        return 1;
    }
    submit(&red53, "tail -n 30 /var/log/nova/nova-api.log");
    if (red53.score != 100) {
        fprintf(stderr, "self-test: INC-0053 duplicated API clue\n");
        return 1;
    }
    snprintf(red53.input, sizeof(red53.input), "grep req-");
    red53.input_len = (int)strlen(red53.input);
    game_tab_complete(&red53);
    if (strncmp(red53.input, "grep req-7a91", 13) != 0) {
        fprintf(stderr, "self-test: INC-0053 request completion missing after discovery\n");
        return 1;
    }
    red53.input[0] = 0;
    red53.input_len = 0;
    submit(&red53, "grep req-deadbeef /var/log/nova/*.log");
    if (red53.clues != CLUE_A || !terminal_contains(&red53, "NO MATCHING REQUEST ID")) {
        fprintf(stderr, "self-test: INC-0053 wrong request ID scored\n");
        return 1;
    }
    submit(&red53, "grep req-7a91 /var/log/nova/nova-api.log");
    if (red53.clues != CLUE_A) {
        fprintf(stderr, "self-test: INC-0053 single-log grep scored full trace\n");
        return 1;
    }
    submit(&red53, "grep req-7a91 /var/log/nova/*.log");
    if (red53.clues != (CLUE_A | CLUE_B) || red53.score != 300 ||
        !terminal_contains(&red53, "RPC NOT CONSUMED")) {
        fprintf(stderr, "self-test: INC-0053 request trace failed\n");
        return 1;
    }
    submit(&red53, "rabbitmqctl list_queues");
    if (red53.score != 300 || !terminal_contains(&red53, "nova-conductor.q")) {
        fprintf(stderr, "self-test: INC-0053 queue discovery failed\n");
        return 1;
    }
    submit(&red53, "ssh ceph-01");
    submit(&red53, "ls /var/log/nova");
    if (!terminal_contains(&red53, "No such file or directory")) {
        fprintf(stderr, "self-test: INC-0053 Nova directory leaked to storage\n");
        return 1;
    }
    submit(&red53, "ceph -s");
    if (red53.score != 300 || red53.clues != (CLUE_A | CLUE_B) ||
        !terminal_contains(&red53, "SLOW SCRUB")) {
        fprintf(stderr, "self-test: INC-0053 Ceph decoy required/scored\n");
        return 1;
    }
    submit(&red53, "ssh ctrl-02");
    submit(&red53, "rabbitmqctl list_queues name consumers messages_ready");
    if (red53.clues != (CLUE_A | CLUE_B | CLUE_C) || red53.score != 600 ||
        !terminal_contains(&red53, "311")) {
        fprintf(stderr, "self-test: INC-0053 RPC queue evidence failed\n");
        return 1;
    }
    submit(&red53, "rabbitmqctl list_queues name consumers messages_ready");
    if (red53.score != 600) {
        fprintf(stderr, "self-test: INC-0053 duplicated queue evidence\n");
        return 1;
    }
    submit(&red53, "resolve");
    if (!red53.solved) {
        fprintf(stderr, "self-test: INC-0053 correct evidence did not resolve\n");
        return 1;
    }
    /* Ceph was optional: an entirely Nova/RabbitMQ-based investigation must
       be sufficient to complete the incident without SSHing to storage. */
    GameState no_ceph53;
    game_init(&no_ceph53);
    no_ceph53.scenario = 52;
    no_ceph53.clues = 0;
    no_ceph53.score = 0;
    no_ceph53.term_count = 0;
    no_ceph53.home_host[0] = 0;
    no_ceph53.session_host[0] = 0;
    game_ensure_session_context(&no_ceph53);
    submit(&no_ceph53, "tail -n 30 /var/log/nova/nova-api.log");
    submit(&no_ceph53, "grep req-7a91 /var/log/nova/*.log");
    submit(&no_ceph53, "rabbitmqctl list_queues name consumers messages_ready");
    submit(&no_ceph53, "resolve");
    if (!no_ceph53.solved || no_ceph53.score != 1100) {
        fprintf(stderr, "self-test: INC-0053 incorrectly needs Ceph decoy\n");
        return 1;
    }

    /* v0.50 INC-0054: 13:00 is explicitly in the incident. Correlating
       RabbitMQ/Ceph/OVN means three distinct host-local journal queries;
       LLDP and the switch inventory make the uplink independently discoverable.
       No fictitious cloudops shortcut or wrong-port probe earns points. */
    GameState cascade54;
    game_init(&cascade54);
    cascade54.scenario = 53;
    cascade54.term_count = 0;
    cascade54.clues = 0;
    cascade54.score = 0;
    cascade54.home_host[0] = 0;
    cascade54.session_host[0] = 0;
    game_ensure_session_context(&cascade54);
    if (strcmp(cascade54.session_host, "JUMP-01") != 0 ||
        !strstr(scenario_get(53)->incident2, "SINCE 13:00")) {
        fprintf(stderr, "self-test: INC-0054 jump host / time-window clue missing\n");
        return 1;
    }
    submit(&cascade54, "incident");
    if (!terminal_contains(&cascade54, "SINCE 13:00")) {
        fprintf(stderr, "self-test: INC-0054 incident did not display since time\n");
        return 1;
    }
    submit(&cascade54, "cloudops timeline --last 10m");
    submit(&cascade54, "cloudops deps tor2");
    if (cascade54.clues || cascade54.score ||
        !terminal_contains(&cascade54, "NOT A DIAGNOSTIC SHORTCUT")) {
        fprintf(stderr, "self-test: INC-0054 cloudops shortcut still works\n");
        return 1;
    }
    submit(&cascade54, "ssh ctrl-02");
    submit(&cascade54, "journalctl -u rabbitmq-server");
    if (cascade54.clues || !terminal_contains(&cascade54, "--since")) {
        fprintf(stderr, "self-test: INC-0054 missing timestamp-window hint\n");
        return 1;
    }
    submit(&cascade54, "journalctl -u rabbitmq-server --since \"13:00\"");
    if (cascade54.clues || cascade54.score || !terminal_contains(&cascade54, "13:03")) {
        fprintf(stderr, "self-test: INC-0054 prematurely awarded timeline clue\n");
        return 1;
    }
    submit(&cascade54, "ssh ceph-01");
    submit(&cascade54, "journalctl -u rabbitmq-server --since \"13:00\"");
    if (cascade54.clues || cascade54.score || !terminal_contains(&cascade54, "NOT INSTALLED")) {
        fprintf(stderr, "self-test: INC-0054 service / host guard failed\n");
        return 1;
    }
    submit(&cascade54, "journalctl -u ceph-osd --since 13:00");
    if (cascade54.clues || cascade54.score || !terminal_contains(&cascade54, "HEARTBEAT TIMEOUT")) {
        fprintf(stderr, "self-test: INC-0054 Ceph log not usable\n");
        return 1;
    }
    submit(&cascade54, "lldpctl");
    if (!terminal_contains(&cascade54, "TOR-SW-01") || cascade54.clues) {
        fprintf(stderr, "self-test: INC-0054 LLDP on Ceph failed / scored\n");
        return 1;
    }
    submit(&cascade54, "ssh cmp-07");
    submit(&cascade54, "journalctl -u ovn-controller --since \"13:00\"");
    if (cascade54.clues != CLUE_A || cascade54.score != 150 ||
        !terminal_contains(&cascade54, "SOUTHBOUND")) {
        fprintf(stderr, "self-test: INC-0054 3-host timeline score failed\n");
        return 1;
    }
    submit(&cascade54, "journalctl -u ovn-controller --since \"13:00\"");
    if (cascade54.score != 150) {
        fprintf(stderr, "self-test: INC-0054 duplicate journal scoring\n");
        return 1;
    }
    submit(&cascade54, "lldpctl");
    if (!terminal_contains(&cascade54, "ETH1/47")) {
        fprintf(stderr, "self-test: INC-0054 LLDP compute port missing\n");
        return 1;
    }
    submit(&cascade54, "switch port counters eth1/49");
    if (cascade54.score != 150 || !terminal_contains(&cascade54, "SWITCH CLI IS AVAILABLE")) {
        fprintf(stderr, "self-test: INC-0054 switch command accepted on compute\n");
        return 1;
    }
    submit(&cascade54, "ssh tor-sw-01");
    submit(&cascade54, "switch port list");
    if (!terminal_contains(&cascade54, "ETH1/49") || !terminal_contains(&cascade54, "ETH1/50")) {
        fprintf(stderr, "self-test: INC-0054 switch port discovery failed\n");
        return 1;
    }
    submit(&cascade54, "switch port counters eth1/47");
    submit(&cascade54, "switch port counters uplink-2");
    submit(&cascade54, "switch port show eth1/50");
    if (cascade54.score != 150) {
        fprintf(stderr, "self-test: INC-0054 unknown / healthy uplink incorrectly scored\n");
        return 1;
    }
    submit(&cascade54, "switch port counters eth1/49");
    if (cascade54.score != 350 || cascade54.clues != (CLUE_A | CLUE_B)) {
        fprintf(stderr, "self-test: INC-0054 bad uplink counter scoring failed\n");
        return 1;
    }
    submit(&cascade54, "switch port show eth1/49");
    if (cascade54.score != 650 || cascade54.clues != (CLUE_A | CLUE_B | CLUE_C) ||
        !terminal_contains(&cascade54, "TRUNK VLANS")) {
        fprintf(stderr, "self-test: INC-0054 shared trunk dependency failed\n");
        return 1;
    }
    submit(&cascade54, "switch port show eth1/49");
    if (cascade54.score != 650) {
        fprintf(stderr, "self-test: INC-0054 duplicate switch scoring\n");
        return 1;
    }
    submit(&cascade54, "resolve");
    if (!cascade54.solved || cascade54.score != 1150) {
        fprintf(stderr, "self-test: INC-0054 correct investigative path did not resolve\n");
        return 1;
    }

    /* v0.51 final incident: discover 14:20 last heartbeat and correct hosts;
       wrong-host/wrong-device shortcuts must not earn evidence. */
    GameState finale;
    game_init(&finale);
    finale.scenario = 55;
    finale.score = 0;
    finale.term_count = 0;
    finale.home_host[0] = 0;
    finale.session_host[0] = 0;
    game_ensure_session_context(&finale);
    if (strcmp(finale.session_host, "JUMP-01") != 0 ||
        !strstr(scenario_get(55)->incident2, "14:20")) {
        fprintf(stderr, "self-test: INC-0056 did not start on jump with 14:20 clue\n");
        return 1;
    }
    submit(&finale, "openstack compute service list");
    if (!terminal_contains(&finale, "UPDATED AT") ||
        !terminal_contains(&finale, "CMP-09   nova-compute  enabled  down   14:20")) {
        fprintf(stderr, "self-test: INC-0056 compute service Updated At discovery failed\n");
        return 1;
    }
    submit(&finale, "cloudops timeline --last 30m");
    submit(&finale, "ethtool -S enp129s0f1");
    if (finale.score != 0) {
        fprintf(stderr, "self-test: INC-0056 incorrect host/shortcut awarded points\n");
        return 1;
    }
    submit(&finale, "juju status");
    if (!terminal_contains(&finale, "ovn-central/0") ||
        !terminal_contains(&finale, "rabbitmq-server/1")) {
        fprintf(stderr, "self-test: INC-0056 control placement not discoverable\n");
        return 1;
    }
    submit(&finale, "ssh cmp-07");
    submit(&finale, "ethtool -S enp129s0f1");
    submit(&finale, "ssh cmp-09");
    submit(&finale, "ip link show");
    submit(&finale, "cat /proc/net/bonding/bond0");
    if (!terminal_contains(&finale, "ENP129S0F1") ||
        !terminal_contains(&finale, "LINK FAILURE COUNT")) {
        fprintf(stderr, "self-test: INC-0056 NIC identification not discoverable\n");
        return 1;
    }
    submit(&finale, "journalctl -u nova-compute --since \"14:20\"");
    submit(&finale, "ethtool -S enp129s0f0");
    if (finale.score != 0) {
        fprintf(stderr, "self-test: INC-0056 healthy interface incorrectly scored\n");
        return 1;
    }
    submit(&finale, "ethtool -S enp129s0f1");
    if (finale.score != 225 || finale.clues != CLUE_C) {
        fprintf(stderr, "self-test: INC-0056 physical evidence scoring failed\n");
        return 1;
    }
    submit(&finale, "ssh ctrl-01");
    submit(&finale, "ovn-appctl -t ovsdb-server coverage/show");
    submit(&finale, "journalctl -u ovsdb-server-sb --since \"14:20\"");
    submit(&finale, "ssh ctrl-02");
    submit(&finale, "rabbitmqctl cluster_status");
    submit(&finale, "journalctl -u rabbitmq-server --since \"14:20\"");
    if (finale.score != 850 || finale.clues != (CLUE_A | CLUE_B | CLUE_C | CLUE_D)) {
        fprintf(stderr,
                "self-test: INC-0056 multi-domain scoring failed: %d clues=0x%x\n",
                finale.score,
                finale.clues);
        return 1;
    }
    submit(&finale, "rabbitmqctl cluster_status");
    submit(&finale, "journalctl -u rabbitmq-server --since \"14:20\"");
    if (finale.score != 850) {
        fprintf(stderr, "self-test: INC-0056 duplicate scoring\n");
        return 1;
    }
    submit(&finale, "resolve");
    if (!finale.solved || finale.score != 1350) {
        fprintf(stderr, "self-test: INC-0056 did not resolve with 1350 score\n");
        return 1;
    }
    game_enter(&finale);
    if (!finale.campaign_complete || !terminal_contains(&finale, "SHIFT COMPLETE")) {
        fprintf(stderr, "self-test: INC-0056 did not advance to shift summary\n");
        return 1;
    }

    /* Finish scenario 0 then run every remaining incident from its authored evidence table. */
    for (int si = 0; si < CAMPAIGN_SCENARIOS; si++) {
        if (g.scenario != si) {
            fprintf(stderr, "self-test: expected scenario %d, got %d\n", si, g.scenario);
            return 1;
        }
        const ScenarioInfo *sc = scenario_get(si);
        int needs_os = 0;
        for (size_t oi = 0; oi < 5; oi++) {
            const EvidenceRule *oe = &sc->evidence[oi];
            if (!oe->completion)
                break;
            if (strncmp(oe->completion, "openstack", 9) == 0)
                needs_os = 1;
        }
        if (needs_os && strcmp(g.home_host, "JUMP-01") != 0) {
            fprintf(stderr, "self-test: %s should start on JUMP-01, got %s\n", sc->id, g.home_host);
            return 1;
        }
        if (si == 2) {
            submit(&g, "ping 1.1.1.1");
            submit(&g, "resolvectl status");
            submit(&g, "dig openstack.org");
        } else if (si == 6) {
            submit(&g, "openstack network list");
            submit(&g, "openstack network show prod-vlan");
            submit(&g, "ssh cmp-04");
            submit(&g, "ip a");
            submit(&g, "ip -d link show bond0.214");
            submit(&g, "tcpdump -eni bond0 vlan");
        } else if (si == 7) {
            submit(&g, "openstack network list");
            submit(&g, "openstack network show tenant-net");
            submit(&g, "ssh cmp-05");
            submit(&g, "ip link show bond0");
            submit(&g, "ping -M do -s 2000 10.31.0.55");
        } else if (si == 35) {
            submit(&g, "juju status mysql-innodb-cluster");
            submit(&g, "juju show-unit mysql-innodb-cluster/0");
            submit(&g, "juju run mysql-innodb-cluster/0 reboot-cluster-from-complete-outage");
            submit(&g, "juju status mysql-innodb-cluster");
        } else if (si == 50) {
            submit(&g, "ls /etc");
            submit(&g, "ls /etc/prometheus/");
            submit(&g, "cat /etc/prometheus/targets.yml");
            submit(&g, "cat /etc/prometheus/prometheus.yml");
            submit(&g, "openstack server list");
            submit(&g, "openstack server show probe-01");
            submit(&g, "ssh probe-01");
            submit(&g, "ping -c 3 10.80.0.20");
            submit(&g, "ssh cmp-07");
            submit(&g, "ip link show");
            submit(&g, "tcpdump -ni bond0 udp port 6081");
        } else if (si == 53) {
            submit(&g, "ssh ctrl-02");
            submit(&g, "journalctl -u rabbitmq-server --since \"13:00\"");
            submit(&g, "ssh ceph-01");
            submit(&g, "journalctl -u ceph-osd --since \"13:00\"");
            submit(&g, "ssh cmp-07");
            submit(&g, "journalctl -u ovn-controller --since \"13:00\"");
            submit(&g, "lldpctl");
            submit(&g, "ssh tor-sw-01");
            submit(&g, "switch port list");
            submit(&g, "switch port counters eth1/49");
            submit(&g, "switch port show eth1/49");
        } else if (si == 55) {
            submit(&g, "openstack compute service list");
            submit(&g, "juju status");
            submit(&g, "ssh cmp-09");
            submit(&g, "ip link show");
            submit(&g, "cat /proc/net/bonding/bond0");
            submit(&g, "journalctl -u nova-compute --since \"14:20\"");
            submit(&g, "ethtool -S enp129s0f1");
            submit(&g, "ssh ctrl-02");
            submit(&g, "rabbitmqctl cluster_status");
            submit(&g, "journalctl -u rabbitmq-server --since \"14:20\"");
            submit(&g, "ssh ctrl-01");
            submit(&g, "ovn-appctl -t ovsdb-server coverage/show");
            submit(&g, "journalctl -u ovsdb-server-sb --since \"14:20\"");
        } else if (si == 52) {
            submit(&g, "ls /var/log");
            submit(&g, "ls /var/log/nova");
            submit(&g, "tail -n 30 /var/log/nova/nova-api.log");
            submit(&g, "grep req-7a91 /var/log/nova/*.log");
            submit(&g, "rabbitmqctl list_queues");
            submit(&g, "rabbitmqctl list_queues name consumers messages_ready");
        } else if (si == 36) {
            submit(&g, "sha256sum /etc/keystone/fernet-keys/*");
            submit(&g, "ls -l /etc/keystone/fernet-keys/");
            submit(&g, "journalctl -u apache2");
            submit(&g, "ssh ctrl-03");
            submit(&g, "sha256sum /etc/keystone/fernet-keys/*");
        } else
            for (size_t ei = 0; ei < 5; ei++) {
                const EvidenceRule *e = &sc->evidence[ei];
                if (!e->completion)
                    break;
                if ((sc->required_clues & e->clue) && !(g.clues & e->clue)) {
                    selftest_context_for(&g, e->completion);
                    submit(&g, e->completion);
                }
            }
        if (si == 0) {
            if (strcmp(g.session_host, "APP-01") != 0)
                submit(&g, "ssh app-01");
            submit(&g, "ip route replace default via 10.10.20.1 dev ens3");
            submit(&g, "ping 9.9.9.9");
            if (!(g.sim_flags & SIM_ROUTE_FIXED) || !(g.sim_flags & SIM_ROUTE_VALIDATED)) {
                fprintf(stderr, "self-test: stateful route remediation/validation failed\n");
                return 1;
            }
        } else if (si == 1) {
            if (strcmp(g.session_host, "APP-02") != 0)
                submit(&g, "ssh app-02");
            submit(&g, "ip link set ens3 up");
            submit(&g, "ping 10.0.2.1");
            if ((g.sim_flags & (SIM_IFACE_UP | SIM_IFACE_DHCP | SIM_IFACE_VALIDATED)) !=
                (SIM_IFACE_UP | SIM_IFACE_DHCP | SIM_IFACE_VALIDATED)) {
                fprintf(stderr, "self-test: stateful interface remediation/validation failed\n");
                return 1;
            }
        }
        submit(&g, "resolve");
        if (!g.solved) {
            fprintf(stderr,
                    "self-test: scenario %d (%s) did not resolve, clues=0x%x required=0x%x\n",
                    si,
                    sc->id,
                    g.clues,
                    sc->required_clues);
            return 1;
        }
        if (si == 0) {
            if (g.celebration_ms <= 0) {
                fprintf(stderr, "self-test: success celebration was not armed\n");
                return 1;
            }
            if (game_take_sfx(&g) != SFX_SUCCESS) {
                fprintf(stderr, "self-test: success sound event missing\n");
                return 1;
            }

            /* Rev 0.37: a successful RESOLVE may only score/celebrate once.
               Failed resolves remain repeatable, but once solved, repeated
               RESOLVE commands must be idempotent. */
            int score_after_resolve = g.score;
            g.celebration_ms = 0;
            submit(&g, "resolve");
            if (g.score != score_after_resolve) {
                fprintf(stderr,
                        "self-test: repeated resolve awarded points (%d -> %d)\n",
                        score_after_resolve,
                        g.score);
                return 1;
            }
            if (g.celebration_ms != 0) {
                fprintf(stderr, "self-test: repeated resolve re-armed celebration\n");
                return 1;
            }
            if (game_take_sfx(&g) == SFX_SUCCESS) {
                fprintf(stderr, "self-test: repeated resolve re-armed success sound\n");
                return 1;
            }
            if (!terminal_contains(&g, "ALREADY RESOLVED")) {
                fprintf(stderr,
                        "self-test: repeated resolve did not report already-resolved state\n");
                return 1;
            }
        }
        game_enter(&g);
        if (si + 1 < CAMPAIGN_SCENARIOS && (g.scenario != si + 1 || g.solved)) {
            fprintf(stderr, "self-test: did not advance after scenario %d\n", si);
            return 1;
        }
        if (si + 1 < CAMPAIGN_SCENARIOS && g.history_count != 0) {
            fprintf(stderr,
                    "self-test: command history was not reset for new incident %d (count=%d)\n",
                    si + 1,
                    g.history_count);
            return 1;
        }
    }
    if (!g.campaign_complete) {
        fprintf(stderr, "self-test: campaign did not complete\n");
        return 1;
    }
    submit(&g, "exit");
    if (!g.exit_requested)
        submit(&g, "exit");
    if (!g.exit_requested) {
        fprintf(stderr, "self-test: exit command failed\n");
        return 1;
    }
    if (g.score < 40000) {
        fprintf(stderr, "self-test: unexpected score %d\n", g.score);
        return 1;
    }
    printf("self-test: PASS (one-shot resolve + first-run tutorial + role-aware tools/services + save/load + per-node history + %d-scenario campaign + exit, score=%d)\n",
           CAMPAIGN_SCENARIOS,
           g.score);
    return 0;
}

static int dump_frame(const char *path, int mode) {
    uint32_t *fb = calloc(FB_W * FB_H, sizeof(uint32_t));
    if (!fb)
        return 1;
    LeaderboardClient leaderboard_client;
    lb_client_init(&leaderboard_client);

    GameState game;
    game_init(&game);
    if (mode == 1) {
        const ScenarioInfo *sc = scenario_get(0);
        for (size_t ei = 0; ei < 5; ei++) {
            const EvidenceRule *e = &sc->evidence[ei];
            if (!e->completion)
                break;
            if (sc->required_clues & e->clue)
                submit(&game, e->completion);
        }
        submit(&game, "resolve");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 2)
        game_render_boot(4.65, fb);
    else if (mode == 3) {
        submit(&game, "ping cmp-07");
        submit(&game, "ping");
        submit(&game, "ip r");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 4) {
        submit(&game, "ip addr show ens3");
        submit(&game, "ip route");
        submit(&game, "ip route add default 10.10.20.1 via ens3");
        submit(&game, "ip route replace default via 10.10.20.1 dev ens3");
        submit(&game, "ip route");
        submit(&game, "ping 8.8.8.8");
        submit(&game, "resolve");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 5) {
        game.scenario = 1;
        game.clues = 0;
        game.score = 1000;
        game.sim_flags = 0;
        game.solved = 0;
        game.term_count = 0;
        snprintf(game.home_host, sizeof(game.home_host), "APP-02");
        snprintf(game.session_host, sizeof(game.session_host), "APP-02");
        game.ssh_depth = 0;
        submit(&game, "ip link");
        submit(&game, "ip addr");
        submit(&game, "journalctl -u systemd-networkd");
        submit(&game, "ip link set dev ens3 up");
        submit(&game, "ip route");
        submit(&game, "ping 1.1.1.1");
        submit(&game, "resolve");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 6) {
        game.scenario = 1;
        game.clues = 0;
        game.score = 1000;
        game.sim_flags = 0;
        game.solved = 0;
        game.term_count = 0;
        snprintf(game.home_host, sizeof(game.home_host), "APP-02");
        snprintf(game.session_host, sizeof(game.session_host), "APP-02");
        game.ssh_depth = 0;
        game_system_message(&game,"NINJA SRE SHELL 0.51 - TYPE HELP");
        game_system_message(&game, "INC-0002 ACTIVE: APP-02 HAS NO NETWORK AFTER REBOOT");
        submit(&game, "ip addr");
        submit(&game, "ip route");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 7) {
        game.scenario = 5;
        game.clues = 0;
        game.score = 4000;
        game.sim_flags = 0;
        game.solved = 0;
        game.term_count = 0;
        snprintf(game.home_host, sizeof(game.home_host), "CTRL-03");
        snprintf(game.session_host, sizeof(game.session_host), "CTRL-03");
        game.ssh_depth = 0;
        game_system_message(&game,
                            "INC-0006 ACTIVE: KEYSTONE TOKENS FAIL INTERMITTENTLY ON CTRL-03");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 8) {
        game.scenario = 2;
        game.clues = 0;
        game.score = 2000;
        game.sim_flags = 0;
        game.solved = 0;
        game.term_count = 0;
        snprintf(game.home_host, sizeof(game.home_host), "APP-03");
        snprintf(game.session_host, sizeof(game.session_host), "APP-03");
        game.ssh_depth = 0;
        game_system_message(&game, "INC-0003 ACTIVE: APP-03 REACHES IPS BUT HOSTNAMES FAIL");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 9) {
        game.scenario = 1;
        game.clues = CLUE_A | CLUE_B | CLUE_C;
        game.score = 1500;
        game.sim_flags = SIM_IFACE_UP | SIM_IFACE_DHCP | SIM_IFACE_VALIDATED;
        game.solved = 0;
        game.term_count = 0;
        snprintf(game.home_host, sizeof(game.home_host), "APP-02");
        snprintf(game.session_host, sizeof(game.session_host), "APP-02");
        game.ssh_depth = 0;
        submit(&game, "resolve");
        game_tick(&game, 0.45);
        game_render(&game, fb);
    } else if (mode == 10) {
        game.scenario = 2;
        game.clues = 0;
        game.score = 2000;
        game.sim_flags = 0;
        game.solved = 0;
        game.term_count = 0;
        snprintf(game.home_host, sizeof(game.home_host), "APP-03");
        snprintf(game.session_host, sizeof(game.session_host), "APP-03");
        game.ssh_depth = 0;
        game_system_message(&game, "INC-0003 ACTIVE: DIRECT IP CONNECTIVITY WORKS; DNS NAMES FAIL");
        submit(&game, "ping 9.9.9.9");
        submit(&game, "resolvectl status");
        submit(&game, "dig example.net");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 11) {
        game.scenario = 2;
        game.clues = 0;
        game.score = 2000;
        game.sim_flags = 0;
        game.solved = 0;
        game.term_count = 0;
        snprintf(game.home_host, sizeof(game.home_host), "APP-03");
        snprintf(game.session_host, sizeof(game.session_host), "APP-03");
        game.ssh_depth = 0;
        game_system_message(&game, "INC-0003 ACTIVE: APP-03 IS A VM ON CMP-07");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 12) {
        game.scenario = 6;
        game.clues = 0;
        game.score = 5100;
        game.sim_flags = 0;
        game.solved = 0;
        game.term_count = 0;
        game.home_host[0] = 0;
        game.session_host[0] = 0;
        game.ssh_depth = 0;
        game_ensure_session_context(&game);
        game_system_message(&game, "INC-0007 ACTIVE: PROVIDER VLAN FAILURE IS LIMITED TO CMP-04");
        game_system_message(&game, "JUMP-01: OPENSTACK CLI READY (CLOUD=REGION-ONE)");
        submit(&game, "openstack network list");
        submit(&game, "openstack network show prod-vlan");
        submit(&game, "ssh cmp-04");
        submit(&game, "ip a");
        submit(&game, "ip -d link show bond0.214");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 13) {
        game.scenario = 7;
        game.clues = 0;
        game.score = 6100;
        game.sim_flags = 0;
        game.solved = 0;
        game.term_count = 0;
        game.home_host[0] = 0;
        game.session_host[0] = 0;
        game.ssh_depth = 0;
        game_ensure_session_context(&game);
        game_system_message(&game, "INC-0008 ACTIVE: LARGE TRANSFERS FAIL ON CMP-05");
        submit(&game, "openstack network list");
        submit(&game, "openstack network show tenant-net");
        submit(&game, "ssh cmp-05");
        submit(&game, "ip link show bond0");
        submit(&game, "ping -M do -s 2048 10.31.0.44");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 14) {
        game.scenario = 10;
        game.clues = 0;
        game.score = 8500;
        game.sim_flags = 0;
        game.solved = 0;
        game.term_count = 0;
        snprintf(game.home_host, sizeof(game.home_host), "CMP-09");
        snprintf(game.session_host, sizeof(game.session_host), "CMP-09");
        game.ssh_depth = 0;
        game_system_message(&game, "INC-0011 ACTIVE: INTERMITTENT PACKET LOSS ON CMP-09");
        submit(&game, "ip a");
        submit(&game, "ip -s link show enp129s0f0");
        submit(&game, "ethtool -S enp129s0f0");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 15) {
        game.tutorial_seen = 0;
        game_show_tutorial(&game);
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 18) {
        game.tutorial_seen = 0;
        game_show_tutorial(&game);
        game_tutorial_page_change(&game, 1);
        game_tick(&game,2.3);
        game_render(&game, fb);
    } else if (mode == 19) {
        game.tutorial_seen = 1;
        game.scenario = 52;
        game.clues = CLUE_A | CLUE_B | CLUE_C;
        game.score = 55250;
        game.solved = 1;
        game.term_count = 0;
        snprintf(game.home_host, sizeof(game.home_host), "CTRL-02");
        snprintf(game.session_host, sizeof(game.session_host), "CTRL-02");
        game.ssh_depth = 0;
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 16) {
        game.tutorial_seen = 1;
        game.scenario = 36;
        game.score = 38400;
        game.lb_popup = LB_UI_JOIN;
        game.lb_join_field = 1;
        snprintf(game.lb_server, sizeof(game.lb_server), "10.0.0.50:4747");
        snprintf(game.lb_username, sizeof(game.lb_username), "nightpager");
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else if (mode == 17) {
        game.tutorial_seen = 1;
        game.scenario = 36;
        game.score = 38400;
        game.lb_connected = 1;
        game.lb_rank = 4;
        game.lb_total = 6;
        game.lb_popup = LB_UI_BOARD;
        snprintf(game.lb_server, sizeof(game.lb_server), "10.0.0.50:4747");
        snprintf(game.lb_username, sizeof(game.lb_username), "nightpager");
        const char *n[] = {"ninja-ops", "cloudtech", "sretry", "nightpager", "devops", "packetcat"};
        int ch[] = {56, 54, 51, 37, 36, 34};
        int sc[] = {61200, 58800, 55200, 38400, 37200, 35100};
        game.lb_row_count = 6;
        for (int i = 0; i < 6; i++) {
            game.lb_rows[i].rank = i + 1;
            snprintf(game.lb_rows[i].username, sizeof(game.lb_rows[i].username), "%s", n[i]);
            game.lb_rows[i].challenge = ch[i];
            game.lb_rows[i].solved = ch[i];
            game.lb_rows[i].score = sc[i];
            game.lb_rows[i].connected = 1;
        }
        game_tick(&game, 2.3);
        game_render(&game, fb);
    } else {
        game_tick(&game, 2.3);
        game_render(&game, fb);
    }
    int rc = write_ppm(path, fb);
    free(fb);
    return rc;
}

static void print_usage(FILE *out) {
    fprintf(out,
        "Ninja SRE - Cloud Incident Simulator 0.51\n"
        "Usage: ninja-sre [options]\n\n"
            "Gameplay options:\n"
            "  -h, --help                  Show this help and exit\n"
            "      --new-game              Start a fresh campaign instead of auto-resume\n"
            "      --skip-intro            Skip the opening animation and title music\n"
            "      --debug-input           Log SDL key/text input events to stderr\n"
            "      --self-test             Run the full built-in regression test and exit\n\n"
            "Developer frame dumps (PPM):\n"
            "      --dump-frame FILE       Render the default incident screen\n"
        "      --dump-solved FILE      Render a resolved-incident screen\n"
            "      --dump-inc0053-solved FILE Render the INC-0053 resolved popup\n"
            "      --dump-boot FILE        Render the opening screen\n"
            "      --dump-command-demo FILE\n"
            "      --dump-route-demo FILE\n"
            "      --dump-interface-demo FILE\n"
            "      --dump-font-demo FILE\n"
            "      --dump-time-traveler FILE\n"
            "      --dump-app-topology FILE\n"
            "      --dump-celebration FILE\n"
            "      --dump-dns-demo FILE\n"
            "      --dump-vm-topology FILE\n"
            "      --dump-vlan-host FILE\n"
            "      --dump-mtu-discovery FILE\n"
            "      --dump-device-context FILE\n"
            "      --dump-tutorial FILE    Render tutorial page 1 (basics)\n"
            "      --dump-tutorial-leaderboard FILE\n"
            "                               Render tutorial page 2 (leaderboard)\n"
            "      --dump-lb-join FILE     Render the leaderboard join popup\n"
            "      --dump-leaderboard FILE Render the leaderboard popup\n\n"
            "Normal startup auto-resumes the last saved shift when one exists.\n"
            "In-game controls: F1 help, F5 save, F9 load, Ctrl+L clear, Esc exit.\n"
            "Optional leaderboard: type join, leaderboard, or leave in the game terminal.\n");
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(stdout);
            return 0;
        }
    if (argc == 2 && strcmp(argv[1], "--self-test") == 0)
        return self_test();
    if (argc == 3 && strcmp(argv[1], "--dump-frame") == 0)
        return dump_frame(argv[2], 0);
    if (argc == 3 && strcmp(argv[1], "--dump-solved") == 0)
        return dump_frame(argv[2], 1);
    if (argc == 3 && strcmp(argv[1], "--dump-inc0053-solved") == 0)
        return dump_frame(argv[2], 19);
    if (argc == 3 && strcmp(argv[1], "--dump-boot") == 0)
        return dump_frame(argv[2], 2);
    if (argc == 3 && strcmp(argv[1], "--dump-command-demo") == 0)
        return dump_frame(argv[2], 3);
    if (argc == 3 && strcmp(argv[1], "--dump-route-demo") == 0)
        return dump_frame(argv[2], 4);
    if (argc == 3 && strcmp(argv[1], "--dump-interface-demo") == 0)
        return dump_frame(argv[2], 5);
    if (argc == 3 && strcmp(argv[1], "--dump-font-demo") == 0)
        return dump_frame(argv[2], 6);
    if (argc == 3 && strcmp(argv[1], "--dump-time-traveler") == 0)
        return dump_frame(argv[2], 7);
    if (argc == 3 && strcmp(argv[1], "--dump-app-topology") == 0)
        return dump_frame(argv[2], 8);
    if (argc == 3 && strcmp(argv[1], "--dump-celebration") == 0)
        return dump_frame(argv[2], 9);
    if (argc == 3 && strcmp(argv[1], "--dump-dns-demo") == 0)
        return dump_frame(argv[2], 10);
    if (argc == 3 && strcmp(argv[1], "--dump-vm-topology") == 0)
        return dump_frame(argv[2], 11);
    if (argc == 3 && strcmp(argv[1], "--dump-vlan-host") == 0)
        return dump_frame(argv[2], 12);
    if (argc == 3 && strcmp(argv[1], "--dump-mtu-discovery") == 0)
        return dump_frame(argv[2], 13);
    if (argc == 3 && strcmp(argv[1], "--dump-device-context") == 0)
        return dump_frame(argv[2], 14);
    if (argc == 3 && strcmp(argv[1], "--dump-tutorial") == 0)
        return dump_frame(argv[2], 15);
    if (argc == 3 && strcmp(argv[1], "--dump-tutorial-leaderboard") == 0)
        return dump_frame(argv[2], 18);
    if (argc == 3 && strcmp(argv[1], "--dump-lb-join") == 0)
        return dump_frame(argv[2], 16);
    if (argc == 3 && strcmp(argv[1], "--dump-leaderboard") == 0)
        return dump_frame(argv[2], 17);

    int new_game = 0, debug_input = 0, skip_intro = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--new-game") == 0)
            new_game = 1;
        else if (strcmp(argv[i], "--debug-input") == 0)
            debug_input = 1;
        else if (strcmp(argv[i], "--skip-intro") == 0)
            skip_intro = 1;
        else {
            fprintf(stderr,
                    "ninja-sre: unknown option: %s\nTry 'ninja-sre --help' for usage.\n",
                    argv[i]);
            return 2;
        }
    }

    char save_path[1024];
    if (savegame_default_path(save_path, sizeof(save_path)) != 0) {
        fprintf(stderr, "Unable to determine save-game path.\n");
        return 1;
    }

    /* SDL2 owns the native window/input path. On Wayland this avoids XWayland
       entirely; on X11 SDL2 selects its X11 backend. Rendering remains our own
       1280x720 software framebuffer and explicitly requests SDL's software
       renderer, so no OpenGL/Vulkan/special GPU is required. */
    SDL_SetHint("SDL_RENDER_SCALE_QUALITY", "0");
    int preferred_wayland = 0;
    if (!getenv("SDL_VIDEODRIVER") && getenv("WAYLAND_DISPLAY")) {
        setenv("SDL_VIDEODRIVER", "wayland", 0);
        preferred_wayland = 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        if (preferred_wayland) {
            fprintf(stderr,
                    "Native Wayland SDL init failed (%s); retrying SDL auto backend.\n",
                    SDL_GetError());
            SDL_Quit();
            unsetenv("SDL_VIDEODRIVER");
            if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
                fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
                return 1;
            }
        } else {
            fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
            return 1;
        }
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
        fprintf(stderr, "SDL audio unavailable: %s (continuing without sound)\n", SDL_GetError());
    SDL_Window *win = SDL_CreateWindow("Ninja SRE - Cloud Incident Simulator",
                                       (int)SDL_WINDOWPOS_CENTERED,
                                       (int)SDL_WINDOWPOS_CENTERED,
                                       WIN_W,
                                       WIN_H,
                                       SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_Renderer *renderer = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        fprintf(stderr, "SDL software renderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    /* If the desktop exposes a HiDPI backing buffer, try to size the logical
       window so the drawable lands close to exactly 1280x720 physical pixels.
       This avoids a second fractional resample on 125% Wayland desktops. */
    int outw = 0, outh = 0, winw = WIN_W, winh = WIN_H;
    SDL_GetRendererOutputSize(renderer, &outw, &outh);
    if (outw > 0 && outh > 0 && (outw != WIN_W || outh != WIN_H)) {
        double sx = (double)outw / (double)WIN_W, sy = (double)outh / (double)WIN_H;
        if (sx > 1.05 && sy > 1.05 && sx < 3.0 && sy < 3.0) {
            int nw = (int)((double)WIN_W / sx + 0.5), nh = (int)((double)WIN_H / sy + 0.5);
            if (nw >= 640 && nh >= 360) {
                SDL_SetWindowSize(win, nw, nh);
                SDL_Delay(80);
                SDL_GetRendererOutputSize(renderer, &outw, &outh);
            }
        }
    }
    SDL_RenderSetLogicalSize(renderer, WIN_W, WIN_H);
    SDL_Texture *texture = SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, FB_W, FB_H);
    if (!texture) {
        fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    const char *driver = SDL_GetCurrentVideoDriver();
    SDL_GetWindowSize(win, &winw, &winh);
    SDL_GetRendererOutputSize(renderer, &outw, &outh);
    fprintf(stderr,
            "Ninja SRE video: SDL2/%s window=%dx%d drawable=%dx%d framebuffer=%dx%d\n",
            driver ? driver : "unknown",
            winw,
            winh,
            outw,
            outh,
            FB_W,
            FB_H);

    uint32_t *fb = calloc(FB_W * FB_H, sizeof(uint32_t));
    if (!fb) {
        fprintf(stderr, "Out of memory\n");
        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    AudioState audio;
    audio_init(&audio);
    SDL_StartTextInput();

    LeaderboardClient leaderboard_client;
    lb_client_init(&leaderboard_client);
    GameState game;
    game_init(&game);
    if (!new_game) {
        char err[160] = {0};
        int rc = savegame_load(&game, save_path, err, sizeof(err));
        if (rc == 1) {
            game.exit_requested = 0;
            game_system_message(&game, "AUTO-RESUME: PREVIOUS SESSION RESTORED.");
            game_flash(&game, "SESSION RESTORED");
        } else if (rc < 0)
            fprintf(stderr, "Save-game load warning: %s\n", err);
    } else {
        save_now(&game, save_path, 0);
        game_system_message(&game, "NEW SESSION STARTED (--new-game).");
    }
    if (!game.tutorial_seen)
        game_show_tutorial(&game);

    int running = 1, booting = !skip_intro;
    double last = now_s(), boot_start = last;
    if (booting)
        audio_play_intro(&audio);
    if (skip_intro && !game.campaign_complete && !game.solved)
        game.pending_sfx = SFX_INCIDENT;

    while (running) {
        double loop_now = now_s();
        if (booting && loop_now - boot_start >= BOOT_SECONDS) {
            booting = 0;
            last = loop_now;
            if (!game.campaign_complete && !game.solved)
                game.pending_sfx = SFX_INCIDENT;
        }

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = 0;
                continue;
            }
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode ks = e.key.keysym.sym;
                Uint16 mod = e.key.keysym.mod;
                if (debug_input)
                    fprintf(stderr,
                            "key: scancode=%d keycode=%d mod=0x%x repeat=%u\n",
                            e.key.keysym.scancode,
                            (int)ks,
                            (unsigned)mod,
                            e.key.repeat);
                if (booting) {
                    audio_stop(&audio);
                    booting = 0;
                    last = now_s();
                    if (!game.campaign_complete && !game.solved)
                        game.pending_sfx = SFX_INCIDENT;
                    continue;
                }
                if (game.tutorial_open) {
                    if (ks == SDLK_RIGHT)
                        game_tutorial_page_change(&game, 1);
                    else if (ks == SDLK_LEFT)
                        game_tutorial_page_change(&game, -1);
                    else if (ks == SDLK_ESCAPE || ks == SDLK_RETURN || ks == SDLK_KP_ENTER) {
                        game_dismiss_tutorial(&game);
                        save_now(&game, save_path, 0);
                    }
                    continue;
                }
                if (game.lb_popup) {
                    if (ks == SDLK_ESCAPE)
                        game_leaderboard_popup_close(&game);
                    else if (game.lb_popup == LB_UI_JOIN && ks == SDLK_BACKSPACE)
                        game_leaderboard_popup_backspace(&game);
                    else if (game.lb_popup == LB_UI_JOIN && ks == SDLK_TAB)
                        game_leaderboard_popup_tab(&game);
                    else if (ks == SDLK_RETURN || ks == SDLK_KP_ENTER)
                        game_leaderboard_popup_enter(&game);
                    else if (game.lb_popup == LB_UI_BOARD && (ks == 'r' || ks == 'R'))
                        game.lb_action = LB_ACTION_FETCH;
                    continue;
                }
                if (ks == SDLK_ESCAPE)
                    running = 0;
                else if (ks == SDLK_BACKSPACE)
                    game_backspace(&game);
                else if (ks == SDLK_UP)
                    game_history_prev(&game);
                else if (ks == SDLK_DOWN)
                    game_history_next(&game);
                else if (ks == SDLK_TAB)
                    game_tab_complete(&game);
                else if ((mod & KMOD_CTRL) && (ks == 'l' || ks == 'L'))
                    game_clear_terminal(&game);
                else if (ks == SDLK_RETURN || ks == SDLK_KP_ENTER) {
                    game_enter(&game);
                    save_now(&game, save_path, 0);
                    if (game.exit_requested)
                        running = 0;
                } else if (ks == SDLK_F1) {
                    submit(&game, "help");
                    save_now(&game, save_path, 0);
                } else if (ks == SDLK_F5)
                    save_now(&game, save_path, 1);
                else if (ks == SDLK_F9) load_now(&game, save_path, 1);
            } else if (e.type == SDL_TEXTINPUT) {
                if (debug_input)
                    fprintf(stderr, "text: %s\n", e.text.text);
                if (booting) {
                    audio_stop(&audio);
                    booting = 0;
                    last = now_s();
                    if (!game.campaign_complete && !game.solved)
                        game.pending_sfx = SFX_INCIDENT;
                    continue;
                }
                if (game.tutorial_open)
                    continue;
                if (game.lb_popup == LB_UI_JOIN) {
                    for (const unsigned char *p = (const unsigned char *)e.text.text; *p; p++)
                        if (*p >= 32 && *p < 127)
                            game_leaderboard_popup_char(&game, (char)*p);
                    continue;
                }
                if (game.lb_popup)
                    continue;
                for (const unsigned char *p = (const unsigned char *)e.text.text; *p; p++)
                    if (*p >= 32 && *p < 127)
                        game_char(&game, (char)*p);
            }
        }

        if (!running)
            break;
        if (!booting)
            leaderboard_process(&game, &leaderboard_client);
        if (booting)
            game_render_boot(now_s() - boot_start, fb);
        else {
            if (!game.tutorial_open && !game.lb_popup)
                play_pending_sfx(&audio, &game);
            double t = now_s();
            double dt = t - last;
            if (dt > .1)
                dt = .1;
            last = t;
            game_tick(&game, dt);
            game_render(&game, fb);
        }
        if (SDL_UpdateTexture(texture, NULL, fb, FB_W * (int)sizeof(uint32_t)) != 0 && debug_input)
            fprintf(stderr, "SDL_UpdateTexture: %s\n", SDL_GetError());
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    save_now(&game, save_path, 0);
    lb_client_leave(&leaderboard_client);
    SDL_StopTextInput();
    audio_shutdown(&audio);
    free(fb);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
