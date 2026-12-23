#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int count_locks(const Board *b) {
  int r, c, n = 0;
  for (r = 0; r < BOARD_N; r++)
    for (c = 0; c < BOARD_N; c++)
      if (b->cells[r][c].locked) n++;
  return n;
}

static void set_goal(Game *g) {
  int t = (g->level - 1) % 5;
  int locks = count_locks(&g->board);
  g->goal_have = 0;
  g->level_score = 0;
  g->goal_color = 0;
  if (g->level >= 4 && locks > 0 && t == 4) {
    g->goal_type = GOAL_UNLOCK;
    g->goal_need = locks < 3 ? locks : 3;
    if (g->goal_need < 1) g->goal_need = 1;
    return;
  }
  if (t == 0) {
    g->goal_type = GOAL_CLEAR;
    g->goal_need = 18 + g->level * 4;
  } else if (t == 1) {
    g->goal_type = GOAL_COLOR;
    g->goal_color = 1 + (g->level % N_COLORS);
    g->goal_need = 8 + g->level;
  } else if (t == 2) {
    g->goal_type = GOAL_SPECIAL;
    g->goal_need = 1 + g->level / 5;
  } else if (t == 3) {
    g->goal_type = GOAL_CASCADE;
    g->goal_need = 3 + g->level / 6;
    if (g->goal_need > 6) g->goal_need = 6;
  } else {
    g->goal_type = GOAL_SCORE;
    g->goal_need = 800 + g->level * 350;
  }
}

static void grant_start_powers(Game *g) {
  if (g->mode == MODE_ENDLESS) {
    g->hints = 5;
    g->smashes = 2;
    g->bolts = 2;
    g->shuffles = 3;
    g->paints = 2;
    g->free_reshuffle = 99;
    g->time_left = 0;
  } else if (g->mode == MODE_TIMED) {
    g->hints = 2;
    g->smashes = 1;
    g->bolts = 1;
    g->shuffles = 1;
    g->paints = 1;
    g->free_reshuffle = 1;
    g->time_left = 75;
  } else {
    g->hints = 3;
    g->smashes = 1;
    g->bolts = 1;
    g->shuffles = 1;
    g->paints = 1;
    g->free_reshuffle = 1;
    g->time_left = 0;
  }
}

static void level_up(Game *g) {
  g->level++;
  g->hints++;
  if (g->level % 2 == 0) g->smashes++;
  if (g->level % 3 == 0) g->bolts++;
  if (g->level % 4 == 0) g->shuffles++;
  if (g->level % 5 == 0) g->paints++;
  if (g->mode == MODE_TIMED) {
    g->time_left += 8;
    if (g->time_left > 150) g->time_left = 150;
  }
  board_place_obstacles(&g->board, g->level);
  set_goal(g);
  g->note = NOTE_LEVEL;
}

static void check_goal(Game *g) {
  while (g->status == ST_PLAYING && g->goal_need > 0 && g->goal_have >= g->goal_need)
    level_up(g);
}

void game_init(Game *g, int mode, unsigned seed) {
  ScoreEntry saved[N_MODES][N_SCORES];
  int saved_n[N_MODES];
  memcpy(saved, g->scores, sizeof(saved));
  memcpy(saved_n, g->score_n, sizeof(saved_n));

  memset(g, 0, sizeof(*g));
  memcpy(g->scores, saved, sizeof(saved));
  memcpy(g->score_n, saved_n, sizeof(saved_n));

  if (mode < 0 || mode >= N_MODES) mode = MODE_CLASSIC;
  g->mode = mode;
  g->status = ST_PLAYING;
  g->level = 1;
  grant_start_powers(g);
  board_seed(&g->board, seed ? seed : (unsigned)time(0));
  board_fill_stable(&g->board);
  board_place_obstacles(&g->board, g->level);
  set_goal(g);
}

void game_reset_combo(Game *g) {
  g->combo = 0;
}

long game_apply_wave(Game *g, const WaveResult *w) {
  long pts;
  int col;
  if (!w) return 0;
  if (w->cleared <= 0 && w->unlocked <= 0) return 0;
  if (w->cleared > 0) {
    g->combo++;
    if (g->combo > g->best_combo) g->best_combo = g->combo;
  }
  pts = (long)w->cleared * 10L * (long)(g->combo > 0 ? g->combo : 1);
  pts += 8L * w->unlocked;
  if (w->created == KIND_ORBIS) pts += 50;
  if (w->created == KIND_CRUX) pts += 100;
  if (w->created == KIND_OMNIS) pts += 250;
  pts += 20L * w->orbis_popped + 40L * w->crux_popped + 80L * w->omnis_popped;
  pts = pts * (10 + g->level) / 10;
  g->score += pts;
  g->level_score += pts;
  g->stones_cleared += w->cleared;
  if (w->created == KIND_OMNIS) g->cascade_omnis = 1;

  if (g->goal_type == GOAL_CLEAR) g->goal_have += w->cleared;
  else if (g->goal_type == GOAL_COLOR) {
    col = g->goal_color;
    if (col >= 1 && col <= N_COLORS) g->goal_have += w->color_cleared[col];
  } else if (g->goal_type == GOAL_SPECIAL && w->created) {
    g->goal_have++;
  } else if (g->goal_type == GOAL_CASCADE) {
    if (g->combo > g->goal_have) g->goal_have = g->combo;
  } else if (g->goal_type == GOAL_SCORE) {
    g->goal_have = (int)g->level_score;
  } else if (g->goal_type == GOAL_UNLOCK) {
    g->goal_have += w->unlocked;
  }
  return pts;
}

void game_end(Game *g, int reason) {
  g->status = ST_OVER;
  g->over_reason = reason;
}

void game_finish_cascade(Game *g) {
  if (g->combo >= 5) g->smashes++;
  if (g->cascade_omnis) g->bolts++;
  if (g->mode == MODE_TIMED && g->combo >= 2) {
    g->time_left += 2;
    if (g->time_left > 150) g->time_left = 150;
  }
  g->combo = 0;
  g->cascade_omnis = 0;
  g->armed = PWR_NONE;
  check_goal(g);
  game_ensure_moves(g);
}

int game_ensure_moves(Game *g) {
  int leveled = (g->note == NOTE_LEVEL);
  g->note = NOTE_NONE;
  if (g->status != ST_PLAYING) return 0;
  if (board_has_move(&g->board)) {
    if (leveled) g->note = NOTE_LEVEL;
    return 1;
  }
  if (g->mode == MODE_ENDLESS) {
    board_shuffle(&g->board);
    g->note = NOTE_SHUFFLED;
    return 1;
  }
  if (g->shuffles > 0 || g->free_reshuffle > 0) {
    if (g->shuffles > 0) g->shuffles--;
    else g->free_reshuffle--;
    board_shuffle(&g->board);
    if (board_has_move(&g->board)) {
      g->note = NOTE_SHUFFLED;
      return 1;
    }
  }
  game_end(g, OVER_NOMOVES);
  return 0;
}

int game_try_swap(Game *g, int r0, int c0, int r1, int c1) {
  Cell a, d;
  int omnis, combo;
  if (g->status != ST_PLAYING) return SWAP_NONE;
  if (!board_can_swap(&g->board, r0, c0, r1, c1)) return SWAP_NONE;
  g->moves++;
  a = g->board.cells[r0][c0];
  d = g->board.cells[r1][c1];
  omnis = a.kind == KIND_OMNIS || d.kind == KIND_OMNIS;
  combo = cell_special(a) && cell_special(d);
  if (omnis && !combo) return SWAP_OMNIS;
  if (combo) {
    board_swap(&g->board, r0, c0, r1, c1);
    return SWAP_COMBO;
  }
  board_swap(&g->board, r0, c0, r1, c1);
  return SWAP_MATCH;
}

int game_arm_ok(const Game *g, int pwr) {
  if (pwr == PWR_HINT) return g->hints > 0;
  if (pwr == PWR_SMASH) return g->smashes > 0;
  if (pwr == PWR_BOLT) return g->bolts > 0;
  if (pwr == PWR_SHUFFLE) return g->shuffles > 0;
  if (pwr == PWR_PAINT) return g->paints > 0;
  return 0;
}

int game_use_hint(Game *g, int *r0, int *c0, int *r1, int *c1) {
  if (g->status != ST_PLAYING) return 0;
  if (g->hints <= 0) return 0;
  if (!board_find_hint(&g->board, r0, c0, r1, c1)) return 0;
  g->hints--;
  return 1;
}

int game_use_shuffle(Game *g) {
  if (g->status != ST_PLAYING) return 0;
  if (g->shuffles <= 0) return 0;
  g->shuffles--;
  board_shuffle(&g->board);
  return 1;
}

int game_use_paint(Game *g, int r, int c, unsigned char color) {
  if (g->status != ST_PLAYING) return 0;
  if (g->paints <= 0) return 0;
  if (!board_paint(&g->board, r, c, color)) return 0;
  g->paints--;
  g->moves++;
  g->armed = PWR_NONE;
  return 1;
}

int game_goal_pct(const Game *g) {
  if (g->goal_need <= 0) return 0;
  if (g->goal_have >= g->goal_need) return 100;
  return (g->goal_have * 100) / g->goal_need;
}

void game_goal_text(const Game *g, char *buf, int n) {
  if (!buf || n <= 0) return;
  if (g->goal_type == GOAL_COLOR) {
    snprintf(buf, (size_t)n, "Clear %d %s   %d/%d",
             g->goal_need, board_color_name(g->goal_color),
             g->goal_have, g->goal_need);
  } else if (g->goal_type == GOAL_SPECIAL) {
    snprintf(buf, (size_t)n, "Make %d special%s   %d/%d",
             g->goal_need, g->goal_need == 1 ? "" : "s",
             g->goal_have, g->goal_need);
  } else if (g->goal_type == GOAL_CASCADE) {
    snprintf(buf, (size_t)n, "Cascade x%d   best %d",
             g->goal_need, g->goal_have);
  } else if (g->goal_type == GOAL_SCORE) {
    snprintf(buf, (size_t)n, "Score %d this level   %d/%d",
             g->goal_need, g->goal_have, g->goal_need);
  } else if (g->goal_type == GOAL_UNLOCK) {
    snprintf(buf, (size_t)n, "Unlock %d stones   %d/%d",
             g->goal_need, g->goal_have, g->goal_need);
  } else {
    snprintf(buf, (size_t)n, "Clear %d stones   %d/%d",
             g->goal_need, g->goal_have, g->goal_need);
  }
}

const char *game_mode_name(int mode) {
  if (mode == MODE_ENDLESS) return "Endless";
  if (mode == MODE_TIMED) return "Timed";
  return "Classic";
}

const char *game_over_text(const Game *g) {
  if (g->over_reason == OVER_TIME) return "Time is up";
  return "No moves left";
}

void game_add_score(Game *g, long when) {
  ScoreEntry e;
  int i, n, mode;
  if (g->score <= 0) return;
  mode = g->mode;
  e.score = g->score;
  e.level = g->level;
  e.mode = mode;
  e.when = when;
  n = g->score_n[mode];
  for (i = 0; i < n; i++) {
    if (e.score > g->scores[mode][i].score) break;
  }
  if (i >= N_SCORES) return;
  if (n < N_SCORES) n++;
  if (i < n - 1) {
    memmove(&g->scores[mode][i + 1], &g->scores[mode][i],
            sizeof(ScoreEntry) * (size_t)(n - 1 - i));
  }
  g->scores[mode][i] = e;
  g->score_n[mode] = n;
}

int game_save(const Game *g, const char *path) {
  FILE *f;
  int r, c;
  if (!path) return 0;
  f = fopen(path, "w");
  if (!f) return 0;
  fprintf(f, "magic=TRIA1\n");
  fprintf(f, "over=%d\n", g->over_reason);
  fprintf(f, "mode=%d\n", g->mode);
  fprintf(f, "status=%d\n", g->status);
  fprintf(f, "score=%ld\n", g->score);
  fprintf(f, "level=%d\n", g->level);
  fprintf(f, "goal_type=%d\n", g->goal_type);
  fprintf(f, "goal_need=%d\n", g->goal_need);
  fprintf(f, "goal_have=%d\n", g->goal_have);
  fprintf(f, "goal_color=%d\n", g->goal_color);
  fprintf(f, "level_score=%ld\n", g->level_score);
  fprintf(f, "combo=%d\n", g->combo);
  fprintf(f, "best_combo=%d\n", g->best_combo);
  fprintf(f, "stones=%d\n", g->stones_cleared);
  fprintf(f, "moves=%d\n", g->moves);
  fprintf(f, "hints=%d\n", g->hints);
  fprintf(f, "smashes=%d\n", g->smashes);
  fprintf(f, "bolts=%d\n", g->bolts);
  fprintf(f, "shuffles=%d\n", g->shuffles);
  fprintf(f, "paints=%d\n", g->paints);
  fprintf(f, "free=%d\n", g->free_reshuffle);
  fprintf(f, "time=%d\n", g->time_left);
  fprintf(f, "rng=%u\n", g->board.rng);
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      fprintf(f, "c%d%d=%u,%u,%u\n", r, c,
              (unsigned)g->board.cells[r][c].color,
              (unsigned)g->board.cells[r][c].kind,
              (unsigned)g->board.cells[r][c].locked);
    }
  }
  fclose(f);
  return 1;
}

int game_load(Game *g, const char *path) {
  FILE *f;
  char line[128];
  int got_magic = 0;
  ScoreEntry saved[N_MODES][N_SCORES];
  int saved_n[N_MODES];
  if (!path) return 0;
  f = fopen(path, "r");
  if (!f) return 0;
  memcpy(saved, g->scores, sizeof(saved));
  memcpy(saved_n, g->score_n, sizeof(saved_n));
  memset(g, 0, sizeof(*g));
  memcpy(g->scores, saved, sizeof(saved));
  memcpy(g->score_n, saved_n, sizeof(saved_n));
  g->level = 1;
  while (fgets(line, sizeof(line), f)) {
    char *eq = strchr(line, '=');
    char *val;
    size_t L;
    if (!eq) continue;
    *eq = '\0';
    val = eq + 1;
    L = strlen(val);
    while (L > 0 && (val[L - 1] == '\n' || val[L - 1] == '\r')) val[--L] = '\0';
    if (strcmp(line, "magic") == 0) got_magic = (strcmp(val, "TRIA1") == 0);
    else if (strcmp(line, "over") == 0) g->over_reason = atoi(val);
    else if (strcmp(line, "mode") == 0) g->mode = atoi(val);
    else if (strcmp(line, "status") == 0) g->status = atoi(val);
    else if (strcmp(line, "score") == 0) g->score = atol(val);
    else if (strcmp(line, "level") == 0) g->level = atoi(val);
    else if (strcmp(line, "goal_type") == 0) g->goal_type = atoi(val);
    else if (strcmp(line, "goal_need") == 0) g->goal_need = atoi(val);
    else if (strcmp(line, "goal_have") == 0) g->goal_have = atoi(val);
    else if (strcmp(line, "goal_color") == 0) g->goal_color = atoi(val);
    else if (strcmp(line, "level_score") == 0) g->level_score = atol(val);
    else if (strcmp(line, "combo") == 0) g->combo = atoi(val);
    else if (strcmp(line, "best_combo") == 0) g->best_combo = atoi(val);
    else if (strcmp(line, "stones") == 0) g->stones_cleared = atoi(val);
    else if (strcmp(line, "moves") == 0) g->moves = atoi(val);
    else if (strcmp(line, "hints") == 0) g->hints = atoi(val);
    else if (strcmp(line, "smashes") == 0) g->smashes = atoi(val);
    else if (strcmp(line, "bolts") == 0) g->bolts = atoi(val);
    else if (strcmp(line, "shuffles") == 0) g->shuffles = atoi(val);
    else if (strcmp(line, "paints") == 0) g->paints = atoi(val);
    else if (strcmp(line, "free") == 0) g->free_reshuffle = atoi(val);
    else if (strcmp(line, "time") == 0) g->time_left = atoi(val);
    else if (strcmp(line, "rng") == 0) g->board.rng = (unsigned)strtoul(val, 0, 10);
    else if (line[0] == 'c' && strlen(line) == 3) {
      int r = line[1] - '0';
      int c = line[2] - '0';
      unsigned col = 0, kind = 0, locked = 0;
      if (r >= 0 && r < BOARD_N && c >= 0 && c < BOARD_N &&
          sscanf(val, "%u,%u,%u", &col, &kind, &locked) >= 2) {
        g->board.cells[r][c].color = (unsigned char)col;
        g->board.cells[r][c].kind = (unsigned char)kind;
        g->board.cells[r][c].locked = (unsigned char)(locked ? 1 : 0);
      }
    }
  }
  fclose(f);
  if (!got_magic) return 0;
  if (g->mode < 0 || g->mode >= N_MODES) g->mode = MODE_CLASSIC;
  if (g->level < 1) g->level = 1;
  if (g->goal_need < 1) set_goal(g);
  g->armed = PWR_NONE;
  g->combo = 0;
  board_trim_obstacles(&g->board, g->level);
  return 1;
}

int game_save_scores(const Game *g, const char *path) {
  FILE *f;
  int m, i;
  if (!path) return 0;
  f = fopen(path, "w");
  if (!f) return 0;
  fprintf(f, "magic=TRSC1\n");
  for (m = 0; m < N_MODES; m++) {
    fprintf(f, "n%d=%d\n", m, g->score_n[m]);
    for (i = 0; i < g->score_n[m] && i < N_SCORES; i++) {
      fprintf(f, "s%d%d=%ld,%d,%ld\n", m, i,
              g->scores[m][i].score,
              g->scores[m][i].level,
              g->scores[m][i].when);
    }
  }
  fclose(f);
  return 1;
}

int game_load_scores(Game *g, const char *path) {
  FILE *f;
  char line[128];
  int ok = 0;
  if (!path) return 0;
  f = fopen(path, "r");
  if (!f) return 0;
  memset(g->scores, 0, sizeof(g->scores));
  memset(g->score_n, 0, sizeof(g->score_n));
  while (fgets(line, sizeof(line), f)) {
    char *eq = strchr(line, '=');
    char *val;
    size_t L;
    if (!eq) continue;
    *eq = '\0';
    val = eq + 1;
    L = strlen(val);
    while (L > 0 && (val[L - 1] == '\n' || val[L - 1] == '\r')) val[--L] = '\0';
    if (strcmp(line, "magic") == 0) ok = (strcmp(val, "TRSC1") == 0);
    else if (line[0] == 'n' && line[1] >= '0' && line[1] < '0' + N_MODES) {
      int m = line[1] - '0';
      g->score_n[m] = atoi(val);
      if (g->score_n[m] > N_SCORES) g->score_n[m] = N_SCORES;
      if (g->score_n[m] < 0) g->score_n[m] = 0;
    } else if (line[0] == 's' && strlen(line) >= 3) {
      int m = line[1] - '0';
      int i = line[2] - '0';
      long sc = 0, when = 0;
      int lv = 0;
      if (m >= 0 && m < N_MODES && i >= 0 && i < N_SCORES &&
          sscanf(val, "%ld,%d,%ld", &sc, &lv, &when) == 3) {
        g->scores[m][i].score = sc;
        g->scores[m][i].level = lv;
        g->scores[m][i].mode = m;
        g->scores[m][i].when = when;
      }
    }
  }
  fclose(f);
  return ok;
}

int game_save_prefs(int coach_done, const char *path) {
  FILE *f;
  if (!path) return 0;
  f = fopen(path, "w");
  if (!f) return 0;
  fprintf(f, "magic=TRPF1\n");
  fprintf(f, "coach=%d\n", coach_done ? 1 : 0);
  fclose(f);
  return 1;
}

int game_load_prefs(int *coach_done, const char *path) {
  FILE *f;
  char line[128];
  int ok = 0;
  if (coach_done) *coach_done = 0;
  if (!path) return 0;
  f = fopen(path, "r");
  if (!f) return 0;
  while (fgets(line, sizeof(line), f)) {
    char *eq = strchr(line, '=');
    char *val;
    size_t L;
    if (!eq) continue;
    *eq = '\0';
    val = eq + 1;
    L = strlen(val);
    while (L > 0 && (val[L - 1] == '\n' || val[L - 1] == '\r')) val[--L] = '\0';
    if (strcmp(line, "magic") == 0) ok = (strcmp(val, "TRPF1") == 0);
    else if (strcmp(line, "coach") == 0 && coach_done)
      *coach_done = atoi(val) ? 1 : 0;
  }
  fclose(f);
  return ok;
}
