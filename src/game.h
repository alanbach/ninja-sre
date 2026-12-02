#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#include <stddef.h>

#define FB_W 1280
#define FB_H 720
#define TERM_LINES 22
#define TERM_COLS 120
#define CAMPAIGN_SCENARIOS 56
#define COMMAND_HISTORY 64
#define GAME_LB_ROWS 10

typedef enum { LB_UI_NONE = 0, LB_UI_JOIN = 1, LB_UI_BOARD = 2 } LeaderboardPopup;
typedef enum {
    LB_ACTION_NONE = 0,
    LB_ACTION_JOIN = 1,
    LB_ACTION_FETCH = 2,
    LB_ACTION_LEAVE = 3,
    LB_ACTION_UPDATE = 4 } LeaderboardAction;
typedef struct {
    int rank;
    char username[21];
    int challenge;
    int solved;
    int score;
    int connected;
} GameLeaderboardRow;

/* Clue bits are deliberately generic so each authored scenario can reuse them. */
typedef enum { CLUE_A = 1, CLUE_B = 2, CLUE_C = 4, CLUE_D = 8 } ClueBits;
typedef enum { SFX_NONE = 0, SFX_INCIDENT = 1, SFX_TERMINAL_BELL = 2, SFX_SUCCESS = 3 } SoundEvent;

/* Mutable simulation flags. These model changes made by the player rather than
   merely matching diagnostic commands against static scenario text. */
enum {
    SIM_ROUTE_DEFAULT_REMOVED = 1u << 0,
    SIM_ROUTE_FIXED = 1u << 1,
    SIM_ROUTE_VALIDATED = 1u << 2,
    SIM_IFACE_UP = 1u << 3,
    SIM_IFACE_DHCP = 1u << 4,
    SIM_IFACE_VALIDATED = 1u << 5,
    SIM_MYSQL_RECOVERED = 1u << 6,
    SIM_MYSQL_VALIDATED = 1u << 7,
    SIM_FERNET_GOOD_SEEN = 1u << 8,
    SIM_FERNET_BAD_SEEN = 1u << 9,
    SIM_CASCADE_RMQ_LOG = 1u << 10,
    SIM_CASCADE_CEPH_LOG = 1u << 11,
    SIM_CASCADE_OVN_LOG = 1u << 12,
    SIM_FINAL_NOVA_LOG = 1u << 13,
    SIM_FINAL_RMQ_LOG = 1u << 14,
    SIM_FINAL_SB_LOG = 1u << 15
};

typedef struct {
    char terminal[TERM_LINES][TERM_COLS];
    int term_count;
    char input[TERM_COLS];
    int input_len;
    uint32_t clues;
    int score;
    int solved;
    int scenario;
    int campaign_complete;
    int exit_requested;
    int flash_message_ms;
    int celebration_ms;
    char flash_message[96];
    double elapsed;
    SoundEvent pending_sfx;
    uint32_t sim_flags;
    char home_host[24];
    char session_host[24];
    int ssh_depth;
    int tutorial_seen;
    int tutorial_open;
    int tutorial_page; /* 0: basics, 1: leaderboard, 2: switch CLI; transient */
    char history[COMMAND_HISTORY][TERM_COLS];
    char history_host[COMMAND_HISTORY][24];
    int history_count;
    int history_cursor;
    char history_draft[TERM_COLS];
    int lb_connected;
    int lb_rank;
    int lb_total;
    int lb_popup;
    int lb_join_field;
    int lb_action;
    char lb_server[96];
    char lb_username[21];
    char lb_message[96];
    GameLeaderboardRow lb_rows[GAME_LB_ROWS];
    int lb_row_count;
} GameState;

void game_init(GameState *g);
void game_tick(GameState *g, double dt);
void game_char(GameState *g, char c);
void game_backspace(GameState *g);
void game_tab_complete(GameState *g);
void game_clear_terminal(GameState *g);
void game_history_prev(GameState *g);
void game_history_next(GameState *g);
SoundEvent game_take_sfx(GameState *g);
void game_enter(GameState *g);
void game_render(GameState *g, uint32_t *fb);
void game_render_boot(double t, uint32_t *fb);
void game_system_message(GameState *g, const char *s);
void game_flash(GameState *g, const char *s);
void game_ensure_session_context(GameState *g);
void game_show_tutorial(GameState *g);
void game_dismiss_tutorial(GameState *g);
void game_tutorial_page_change(GameState *g, int direction);
int game_semantic_color_selftest(void);
LeaderboardAction game_take_leaderboard_action(GameState *g);
void game_leaderboard_join_result(GameState *g, int ok, const char *message, int rank, int total);
void game_leaderboard_sync(
    GameState *g, int connected, int rank, int total, const char *server, const char *username);
void game_leaderboard_board(GameState *g,
                            const GameLeaderboardRow *rows,
                            int count,
                            int rank,
                            int total,
                            const char *message);
void game_leaderboard_lost(GameState *g, const char *message);
void game_leaderboard_popup_char(GameState *g, char c);
void game_leaderboard_popup_backspace(GameState *g);
void game_leaderboard_popup_tab(GameState *g);
void game_leaderboard_popup_enter(GameState *g);
void game_leaderboard_popup_close(GameState *g);

#endif
