/* An added arena's own show intro: raw BGRA pictures (1024 x 512, 30 a second, from ffmpeg by intro_bik.ps1) on the
 * standard input, made into a Bink 1 movie ("BIKi", no sound) within the limits of the game's own
 * (movies\season\loading_*_pyro.bik: 27 KB a frame on average, 64 KB at most).
 *
 * The Mod Maker's encoder (port/src/modmaker/video/bink_encode.c) knows no DCT block: at this size and rate its picture
 * falls apart. This one writes the same format with the DCT blocks too (intra, and motion + difference), each block in
 * the kind that costs least for what it loses. What the decoder does: port/src/modmaker/video/bink_decode.c, whose
 * tables (FFmpeg's, LGPL 2.1+) are used here. */
#include <emmintrin.h>
#include <fcntl.h>
#include <io.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../port/src/modmaker/video/bink_tables.h"

enum { W = 1024, H = 512, SKIP = 0, MOTION = 2, INTRA = 5, FILL = 6, INTER = 7, RAW = 9 };
enum { PEAK = 60000, RATE = 25000, SAVED = 400000 };

/* ---- bits, least significant first */
typedef struct { uint8_t *p; size_t n; uint64_t acc; int bits; } Bits;
static void put(Bits *b, uint32_t v, int n) {
  b->acc |= (uint64_t)(v & (uint32_t)((1ull << n) - 1)) << b->bits;
  for (b->bits += n; b->bits >= 8; b->bits -= 8, b->acc >>= 8)
    b->p[b->n++] = (uint8_t)b->acc;
}
static void align32(Bits *b) {
  while ((b->n * 8 + b->bits) & 31)
    put(b, 0, 1);
}
static int len_for(unsigned v) { int r = 0; while (v) v >>= 1, r++; return r; }

/* ---- the DCT, the decoder's inverse and the forward made from it */
#define MUL(X, Y) ((int)((unsigned)(X) * (Y)) >> 11)
static void idct1(const int *s, int st, int *d, int row) {
  const int a0 = s[0] + s[4 * st], a1 = s[0] - s[4 * st], a2 = s[2 * st] + s[6 * st], a3 = MUL(2896, s[2 * st] - s[6 * st]);
  const int a4 = s[5 * st] + s[3 * st], a5 = s[5 * st] - s[3 * st], a6 = s[st] + s[7 * st], a7 = s[st] - s[7 * st];
  const int b0 = a4 + a6, b1 = MUL(3784, a5 + a7), b2 = MUL(-5352, a5) - b0 + b1, b3 = MUL(2896, a6 - a4) - b2;
  const int b4 = MUL(2217, a7) + b3 - b1;
  const int o[8] = {a0 + a2 + b0, a1 + a3 - a2 + b2, a1 - a3 + a2 + b3, a0 - a2 - b4,
                    a0 - a2 + b4, a1 - a3 + a2 - b3, a1 + a3 - a2 - b2, a0 + a2 - b0};
  for (int i = 0; i < 8; i++)
    d[i * st] = row ? (o[i] + 0x7F) >> 8 : o[i];
}
static void idct(const int *in, int *out) {
  int t[64];
  for (int i = 0; i < 8; i++)
    idct1(in + i, 8, t + i, 0);
  for (int i = 0; i < 8; i++)
    idct1(t + i * 8, 1, out + i * 8, 1);
}
static float g_fwd[8][8]; /* pixels -> what idct1 undoes */
static void make_fwd(void) {
  double a[8][16];
  for (int k = 0; k < 8; k++) {
    int s[8] = {0}, d[8];
    s[k] = 1 << 16;
    idct1(s, 1, d, 0);
    for (int i = 0; i < 8; i++)
      a[i][k] = d[i] / 65536.0, a[i][8 + k] = i == k;
  }
  for (int c = 0; c < 8; c++) {
    int p = c;
    for (int i = c; i < 8; i++)
      if (fabs(a[i][c]) > fabs(a[p][c])) p = i;
    for (int j = 0; j < 16; j++) { double t = a[c][j]; a[c][j] = a[p][j]; a[p][j] = t; }
    const double v = a[c][c];
    for (int j = 0; j < 16; j++) a[c][j] /= v;
    for (int i = 0; i < 8; i++)
      if (i != c) { const double f = a[i][c]; for (int j = 0; j < 16; j++) a[i][j] -= f * a[c][j]; }
  }
  for (int i = 0; i < 8; i++)
    for (int j = 0; j < 8; j++) g_fwd[i][j] = (float)a[i][8 + j];
}
static void fdct(const int *px, float *out) { /* out x 256: as the decoder's coefficients */
  float t[64];
  for (int y = 0; y < 8; y++)
    for (int k = 0; k < 8; k++) {
      float s = 0;
      for (int x = 0; x < 8; x++) s += g_fwd[k][x] * px[y * 8 + x];
      t[y * 8 + k] = s;
    }
  for (int k = 0; k < 8; k++)
    for (int x = 0; x < 8; x++) {
      float s = 0;
      for (int y = 0; y < 8; y++) s += g_fwd[k][y] * t[y * 8 + x];
      out[k * 8 + x] = s * 256.f;
    }
}

/* The coefficients 1-63 (in the scan's order), as the decoder's read_dct_coeffs reads them; b NULL: counts the bits only. */
static int put_coeffs(Bits *b, const int *c, int quant) {
  int cl[128], ml[128], start = 64, end = 64, bits = 0, n = 0, top = 0;
#define P(v, k) do { n += (k); if (b) put(b, (uint32_t)(v), k); } while (0)
#define COEF(i) do { const int v_ = c[i], m_ = v_ < 0 ? -v_ : v_; if (bits) P(m_ & ((1 << bits) - 1), bits); P(v_ < 0, 1); } while (0)
#define BIG(i) ((c[i] < 0 ? -c[i] : c[i]) >> bits)
  for (int i = 1; i < 64; i++) { const int m = len_for((unsigned)abs(c[i])); if (m > top) top = m; }
  static const int c0[6] = {4, 24, 44, 1, 2, 3}, m0[6] = {0, 0, 0, 3, 3, 3};
  for (int i = 0; i < 6; i++) cl[end] = c0[i], ml[end++] = m0[i];
  P(top, 4);
  for (bits = top - 1; bits >= 0; bits--) {
    int pos = start;
    while (pos < end) {
      const int cc = cl[pos], mode = ml[pos];
      if (!(cc | mode)) { pos++; continue; }
      const int span = mode == 0 ? 20 : mode == 1 ? 16 : mode == 2 ? 4 : 1;
      int any = 0;
      for (int i = cc; i < cc + span && !any; i++) any = BIG(i) != 0;
      P(any, 1);
      if (!any) { pos++; continue; }
      if (mode == 1) {
        ml[pos] = 2;
        for (int i = 1; i < 4; i++) cl[end] = cc + 4 * i, ml[end++] = 2;
      } else if (mode == 3) {
        COEF(cc);
        cl[pos] = ml[pos] = 0, pos++;
      } else {
        if (mode == 0) cl[pos] = cc + 4, ml[pos] = 1;
        else cl[pos] = ml[pos] = 0, pos++;
        for (int i = cc; i < cc + 4; i++) {
          if (BIG(i)) { P(0, 1); COEF(i); }
          else { P(1, 1); cl[--start] = i; ml[start] = 3; }
        }
      }
    }
  }
  P(quant, 4);
  return n;
}

/* ---- a plane */
typedef struct { uint8_t type, fill; int8_t mx, my; int c[64]; } Blk;
typedef struct { int w, h; uint8_t *cur, *ref, *next; int8_t *mv; Blk *b; } Plane;

static int sad8(const uint8_t *a, const uint8_t *b, int w) {
  __m128i s = _mm_setzero_si128();
  for (int y = 0; y < 8; y += 2)
    s = _mm_add_epi32(s, _mm_sad_epu8(_mm_unpacklo_epi64(_mm_loadl_epi64((const __m128i *)(a + y * w)), _mm_loadl_epi64((const __m128i *)(a + y * w + w))),
                                      _mm_unpacklo_epi64(_mm_loadl_epi64((const __m128i *)(b + y * w)), _mm_loadl_epi64((const __m128i *)(b + y * w + w)))));
  return _mm_cvtsi128_si32(s) + _mm_cvtsi128_si32(_mm_srli_si128(s, 8));
}
static void search(Plane *p) {
  const int w = p->w, h = p->h, bw = w / 8;
  for (int y = 0; y < h; y += 8)
    for (int x = 0; x < w; x += 8) {
      const uint8_t *c = p->cur + y * w + x, *r = p->ref + y * w + x;
      int8_t *mv = p->mv + (y / 8 * bw + x / 8) * 2;
      const int lx = x ? mv[-2] : 0, ly = x ? mv[-1] : 0;
      int best = sad8(c, r, w), bx = 0, by = 0;
      if (best > 64)
        for (int dy = -15; dy <= 15; dy++)
          for (int dx = -15; dx <= 15; dx++) {
            if (x + dx < 0 || y + dy < 0 || x + dx + 8 > w || y + dy + 8 > h) continue;
            const int s = sad8(c, r + dy * w + dx, w) + (dx == lx && dy == ly ? 0 : 24) + (dx || dy ? 8 : 0);
            if (s < best) best = s, bx = dx, by = dy;
          }
      mv[0] = (int8_t)bx, mv[1] = (int8_t)by;
    }
}

/* One DCT candidate for block px (what to code) over pred: its loss, or -1 when the decoder's bytes would wrap. */
static double try_dct(const int *px, const int *pred, const int32_t *quant, int intra, int *c, int *out) {
  float f[64];
  int d[64] = {0}, r[64];
  double e = 0;
  fdct(px, f);
  for (int i = 0; i < 64; i++) {
    const float v = f[bink_scan[i]] * 2048.f / quant[i], m = fabsf(v);
    int k = (int)(m + (i == 0 ? .5f : intra ? .4f : .33f));
    if (k > 1023) k = i == 0 && intra ? (k > 2047 ? 2047 : k) : 1023;
    c[i] = v < 0 ? -k : k;
    d[bink_scan[i]] = (int)((uint32_t)c[i] * (uint32_t)quant[i]) >> 11;
  }
  if (intra && c[0] < 0) return -1;
  idct(d, r);
  for (int i = 0; i < 64; i++) {
    const int v = r[i] + (pred ? pred[i] : 0), t = px[i] - r[i];
    if (v < 0 || v > 255) return -1;
    out[i] = v;
    e += t * t;
  }
  return e;
}

static void choose(Plane *p, int q, int key) {
  const int w = p->w, bw = w / 8, bh = p->h / 8;
  const double s = bink_intra_quant[q][0] / 65536.0, lam = 0.9 * s * s;
#pragma omp parallel for schedule(dynamic, 4)
  for (int by = 0; by < bh; by++)
    for (int bx = 0; bx < bw; bx++) {
      const int at = by * 8 * w + bx * 8;
      const uint8_t *c = p->cur + at;
      const int8_t *mv = p->mv + (by * bw + bx) * 2;
      Blk *b = p->b + by * bw + bx, t;
      int px[64], df[64], pr[64], out[64], keep[64], sum = 0;
      double best = 1e30, e, j;
      for (int i = 0; i < 64; i++) sum += px[i] = c[(i >> 3) * w + (i & 7)];
#define TAKE(cost) if ((j = (cost)) < best) { best = j; *b = t; memcpy(keep, out, sizeof keep); }
      memset(&t, 0, sizeof t);
      if (!key)
        for (int k = 0; k < (mv[0] || mv[1] ? 2 : 1); k++) {
          const uint8_t *r = p->ref + at + (k ? mv[1] * w + mv[0] : 0);
          e = 0;
          for (int i = 0; i < 64; i++) pr[i] = r[(i >> 3) * w + (i & 7)], df[i] = px[i] - pr[i], e += df[i] * df[i];
          t.mx = k ? mv[0] : 0, t.my = k ? mv[1] : 0, t.type = k ? MOTION : SKIP;
          memcpy(out, pr, sizeof out);
          TAKE(e + lam * (k ? 11 : 1));
          t.type = INTER;
          if (e > 64 * s && (e = try_dct(df, pr, bink_inter_quant[q], 0, t.c, out)) >= 0)
            TAKE(e + lam * (k ? 18 : 12) + lam * put_coeffs(NULL, t.c, q));
        }
      t.type = FILL, t.fill = (uint8_t)((sum + 32) >> 6), e = 0;
      for (int i = 0; i < 64; i++) out[i] = t.fill, e += (px[i] - t.fill) * (px[i] - t.fill);
      TAKE(e + lam * 11);
      t.type = INTRA;
      if ((e = try_dct(px, NULL, bink_intra_quant[q], 1, t.c, out)) >= 0)
        TAKE(e + lam * 9 + lam * put_coeffs(NULL, t.c, q));
      if (best > lam * 520) { t.type = RAW; memcpy(out, px, sizeof out); TAKE(lam * 520); }
      for (int i = 0; i < 64; i++) p->next[at + (i >> 3) * w + (i & 7)] = (uint8_t)keep[i];
    }
}

/* the Huffman tree (one of the 16 shapes, the most frequent symbols first) that costs least for these counts */
typedef struct { uint8_t num, pos[16]; } Tree;
static Tree put_tree(Bits *b, const int *hist) {
  Tree t = {0};
  int order[16], best = 4, bn = 0, bk = 0;
  for (int i = 0; i < 16; i++) best += 4 * hist[i], order[i] = i, t.pos[i] = (uint8_t)i;
  for (int i = 0; i < 16; i++)
    for (int j = i + 1; j < 16; j++)
      if (hist[order[j]] > hist[order[i]]) { const int k = order[i]; order[i] = order[j]; order[j] = k; }
  int bpos[16];
  for (int k = 1; k <= 8; k++) {
    int pos[16], used[16] = {0}, n = 0;
    for (; n < k; n++) pos[order[n]] = n, used[order[n]] = 1;
    for (int i = 0; i < 16; i++) if (!used[i]) pos[i] = n++;
    for (int m = 1; m < 16; m++) {
      int cost = 8 + 4 * k;
      for (int i = 0; i < 16; i++) cost += hist[i] * bink_tree_lens[m][pos[i]];
      if (cost < best) best = cost, bn = m, bk = k, memcpy(bpos, pos, sizeof pos);
    }
  }
  put(b, (uint32_t)bn, 4);
  if (bn) {
    put(b, 1, 1);
    put(b, (uint32_t)bk - 1, 3);
    for (int i = 0; i < bk; i++) put(b, (uint32_t)order[i], 4);
    for (int i = 0; i < 16; i++) t.pos[i] = (uint8_t)bpos[i];
    t.num = (uint8_t)bn;
  }
  return t;
}
static void sym(Bits *b, const Tree *t, int s) { put(b, bink_tree_bits[t->num][t->pos[s]], bink_tree_lens[t->num][t->pos[s]]); }

/* a row's block types, runs of the last one as 12-15 (4, 8, 12, 32 more): the symbols, how many */
static int type_syms(const Blk *b, int n, int *out) {
  static const int runs[4] = {4, 8, 12, 32};
  int k = 0;
  for (int i = 0; i < n;) {
    int run = 0;
    out[k++] = b[i++].type;
    while (i + run < n && b[i + run].type == b[i - 1].type) run++;
    for (int r = 3; r >= 0; r--)
      while (run >= runs[r]) out[k++] = 12 + r, run -= runs[r], i += runs[r];
  }
  return k;
}

/* values sent a row at a time, as the decoder asks: the next row that has some, once the last were used; 0: no more */
typedef struct { int *v, *start, supplied, used, next, done; } Src;
static int batch(Bits *b, Src *s, int by, int bh, int len, int *from) {
  if (s->done || s->supplied != s->used) return 0;
  int r = s->next > by ? s->next : by;
  while (r < bh && s->start[r + 1] == s->start[r]) r++;
  const int n = r < bh ? s->start[r + 1] - s->start[r] : 0;
  put(b, (uint32_t)n, len);
  if (!n) { s->done = 1; return 0; }
  *from = s->start[r], s->supplied += n, s->next = r + 1;
  return n;
}
static void put_dcs(Bits *b, const int *v, int n, int sign) {
  put(b, (uint32_t)abs(v[0]), 11 - sign);
  if (sign && v[0]) put(b, v[0] < 0, 1);
  for (int i = 1; i < n; i += 8) {
    const int m = n - i < 8 ? n - i : 8;
    int size = 0;
    for (int j = i; j < i + m; j++) { const int k = len_for((unsigned)abs(v[j] - v[j - 1])); if (k > size) size = k; }
    put(b, (uint32_t)size, 4);
    for (int j = i; size && j < i + m; j++) {
      const int d = v[j] - v[j - 1];
      put(b, (uint32_t)abs(d), size);
      if (d) put(b, d < 0, 1);
    }
  }
}

enum { COL, MVX, MVY, DCI, DCP, NSRC };
static void put_plane(Bits *b, const Plane *p, int q) {
  const int w = p->w, bw = w / 8, bh = p->h / 8, small = len_for((unsigned)bw + 511), lcol = len_for((unsigned)bw * 64 + 511);
  static int mem[NSRC][W * H + 8], starts[NSRC][H / 8 + 1];
  static int types[W];
  Src s[NSRC];
  int n[NSRC] = {0}, ht[16] = {0}, hh[16][16] = {{0}}, hl[16] = {0}, hx[16] = {0}, hy[16] = {0}, last = 0, from = 0, k;
  for (int by = 0; by < bh; by++) {
    for (int i = 0; i < NSRC; i++) starts[i][by] = n[i];
    for (int bx = 0; bx < bw; bx++) {
      const Blk *t = p->b + by * bw + bx;
      if (t->type == FILL) mem[COL][n[COL]++] = t->fill;
      if (t->type == RAW)
        for (int i = 0; i < 64; i++) mem[COL][n[COL]++] = p->cur[(by * 8 + (i >> 3)) * w + bx * 8 + (i & 7)];
      if (t->type == MOTION || t->type == INTER) mem[MVX][n[MVX]++] = t->mx, mem[MVY][n[MVY]++] = t->my;
      if (t->type == INTRA) mem[DCI][n[DCI]++] = t->c[0];
      if (t->type == INTER) mem[DCP][n[DCP]++] = t->c[0];
    }
    k = type_syms(p->b + by * bw, bw, types);
    for (int i = 0; i < k; i++) ht[types[i]]++;
  }
  for (int i = 0; i < NSRC; i++) starts[i][bh] = n[i], s[i] = (Src){mem[i], starts[i], 0, 0, 0, 0};
  for (int i = 0; i < n[COL]; i++) hh[last][mem[COL][i] >> 4]++, last = mem[COL][i] >> 4, hl[mem[COL][i] & 15]++;
  for (int i = 0; i < n[MVX]; i++) hx[abs(mem[MVX][i])]++, hy[abs(mem[MVY][i])]++;
  const Tree tt = put_tree(b, ht);
  put(b, 0, 4); /* (sub-blocks: none) */
  Tree th[16];
  for (int i = 0; i < 16; i++) th[i] = put_tree(b, hh[i]);
  const Tree tl = put_tree(b, hl);
  put(b, 0, 4); /* (patterns: none) */
  const Tree tx = put_tree(b, hx), ty = put_tree(b, hy);
  put(b, 0, 4); /* (runs: none) */
  last = 0;
  for (int by = 0; by < bh; by++) {
    put(b, (uint32_t)bw, small);
    put(b, 0, 1);
    k = type_syms(p->b + by * bw, bw, types);
    for (int i = 0; i < k; i++) sym(b, &tt, types[i]);
    if (!by) put(b, 0, len_for((unsigned)(w >> 4) + 511));
    if ((k = batch(b, &s[COL], by, bh, lcol, &from)) != 0) {
      put(b, 0, 1);
      for (int i = from; i < from + k; i++) sym(b, &th[last], mem[COL][i] >> 4), last = mem[COL][i] >> 4, sym(b, &tl, mem[COL][i] & 15);
    }
    if (!by) put(b, 0, len_for((unsigned)(bw << 3) + 511));
    for (int a = MVX; a <= MVY; a++)
      if ((k = batch(b, &s[a], by, bh, small, &from)) != 0) {
        put(b, 0, 1);
        for (int i = from; i < from + k; i++) {
          sym(b, a == MVX ? &tx : &ty, abs(mem[a][i]));
          if (mem[a][i]) put(b, mem[a][i] < 0, 1);
        }
      }
    for (int a = DCI; a <= DCP; a++)
      if ((k = batch(b, &s[a], by, bh, small, &from)) != 0) put_dcs(b, mem[a] + from, k, a == DCP);
    if (!by) put(b, 0, len_for((unsigned)bw * 48 + 511));
    for (int bx = 0; bx < bw; bx++) {
      const Blk *t = p->b + by * bw + bx;
      if (t->type == INTRA || t->type == INTER) put_coeffs(b, t->c, q);
    }
    for (int i = 0; i < NSRC; i++) s[i].used += starts[i][by + 1] - starts[i][by];
  }
  align32(b);
}

static Plane plane(int w, int h) {
  Plane p = {w, h, calloc(w, h), calloc(w, h), calloc(w, h), calloc(w / 8 * h / 8, 2), calloc(w / 8 * h / 8, sizeof(Blk))};
  return p;
}
static void to_yuv(const uint8_t *s, Plane *y, Plane *u, Plane *v) { /* BT.601, 16-235, as the game's */
  for (int i = 0; i < W * H; i++) y->cur[i] = (uint8_t)((66 * s[i * 4 + 2] + 129 * s[i * 4 + 1] + 25 * s[i * 4] + 128) / 256 + 16);
  for (int j = 0; j < H / 2; j++)
    for (int i = 0; i < W / 2; i++) {
      const uint8_t *a = s + (j * 2 * W + i * 2) * 4, *c = a + W * 4;
      const int b = (a[0] + a[4] + c[0] + c[4]) / 4, g = (a[1] + a[5] + c[1] + c[5]) / 4, r = (a[2] + a[6] + c[2] + c[6]) / 4;
      u->cur[j * W / 2 + i] = (uint8_t)((-38 * r - 74 * g + 112 * b + 32896) >> 8);
      v->cur[j * W / 2 + i] = (uint8_t)((112 * r - 94 * g - 18 * b + 32896) >> 8);
    }
}

int main(int argc, char **argv) {
  const int frames = argc == 3 ? atoi(argv[2]) : 0;
  uint8_t *pic = malloc(W * H * 4);
  FILE *f = frames > 0 ? fopen(argv[1], "wb") : NULL;
  uint32_t *at = calloc((size_t)frames + 1, 4), largest = 0, pos = 44 + 4 * ((uint32_t)frames + 1);
  Bits b = {malloc(8 << 20), 0, 0, 0};
  Plane pl[3] = {plane(W, H), plane(W / 2, H / 2), plane(W / 2, H / 2)}; /* Y, V, U: the file's order */
  uint64_t total = 0;
  int n = 0, q = 4, sumq = 0;
  if (!f) return fprintf(stderr, "intro_bik <out.bik> <frames> < pictures\n"), 1;
  _setmode(_fileno(stdin), _O_BINARY);
  make_fwd();
  fseek(f, (long)pos, SEEK_SET);
  for (; n < frames; ++n) {
    if (fread(pic, 1, W * H * 4, stdin) != W * H * 4 && !n) return fprintf(stderr, "no picture\n"), 1;
    to_yuv(pic, &pl[0], &pl[2], &pl[1]);
    if (n)
      for (int i = 0; i < 3; i++) search(&pl[i]);
    /* this frame's share: the rate, and some of what earlier frames left */
    const double left = (double)RATE * n + SAVED - (double)total;
    double cap = RATE + left / 12;
    if (cap > PEAK || !n) cap = PEAK;
    if (cap < 8000) cap = 8000;
    for (q = q > 1 ? q - 2 : 0;; q++) {
      b.n = 4, b.bits = 0, b.acc = 0;
      for (int i = 0; i < 3; i++) {
        choose(&pl[i], q, !n);
        put_plane(&b, &pl[i], q);
        if (!i) { const uint32_t y = (uint32_t)b.n; memcpy(b.p, &y, 4); }
      }
      if (b.n <= cap || q == 15) break;
    }
    sumq += q;
    for (int i = 0; i < 3; i++) { uint8_t *t = pl[i].ref; pl[i].ref = pl[i].next; pl[i].next = t; }
    at[n] = pos | (n ? 0 : 1);
    if (fwrite(b.p, 1, b.n, f) != b.n) return fprintf(stderr, "write failed\n"), 1;
    pos += (uint32_t)b.n, total += b.n;
    if (b.n > largest) largest = (uint32_t)b.n;
  }
  at[frames] = pos;
  uint32_t h[11] = {0x694B4942, pos - 8, (uint32_t)frames, largest, (uint32_t)frames, W, H, 30, 1, 0, 0};
  fseek(f, 0, SEEK_SET);
  fwrite(h, 4, 11, f);
  fwrite(at, 4, (size_t)frames + 1, f);
  if (fclose(f)) return 1;
  printf("%d frames, %llu bytes a frame, %u at most, quality step %.1f of 15\n", frames, (unsigned long long)(total / (uint64_t)frames), largest, (double)sumq / frames);
  return 0;
}
