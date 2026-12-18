#pragma bank 12
/* The bug builder (step 5, split from bug.c so the art can grow): stamps the parts into a canvas and cuts it into sprites. */
#include <string.h>
#include "wram.h"
#include "bug.h"

/* ---- the picture */
BugSet bug_set;
typedef char bug_tiles_size_check[(BUG_MAXCELL == 11 && BUG_FRAMES == 2) ? 1 : -1];   /* BUG_TILE in wram.h assumes 2 x 11 x 32 */
#define bpx WRAM_AT(WRAM_BPX, UINT8)                     /* the canvas, BUG_BW x BUG_BH (wram.h) */
#define PX(x, y) bpx[(UINT16)(y) * BUG_BW + (x)]
#define HEAD_UP 1                                  /* the head sits level with the shell: its oval (rows 0..9 of its cell) is centred on the body */
#define HEAD_LO 17
#ifndef MINI_THR
#define MINI_THR 2          /* a 2x2 block needs this many opaque pixels to stay opaque ... */
#endif
#ifndef MINI_THIN
#define MINI_THIN 1         /* ... except a single outline pixel (keeps thin legs and feelers) */
#endif
#ifndef MINI_TIE_FILL
#define MINI_TIE_FILL 1     /* on a tie the later (fill) colour wins over the outline */
#endif

static UINT8 part_px(const BugPart *p, UINT8 x, UINT8 y){ UINT16 i = (UINT16)y * p->w + x; return (p->px[i >> 2] >> ((i & 3) << 1)) & 3; }
static void stamp(const BugPart *p, UINT8 x0, UINT8 y0){
    UINT8 x, y, v;
    if(!p->w) return;
    for(y = 0; y < p->h; y++) for(x = 0; x < p->w; x++){ v = part_px(p, x, y); if(v) PX(x0 + p->ox + x, y0 + p->oy + y) = v; }
}

static UINT8 pat_on(UINT8 p, UINT8 x, UINT8 y, UINT8 w){
    INT8 dx, dy; UINT8 t;
    switch(p){
        case 1:  return (x % 6) < 2;
        case 2:  return (((x + ((y >> 2) & 1) * 4) & 7) < 2) && ((y & 3) < 2);
        case 3:  return ((y + 1) % 5) < 2;
        case 4:  return ((x >> 1) + (y >> 1)) & 1;
        case 5:  t = x & 7; t = t < 4 ? t : 8 - t; return y == 4 + t || y == 5 + t;
        case 6:  return (x & 3) == 2 && (y & 3) == 2;
        case 7:  dx = (x & 7) - 4; dy = (y & 7) - 4; if(dx < 0) dx = -dx; if(dy < 0) dy = -dy; return dx + dy == 3;
        case 8:  return ((x + (y >> 1)) % 6) < 2;
        case 9:  return x >= (w >> 1);
        case 10: return ((x * 5 + y * 11 + x * y) & 7) == 0;
        case 11: dx = x - (w >> 1); dy = (y - 6) * 2; return (((INT16)dx * dx + (INT16)dy * dy) / 12) & 1;
    }
    return 0;
}
static void draw_shell(const BugLook *l, UINT8 x0, UINT8 W){
    const BugPart *s = &bp_shell[l->pt[BP_SHAPE] * 3 + l->pt[BP_LENGTH]];
    UINT8 top[32], x, y, d, pat = l->pt[BP_PAT], fin = l->pt[BP_FINISH], on;
    stamp(s, x0, 16);
    for(x = 0; x < W; x++){ top[x] = 99; for(y = 0; y < 12; y++) if(PX(x0 + x, 16 + y)){ top[x] = y; break; } }
    for(y = 0; y < 12; y++) for(x = 0; x < W; x++) if(PX(x0 + x, 16 + y) == 2){
        if(pat) on = pat_on(pat, x, y, W);
        else {
            d = y - top[x]; on = 0;
            if(fin == 0) on = (d == 1 && x >= W / 5 + 1 && x < W / 5 + 5);
            else if(fin == 2) on = (d == 1 && x >= 3 && x + 4 < W);
            else if(fin == 3) on = (d >= 1 && d < 4 && (x * 3 + y) % 7 == 0);
        }
        if(on) PX(x0 + x, 16 + y) = 3;
    }
    if(W >= 24 && !pat){                                              /* a seam between the thorax and the abdomen: it is a bug, not a pill */
        UINT8 sx = W - 9;
        for(y = 1; y < 11; y++) if(PX(x0 + sx, 16 + y) == 2 && PX(x0 + sx, 16 + y - 1) && PX(x0 + sx, 16 + y + 1)) PX(x0 + sx, 16 + y) = 1;
    }
}
static void draw_back(const BugLook *l, UINT8 x0, UINT8 W){      /* gear on the back: in the wing cell, with a stem down to the shell */
    const BugPart *b = &bp_back[l->pt[BP_BACK]];
    UINT8 cx = x0 + (W >> 1) - 4, x, y, top;
    if(!b->w) return;
    stamp(b, cx, 0);
    for(x = cx; x < cx + 8; x++) if(PX(x, 15)){
        for(top = 16; top < 28 && !PX(x, top); top++) ;
        if(top < 28) for(y = 16; y < top; y++) PX(x, y) = 1;       /* (index 1 is the outline in the shell's palette) */
    }
}
static void join_wings(UINT8 x0, UINT8 W){                          /* wings sit ON the shell: no hovering gap, no double outline between them */
    UINT8 x;
    for(x = x0; x < x0 + W; x++){
        if(!PX(x, 15)) continue;
        if(!PX(x, 16) && PX(x, 17)) PX(x, 16) = 1;                      /* a gap row: bridge it with the shell's outline */
        if(PX(x, 16) && PX(x, 14)) PX(x, 15) = 2;                        /* the wing's own bottom outline: its body runs down into the shell instead */
    }
}
static void draw_legs(const BugLook *l, UINT8 x0, UINT8 W, UINT8 f){      /* splayed, jointed legs: the front ones lean forward, the back ones back, they step in pairs */
    UINT8 n = 3 + l->pt[BP_LEGS], i, lx, by, y, k, st = l->pt[BP_LEGST], lift, len;
    INT8 dir, x;
    for(i = 0; i < n; i++){
        lx = x0 + 3 + (UINT8)(((UINT16)(W - 7) * i) / (n - 1));
        dir = (i * 2 < n - 1) ? -1 : (i * 2 > n - 1) ? 1 : 0;
        lift = (i + f) & 1; len = 4 - lift;
        by = 16;
        for(y = 0; y < 12; y++) if(PX(lx, 16 + y)) by = 16 + y;
        for(k = 1; k <= len; k++){
            y = by + k;
            x = (INT8)lx + (k >= 2 ? dir : 0) + (k >= 3 ? dir * (lift ? 0 : 1) : 0) + (lift && k == len ? 1 : 0);
            if(x < 0) continue;
            if(!PX(x, y)) PX(x, y) = 1;
            if(st == 1 && !PX(x + 1, y)) PX(x + 1, y) = 1;
            if(st == 2 && k == 1 && !PX(x + 1, y)) PX(x + 1, y) = 1;
            if(st == 3 && k == len){ if(!PX(x + 1, y)) PX(x + 1, y) = 1; if(!PX(x + 2, y)) PX(x + 2, y) = 1; }
        }
    }
}

UINT8 bug_cell_pal(UINT8 c){ return c < 4 ? 3 : c < 9 ? 0 : c == 9 ? 2 : 1; }

static void draw_canvas(const BugLook *l, UINT8 f, UINT8 tc, UINT8 hc, UINT8 W){
    memset(bpx, 0, BUG_BW * BUG_BH);
    if(l->pt[BP_WING]) stamp(&bp_wings[l->pt[BP_WING] * 3 + l->pt[BP_LENGTH]], tc * 8, 0);
    if(tc) stamp(&bp_tail[l->pt[BP_TAIL]], 0, 16);
    draw_shell(l, tc * 8, W);
    draw_back(l, tc * 8, W);
    if(l->pt[BP_WING]) join_wings(tc * 8, W);
    draw_legs(l, tc * 8, W, f);
    stamp(&bp_head[0], hc * 8, HEAD_LO);
    stamp(&bp_neck[l->pt[BP_NECK]], hc * 8, HEAD_LO);
    stamp(&bp_eye[l->pt[BP_EYE]], hc * 8, HEAD_LO);
    stamp(&bp_mouth[l->pt[BP_MOUTH]], hc * 8, HEAD_LO);
    stamp(&bp_cheek[l->pt[BP_CHEEK]], hc * 8, HEAD_LO);
    stamp(&bp_ant[l->pt[BP_ANT]], hc * 8, HEAD_UP);
    stamp(&bp_horn[l->pt[BP_HORN]], hc * 8, HEAD_UP);
    stamp(&bp_hat[l->pt[BP_HAT]], hc * 8, HEAD_UP);
}

/* ---- half-size sprites (step 11): the full canvas above is boiled down 2x2 -> 1 and cut into 8x16 cells by (column, region).
   Mini picture: body columns of 8 px (up to 3) then the head in the right half of its own cell, so w = hc * 4 + 4.
   Regions (= palettes): 3 wings (mini rows 0..7), 0 shell (8..15), 2 hat (0..8), 1 face (8..16).
   Cells never overlap vertically inside a column: wing cell top = -8, shell top = 8, hat top = -7, face top = 8.
   BugSpr.y is that top + MINI_BIAS so it stays unsigned. Cells keep their old numbers: wings 0..2, shell 4..6, hat 9, face 10. */
#define MINI_BIAS 8
/* Caller guarantees both columns/rows are inside the preview canvas.
   Both columns of a 2px block always have the same shell/head region. */
static UINT8 mini_px(const UINT8 *src,UINT8 my,UINT8 face,UINT8 *reg){
    UINT8 cnt[4],rg[4],v,r0,r1,tot,best,i;
    cnt[0]=cnt[1]=cnt[2]=cnt[3]=0;rg[1]=rg[2]=rg[3]=0;
    r0=face?(my*2<HEAD_LO?2:1):(my<8?3:0);
    r1=face?(my*2+1<HEAD_LO?2:1):r0;
#define SAMPLE(offset,region) do{v=src[offset];if(v){if(!cnt[v])rg[v]=region;cnt[v]++;}}while(0)
    if(!face || my) { SAMPLE(0,r0); SAMPLE(1,r0); }
    if(my<16 || face) {
        if(my<16) { SAMPLE(BUG_BW,r1); SAMPLE(BUG_BW+1,r1); }
    }
    if(!face && my==16) return 0;
#undef SAMPLE
    tot=cnt[1]+cnt[2]+cnt[3];
    if(!tot || (tot<MINI_THR && !(cnt[1] && MINI_THIN))) return 0;
    best=1;
    for(i=2;i<4;i++) if(cnt[i]>cnt[best] || (cnt[i]==cnt[best] && MINI_TIE_FILL)) best=i;
    *reg=rg[best];
    return best;
}
static void mini_cut(UINT8 f, UINT8 hc, UINT8 *used){
    UINT8 mx, my, v, r, c, cx, row, *t, bw = hc * 4;
    wram_bank(WB_BUGTILES); for(c = 0; c < BUG_MAXCELL; c++) memset(BUG_TILE(f, c), 0, 32); wram_bank(1);
    /* Measure a 2x2 block's transparency before collecting counts and
       palette regions. The existing reduction still handles mixed blocks. */
    for(my = 0; my < 17; my++){
        const UINT8 *src = bpx + (UINT16)my * (2 * BUG_BW);
        for(mx = 0; mx < bw + 4; mx++, src += 2){
            if(!(src[0] | src[1] | src[BUG_BW] | src[BUG_BW + 1])) continue;
            v = mini_px(src, my, mx >= bw, &r);
            if(!v) continue;
            if(mx >= bw){ c = r == 2 ? 9 : 10; cx = mx - (bw - 4); }
            else { c = (r == 3 ? 0 : 4) + (mx >> 3); cx = mx & 7; }
            row = r == 3 ? my + 8 : r == 2 ? my + 7 : my - 8;
            if(row > 15) continue;
            wram_bank(WB_BUGTILES); t = BUG_TILE(f, c) + row * 2;      /* the canvas (bank 1) is read above, the tiles (bank 5) written here */
            t[0] |= (v & 1) << (7 - cx); t[1] |= (v >> 1) << (7 - cx);
            wram_bank(1);
            used[c] = 1;
        }
    }
}

void bug_build(const BugLook *l) BANKED {
    UINT8 W = 16 + 8 * l->pt[BP_LENGTH], tc = l->pt[BP_TAIL] ? 1 : 0, hc = tc + (W >> 3), c, n = 0;
    UINT8 used[BUG_MAXCELL];
    memset(used, 0, sizeof used);
    draw_canvas(l, 1, tc, hc, W); mini_cut(1, hc, used);
    draw_canvas(l, 0, tc, hc, W); mini_cut(0, hc, used);       /* frame 0 last: it stays in bpx for previews */
    for(c = 0; c < BUG_MAXCELL; c++) if(used[c]){
        bug_set.s[n].x = c < 4 ? c * 8 : c < 8 ? (c - 4) * 8 : hc * 4 - 4;
        bug_set.s[n].y = c < 4 ? 0 : c < 8 ? 16 : c == 9 ? 1 : 16;
        bug_set.s[n].cell = c; bug_set.s[n].pal = bug_cell_pal(c); n++;
    }
    bug_set.n = n; bug_set.w = hc * 4 + 4;
}
UINT8 bug_hc(const BugLook *l) BANKED { return (l->pt[BP_TAIL] ? 1 : 0) + ((16 + 8 * l->pt[BP_LENGTH]) >> 3); }
/* The regions are constant across each half of a row. Keeping the row
   tags outside the pixel loop also skips the already untagged shell rows. */
static void tag_canvas(UINT8 split){
    UINT8 *p = bpx, x, y, right;
    for(y = 0; y < BUG_BH; y++){
        if(y < 16) for(x = 0; x < split; x++, p++){ if(*p) *p |= 12; }
        else p += split;
        right = y < HEAD_LO ? 8 : 4;
        for(x = split; x < BUG_BW; x++, p++){ if(*p) *p |= right; }
    }
}
void bug_tag_canvas(UINT8 hc) BANKED {                    /* tag the unscaled canvas for the big preview */
    tag_canvas(hc * 8);
}
void bug_draw_canvas(const BugLook *l, UINT8 f) BANKED {   /* directly draw an untagged pose */
    UINT8 W = 16 + 8 * l->pt[BP_LENGTH], tc = l->pt[BP_TAIL] ? 1 : 0, hc = tc + (W >> 3);
    draw_canvas(l, f, tc, hc, W);
}
UINT8 bug_pixel(UINT8 x, UINT8 y){ return (x < BUG_BW && y < BUG_BH) ? PX(x, y) : 0; }
UINT8 bug_peak(void){
    UINT8 cnt[BUG_BH + 16], i, y, peak = 0;
    memset(cnt, 0, sizeof cnt);
    for(i = 0; i < bug_set.n; i++) for(y = 0; y < 16; y++) if(++cnt[bug_set.s[i].y + y] > peak) peak = cnt[bug_set.s[i].y + y];
    return peak;
}
