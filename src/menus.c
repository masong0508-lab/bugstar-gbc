#pragma bank 2
#include <gb/gb.h>
#include <string.h>
#include "sound.h"
#include "input.h"
#include "text.h"
#include "save.h"
#include "menus.h"
#include "sysmenu.h"

/* word-wrap s into `rows` lines of 18 columns starting at row y */
static void print_wrap(UINT8 y, UINT8 rows, const char *s){
    UINT8 r, i, n, last;
    for(r = 0; r < rows; r++){
        while(*s == ' ') s++;
        last = 0;
        for(i = 0; s[i] && i < 18; i++) if(s[i] == ' ') last = i;
        if(!s[i] || s[i] == ' ') n = i; else n = last ? last : i;
        {
            char b[19]; UINT8 k;
            for(k = 0; k < n; k++) b[k] = s[k];
            b[n] = 0; put_line(1, y + r, b, 18);
        }
        s += n;
    }
}

/* ------------------------------------------------------------ options */
enum { OP_DIFF, OP_HUNGER, OP_FAINT, OP_XP, OP_GOLD, OP_MUSIC, OP_SFX, OP_AUTO,
       OP_SHAKE, OP_MAP, OP_NUMS, OP_HINTS, OP_ARROW, OP_BUD, OP_TSPD, OP_RUNB, OP_ASV, OP_CLR, OP_RUM, OP_RUMEV, OP_RUMHUM, NOPT };
static const char *const op_name[NOPT] = { "MODE", "HUNGER", "FAINT LOSS", "XP SPEED", "GOLD",
    "MUSIC", "SOUND FX", "AUTOSAVE", "SCREEN SHAKE", "STAIRS HINT", "DMG NUMBERS", "HINTS", "GUIDE ARROW", "LADYBUGS", "TEXT SPD", "RUN WITH B", "TIMED SAVE", "COLOURS", "RUMBLE", "RUMBLE FOR", "RUMBLE HUM" };
static const char *const op_help[NOPT] = {
    "BABY: 1 DAMAGE, NO LOSSES, 2X XP", "OFF: NOBODY EVER STARVES",
    "OFF: FAINTING COSTS NOTHING", "HOW FAST YOU LEVEL UP", "HOW MUCH GOLD THINGS PAY",
    "THE CHIPTUNE TUNES", "BITES, HITS AND PICKUPS",
    "SAVES AT SHIP, DUNGEON, STATION", "THE JOLT WHEN YOU GET HURT", "WAY DOWN SHOWN IN THE HUD",
    "NUMBERS THAT FLY OFF FOES", "LINES THAT SAY WHAT A DOES", "DOOR OR SHIP DIRECTIONS", "ONE PER 100 LEVELS. SET THE MAX", "HOW FAST TEXT TYPES OUT", "HOLD B, OR TAP B TO TOGGLE", "SAVES EVERY FEW MINUTES", "PALETTE: HIGH CONTRAST HELPS",
    "MOTOR OF RUMBLE CARTS", "ALL, FIGHTS+BIG, BIG ONLY", "ENGINE AND BOOST HUM" };
static const char *const dif_n[6] = { "BABY", "EASY", "NORMAL", "HARD", "BRUTAL", "NIGHTMR" };
static const char *const mus_n[3] = { "OFF", "LOW", "FULL" };
static const char *const mul_n[3] = { "X1", "X2", "X5" };
static const char *const yn_n[2]  = { "OFF", "ON" };
static const char *const tsp_n[4] = { "SLOW", "NORMAL", "FAST", "INSTANT" };
static const char *const run_n[2] = { "HOLD", "TOGGLE" };
static const char *const asv_n[3] = { "OFF", "2 MIN", "5 MIN" };
static const char *const clr_n[4] = { "NORMAL", "CONTRAST", "GREEN", "SEPIA" };
static const char *const rum_n[6] = { "OFF", "LOW", "MEDIUM", "HIGH", "MAX", "EXTREME" };
static const char *const rev_n[3] = { "ALL", "FIGHTS", "BIG" };
static const char *const bud_n[7] = { "ALL", "NONE", "1", "2", "3", "5", "7" };
static UINT8 rum_get(UINT8 i){ return i == OP_RUM ? RUM_LVL() : i == OP_RUMEV ? RUM_EV() : RUM_HUM(); }   /* the three rumble options share opt.cam (rumble.h) */
static void rum_set(UINT8 i, UINT8 v){ if(i == OP_RUM) opt.cam = (opt.cam & ~7) | v; else if(i == OP_RUMEV) opt.cam = (opt.cam & ~0x18) | (v << 3); else opt.cam = (opt.cam & ~0x20) | (v << 5); }

static UINT8 *op_ptr(UINT8 i){
    switch(i){
        case OP_DIFF: return &opt.diff;   case OP_HUNGER: return &opt.hunger;
        case OP_FAINT: return &opt.faint; case OP_XP: return &opt.xpm;      case OP_GOLD: return &opt.goldm;
        case OP_MUSIC: return &opt.music; case OP_SFX: return &opt.sfx;
        case OP_AUTO: return &opt.autosave; case OP_SHAKE: return &opt.shake; case OP_MAP: return &opt.minimap;
        case OP_TSPD: return &opt.tspd;   case OP_RUNB: return &opt.runb;    case OP_ASV: return &opt.asv;   case OP_CLR: return &opt.clr;
        case OP_NUMS: return &opt.nums;   case OP_HINTS: return &opt.hints; default: return &opt.arrow;   /* (OP_BUD shares the arrow's byte) */
    }
}
static const char *op_val(UINT8 i){
    UINT8 v;
    if(i >= OP_RUM){ v = rum_get(i); return i == OP_RUM ? rum_n[v] : i == OP_RUMEV ? rev_n[v] : yn_n[v & 1]; }
    if(i == OP_BUD) return bud_n[BUD_CODE() > 6 ? 0 : BUD_CODE()];
    v = *op_ptr(i);
    switch(i){
        case OP_DIFF: return dif_n[v];
        case OP_MUSIC: return mus_n[v];
        case OP_TSPD: return tsp_n[v & 3];
        case OP_RUNB: return run_n[v & 1];
        case OP_ASV: return asv_n[v > 2 ? 0 : v];
        case OP_CLR: return clr_n[v > 3 ? 0 : v];
        case OP_XP: case OP_GOLD: return mul_n[v];
        default: return yn_n[v & 1];
    }
}
static UINT8 op_max(UINT8 i){            /* number of values */
    if(i >= OP_RUM) return i == OP_RUM ? 6 : i == OP_RUMEV ? 3 : 2;
    if(i == OP_BUD) return 7;
    if(i == OP_TSPD) return 4;
    if(i == OP_ASV) return 3;
    if(i == OP_CLR) return 4;
    return i == OP_DIFF ? 6 : (i == OP_MUSIC || i == OP_XP || i == OP_GOLD) ? 3 : 2;
}

#define OP_ROWS 10                       /* list rows 2..11 */
void ui_tick(UINT8 x, UINT8 y, UINT8 f, UINT8 hx, UINT8 hw, UINT8 hy, UINT8 win) BANKED {   /* a pulsing arrow and a twinkling gold header */
    if(win) txt_win(1);
    UI_BLINK(x, y, f);
    if(!(f & 31)) txt_color(hx, hy, hw, 1, (f & 32) ? TXT_WHITE : TXT_GOLD);
    if(win) txt_win(0);
}
static const char *const item[SM_COUNT] = { "RESUME", "STATUS", "SAVE", "OPTIONS", "MY BUG", "SKILLS", "EXTRAS", "FEATS", "GUIDE", "TO TITLE" };

void sm_slide(UINT8 from, UINT8 to) BANKED{   /* Open and close in at most eight frames. */
    UINT8 x = from;
    while(x != to){
        if(x > to) x = (x - to > 16) ? x - 16 : to; else x = (to - x > 16) ? x + 16 : to;
        move_win(x, SM_WY);
        wait_vbl_done();
    }
}

void sm_draw(UINT8 sel) BANKED{
    UINT8 i;
    txt_win(1);
    txt_line(1, SM_ROW(3) + 1, "MANAGE", SM_W - 2);
    txt_line(1, SM_ROW(8) + 1, "LEAVE", SM_W - 2);
    txt_color(1, SM_ROW(3) + 1, SM_W - 2, 1, TXT_GREY);
    txt_color(1, SM_ROW(8) + 1, SM_W - 2, 1, TXT_GREY);
    for(i = 0; i < SM_COUNT; i++){
        txt_line(1, SM_ROW(i), i == sel ? S_CURSOR : " ", 1);
        txt_line(2, SM_ROW(i), item[sm_order[i]], SM_W - 3);
    }
    sm_hint(sm_order[sel]);
    txt_win(0);
}

void sm_select(UINT8 old, UINT8 sel) BANKED{
    txt_win(1);
    txt_line(1, SM_ROW(old), " ", 1);
    txt_line(1, SM_ROW(sel), S_CURSOR, 1);
    sm_hint(sm_order[sel]);
    txt_win(0);
}

void sm_frame(void) BANKED{                               /* the box, the title and the help line: drawn as a redraw, so only changes reach the screen */
    txt_win(1); txt_soft(); txt_box(0, 0, SM_W, SM_H);
    txt_color(0, 0, SM_W, SM_H, TXT_WHITE);
    txt_line(1, 1, "SYSTEM", SM_W - 2); txt_color(1, 1, SM_W - 2, 1, TXT_GOLD);
    txt_line(1, SM_H - 2, "B: BACK", SM_W - 2); txt_color(1, SM_H - 2, SM_W - 2, 1, TXT_GREY);
    txt_soft_end(); txt_win(0);
}
void options_screen(void) BANKED {
    UINT8 sel = 0, top = 0, dirty = 1, i, f = 0;
    for(;;){
        if(dirty){
            dirty = 0;
            txt_soft();                                                  /* the whole page is described again; only what changed reaches video memory */
            txt_box(0, 1, 20, 12); txt_box(0, 13, 20, 4);
            put_line(7, 0, "OPTIONS", 7); txt_color(7, 0, 7, 1, (f & 32) ? TXT_WHITE : TXT_GOLD);
            put_line(2, 17, "< > CHANGE B:BACK", 17); txt_color(2, 17, 18, 1, TXT_GREY);
            for(i = 0; i < OP_ROWS; i++){
                UINT8 o = top + i; char b[20]; UINT8 nl, vl; const char *v;
                if(o >= NOPT) break;
                v = op_val(o); nl = (UINT8)strlen(op_name[o]); vl = (UINT8)strlen(v);
                memset(b, ' ', 18); b[18] = 0;
                b[0] = (o == sel) ? T_CURSOR : ' ';
                memcpy(b + 1, op_name[o], nl); memcpy(b + 17 - vl, v, vl);
                put_line(1, 2 + i, b, 18);
                txt_color(1, 2 + i, 18, 1, o == sel ? TXT_GOLD : TXT_WHITE);
                txt_color(18 - vl, 2 + i, vl, 1, TXT_GOLD);
            }
            put_line(18, 2, top > 0 ? S_ARROW_UP : " ", 1); put_line(18, 11, top + OP_ROWS < NOPT ? S_ARROW_DN : " ", 1);
            print_wrap(14, 2, op_help[sel]); txt_color(1, 14, 18, 2, TXT_GREY);
        }
        wait_vbl_done(); input_poll();
        f++; if(!(f & 31)){ txt_color(7, 0, 7, 1, (f & 32) ? TXT_WHITE : TXT_GOLD); }
        if(!(f & 15)) put_line(1, 2 + sel - top, (f & 16) ? S_CURSOR : ">", 1);                         /* the arrow pulses */
        if(HITR(J_UP))   { sel = sel ? sel - 1 : NOPT - 1; dirty = 1; sfx(SFX_MOVE); }
        if(HITR(J_DOWN)) { sel = (sel + 1) % NOPT; dirty = 1; sfx(SFX_MOVE); }
        if(sel < top) top = sel;
        if(sel >= top + OP_ROWS) top = sel - OP_ROWS + 1;
        if(HITR(J_LEFT) || HITR(J_RIGHT)){
            UINT8 n = op_max(sel);
            if(sel >= OP_RUM){ UINT8 v = rum_get(sel); rum_set(sel, HITR(J_RIGHT) ? (v + 1) % n : (v + n - 1) % n); rumble(RP_TEST); }   /* (a test buzz when you change it) */
            else if(sel == OP_ARROW) opt.arrow ^= 1;                                          /* (bit 0 only: the ladybug cap sits above it) */
            else if(sel == OP_BUD){ UINT8 v = BUD_CODE(); v = HITR(J_RIGHT) ? (v + 1) % n : (v + n - 1) % n; opt.arrow = (opt.arrow & 1) | (v << 1); }
            else { UINT8 *p = op_ptr(sel); *p = HITR(J_RIGHT) ? (*p + 1) % n : (*p + n - 1) % n; if(sel == OP_CLR) txt_pal_reset(); }     /* (the new colours show at once) */
            sfx(SFX_MOVE);
            dirty = 1;
        }
        if(HIT(J_B) || HIT(J_START)){ settings_save(); sfx(SFX_BACK); return; }
    }
}

/* ------------------------------------------------------------ old saves (version 6) */
void wiped_screen(UINT8 mask) BANKED {
    UINT8 i; char b[20], *d;
    txt_pal_reset();
    txt_cls(); txt_box(0, 2, 20, 13);
    put_line(3, 3, "OLD SAVES ERASED", 16); txt_color(3, 3, 16, 1, TXT_GOLD);
    put_line(2, 5, "THIS VERSION HAS", 17); put_line(2, 6, "NEW WORLDS AND", 17); put_line(2, 7, "TRAITS. OLDER", 17); put_line(2, 8, "SAVES CANNOT BE", 17); put_line(2, 9, "KEPT.", 17);
    d = scat(b, "CLEARED: SLOT ");
    for(i = 0; i < NSLOT; i++) if(mask & (1 << i)){ *d++ = '1' + i; *d++ = ' '; }
    *d = 0; put_line(2, 11, b, 17); txt_color(2, 11, 17, 1, TXT_GREY);
    put_line(2, 13, "A: NEW GAME", 17); txt_color(2, 13, 17, 1, TXT_WHITE);
    for(;;){ wait_vbl_done(); input_poll(); if(HIT(J_A) || HIT(J_START) || HIT(J_B)){ sfx(SFX_OK); break; } }
    txt_cls();
}

/* ------------------------------------------------------------ slot picker */
static UINT8 confirm(const char *l1){
    put_line(1, 15, l1, 18); put_line(1, 16, "A: YES   B: NO", 18);
    for(;;){
        wait_vbl_done(); input_poll();
        if(HIT(J_A)) { put_line(1, 15, "", 18); put_line(1, 16, "", 18); return 1; }
        if(HIT(J_B)) { put_line(1, 15, "", 18); put_line(1, 16, "", 18); return 0; }
    }
}
int slot_picker(UINT8 mode) BANKED {
    UINT8 sel = (mode == 0 && first_good_slot() != 255) ? first_good_slot() : 0, dirty = 1, i;
    Save t; UINT8 good[NSLOT];
    for(;;){
        if(dirty){
            dirty = 0;
            txt_soft();
            put_line(5, 0, mode ? "NEW GAME" : "LOAD GAME", 10); txt_color(5, 0, 10, 1, TXT_GOLD);
            put_line(1, 1, "PICK A SAVE SLOT", 18);
            for(i = 0; i < NSLOT; i++){                          /* a framed card per slot; the chosen one is gold */
                char b[32], *d; UINT8 y = 3 + i * 4;
                good[i] = slot_peek(i, &t);
                txt_box(0, y, 20, 4);
                d = b; *d++ = (i == sel) ? T_CURSOR : ' '; *d++ = '1' + i; *d++ = ' ';
                if(good[i]){ d = scat(d, t.name); d = scat(d, " LV "); u16s(d, t.level); }
                else scat(d, "EMPTY");
                put_line(1, y + 1, b, 18);
                d = b; *d++ = ' '; *d++ = ' ';
                if(good[i]){ d = fmt_time(d, t.secs); d = scat(d, " "); d = u16s(d, t.cores); scat(d, "/8 CORES"); } else *d = 0;
                put_line(1, y + 2, b, 18);
                txt_color(1, y + 1, 18, 2, i == sel ? TXT_GOLD : TXT_WHITE);
            }
            put_line(1, 15, "A:OK  B:BACK", 18); txt_color(1, 15, 18, 2, TXT_GREY);
            put_line(1, 16, good[sel] ? "START: ERASE" : "", 18);
        }
        wait_vbl_done(); input_poll();
        if(HITR(J_UP))   { sel = sel ? sel - 1 : NSLOT - 1; dirty = 1; sfx(SFX_MOVE); }
        if(HITR(J_DOWN)) { sel = (sel + 1) % NSLOT; dirty = 1; sfx(SFX_MOVE); }
        if(HIT(J_B)){ sfx(SFX_BACK); return -1; }
        if(HIT(J_START) && good[sel]){
            char b[20], *d = b; d = scat(d, "ERASE SLOT "); *d++ = '1' + sel; *d++ = '?'; *d = 0;
            if(confirm(b)) slot_erase(sel);
            dirty = 1;
            continue;                        /* the A that confirmed must not also pick the slot */
        }
        if(HIT(J_A)){
            if(mode == 0){ if(good[sel]) return sel; }
            else if(!good[sel]) return sel;
            else {
                char b[20], *d = b; d = scat(d, "OVERWRITE SLOT "); *d++ = '1' + sel; *d++ = '?'; *d = 0;
                if(confirm(b)) return sel;
            }
        }
    }
}
