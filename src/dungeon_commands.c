/* Low-frequency pause UI lives outside the hot dungeon and fixed ROM banks. */
#pragma bank 113
#include "dungeon_commands.h"
#include "dialog.h"
#include "loot.h"
#include "menus.h"
#include "hud.h"
#include "input.h"
#include "save.h"
#include "sound.h"
#include "spell.h"
#include "text.h"

UINT8 dungeon_commands(void) BANKED {
    static const char *const rows[DC_COUNT] =
        { "RESUME", "CHOOSE SPELL", "CAST SPELL", "DRINK POTION", "EAT FOOD", "SYSTEM MENU" };
    UINT8 sel = 0, i, sp = LCDC_REG & LCDCF_OBJON, dirty = 1;
    char label[24];
    HIDE_SPRITES;
    move_win(7, 40);
    for(;;){
        if(dirty){
            dirty = 0;
            spell_label((EX_SPELL & 15) <= 9 ? EX_SPELL & 15 : 0, label);
            txt_win(1); txt_soft();
            txt_box(0, 0, 20, 13);
            txt_line(1, 1, "DUNGEON COMMANDS", 18);
            txt_color(1, 1, 18, 1, TXT_GOLD);
            txt_line(1, 3, label, 18);
            txt_color(1, 3, 18, 1, TXT_GOLD);
            for(i = 0; i < DC_COUNT; i++){
                txt_line(1, 5 + i, i == sel ? S_CURSOR : " ", 1);
                txt_line(2, 5 + i, rows[i], 17);
                txt_color(1, 5 + i, 18, 1, i == sel ? TXT_GOLD : TXT_WHITE);
            }
            txt_line(1, 11, sel == DC_SPELL ? "A: NEXT  B: BACK" : "A: USE   B: BACK", 18);
            txt_color(1, 11, 18, 1, TXT_GREY);
            txt_soft_end(); txt_win(0);
        }
        wait_vbl_done(); input_poll();
        if(HIT(J_B) || HIT(J_START)){ sel = DC_RESUME; break; }
        if(HITR(J_UP)){ sel = sel ? sel - 1 : DC_COUNT - 1; dirty = 1; sfx(SFX_MOVE); }
        else if(HITR(J_DOWN)){ sel++; if(sel == DC_COUNT) sel = 0; dirty = 1; sfx(SFX_MOVE); }
        if(HIT(J_A)){
            if(sel != DC_SPELL) break;
            EX_SPELL = (EX_SPELL & 0x80) | spell_next(EX_SPELL & 15);
            dirty = 1; sfx(SFX_MOVE);
        }
    }
    if(sp) SHOW_SPRITES;
    hud_redraw(); hud_pos(HUD_Y);
    return sel;
}


void dungeon_item(UINT8 eat) BANKED {
    char msg[28]; msg[0] = 0;
    if(eat) loot_eat(msg); else loot_quaff(msg);
    dlg_say(0, msg);
}

void dungeon_arrival_caption(UINT8 depth, UINT8 floors) BANKED {
    char caption[20], *d = u16s(scat(caption, "FLOOR B"), depth);
    u16s(scat(d, "/"), floors);
    txt_win(1); txt_line(0, 2, caption, 20); txt_color(0, 2, 20, 1, TXT_GREY); txt_win(0);
    hud_pos(HUD_Y - 8);
}
