#ifndef LEADERBOARD_CLIENT_H
#define LEADERBOARD_CLIENT_H
#include "leaderboard_proto.h"

typedef struct {
    int rank;
    char username[LB_MAX_USERNAME + 1];
    int challenge;
    int solved;
    int score;
    int connected;
} LeaderboardRow;

typedef struct {
    int fd;
    int joined;
    char server_spec[96];
    char host[64];
    int port;
    char username[LB_MAX_USERNAME + 1];
    char token_hex[LB_TOKEN_HEX];
    char salt_hex[LB_SALT_HEX];
    uint8_t key[32];
    int rank;
    int total;
    LeaderboardRow rows[LB_MAX_ROWS];
    int row_count;
} LeaderboardClient;

void lb_client_init(LeaderboardClient *c);
void lb_client_close(LeaderboardClient *c);
int lb_client_join(LeaderboardClient *c,
                   const char *server,
                   const char *username,
                   int score,
                   int challenge,
                   int solved,
                   char *err,
                   size_t errcap);
int lb_client_update(
    LeaderboardClient *c, int score, int challenge, int solved, char *err, size_t errcap);
int lb_client_fetch(LeaderboardClient *c, char *err, size_t errcap);
void lb_client_leave(LeaderboardClient *c);
int lb_client_tick(LeaderboardClient *c);

#endif
