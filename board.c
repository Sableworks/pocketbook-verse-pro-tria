#include "board.h"

#include <string.h>

int board_in_bounds(int r, int c) {
  return r >= 0 && r < BOARD_N && c >= 0 && c < BOARD_N;
}

int cell_blank(Cell c) {
  return c.kind == KIND_BLANK;
}

int cell_alive(Cell c) {
  if (c.kind == KIND_BLANK) return 0;
  return c.kind == KIND_OMNIS || c.color != 0;
}

int cell_special(Cell c) {
  return c.kind == KIND_ORBIS || c.kind == KIND_CRUX || c.kind == KIND_OMNIS;
}

int cells_same_color(Cell a, Cell b) {
  if (a.kind == KIND_OMNIS || b.kind == KIND_OMNIS) return 0;
  if (a.kind == KIND_BLANK || b.kind == KIND_BLANK) return 0;
  if (a.color == 0 || b.color == 0) return 0;
  return a.color == b.color;
}

const char *board_color_name(int color) {
  static const char *names[N_COLORS + 1] = {
    "", "red", "orange", "yellow", "green", "blue", "purple", "teal"
  };
  if (color < 1 || color > N_COLORS) return "";
  return names[color];
}

const char *board_special_name(int kind) {
  if (kind == KIND_ORBIS) return "Orbis";
  if (kind == KIND_CRUX) return "Crux";
  if (kind == KIND_OMNIS) return "Omnis";
  return "";
}

void board_seed(Board *b, unsigned seed) {
  b->rng = seed ? seed : 1u;
}

int board_rand(Board *b) {
  b->rng = b->rng * 1103515245u + 12345u;
  return (int)((b->rng >> 16) & 32767);
}

int board_rand_n(Board *b, int n) {
  if (n <= 1) return 0;
  return board_rand(b) % n;
}

unsigned char board_rand_color(Board *b) {
  return (unsigned char)(1 + board_rand_n(b, N_COLORS));
}

void board_clear(Board *b) {
  memset(b->cells, 0, sizeof(b->cells));
}

static Cell make_normal(unsigned char color) {
  Cell c;
  c.color = color;
  c.kind = KIND_NORMAL;
  c.locked = 0;
  return c;
}

static Cell make_empty(void) {
  Cell c;
  c.color = 0;
  c.kind = KIND_NORMAL;
  c.locked = 0;
  return c;
}

static Cell make_blank(void) {
  Cell c;
  c.color = 0;
  c.kind = KIND_BLANK;
  c.locked = 0;
  return c;
}

/* Horizontal / vertical run length through (r,c). 0 if empty or omnis. */
static void run_lens(const Board *b, int r, int c, int *hlen, int *vlen) {
  int i;
  Cell cur;
  *hlen = 0;
  *vlen = 0;
  if (!board_in_bounds(r, c)) return;
  cur = b->cells[r][c];
  if (!cell_alive(cur) || cur.kind == KIND_OMNIS) return;

  *hlen = 1;
  for (i = c - 1; i >= 0 && cells_same_color(cur, b->cells[r][i]); i--) (*hlen)++;
  for (i = c + 1; i < BOARD_N && cells_same_color(cur, b->cells[r][i]); i++) (*hlen)++;

  *vlen = 1;
  for (i = r - 1; i >= 0 && cells_same_color(cur, b->cells[i][c]); i--) (*vlen)++;
  for (i = r + 1; i < BOARD_N && cells_same_color(cur, b->cells[i][c]); i++) (*vlen)++;
}

int board_mark_matches(const Board *b, int marked[BOARD_N][BOARD_N]) {
  int r, c, n = 0;
  int hlen, vlen;
  memset(marked, 0, sizeof(int) * BOARD_N * BOARD_N);
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      run_lens(b, r, c, &hlen, &vlen);
      if (hlen >= 3 || vlen >= 3) {
        marked[r][c] = 1;
        n++;
      }
    }
  }
  return n;
}

int board_has_match(const Board *b) {
  int marked[BOARD_N][BOARD_N];
  return board_mark_matches(b, marked) > 0;
}

int board_adjacent(int r0, int c0, int r1, int c1) {
  int dr, dc;
  if (!board_in_bounds(r0, c0) || !board_in_bounds(r1, c1)) return 0;
  dr = r0 - r1;
  dc = c0 - c1;
  if (dr < 0) dr = -dr;
  if (dc < 0) dc = -dc;
  return (dr + dc) == 1;
}

void board_swap(Board *b, int r0, int c0, int r1, int c1) {
  Cell t;
  if (!board_in_bounds(r0, c0) || !board_in_bounds(r1, c1)) return;
  t = b->cells[r0][c0];
  b->cells[r0][c0] = b->cells[r1][c1];
  b->cells[r1][c1] = t;
}

int board_can_swap(Board *b, int r0, int c0, int r1, int c1) {
  int ok;
  Cell a, d;
  if (!board_adjacent(r0, c0, r1, c1)) return 0;
  a = b->cells[r0][c0];
  d = b->cells[r1][c1];
  if (!cell_alive(a) || !cell_alive(d)) return 0;
  if (a.locked || d.locked) return 0;
  if (a.kind == KIND_OMNIS || d.kind == KIND_OMNIS) return 1;
  if (cell_special(a) && cell_special(d)) return 1;
  board_swap(b, r0, c0, r1, c1);
  ok = board_has_match(b);
  board_swap(b, r0, c0, r1, c1);
  return ok;
}

int board_find_hint(Board *b, int *r0, int *c0, int *r1, int *c1) {
  int r, c;
  static const int dr[2] = {0, 1};
  static const int dc[2] = {1, 0};
  int d;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      for (d = 0; d < 2; d++) {
        int nr = r + dr[d], nc = c + dc[d];
        if (!board_in_bounds(nr, nc)) continue;
        if (board_can_swap(b, r, c, nr, nc)) {
          if (r0) *r0 = r;
          if (c0) *c0 = c;
          if (r1) *r1 = nr;
          if (c1) *c1 = nc;
          return 1;
        }
      }
    }
  }
  return 0;
}

int board_has_move(const Board *b) {
  Board tmp = *b;
  return board_find_hint(&tmp, 0, 0, 0, 0);
}

int board_paint(Board *b, int r, int c, unsigned char color) {
  Cell *cell;
  if (!board_in_bounds(r, c)) return 0;
  if (color < 1 || color > N_COLORS) return 0;
  cell = &b->cells[r][c];
  if (!cell_alive(*cell) || cell->kind == KIND_OMNIS || cell->locked) return 0;
  cell->color = color;
  return 1;
}

void board_gravity(Board *b) {
  int c, r;
  for (c = 0; c < BOARD_N; c++) {
    r = BOARD_N - 1;
    while (r >= 0) {
      int bottom, top, rr, ww;
      while (r >= 0 && cell_blank(b->cells[r][c])) r--;
      if (r < 0) break;
      bottom = r;
      top = r;
      while (top >= 0 && !cell_blank(b->cells[top][c])) top--;
      ww = bottom;
      for (rr = bottom; rr > top; rr--) {
        if (cell_alive(b->cells[rr][c])) {
          if (ww != rr) {
            b->cells[ww][c] = b->cells[rr][c];
            b->cells[rr][c] = make_empty();
          }
          ww--;
        }
      }
      while (ww > top) {
        b->cells[ww][c] = make_empty();
        ww--;
      }
      r = top;
    }
  }
}

void board_refill(Board *b) {
  int r, c;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      if (cell_blank(b->cells[r][c])) continue;
      if (!cell_alive(b->cells[r][c]))
        b->cells[r][c] = make_normal(board_rand_color(b));
    }
  }
}

static void mark_if(int marked[BOARD_N][BOARD_N], int r, int c, int *changed) {
  if (!board_in_bounds(r, c)) return;
  if (!marked[r][c]) {
    marked[r][c] = 1;
    if (changed) *changed = 1;
  }
}

static void blast_orbis(int marked[BOARD_N][BOARD_N], int r, int c) {
  int dr, dc;
  for (dr = -1; dr <= 1; dr++)
    for (dc = -1; dc <= 1; dc++)
      mark_if(marked, r + dr, c + dc, 0);
}

static void blast_crux(int marked[BOARD_N][BOARD_N], int r, int c) {
  int i;
  for (i = 0; i < BOARD_N; i++) {
    mark_if(marked, r, i, 0);
    mark_if(marked, i, c, 0);
  }
}

static void expand_specials(const Board *b, int marked[BOARD_N][BOARD_N]) {
  int detonated[BOARD_N][BOARD_N];
  int again = 1;
  memset(detonated, 0, sizeof(detonated));
  while (again) {
    int r, c;
    again = 0;
    for (r = 0; r < BOARD_N; r++) {
      for (c = 0; c < BOARD_N; c++) {
        int k;
        if (!marked[r][c] || detonated[r][c]) continue;
        if (cell_blank(b->cells[r][c])) {
          marked[r][c] = 0;
          continue;
        }
        k = b->cells[r][c].kind;
        if (k == KIND_NORMAL) continue;
        detonated[r][c] = 1;
        again = 1;
        if (k == KIND_ORBIS) {
          blast_orbis(marked, r, c);
        } else if (k == KIND_CRUX) {
          blast_crux(marked, r, c);
        } else if (k == KIND_OMNIS) {
          unsigned char pick = 0;
          int rr, cc;
          for (rr = 0; rr < BOARD_N && !pick; rr++)
            for (cc = 0; cc < BOARD_N && !pick; cc++) {
              if (marked[rr][cc] && b->cells[rr][cc].color)
                pick = b->cells[rr][cc].color;
            }
          if (!pick) {
            for (rr = 0; rr < BOARD_N && !pick; rr++)
              for (cc = 0; cc < BOARD_N && !pick; cc++)
                if (b->cells[rr][cc].color) pick = b->cells[rr][cc].color;
          }
          if (pick) {
            for (rr = 0; rr < BOARD_N; rr++)
              for (cc = 0; cc < BOARD_N; cc++)
                if (b->cells[rr][cc].color == pick) marked[rr][cc] = 1;
          }
        }
      }
    }
  }
}

static int decide_special(const Board *b, const int marked[BOARD_N][BOARD_N],
                          int pref_r, int pref_c, int *sr, int *sc) {
  int r, c, hlen, vlen;
  int has5 = 0, has_lt = 0, has4 = 0;
  int kind;

  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      if (!marked[r][c]) continue;
      run_lens(b, r, c, &hlen, &vlen);
      if (hlen >= 5 || vlen >= 5) has5 = 1;
      if (hlen >= 3 && vlen >= 3) has_lt = 1;
      if (hlen >= 4 || vlen >= 4) has4 = 1;
    }
  }

  if (has5) kind = KIND_OMNIS;
  else if (has_lt) kind = KIND_CRUX;
  else if (has4) kind = KIND_ORBIS;
  else return 0;

  if (board_in_bounds(pref_r, pref_c) && marked[pref_r][pref_c] &&
      !b->cells[pref_r][pref_c].locked) {
    run_lens(b, pref_r, pref_c, &hlen, &vlen);
    if ((kind == KIND_OMNIS && (hlen >= 5 || vlen >= 5)) ||
        (kind == KIND_CRUX && hlen >= 3 && vlen >= 3) ||
        (kind == KIND_ORBIS && (hlen >= 4 || vlen >= 4))) {
      *sr = pref_r;
      *sc = pref_c;
      return kind;
    }
  }

  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      if (!marked[r][c] || b->cells[r][c].locked) continue;
      run_lens(b, r, c, &hlen, &vlen);
      if (kind == KIND_OMNIS && (hlen >= 5 || vlen >= 5)) {
        *sr = r; *sc = c; return kind;
      }
      if (kind == KIND_CRUX && hlen >= 3 && vlen >= 3) {
        *sr = r; *sc = c; return kind;
      }
      if (kind == KIND_ORBIS && (hlen >= 4 || vlen >= 4)) {
        *sr = r; *sc = c; return kind;
      }
    }
  }
  return 0;
}

void board_clear_cells(Board *b, const int marked[BOARD_N][BOARD_N], WaveResult *out) {
  int r, c;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      int k;
      if (!marked[r][c] || !cell_alive(b->cells[r][c])) continue;
      k = b->cells[r][c].kind;
      if (out) {
        out->cleared++;
        if (b->cells[r][c].color)
          out->color_cleared[b->cells[r][c].color]++;
        if (k == KIND_ORBIS) out->orbis_popped++;
        if (k == KIND_CRUX) out->crux_popped++;
        if (k == KIND_OMNIS) out->omnis_popped++;
      }
      b->cells[r][c] = make_empty();
    }
  }
}

static void tally_pops(const Board *b, const int marked[BOARD_N][BOARD_N],
                       const int unlock[BOARD_N][BOARD_N],
                       int skip_r, int skip_c, WaveResult *out) {
  int r, c;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      int k;
      if (unlock && unlock[r][c]) {
        out->unlocked++;
        continue;
      }
      if (!marked[r][c] || (r == skip_r && c == skip_c)) continue;
      if (!cell_alive(b->cells[r][c])) continue;
      k = b->cells[r][c].kind;
      out->cleared++;
      if (b->cells[r][c].color)
        out->color_cleared[b->cells[r][c].color]++;
      if (k == KIND_ORBIS) out->orbis_popped++;
      if (k == KIND_CRUX) out->crux_popped++;
      if (k == KIND_OMNIS) out->omnis_popped++;
    }
  }
}

static void strip_locks(const Board *b, int marked[BOARD_N][BOARD_N],
                        int unlock[BOARD_N][BOARD_N], int match_unlock) {
  int r, c;
  memset(unlock, 0, sizeof(int) * BOARD_N * BOARD_N);
  if (!match_unlock) return;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      if (!marked[r][c]) continue;
      if (!b->cells[r][c].locked) continue;
      unlock[r][c] = 1;
      marked[r][c] = 0;
    }
  }
}

static void plan_from_marks(const Board *b, int marked[BOARD_N][BOARD_N],
                            int spawn_kind, int sr, int sc, int match_unlock,
                            WavePlan *p) {
  unsigned char col = 0;
  memset(p, 0, sizeof(*p));
  strip_locks(b, marked, p->unlock, match_unlock);
  if (spawn_kind && board_in_bounds(sr, sc) && p->unlock[sr][sc])
    spawn_kind = 0;
  memcpy(p->marked, marked, sizeof(p->marked));
  p->spawn_kind = spawn_kind;
  p->spawn_r = sr;
  p->spawn_c = sc;
  if (spawn_kind && board_in_bounds(sr, sc)) {
    col = b->cells[sr][sc].color;
    if (spawn_kind == KIND_OMNIS) col = 0;
  }
  p->spawn_color = col;
  tally_pops(b, marked, p->unlock, spawn_kind ? sr : -1, spawn_kind ? sc : -1,
             &p->result);
  p->result.created = spawn_kind;
  p->result.spawn_r = sr;
  p->result.spawn_c = sc;
}

int board_plan_color(const Board *b, int pref_r, int pref_c, WavePlan *p) {
  int marked[BOARD_N][BOARD_N];
  int sr = -1, sc = -1, kind;
  if (!p) return 0;
  if (board_mark_matches(b, marked) == 0) {
    memset(p, 0, sizeof(*p));
    return 0;
  }
  kind = decide_special(b, marked, pref_r, pref_c, &sr, &sc);
  expand_specials(b, marked);
  plan_from_marks(b, marked, kind, sr, sc, 1, p);
  return 1;
}

static void mark_color(const Board *b, int marked[BOARD_N][BOARD_N],
                       unsigned char col) {
  int r, c;
  if (!col) return;
  for (r = 0; r < BOARD_N; r++)
    for (c = 0; c < BOARD_N; c++)
      if (b->cells[r][c].color == col) marked[r][c] = 1;
}

int board_plan_omnis(const Board *b, int hr, int hc, int tr, int tc, WavePlan *p) {
  int marked[BOARD_N][BOARD_N];
  int r, c;
  Cell target;
  unsigned char col;
  if (!p) return 0;
  memset(p, 0, sizeof(*p));
  if (!board_in_bounds(hr, hc) || !board_in_bounds(tr, tc)) return 0;
  if (b->cells[hr][hc].kind != KIND_OMNIS && b->cells[tr][tc].kind != KIND_OMNIS)
    return 0;
  if (b->cells[hr][hc].kind != KIND_OMNIS) {
    int tmp = hr; hr = tr; tr = tmp;
    tmp = hc; hc = tc; tc = tmp;
  }
  memset(marked, 0, sizeof(marked));
  marked[hr][hc] = 1;
  marked[tr][tc] = 1;
  target = b->cells[tr][tc];
  if (target.kind == KIND_OMNIS) {
    for (r = 0; r < BOARD_N; r++)
      for (c = 0; c < BOARD_N; c++)
        if (!cell_blank(b->cells[r][c])) marked[r][c] = 1;
  } else if (cell_special(target) && target.kind != KIND_OMNIS) {
    return board_plan_combo(b, hr, hc, tr, tc, p);
  } else {
    col = target.color;
    mark_color(b, marked, col);
  }
  expand_specials(b, marked);
  plan_from_marks(b, marked, 0, -1, -1, 0, p);
  return 1;
}

int board_plan_combo(const Board *b, int r0, int c0, int r1, int c1, WavePlan *p) {
  int marked[BOARD_N][BOARD_N];
  int r, c, k0, k1, i;
  Cell a, d;
  if (!p) return 0;
  memset(p, 0, sizeof(*p));
  if (!board_in_bounds(r0, c0) || !board_in_bounds(r1, c1)) return 0;
  a = b->cells[r0][c0];
  d = b->cells[r1][c1];
  if (!cell_special(a) || !cell_special(d)) return 0;
  k0 = a.kind;
  k1 = d.kind;
  memset(marked, 0, sizeof(marked));
  marked[r0][c0] = 1;
  marked[r1][c1] = 1;

  if (k0 == KIND_OMNIS && k1 == KIND_OMNIS) {
    for (r = 0; r < BOARD_N; r++)
      for (c = 0; c < BOARD_N; c++)
        if (!cell_blank(b->cells[r][c])) marked[r][c] = 1;
  } else if (k0 == KIND_OMNIS || k1 == KIND_OMNIS) {
    unsigned char col = (k0 == KIND_OMNIS) ? d.color : a.color;
    int blast = (k0 == KIND_OMNIS) ? k1 : k0;
    mark_color(b, marked, col);
    for (r = 0; r < BOARD_N; r++) {
      for (c = 0; c < BOARD_N; c++) {
        if (b->cells[r][c].color != col) continue;
        if (blast == KIND_ORBIS) blast_orbis(marked, r, c);
        else if (blast == KIND_CRUX) blast_crux(marked, r, c);
      }
    }
  } else if (k0 == KIND_ORBIS && k1 == KIND_ORBIS) {
    for (r = r0 - 2; r <= r0 + 2; r++)
      for (c = c0 - 2; c <= c0 + 2; c++)
        mark_if(marked, r, c, 0);
    for (r = r1 - 2; r <= r1 + 2; r++)
      for (c = c1 - 2; c <= c1 + 2; c++)
        mark_if(marked, r, c, 0);
  } else if ((k0 == KIND_ORBIS && k1 == KIND_CRUX) ||
             (k0 == KIND_CRUX && k1 == KIND_ORBIS)) {
    int cr = (k0 == KIND_CRUX) ? r0 : r1;
    int cc = (k0 == KIND_CRUX) ? c0 : c1;
    for (i = -1; i <= 1; i++) {
      int rr, col;
      for (col = 0; col < BOARD_N; col++) mark_if(marked, cr + i, col, 0);
      for (rr = 0; rr < BOARD_N; rr++) mark_if(marked, rr, cc + i, 0);
    }
  } else if (k0 == KIND_CRUX && k1 == KIND_CRUX) {
    blast_crux(marked, r0, c0);
    blast_crux(marked, r1, c1);
  } else {
    return 0;
  }

  expand_specials(b, marked);
  plan_from_marks(b, marked, 0, -1, -1, 0, p);
  return 1;
}

int board_plan_smash(const Board *b, int r, int c, WavePlan *p) {
  int marked[BOARD_N][BOARD_N];
  if (!p) return 0;
  memset(p, 0, sizeof(*p));
  if (!board_in_bounds(r, c) || !cell_alive(b->cells[r][c])) return 0;
  memset(marked, 0, sizeof(marked));
  marked[r][c] = 1;
  expand_specials(b, marked);
  plan_from_marks(b, marked, 0, -1, -1, 0, p);
  return 1;
}

int board_plan_bolt(const Board *b, int r, int c, WavePlan *p) {
  int marked[BOARD_N][BOARD_N];
  int i;
  if (!p) return 0;
  memset(p, 0, sizeof(*p));
  if (!board_in_bounds(r, c)) return 0;
  memset(marked, 0, sizeof(marked));
  for (i = 0; i < BOARD_N; i++) {
    if (!cell_blank(b->cells[r][i])) marked[r][i] = 1;
  }
  expand_specials(b, marked);
  plan_from_marks(b, marked, 0, -1, -1, 0, p);
  return 1;
}

void board_apply_plan(Board *b, const WavePlan *p) {
  int r, c;
  if (!p) return;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      if (p->unlock[r][c]) {
        b->cells[r][c].locked = 0;
        continue;
      }
      if (!p->marked[r][c]) continue;
      if (cell_blank(b->cells[r][c])) continue;
      if (p->spawn_kind && r == p->spawn_r && c == p->spawn_c) continue;
      b->cells[r][c] = make_empty();
    }
  }
  if (p->spawn_kind && board_in_bounds(p->spawn_r, p->spawn_c)) {
    b->cells[p->spawn_r][p->spawn_c].color = p->spawn_color;
    b->cells[p->spawn_r][p->spawn_c].kind = (unsigned char)p->spawn_kind;
    b->cells[p->spawn_r][p->spawn_c].locked = 0;
  }
}

void board_settle(Board *b) {
  board_gravity(b);
  board_refill(b);
}

int board_resolve_wave(Board *b, int pref_r, int pref_c, WaveResult *out) {
  WavePlan p;
  if (!board_plan_color(b, pref_r, pref_c, &p)) return 0;
  if (out) *out = p.result;
  board_apply_plan(b, &p);
  board_settle(b);
  return 1;
}

int board_activate_omnis(Board *b, int hr, int hc, int tr, int tc, WaveResult *out) {
  WavePlan p;
  if (!board_plan_omnis(b, hr, hc, tr, tc, &p)) return 0;
  if (out) *out = p.result;
  board_apply_plan(b, &p);
  board_settle(b);
  return 1;
}

int board_resolve_all(Board *b, int pref_r, int pref_c, WaveResult *total) {
  WaveResult w;
  int waves = 0;
  int col;
  if (total) memset(total, 0, sizeof(*total));
  while (board_resolve_wave(b, pref_r, pref_c, &w)) {
    waves++;
    if (total) {
      total->cleared += w.cleared;
      total->unlocked += w.unlocked;
      total->orbis_popped += w.orbis_popped;
      total->crux_popped += w.crux_popped;
      total->omnis_popped += w.omnis_popped;
      for (col = 1; col <= N_COLORS; col++)
        total->color_cleared[col] += w.color_cleared[col];
      if (w.created) {
        total->created = w.created;
        total->spawn_r = w.spawn_r;
        total->spawn_c = w.spawn_c;
      }
    }
    pref_r = -1;
    pref_c = -1;
  }
  return waves;
}

int board_smash(Board *b, int r, int c, WaveResult *out) {
  WavePlan p;
  if (!board_plan_smash(b, r, c, &p)) return 0;
  if (out) *out = p.result;
  board_apply_plan(b, &p);
  board_settle(b);
  return 1;
}

int board_bolt(Board *b, int r, int c, WaveResult *out) {
  WavePlan p;
  if (!board_plan_bolt(b, r, c, &p)) return 0;
  if (out) *out = p.result;
  board_apply_plan(b, &p);
  board_settle(b);
  return 1;
}

static int obstacle_counts(int level, int *nlock, int *nblank) {
  int locks = 0, blanks = 0;
  if (level >= 4) locks = 2 + (level - 4);
  if (locks > 8) locks = 8;
  if (level >= 5) blanks = 1 + (level - 5) / 2;
  if (blanks > 4) blanks = 4;
  if (nlock) *nlock = locks;
  if (nblank) *nblank = blanks;
  return locks + blanks;
}

static int count_blanks(const Board *b) {
  int r, c, n = 0;
  for (r = 0; r < BOARD_N; r++)
    for (c = 0; c < BOARD_N; c++)
      if (cell_blank(b->cells[r][c])) n++;
  return n;
}

static int count_locks(const Board *b) {
  int r, c, n = 0;
  for (r = 0; r < BOARD_N; r++)
    for (c = 0; c < BOARD_N; c++)
      if (b->cells[r][c].locked) n++;
  return n;
}

static void trim_obstacles(Board *b, int nlock, int nblank) {
  int r, c;
  int locks = count_locks(b);
  int blanks = count_blanks(b);
  for (r = BOARD_N - 1; r >= 0 && locks > nlock; r--) {
    for (c = BOARD_N - 1; c >= 0 && locks > nlock; c--) {
      if (!b->cells[r][c].locked) continue;
      b->cells[r][c].locked = 0;
      locks--;
    }
  }
  for (r = BOARD_N - 1; r >= 0 && blanks > nblank; r--) {
    for (c = BOARD_N - 1; c >= 0 && blanks > nblank; c--) {
      if (!cell_blank(b->cells[r][c])) continue;
      b->cells[r][c] = make_normal(board_rand_color(b));
      blanks--;
    }
  }
}

void board_trim_obstacles(Board *b, int level) {
  int nlock = 0, nblank = 0;
  int before_lock, before_blank;
  if (!b) return;
  obstacle_counts(level, &nlock, &nblank);
  before_lock = count_locks(b);
  before_blank = count_blanks(b);
  trim_obstacles(b, nlock, nblank);
  if ((count_locks(b) != before_lock || count_blanks(b) != before_blank) &&
      (board_has_match(b) || !board_has_move(b)))
    board_shuffle(b);
}

static void force_obstacles(Board *b, int nlock, int nblank) {
  int r, c;
  int placed = count_blanks(b);
  for (r = 0; r < BOARD_N && placed < nblank; r++) {
    for (c = 0; c < BOARD_N && placed < nblank; c++) {
      if (cell_blank(b->cells[r][c]) || cell_special(b->cells[r][c])) continue;
      b->cells[r][c] = make_blank();
      placed++;
    }
  }
  placed = count_locks(b);
  for (r = 0; r < BOARD_N && placed < nlock; r++) {
    for (c = 0; c < BOARD_N && placed < nlock; c++) {
      if (!cell_alive(b->cells[r][c]) || cell_special(b->cells[r][c])) continue;
      if (b->cells[r][c].locked) continue;
      b->cells[r][c].locked = 1;
      placed++;
    }
  }
}

void board_place_obstacles(Board *b, int level) {
  int nlock = 0, nblank = 0, tries, placed, r, c;
  int have_lock, have_blank;
  obstacle_counts(level, &nlock, &nblank);
  trim_obstacles(b, nlock, nblank);
  have_lock = count_locks(b);
  have_blank = count_blanks(b);
  if (have_lock >= nlock && have_blank >= nblank) {
    if (board_has_match(b) || !board_has_move(b)) board_shuffle(b);
    return;
  }
  if (nlock + nblank <= 0) return;

  for (tries = 0; tries < 80; tries++) {
    Board tmp = *b;
    int guard = 0;
    placed = count_blanks(&tmp);
    while (placed < nblank && guard++ < 400) {
      r = board_rand_n(&tmp, BOARD_N);
      c = board_rand_n(&tmp, BOARD_N);
      if (cell_blank(tmp.cells[r][c]) || cell_special(tmp.cells[r][c])) continue;
      tmp.cells[r][c] = make_blank();
      placed++;
    }
    guard = 0;
    placed = count_locks(&tmp);
    while (placed < nlock && guard++ < 400) {
      r = board_rand_n(&tmp, BOARD_N);
      c = board_rand_n(&tmp, BOARD_N);
      if (!cell_alive(tmp.cells[r][c]) || cell_special(tmp.cells[r][c])) continue;
      if (tmp.cells[r][c].locked) continue;
      tmp.cells[r][c].locked = 1;
      placed++;
    }
    if (placed < nlock || count_blanks(&tmp) < nblank) continue;
    if (!board_has_match(&tmp) && board_has_move(&tmp)) {
      *b = tmp;
      return;
    }
  }

  force_obstacles(b, nlock, nblank);
  if (board_has_match(b) || !board_has_move(b))
    board_shuffle(b);
}

void board_fill_stable(Board *b) {
  int tries, r, c;
  for (tries = 0; tries < 100; tries++) {
    for (r = 0; r < BOARD_N; r++)
      for (c = 0; c < BOARD_N; c++)
        b->cells[r][c] = make_normal(board_rand_color(b));
    if (!board_has_match(b) && board_has_move(b)) return;
  }
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++)
      b->cells[r][c] = make_normal((unsigned char)(1 + (r + 2 * c) % N_COLORS));
  }
  if (board_has_match(b)) {
    for (r = 0; r < BOARD_N; r++) {
      for (c = 0; c < BOARD_N; c++) {
        if (board_has_match(b))
          b->cells[r][c] = make_normal(board_rand_color(b));
      }
    }
  }
}

void board_shuffle(Board *b) {
  Cell list[BOARD_N * BOARD_N];
  int pos_r[BOARD_N * BOARD_N], pos_c[BOARD_N * BOARD_N];
  int n = 0, r, c, i, j, tries;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      if (cell_blank(b->cells[r][c])) continue;
      pos_r[n] = r;
      pos_c[n] = c;
      list[n] = b->cells[r][c];
      n++;
    }
  }

  for (tries = 0; tries < 80; tries++) {
    for (i = n - 1; i > 0; i--) {
      Cell t;
      j = board_rand_n(b, i + 1);
      t = list[i];
      list[i] = list[j];
      list[j] = t;
    }
    for (i = 0; i < n; i++)
      b->cells[pos_r[i]][pos_c[i]] = list[i];
    if (!board_has_match(b) && board_has_move(b)) return;
  }

  /* Keep blank cells, but rebuild the stones if shuffling never settled. */
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      if (cell_blank(b->cells[r][c])) continue;
      b->cells[r][c] = make_normal(board_rand_color(b));
    }
  }
  for (tries = 0; tries < 80; tries++) {
    if (!board_has_match(b) && board_has_move(b)) return;
    for (r = 0; r < BOARD_N; r++) {
      for (c = 0; c < BOARD_N; c++) {
        if (cell_blank(b->cells[r][c])) continue;
        b->cells[r][c] = make_normal(board_rand_color(b));
      }
    }
  }
}
