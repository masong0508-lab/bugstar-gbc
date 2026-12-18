#include <gb/gb.h>
#include "sound.h"
#include "save.h"
#include "menus.h"
#include "text.h"
#include "hud.h"
#include "dialog.h"
#include "wram.h"

/* window map columns */
#define HP_BAR_X 1      /* 6 tiles incl. caps */
#define HP_NUM_X 6      /* 4 characters: 0..9999, then 10K..65K */
#define LV_X     11     /* "LV 99" */
#define GOLD_X   1      /* up to 9 digits */
#define MP_ICON  10
#define MP_BAR_X 11     /* 6 tiles incl. caps */
#define MP_NUM_X 16     /* 4 characters */
#define BAR_W    5
#define MP_BAR_W 5
#define GOLD_MAX 999999999UL

static UINT16 l_hp, l_mp, l_lv; static UINT32 l_gold;
static UINT16 d_hp, d_mp;                            /* what the bars show: they glide to the real value (living bars) */
static UINT8 l_pulse, l_grit, l_gift, l_quirk;
static UINT16 l_hpmax;
static UINT16 ease(UINT16 d, UINT16 t){              /* an eighth of the way each frame, at least one step */
    UINT16 s;
    if(d < t){ s = (t - d) >> 3; if(!s) s = 1; return d + s; }
    if(d > t){ s = (d - t) >> 3; if(!s) s = 1; return d - s; }
    return d;
}
static void numk(char *b, UINT16 v){                 /* 4 characters: 9999, then 10K ... 65K (the level cap is 999: HP and MP reach 2000+) */
    if(v < 10000) u16s(b, v); else { char *e = u16s(b, v / 1000); *e++ = 'K'; *e = 0; }
}

/* (up to level 99 the same curve as ever; past 99 the levels give less, so a level 900 bug does not overflow anything) */
UINT16 hud_hpmax(UINT16 level){ UINT16 l = level > 99 ? 99 : level; return tr_hp(5 + 5 * l + (level > 99 ? 2 * (level - 99) : 0) + 4 * UPG(SK_GRIT)); }
UINT16 hud_mpmax(UINT16 level){ UINT16 l = level > 99 ? 99 : level; return tr_mp(2 + 3 * l + (level > 99 ? level - 99 : 0) + 8 * UPG(UP_SHIELD)); }   /* (in space the MP bar is the ship's shield) */

static UINT8 on;
void hud_pos(UINT8 y){ move_win(7, y); }
void hud_show(void){ hud_pos(HUD_Y); SHOW_WIN; on = 1; }
void hud_hide(void){ HIDE_WIN; on = 0; }
UINT8 hud_is_on(void){ return on; }

void hud_redraw(void){
    txt_win(1);
    txt_soft();                                      /* as txt_cls(), but only the cells that change are written (the box that was here leaves no blank frame) */
    txt_put(0, 0, S_HEART);
    txt_put(0, 1, S_COIN);
    txt_put(MP_ICON, 1, S_STAR);
    txt_color(MP_ICON, 1, 1, 1, TXT_GOLD);
    txt_win(0);
    d_hp = sv.hp; d_mp = sv.mp; l_pulse = 255;
    l_hp = l_mp = l_lv = 0xFFFF; l_gold = 0xFFFFFFFFUL;   /* impossible values: everything redraws once */
    hud_update();
    txt_soft_end();
}
void hud_init(void){ hud_redraw(); hud_show(); }

void hud_update(void){
    char b[12]; UINT8 hp_changed, lv_changed, max_changed, low, pulse;
    lv_changed = sv.level != l_lv;
    if(lv_changed){ d_hp = sv.hp; d_mp = sv.mp; }
    max_changed = lv_changed || l_grit != UPG(SK_GRIT) || l_gift != sv.gift || l_quirk != sv.quirk;
    if(max_changed){
        l_hpmax = hud_hpmax(sv.level);
        l_grit = UPG(SK_GRIT); l_gift = sv.gift; l_quirk = sv.quirk;
    }
    low = sv.hp < ((l_hpmax >> 2) + ((l_hpmax & 3) != 0));
    pulse = low ? (UINT8)((UINT8)frames32() >> 4) & 1 : 0;           /* low HP: the heart bar blinks red */
    hp_changed = sv.hp != l_hp || d_hp != sv.hp || max_changed;
    txt_win(1);
    if(hp_changed){
        d_hp = ease(d_hp, sv.hp);
        txt_bar(HP_BAR_X, 0, BAR_W, d_hp, l_hpmax);
        if(sv.hp != l_hp || max_changed){
            numk(b, sv.hp); txt_line(HP_NUM_X, 0, b, 4);
            txt_color(HP_NUM_X, 0, 4, 1, low ? TXT_RED : TXT_WHITE);
            l_hp = sv.hp;
        }
    }
    { UINT8 c = low ? 1 + pulse : 0;                                  /* 0 healthy, 1 low (red), 2 low (gold half of the blink) */
      if(c != l_pulse){ txt_color(0, 0, HP_BAR_X + BAR_W, 1, c == 0 ? TXT_WHITE : c == 1 ? TXT_RED : TXT_GOLD); l_pulse = c; } }
    if(lv_changed){
        char *d = scat(b, sv.level > 99 ? "L" : "LV "); u16s(d, sv.level); txt_line(LV_X, 0, b, 5);   /* "LV 99", then "L100" */
    }
    if(sv.mp != l_mp || d_mp != sv.mp || lv_changed){
        d_mp = ease(d_mp, sv.mp);
        txt_bar(MP_BAR_X, 1, MP_BAR_W, d_mp, hud_mpmax(sv.level));
        if(sv.mp != l_mp || lv_changed){ numk(b, sv.mp); txt_line(MP_NUM_X, 1, b, 4); l_mp = sv.mp; }
    }
    l_lv = sv.level;
    if(sv.gold != l_gold){
        char g[12]; UINT32 v = sv.gold > GOLD_MAX ? GOLD_MAX : sv.gold;
        u32s(g, v); txt_line(GOLD_X, 1, g, 9);
        l_gold = sv.gold;
    }
    txt_win(0);
}

void gain_xp(UINT16 n){
    char *b = WRAM_AT(WRAM_FADE + 160, char), *d; UINT16 need;   /* (not on the stack: it overflowed into cur_slot) */
    { static const UINT8 xm[3] = {1, 2, 5}; n *= xm[opt.xpm]; }               /* OPTIONS > XP SPEED: x1 / x2 / x5 */
    if(!opt.diff) n += n;                                                     /* BABY doubles */
    n = tr_xp(n);                                                             /* a CLEVER bug learns faster */
    sv.xp += n;
    while(sv.level < 999 && sv.xp >= (need = sv.level * 12)){
        sv.xp -= need; sv.level++; sv.hp = hud_hpmax(sv.level); sv.mp = hud_mpmax(sv.level);
        sfx(SFX_LEVEL); d = scat(b, "LEVEL UP! YOU ARE LEVEL "); d = u16s(d, sv.level); d = scat(d, (sv.level % 5) ? ". +1 SKILL POINT! " : ". +3 SKILL POINTS! "); scat(d, "SPEND IT IN SYSTEM > SKILLS."); dlg_say(0, b);
        if(!(sv.level % 100) && sv.level <= BUD_MAX * 100) dlg_say(0, "LV UP! A NEW LADYBUG BUDDY JOINS YOU!");   /* one every 100 levels */
    }
}

INT8 shake_x, shake_y; static UINT8 shake_t;
void shake(UINT8 n){ if(opt.shake && n > shake_t) shake_t = n; }
void shake_tick(void){
    if(shake_t){ shake_t--; shake_x = (shake_t & 1) ? 2 : -2; shake_y = (shake_t & 2) ? 1 : -1; if(shake_t < 4){ shake_x >>= 1; shake_y = 0; } }
    else shake_x = shake_y = 0;
}
