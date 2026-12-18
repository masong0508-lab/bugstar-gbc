#pragma bank 5
/* BUGSTAR GBC - step 7: the dungeon, top-down.
   Every floor is 32x32 metatiles of 16x16 px, grown from the save's seed and the floor number: up to 8 rooms joined by corridors,
   the way up in the first room, the way down (or, on the last floor, the queen and a caged friend) in the last one, chests,
   potions, and monsters that come for you when you are close. A bites in the way you face, B runs, SELECT drinks a potion,
   START is the SYSTEM menu. A dungeon has 3 floors, plus one for every world already freed (up to 6). Beat the queen and the
   world is free. If your hearts run out you faint, and Bolt drags you back to the ship (you lose a quarter of your gold). */
#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "wram.h"
#include "fx.h"
#include "sound.h"
#include "input.h"
#include "save.h"
#include "text.h"
#include "hud.h"
#include "dialog.h"
#include "shop.h"
#include "sysmenu.h"
#include "spell.h"
#include "lab.h"
#include "menus.h"
#include "bug.h"
#include "bugspr.h"
#include "dungeon_art.h"
#include "dungeon.h"
#include "loot.h"
#include "feat.h"
#include "wild.h"

#include "dungeon_int.h"
#include "dungeon_extra.h"
#include "dungeon_commands.h"
typedef char dg_vram_layout[(MON_TILE0 >= DG_NTILES && !(MON_TILE0 & 1) && MON_TILE0 + MON_NTILES + DG_EXTRA_TILES <= PET_TILE) ? 1 : -1];

Room   rooms[NROOM]; UINT8 nrooms;
Mon    mon[NMON];
typedef struct { UINT16 x, y; UINT8 t, n, pal; } Fx;              /* a burst (n = 255) or a damage number rising, t frames left */
#define NFX 4
static Fx     fxs[NFX];
UINT8  depth, floors, kind; static UINT8 inv, atk, face, frame, step;
UINT8  hell, pit;
static UINT8  pit_wave, pit_tier;                          /* the city pit: one big room, waves of monsters */
static const UINT8 qbrood[12] = { K_CRAWLER, K_GOLEM, K_MOTH, K_SPORE, K_SHADE, K_STINGER, K_CRAB, K_REAPER, K_MOTH, K_REAPER, K_SPORE, K_STINGER };   /* what each kind of queen calls */
UINT8  evt, lab;                                         /* this floor's event (spell.h); lab: this floor is a maze */
static UINT8  stop;
UINT8 boss_clue_seen; /* per-floor; cached for this expedition, no added SRAM field */
UINT16 bx, by, rng; static UINT16 cam_x, cam_y;
UINT8 dn_x = 255, dn_y;   /* the way down (metatile), for the STAIRS HINT in the HUD; 255 = none on this floor */
static UINT8  left_mt, top_mt;

static UINT8 rnd8(void){ rng ^= rng << 7; rng ^= rng >> 9; rng ^= rng << 8; return (UINT8)rng; }
static UINT8 rndn(UINT8 n){ return n ? (UINT8)(((UINT16)rnd8() * n) >> 8) : 0; }
static const UINT8 solid_tab[DG_NMT] = { 0, 0, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 0 };   /* by tile: wall, face, cage, chest, opened chest and freed cage stop you */
#define solid_mt(t) solid_tab[t]
/* (x >> 4 done as (x >> 1) >> 3 on a byte, and the row as a mask and one shift: 16-bit shifts by 4 are slow on this CPU, and this runs for every step of every monster) */
static UINT8 ground_at(UINT16 x, UINT16 y){ if((x | y) >= DW * 16) return D_WALL; return dmap[(UINT16)((y & 0x1F0) << 1) + (UINT8)(((UINT8)(x >> 1)) >> 3)]; }

/* making a floor: dungeon_gen.c (bank 37) */
/* ------------------------------------------------------------ drawing */
/* Walls and floors are blended like the planet's ground (dungeon_art.h): a quarter whose cell and three neighbours are not all
   the same (wall or floor) is a blend tile, flipped to face its corner, so rooms get rounded corners with a shadow along the wall. */
static UINT8 mt_at(UINT8 x, UINT8 y){ return (x < DW && y < DW) ? DM(x, y) : D_WALL; }
static void draw_mt(UINT8 x, UINT8 y){
    UINT8 mt = mt_at(x, y), t[4], a[4], bx2 = (x & 15) << 1, by2 = (y & 15) << 1, q, l0, l1, l2, l3, sx, sy;
    if(dg_mtlvl[mt] >= 4){
        t[0] = mt * 4; t[1] = mt * 4 + 1; t[2] = mt * 4 + 2; t[3] = mt * 4 + 3; a[0] = a[1] = a[2] = a[3] = 0x08 | (4 + dg_mtpal[mt]);
    } else {
        l0 = dg_mtlvl[mt] & 1;
        for(q = 0; q < 4; q++){
            sx = (q & 1) ? x + 1 : x - 1; sy = (q & 2) ? y + 1 : y - 1;
            l1 = dg_mtlvl[mt_at(sx, y)] & 1; l2 = dg_mtlvl[mt_at(x, sy)] & 1; l3 = dg_mtlvl[mt_at(sx, sy)] & 1;
            if(l0 == l1 && l0 == l2 && l0 == l3){ t[q] = mt * 4 + q; a[q] = 0x08 | (4 + dg_mtpal[mt]); }
            else { t[q] = DG_NMT * 4 + (l0 | (l1 << 1) | (l2 << 2) | (l3 << 3)) - 1; a[q] = 0x08 | 4 | ((q & 1) ? 0x20 : 0) | ((q & 2) ? 0x40 : 0); }
        }
    }
    VBK_REG = VBK_BANK_1; set_bkg_tiles(bx2, by2, 2, 2, a);
    VBK_REG = VBK_BANK_0; set_bkg_tiles(bx2, by2, 2, 2, t);
}
static void camera(void){
    INT16 cx = (INT16)bx - BUG_SX, cy = (INT16)by - BUG_SY;
    if(cx < 0) cx = 0; if(cx > DW * 16 - 160) cx = DW * 16 - 160;
    if(cy < 0) cy = 0; if(cy > DW * 16 - 128) cy = DW * 16 - 128;
    cam_x = (UINT16)cx; cam_y = (UINT16)cy;
}
/* Scrolling: the drawn window is one metatile wider than the screen needs on every side, so a new column or row is drawn ahead of
   the time it shows (16 px of scrolling = 5+ frames) and is spread over frames, 4 tiles a frame, instead of 10 at once. */
static UINT8 scj_k, scj_x, scj_y, scj_n;                          /* the column (1) or row (2) being drawn: its next tile, tiles left */
static void job_run(UINT8 n){ while(n-- && scj_n){ draw_mt(scj_x, scj_y); if(scj_k == 1) scj_y++; else scj_x++; scj_n--; } }
static void draw_all(void){
    UINT8 i, j; left_mt = (UINT8)(cam_x >> 4); top_mt = (UINT8)(cam_y >> 4); scj_n = 0;
    for(j = 0; j < VIEW_H + 3; j++) for(i = 0; i < VIEW_W + 2; i++) draw_mt(left_mt - 1 + i, top_mt - 1 + j);
}
static void scroll_fill(void){
    UINT8 l = (UINT8)(cam_x >> 4), t = (UINT8)(cam_y >> 4);
    while(l != left_mt || t != top_mt){
        job_run(255);                                              /* (a new step before the last one is drawn: finish it first) */
        if(l != left_mt){ scj_k = 1; scj_y = top_mt - 1; scj_n = VIEW_H + 3;
            if((UINT8)(l - left_mt) < 128){ left_mt++; scj_x = left_mt + VIEW_W; } else { left_mt--; scj_x = left_mt - 1; } }
        else { scj_k = 2; scj_x = left_mt - 1; scj_n = VIEW_W + 2;
            if((UINT8)(t - top_mt) < 128){ top_mt++; scj_y = top_mt + VIEW_H + 1; } else { top_mt--; scj_y = top_mt - 1; } }
    }
    job_run(4);
}
static void set_mt(UINT8 x, UINT8 y, UINT8 mt){ DM(x, y) = mt; draw_mt(x, y); }
static UINT8 show_fx(UINT8 o);
static UINT8 show_lady(UINT8 o);
static void show_mons(void){                                       /* every monster near the screen, as sprites */
    UINT8 i, o = OAM_MON0, k;
    for(i = 0; i < NMON; i++){
        Mon *m = &mon[i]; INT16 sx, sy; UINT8 big, cols, rows, base, pal;
        if(!m->alive || (m->flash & 2)) continue;
        big = m->kind == K_QUEEN; cols = big ? 2 : 1; rows = 1;                 /* half size (11c): 8x8 monsters, a 16x16 queen */
        sx = (INT16)m->x - (INT16)cam_x - (big ? 8 : 4); sy = (INT16)m->y - (INT16)cam_y - (big ? 22 : 10);
        if(sx < -32 || sx > 168 || sy < -32 || sy > 136) continue;
        if(o + cols * rows > 36) break;                              /* (keep a few for bursts and numbers) */
        base = MON_TILE0 + (big ? MON_T_QUEEN(m->frame) : m->kind < K_CRAWLER ? MON_T_SMALL(m->kind, m->frame) : DG_EXTRA_TILE(m->kind, m->frame)); pal = big ? 0 : DG_BASE_FAMILY(m->kind);
        for(k = 0; k < cols * rows; k++){
            set_sprite_tile(o, base + k * 2); set_sprite_prop(o, pal | 0x08);
            move_sprite(o, (UINT8)(sx + (k % cols) * 8 + 8), (UINT8)(sy + (k / cols) * 16 + 16)); o++;
        }
    }
    o = show_fx(o); o = show_lady(o);
    while(o < 40) move_sprite(o++, 0, 0);
}
static void fx_add(UINT16 x, UINT16 y, UINT8 n, UINT8 pal){
    if(n != 255 && !opt.nums) return;                                 /* OPTIONS > DAMAGE NUMBERS off */
    UINT8 i, best = 0;
    for(i = 1; i < NFX; i++) if(fxs[i].t < fxs[best].t) best = i;      /* a free one, or the oldest */
    fxs[best].x = x; fxs[best].y = y; fxs[best].n = n; fxs[best].pal = pal; fxs[best].t = n == 255 ? 16 : 32;
}
static UINT8 show_fx(UINT8 o){                                     /* bursts and numbers, in the sprites left over; returns the next free one */
    UINT8 i;
    for(i = 0; i < NFX; i++){
        Fx *f = &fxs[i]; INT16 sx, sy;
        if(!f->t) continue;
        f->t--;
        sx = (INT16)f->x - (INT16)cam_x; sy = (INT16)f->y - (INT16)cam_y;
        if(sx < -16 || sx > 176 || sy < -16 || sy > 140) continue;
        if(f->n == 255){                                           /* the burst: 8x8, two frames */
            UINT8 t = MON_TILE0 + MON_T_POOF(f->t < 8);
            if(o > 39) break;
            set_sprite_tile(o, t); set_sprite_prop(o, f->pal | 0x08);
            move_sprite(o, (UINT8)(sx + 4), (UINT8)(sy + 12)); o++;
        } else {                                                   /* the number floats up */
            UINT8 d[3], nd = 0, v = f->n, k; INT16 x;
            do { d[nd++] = v % 10; v /= 10; } while(v && nd < 3);
            sy -= (32 - f->t) >> 1;
            if(o + nd > 40) break;
            x = sx - nd * 4 + 8;
            for(k = nd; k--;){
                set_sprite_tile(o, MON_TILE0 + MON_T_DIGIT(d[k])); set_sprite_prop(o, 2 | 0x08);
                move_sprite(o, (UINT8)x, (UINT8)(sy + 16)); o++; x += 7;
            }
        }
    }
    return o;
}
static void show_bite(void){
    if(!atk || atk < 4){ move_sprite(OAM_BITE, 0, 0); move_sprite(OAM_BITE + 1, 0, 0); return; }
    { INT16 sx = (INT16)(bx - cam_x) - 8, sy = (INT16)(by - cam_y) - 22;     /* (a 16x16 spot, as before; the flash is 8x8 in its middle) */
      if(face == 0) sx += 20; else if(face == 1) sx -= 20; else if(face == 2) sy -= 14; else sy += 18;
      set_sprite_tile(OAM_BITE, MON_TILE0 + MON_T_BITE); set_sprite_prop(OAM_BITE, 3 | 0x08);
      move_sprite(OAM_BITE, (UINT8)(sx + 12), (UINT8)(sy + 20)); move_sprite(OAM_BITE + 1, 0, 0); }
}
static void show_bug(void){
    INT16 sx = (INT16)bx - (INT16)cam_x - bugspr_w() / 2, sy = (INT16)by - (INT16)cam_y - BUGSPR_UP;
    if(inv & 4) bugspr_show(0, 200, face == 1, frame);           /* blink while you can't be hurt */
    else bugspr_show((UINT8)sx, (UINT8)sy, face == 1, frame);
}
static void enter_gfx(void){                                       /* everything onto the screen (LCD off) */
    UINT8 i;
    for(i = 0; i < 40; i++) move_sprite(i, 0, 0);
    VBK_REG = VBK_BANK_1;
    dungeon_tiles_load(MON_TILE0);
    dg_extra_load(MON_TILE0);                 /* eight extra two-frame monsters, loaded just once per scene */
    VBK_REG = VBK_BANK_0;
    pet_load();
    txt_pal_reset();
    set_bkg_palette(4, 4, &dg_pals[kind * 16]);
    set_sprite_palette(0, 4, mon_pals); bst_pals(kind);
    camera(); SCX_REG = (UINT8)cam_x; SCY_REG = (UINT8)cam_y; draw_all();
}
static void stairs_hint(void){                                   /* OPTIONS > STAIRS HINT: the way down in the HUD, like "NE12" (compass letters + metatiles away) */
    char t[8], *p = t; INT16 dx, dy, ax, ay; UINT8 n;
    if(dn_x == 255){ txt_win(1); txt_line(16, 0, "", 4); txt_win(0); return; }
    dx = (INT16)dn_x - (INT16)(bx >> 4); dy = (INT16)dn_y - (INT16)(by >> 4); ax = dx < 0 ? -dx : dx; ay = dy < 0 ? -dy : dy;
    if(!ax && !ay){ *p++ = 'O'; *p++ = 'N'; }
    else{
    if(ay * 2 >= ax) *p++ = dy < 0 ? 'N' : 'S';
    if(ax * 2 >= ay) *p++ = dx < 0 ? 'W' : 'E';
    }
    while(p < t + 2) *p++ = ' ';
    n = (UINT8)(ax > ay ? ax : ay); *p = 0; u16s(p, n);
    txt_win(1); txt_line(16, 0, t, 4); txt_color(16, 0, 4, 1, TXT_GOLD); txt_win(0);
}
static void redraw(void){ if(sys_gfx_lost){ enter_gfx(); return; } SCX_REG = (UINT8)cam_x; SCY_REG = (UINT8)cam_y; txt_pal_reset(); set_bkg_palette(4, 4, &dg_pals[kind * 16]); draw_all(); }

/* ------------------------------------------------------------ moving and fighting */
static UINT8 blocked(UINT16 x, UINT16 y, UINT8 r){                 /* a box 2r wide and 4 tall at the feet */
    UINT16 l=(UINT16)(x-r), rr=(UINT16)(x+r-1), t=(UINT16)(y-3), row, bot;
    UINT8 a,b;
    /* Outside the map is solid, including unsigned coordinate underflow.
       Resolve shared rows/columns once; small feet often touch just one
       metatile. Keep the original four-corner collision rule exactly. */
    if((l|rr|t|y)>=DW*16) return 1;
    a=(UINT8)(((UINT8)(l>>1))>>3); b=(UINT8)(((UINT8)(rr>>1))>>3);
    row=(UINT16)((t&0x1F0)<<1); bot=(UINT16)((y&0x1F0)<<1);
    if(solid_mt(dmap[row+a])) return 1;
    if(a!=b && solid_mt(dmap[row+b])) return 1;
    if(row==bot) return 0;
    if(solid_mt(dmap[bot+a])) return 1;
    return a!=b && solid_mt(dmap[bot+b]);
}
static void hurt(UINT8 n, INT8 kx, INT8 ky){
    UINT8 k;
    if(inv) return;
    { UINT8 a = UPG(UP_SHELL) + UPG(SK_GUARD) / 3 + (TRICK(3) ? 1 : 0) + loot_armor(); n = n > a ? n - a : 1; n = diff_dmg(n); }
    sv.hp = sv.hp > n ? sv.hp - n : 0; inv = TRICK(5) ? 75 : 50; sfx(SFX_HURT); shake(10);
    for(k = 0; k < 10; k++){ if(!blocked(bx + kx, by + ky, 5)){ bx += kx; by += ky; } }   /* knocked back */
}
#ifdef TEST_BOSS
static UINT8 bite_power(void){ return 30; }
#else
static UINT8 bite_power(void){ return CLAMP8(tr_bite((UINT16)2 + sv.level + (sv.friends > 6 ? 6 : sv.friends) + UPG(SK_MIGHT) + 2 * UPG(UP_FANG) + (TRICK(2) ? 2 : 0) + loot_bite())); }
#endif
static void mon_spawn(UINT8 kind, UINT16 x, UINT16 y, UINT8 hp, UINT8 st, UINT16 px, UINT16 py);
static void spell_hit(Mon *m, UINT8 p){                            /* a spell hurts a monster (it never finishes the queen) */
    if(m->kind == K_QUEEN && p >= m->hp) p = m->hp - 1;
    if(p > m->hp) p = (UINT8)m->hp;
    m->hp -= p; m->flash = 12; fx_add(m->x, m->y - 18, p, 2);
    if(!m->hp){ m->alive = 0; sfx(SFX_DIE); fx_add(m->x - 8, m->y - 10, 255, m->kind); kill_pay(m); }
}
static UINT8 portal_go;
static void cast(void){
    UINT8 s = EX_SPELL & 15, i;
    if(s > 9) s = EX_SPELL &= 0x80;
    if(s == 4 && (hell || pit)){ sfx(SFX_BACK); dlg_say(0, "THE PORTAL FIZZLES HERE."); return; }
    if(!spell_pay(s)) return;
    if(s > 1 && s < 5){ if(s == 3) inv = 250; if(s == 4){ portal_set(depth); portal_go = 1; dlg_say(0, "A PORTAL OPENS! THE DOOR BRINGS YOU BACK HERE."); } return; }
    if(s < 5) sfx(SFX_FIRE); shake(s == 7 ? 24 : s == 9 ? 30 : 6);
    for(i = 0; i < NMON; i++){
        Mon *m = &mon[i]; UINT8 d;
        if(!m->alive) continue;
        d = spell_dmg(s, face, (INT16)m->x - (INT16)bx, (INT16)m->y - 6 - (INT16)by);
        if(d) spell_hit(m, d);
    }
}
/* Share the exact bite point between collision and the post-Queen prompt. */
#define BITE_X ((INT16)bx + (face == 0 ? 16 : face == 1 ? -16 : 0))
#define BITE_Y ((INT16)by + (face == 2 ? -16 : face == 3 ? 12 : 0))
static void do_bite(void){
    UINT8 i; INT16 hx = BITE_X, hy = BITE_Y - 6;
    UINT16 active=0, bit=1; /* a bite only strikes monsters alive when it began */
    for(i=0;i<NMON;i++,bit<<=1) if(mon[i].alive) active|=bit;
    for(i=0,bit=1;i<NMON;i++,bit<<=1){
        Mon *m = &mon[i]; INT16 dx, dy; UINT8 reach;
        if(!(active&bit) || !m->alive) continue;
        reach = m->kind == K_QUEEN ? 22 : 14;
        dx = (INT16)m->x - hx; dy = (INT16)m->y - 6 - hy; if(dx < 0) dx = -dx; if(dy < 0) dy = -dy;
        if(dx > reach || dy > reach) continue;
        { UINT8 p = bite_power(); if(p > m->hp) p = (UINT8)m->hp; m->hp -= p; fx_add(m->x, m->y - 18, p, 2); } sfx(SFX_HIT); stop = 3;
        m->flash = 12; m->kx = face == 0 ? 2 : face == 1 ? -2 : 0; m->ky = face == 3 ? 2 : face == 2 ? -2 : 0;
        if(!m->hp){
            m->alive = 0; sfx(m->kind == K_QUEEN ? SFX_FIRE : SFX_DIE); shake(m->kind == K_QUEEN ? 40 : 5); stop = 6;
            fx_add(m->x - 8, m->y - 10, 255, m->kind == K_QUEEN ? 0 : m->kind);
            if(m->kind == K_QUEEN){ fx_add(m->x - 12, m->y - 10, 255, 0); fx_add(m->x + 4, m->y - 11, 255, 3); fx_add(m->x - 4, m->y + 2, 255, 2); }   /* she goes up big */
            if(m->kind == K_QUEEN){ sv.gold += LUCKY(200 + sv.zone * 100); gain_xp(40 + sv.zone * 20); bst_kill(K_QUEEN, kind, depth); }
            else {
                kill_pay(m); /* pay for the defeated parent before its slot can be reused */
                if((m->kind == K_SLIME || m->kind == K_SPORE) && m->st != 9){
                    UINT8 sk=m->kind,h=2+depth; UINT16 sx=m->x,sy=m->y;
                    mon_spawn(sk,sx-10,sy,h,9,sx,sy);
                    mon_spawn(sk,sx+10,sy,h,9,sx,sy);
                }
            }
        }
    }
    { UINT8 tx = (UINT8)((UINT16)hx >> 4), ty = (UINT8)((UINT16)(hy + 6) >> 4);    /* biting a chest or a cage opens it */
      if(tx < DW && ty < DW){
          if(DM(tx, ty) == D_CHEST){ UINT16 g = 20 + depth * 10 + rndn(20); char b[32], *d; set_mt(tx, ty, D_OPEN); g = LUCKY(g); sv.gold += g + loot_clover(g); sfx(SFX_COIN);
              /* Opening a real Queen-floor chest reveals the King's records;
                 the original treasure still rolls normally. */
              if(depth == floors && !hell && !pit && !boss_clue_seen && !world_freed(sv.star)){
                  boss_clue_seen = 1; boss_evidence(sv.cores);
              }
              { char lb[40]; lb[0] = 0; if(loot_chest(depth, lb)){ dlg_say(0, lb); } else
              if(rndn(3) == 0 && sv.potions < 9){ sv.potions++; dlg_say(0, "GOLD AND A POTION! USE IT FROM START."); }
              else { d = scat(b, "THE CHEST HOLDS "); d = u16s(d, g); scat(d, " GOLD"); dlg_say(0, b); } } }
          else if(DM(tx, ty) == D_CAGE){
              UINT8 q; for(q = 0; q < NMON; q++) if(mon[q].alive && mon[q].kind == K_QUEEN) break;
              if(q < NMON) dlg_say("BOLT", "THE QUEEN IS STILL HERE!");
              else { set_mt(tx, ty, D_FREED); sv.friends++; atk = 0; sfx(SFX_FANFARE); } } } }
}
static void mon_spawn(UINT8 kind, UINT16 x, UINT16 y, UINT8 hp, UINT8 st, UINT16 px, UINT16 py){   /* a new monster in a free slot (not the queen's); (px, py): where to put it if (x, y) is in a wall */
    UINT8 i;
    if(blocked(x, y, 5)){ x = px; y = py; }
    for(i = 0; i < NMON - 1; i++) if(!mon[i].alive){
        Mon *m = &mon[i]; memset(m, 0, sizeof *m);
        m->kind = kind; m->x = x; m->y = y; m->hp = hp; m->st = st; m->alive = 1; m->flash = 8;
        fx_add(x - 8, y - 10, 255, DG_BASE_FAMILY(kind));
        return;
    }
}
static void mon_step(void){
    UINT8 i;
    for(i = 0; i < NMON; i++){
        Mon *m = &mon[i]; INT16 dx, dy; UINT8 sp, n, r;
        if(!m->alive) continue;
        if(m->flash) m->flash--;
        if(m->kx || m->ky){ if(!blocked(m->x + m->kx * 2, m->y + m->ky * 2, 5)){ m->x += m->kx * 2; m->y += m->ky * 2; } if(!m->flash || m->flash < 6){ m->kx = m->ky = 0; } continue; }
        dx = (INT16)bx - (INT16)m->x; dy = (INT16)by - (INT16)m->y;
        if(dx > 112 || dx < -112 || dy > 100 || dy < -100) continue;       /* asleep until you come near */
        r = m->kind == K_QUEEN ? 12 : 5;
        if(m->kind == K_SPIDER){                                    /* crouch, blink, then lunge */
            if(m->st == 1){ m->flash = 2 + (m->t & 2); if(!--m->t){ m->st = 2; m->t = 12; m->lx = dx > 4 ? 3 : dx < -4 ? -3 : 0; m->ly = dy > 4 ? 3 : dy < -4 ? -3 : 0; } continue; }
            if(m->st == 2){
                if(!blocked(m->x + m->lx, m->y, r)) m->x += m->lx;
                if(!blocked(m->x, m->y + m->ly, r)) m->y += m->ly;
                if(!--m->t){ m->st = 0; m->t = 80; }
                goto contact;
            }
            if(m->t) m->t--;
            else if(dx > -56 && dx < 56 && dy > -48 && dy < 48){ m->st = 1; m->t = 18; sfx(SFX_HISS); continue; }
        }
        if(m->kind == K_QUEEN && ++m->t >= 230 - (kind >= 6 ? kind - 6 : kind) * 12){        /* she calls her brood: each kind of queen calls something else, some also stamp */
            UINT8 bk = qbrood[kind], kq = kind >= 6 ? kind - 6 : kind;
            m->t = 0; sfx(SFX_HISS); shake(8);
            mon_spawn(bk, m->x - 20, m->y + 4, 3 + depth, 0, m->x, m->y + 16); mon_spawn(bk, m->x + 20, m->y + 4, 3 + depth, 0, m->x, m->y + 16);
            if(kq == 1 || kq == 3 || kq == 5) mon_spawn(bk, m->x, m->y + 22, 3 + depth, 0, m->x, m->y + 16);
            if(kq == 2 || kq == 5){ shake(14); sfx(SFX_BOOM); if(dx < 52 && dx > -52 && dy < 44 && dy > -44) hurt(2 + sv.zone, dx > 0 ? 2 : -2, dy > 0 ? 2 : -2); }   /* she stamps */
        }
        sp = m->kind == K_WASP ? 3 : m->kind == K_SLIME ? 0 : m->kind == K_QUEEN ? 1 : 1;   /* steps per 2 frames */
        if(m->kind == K_SLIME) sp = (step & 1); else if(m->kind == K_QUEEN) sp = (step & 1) ? 1 : 0; else if(m->kind == K_BEETLE) sp = (step & 3) ? 1 : 0; else if(m->kind == K_SPIDER) sp = (step & 1) ? 2 : 1;
        else if(m->kind >= K_CRAWLER && m->kind < K_QUEEN) sp = dg_extra_motion(m, &dx, &dy, step);
        for(n = 0; n < sp; n++){
            if(dx > 3 && !blocked(m->x + 1, m->y, r)) m->x++; else if(dx < -3 && !blocked(m->x - 1, m->y, r)) m->x--;
            if(dy > 3 && !blocked(m->x, m->y + 1, r)) m->y++; else if(dy < -3 && !blocked(m->x, m->y - 1, r)) m->y--;
        }
        if(!(step & 7)) m->frame ^= 1;
contact:
        { INT16 ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, reach = m->kind == K_QUEEN ? 22 : 11;
          if(ax < reach && ay < reach - 2 && !inv){ UINT8 dmg = 1 + depth / 2 + sv.zone + (m->kind == K_BEETLE || m->kind == K_GOLEM || m->kind == K_CRAB) + (m->kind == K_QUEEN) * (2 + sv.zone) + bst_dmg(m->kind, kind);
              hurt(dmg, dx > 0 ? 2 : dx < 0 ? -2 : 0, dy > 0 ? 2 : dy < 0 ? -2 : 0); } }
    }
}


/* ------------------------------------------------------------ pets, and the city pit */
/* ladybug buddies: one for every 100 player levels (up to nine; OPTIONS > LADYBUGS is how many you bring at most). They keep a place round
   you, nip the monsters near them (never the last bit of health: the kill is yours) and never get hurt. */
#define NLB BUD_MAX
static UINT16 lbx[NLB], lby[NLB]; static UINT8 lbn;                 /* where each one is (feet), and how many are out */
static const INT8 lb_ox[NLB] = { -16, 16, -26, 26, -10, 10, -34, 34, 0 }, lb_oy[NLB] = { 6, 6, 12, 12, 16, 16, 18, 18, 22 };
static UINT8 lb_count(void){ UINT8 n = 0, c = BUD_CAP(); UINT16 l = sv.level; while(l >= 100 && n < NLB){ l -= 100; n++; } return n < c ? n : c; }
static void lb_reset(void){ UINT8 i; lbn = lb_count(); for(i = 0; i < NLB; i++){ lbx[i] = bx; lby[i] = by; } }
static void lb_step(void){
    UINT8 i;
    if(!(step & 63)){ UINT8 n = lb_count(); while(lbn < n){ lbx[lbn] = bx; lby[lbn] = by; lbn++; } lbn = n; }   /* (a new one joins at once, at your feet) */
    for(i = 0; i < lbn; i++){
        INT16 dx = (INT16)bx + lb_ox[i] - (INT16)lbx[i], dy = (INT16)by + lb_oy[i] - (INT16)lby[i]; UINT8 n = (dx > 20 || dx < -20 || dy > 20 || dy < -20) ? 2 : 1;
        if(dx > 56 || dx < -56 || dy > 48 || dy < -48){ lbx[i] = bx; lby[i] = by; continue; }       /* far behind or stuck: hop to you */
        while(n--){
            if(dx > 1 && !blocked(lbx[i] + 1, lby[i], 3)){ lbx[i]++; dx--; } else if(dx < -1 && !blocked(lbx[i] - 1, lby[i], 3)){ lbx[i]--; dx++; }
            if(dy > 1 && !blocked(lbx[i], lby[i] + 1, 3)){ lby[i]++; dy--; } else if(dy < -1 && !blocked(lbx[i], lby[i] - 1, 3)){ lby[i]--; dy++; }
        }
    }
}
static UINT8 show_lady(UINT8 o){                                   /* the ladybugs, in the sprites left over (monsters and numbers came first) */
    UINT8 i;
    for(i = 0; i < lbn && o < 40; i++){
        INT16 sx = (INT16)lbx[i] - (INT16)cam_x - 4, sy = (INT16)lby[i] - (INT16)cam_y - 10;
        if(sx < -8 || sx > 160 || sy < -16 || sy > 144) continue;
        set_sprite_tile(o, MON_TILE0 + MON_T_LADY(((step >> 3) + i) & 1)); set_sprite_prop(o, 2 | 0x08);
        move_sprite(o, (UINT8)(sx + 8), (UINT8)(sy + 16)); o++;
    }
    return o;
}
static UINT8 chip(UINT16 px, UINT16 py, UINT8 p){                    /* one nip at a monster near this spot */
    UINT8 j;
    for(j = 0; j < NMON; j++){
        Mon *m = &mon[j]; INT16 dx, dy;
        if(!m->alive || m->hp < 2) continue;
        dx = (INT16)m->x - (INT16)px; dy = (INT16)m->y - (INT16)py; if(dx < 0) dx = -dx; if(dy < 0) dy = -dy;
        if(dx < 24 && dy < 20){ if(p >= m->hp) p = m->hp - 1; m->hp -= p; m->flash = 6; fx_add(m->x, m->y - 18, p, 2); return 1; }
    }
    return 0;
}
static void pets_fight(void){                                      /* your friends chip at monsters near them (they never finish one off: the kill is yours) */
    UINT8 i; UINT16 px, py;
    if(!(step & 31)) for(i = 0; i < 3; i++){ if(!pet_get(i, &px, &py)) break; chip(px, py, CLAMP8(1 + sv.level / 6)); }
    for(i = 0; i < lbn; i++) if(!((UINT8)(step + i * 3) & 31)) chip(lbx[i], lby[i], CLAMP8(1 + sv.level / 12));
}
static UINT8 pit_tick(void){                                        /* the next wave when the last one is down; DG_WIN-worthy after the last */
    UINT8 i, n;
    for(i = 0; i < NMON; i++) if(mon[i].alive) return 0;
    if(pit_wave >= 10) return 1;
    pit_wave++;
    n = 2 + pit_wave / 2; if(n > 8) n = 8;
    for(i = 0; i < n; i++){
        UINT8 k = dg_pit_kind(pit_wave, i, rndn(12)), x = (i & 1) ? 22 : 9, y = 11 + (i >> 1) * 2;
        UINT16 hp = ((k & 3) == K_BEETLE ? 8 : (k & 3) == K_WASP ? 3 : (k & 3) == K_SLIME ? 5 : 4) + pit_wave + pit_tier + sv.level / 2 + (k >= K_CRAWLER ? 4 : 0);
        mon_spawn(k, ((UINT16)x << 4) + 8, ((UINT16)y << 4) + 12, hp > 250 ? 250 : (UINT8)hp, 0, ((UINT16)16 << 4) + 8, ((UINT16)16 << 4));
    }
    sfx(SFX_HISS); shake(6); return 0;
}
/* ------------------------------------------------------------ the floors */
static int play_floor(void){                                       /* returns DG_* when this floor is left */
    UINT8 k, ox, oy, was_on = 1, cage_hint = 255, select_pending = 0, arrival = 0;
    { UINT8 i; for(i = 0; i < NFX; i++) fxs[i].t = 0; }
    fade_out(); DISPLAY_OFF; dg_make_floor(); enter_gfx(); hud_init(); music(depth == floors || pit ? MUS_BOSS : MUS_DUNGEON_K(kind)); bugspr_load(&sv.look); SHOW_BKG; SHOW_SPRITES;
    show_bug(); fade_in();
    if(depth > sv.deepest) sv.deepest = depth;
#ifdef TEST_BOSS
    { Room *r = &rooms[nrooms - 1]; bx = ((UINT16)(r->x + r->w / 2) << 4) + 8; by = ((UINT16)(r->y + r->h - 1) << 4) + 12; }
#endif
    dg_floor_intro();
    if(!pit && depth < floors){
        dungeon_arrival_caption(depth, floors); arrival = 90;
    }
    pet_reset(bx, by); lb_reset();
    for(;;){
        input_poll(); k = keys; step++;
        { INT8 vx = (k & J_LEFT) ? -1 : (k & J_RIGHT) ? 1 : 0, vy = (k & J_UP) ? -1 : (k & J_DOWN) ? 1 : 0; UINT8 sp = (k & J_B) ? (TRICK(1) ? 3 : 2) : 1, n;
          if(vx > 0) face = 0; else if(vx < 0) face = 1; else if(vy < 0) face = 2; else if(vy > 0) face = 3;
          for(n = 0; n < sp; n++){ if(vx && !blocked(bx + vx, by, 5)) bx += vx; if(vy && !blocked(bx, by + vy, 5)) by += vy; }
          if((vx || vy) && !(step & 7)) frame ^= 1; }
        if(HIT(J_A) && !(k & J_SELECT) && !atk){ atk = 12; sfx(SFX_BITE); do_bite(); }
        if(atk) atk--;
        if(inv) inv--;
        if(!(step & 127) && sv.mp < hud_mpmax(sv.level)) sv.mp++;
        mon_step(); lb_step(); pets_fight(); if(TRICK(4) && !step && sv.hp && sv.hp < hud_hpmax(sv.level)) sv.hp++;
        if(!(step & 31) && loot_auto()) dlg_say(0, "LOW! DRANK A POTION.");
        if(pit && pit_tick()) return DG_WIN;
        camera(); scroll_fill();
        ox = (UINT8)(bx >> 4); oy = (UINT8)((by - 2) >> 4);
        if(sv.potions < 9 && DM(ox, oy) == D_POTION){ set_mt(ox, oy, (rnd8() & 1) ? D_FLOOR : D_FLOOR2); sv.potions++; sfx(SFX_PICK); dlg_say(0, "A HEALTH POTION! USE IT FROM START."); }
        { UINT8 r = dg_stair_step(DM(ox, oy), &was_on); if(r){ sfx(SFX_STAIRS); return r; } }
        /* A bare Select is committed on release; pressing Select first
           in a shortcut can no longer spend MP before the second key. */
        if(HIT(J_SELECT)) select_pending = 1;
        if(select_pending){
            if((k & J_SELECT) && (k & J_A)){
                char b[24]; select_pending = 0;
                EX_SPELL = (EX_SPELL & 0x80) | spell_next(EX_SPELL & 15);
                spell_label(EX_SPELL & 15, b); dlg_say(0, b);
            } else if((k & J_SELECT) && (k & (J_DOWN | J_B))){
                select_pending = 0; dungeon_item(k & J_DOWN);
            } else if(!(k & J_SELECT)){
                select_pending = 0; cast(); if(portal_go) return DG_EXIT;
            }
        }
        if(!((UINT8)frames32() & 127) && loot_regen()) dlg_say(0, "HUNGRY? START > EAT FOOD");
        wait_vbl_done();
        shake_tick(); SCX_REG = (UINT8)cam_x + shake_x; SCY_REG = (UINT8)cam_y + shake_y;
        show_bug(); show_mons(); show_bite(); pet_push(bx, by); { UINT8 po[3]; po[0] = 2; po[1] = 3; po[2] = 15; pet_draw(po, cam_x, cam_y, 0); }
        hud_update();
        if(arrival && !--arrival && WY_REG == HUD_Y - 8) hud_pos(HUD_Y);
        if(opt.minimap && !((UINT8)frames32() & 15)) stairs_hint();
        while(stop){ stop--; wait_vbl_done(); }
#ifdef TEST_FAINT
        { static UINT16 tf; if(++tf == 400) sv.hp = 0; }
#endif
        if(!sv.hp) return DG_FAINT;
        if(depth == floors){ UINT8 q; for(q = 0; q < NMON; q++) if(mon[q].alive && mon[q].kind == K_QUEEN) break;
            if(q == NMON && mon[NMON - 1].kind == K_QUEEN && ground_at(bx, by) != D_CAGE){     /* the queen is down: has the cage been bitten open? (one look at where make_floor put it; this used to scan all 1024 tiles every frame) */
                Room *r = &rooms[nrooms - 1];
                UINT8 cx = r->x + r->w / 2, cy = r->y + 1;
                UINT8 cell = DM(cx, cy);
                if(cell == D_FREED) return DG_WIN;
                if(cell == D_CAGE){
                    UINT8 ready = !atk && !(k & J_SELECT)
                        && ((UINT16)BITE_X >> 4) == cx && ((UINT16)BITE_Y >> 4) == cy;
                    if(cage_hint != ready || WY_REG != HUD_Y - 8){
                        txt_win(1); txt_line(0, 2, ready ? "A: BITE CAGE" : "FIND AND FACE CAGE", 20);
                        txt_color(0, 2, 20, 1, TXT_GOLD); txt_win(0);
                        hud_pos(HUD_Y - 8); cage_hint = ready;
                    }
                }
            }
        }
        if(HIT(J_START)){
            UINT8 action;
            select_pending = 0; arrival = 0;
            action = dungeon_commands();
            if(action == DC_SYSTEM){
                if(sysmenu_run(redraw) == SYS_TITLE) return DG_TITLE;
                bugspr_load(&sv.look);
            } else if(action == DC_CAST){ cast(); if(portal_go) return DG_EXIT; }
            else if(action == DC_POTION || action == DC_EAT) dungeon_item(action == DC_EAT);
        }
    }
}
int dungeon_run(void) BANKED {
    int r;
    dg_trip_reset();
    kind = world_kind(world_seed(sv.star));
    floors = 3 + (sv.zone > 3 ? 3 : sv.zone);
    depth = 1; inv = 0; atk = 0; face = 3; portal_go = 0;
#ifdef TEST_DEPTH
    { static UINT8 once; if(!once){ once = 1; depth = TEST_DEPTH; } }                 /* (test builds: the first run starts deep; later runs open where the PORTAL spell says) */
#endif
    { UINT8 pf = portal_take(); if(pf && pf <= floors) depth = pf; }
#ifdef TEST_LAB
    depth = 2;
#endif
#ifdef TEST_BOSS
    depth = floors; ex.tricks = 0xFFF; sv.friends = 3;              /* (test builds: straight to the queen) */
#endif
    for(;;){
        r = play_floor();
        if(dg_travel((UINT8)r)) continue;
        break;
    }
    dg_trip_reset();
    { UINT8 i; for(i = 0; i < 40; i++) move_sprite(i, 0, 0); }
    if(r == DG_FAINT){ if(opt.diff && opt.faint && !shop_clover()) sv.gold -= sv.gold / 4; sv.hp = hud_hpmax(sv.level) / 2; if(!sv.hp) sv.hp = 1; dlg_say("BOLT", "YOU FAINTED. I DRAGGED YOU BACK TO THE SHIP. SOME GOLD FELL OUT."); }
    else if(r == DG_WIN) dungeon_won(kind);
    else if(r == DG_EXIT && !portal_go) dlg_say(0, "YOU CLIMB BACK OUT INTO THE DAYLIGHT.");
    feats_check();
    return r;
}
int dungeon_hell(UINT8 moon) BANKED {
    int r;
    kind = world_kind(world_seed(sv.star)); if(moon) kind = (kind + 6) % 12; floors = 99; depth = 1; inv = 0; atk = 0; face = 3; hell = 1 + moon;
    for(;;){ hell_set(depth, moon); r = play_floor(); if(r == DG_DOWN){ depth++; continue; } break; }
    hell = 0; { UINT8 i; for(i = 0; i < 40; i++) move_sprite(i, 0, 0); }
    if(r == DG_EXIT || r == DG_FAINT) hell_end(r, depth, moon); else hell_t = 0;
    return r;
}
int dungeon_pit(UINT8 tier) BANKED {                                 /* the city pit: returns (waves cleared << 4) | how it ended (DG_WIN: all ten, DG_EXIT: gave up, DG_FAINT) */
    int r; UINT8 w;
    kind = world_kind(world_seed(sv.star));
    floors = 2; depth = 1; inv = 0; atk = 0; face = 3; pit = 1; pit_wave = 0; pit_tier = tier;
    r = play_floor();
    pit = 0;
    { UINT8 i; for(i = 0; i < 40; i++) move_sprite(i, 0, 0); }
    w = r == DG_WIN ? pit_wave : (pit_wave ? pit_wave - 1 : 0);
    if(r == DG_FAINT){ sv.hp = hud_hpmax(sv.level) / 2; if(!sv.hp) sv.hp = 1; }
    return (int)((w << 4) | (UINT8)r);
}
