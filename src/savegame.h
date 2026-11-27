#ifndef SAVEGAME_H
#define SAVEGAME_H

#include <stddef.h>
#include "game.h"

#define SAVEGAME_VERSION 8

/* Returns 1 on success, 0 if no save exists, -1 on error/incompatible file. */
int savegame_load(GameState *g, const char *path, char *err, size_t err_len);
int savegame_save(const GameState *g, const char *path, char *err, size_t err_len);
int savegame_exists(const char *path);
int savegame_default_path(char *out, size_t out_len);

#endif
