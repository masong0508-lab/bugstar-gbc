/* Actual inventory and menu logic, with the GBC's packed structs and SRAM banks. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <gb/gb.h>
#include "loot.c"

Save sv;
Opts opt;
UINT8 cur_slot, LCDC_REG, stub_win, keys, keys_old, keys_rep;
static UINT8 ram[NSLOT][8192], actions[4], tick;
static char rows[18][19];
static UINT8 colors[18][18];
static unsigned discounts, hp_calls, mp_calls, writes;
void sram_read_at(UINT8 bank,UINT16 off,void *dst,UINT16 n){
    assert(bank<NSLOT && off==SQ_OFF && n==26);
    memcpy(dst,ram[bank]+off,n);
}
void sram_write_at(UINT8 bank,UINT16 off,const void *src,UINT16 n){
    assert(bank<NSLOT && off==SQ_OFF && n==26);
    memcpy(ram[bank]+off,src,n); writes++;
}
UINT16 hud_hpmax(UINT16 lv){(void)lv;hp_calls++;return 100;}
UINT16 hud_mpmax(UINT16 lv){(void)lv;mp_calls++;return 40;}
UINT8 fame_disc(void){discounts++;return 16;}
UINT32 frames32(void){return 123;}
void wait_vbl_done(void){}
void input_poll(void){assert(tick<sizeof actions);keys_old=keys;keys=keys_rep=actions[tick++];}
void move_win(UINT8 x,UINT8 y){(void)x;(void)y;}
void sfx(UINT8 n){(void)n;}
void txt_win(UINT8 w){(void)w;}
void txt_soft(void){}
void txt_soft_end(void){}
void txt_box(UINT8 x,UINT8 y,UINT8 w,UINT8 h){(void)x;(void)y;(void)w;(void)h;}
void txt_line(UINT8 x,UINT8 y,const char *s,UINT8 w){
    assert(x==1 && y<18 && w==18);
    snprintf(rows[y],19,"%-18.18s",s);
}
void txt_color(UINT8 x,UINT8 y,UINT8 w,UINT8 h,UINT8 p){
    assert(x>=1 && x+w<=19 && y<18 && h==1);
    memset(&colors[y][x-1],p,w);
}
static void menu(UINT8 mode,UINT8 a,UINT8 b2){
    actions[0]=a;actions[1]=b2;actions[2]=J_B;tick=keys=0;loot_run(mode);
}
int main(void){
    char msg[28];
    assert(sizeof(Bag)==26);
    cur_slot=0;sv.seed=777;sv.hp=100;sv.mp=0;
    assert(give(L_MANA) && give(W0));hg=150;
    cur_slot=1; /* Same world seed. The first action must read the new bank. */
    writes=0;assert(!loot_quaff(msg) && !writes && sv.mp==0);
    assert(!have(W0) && !hg);
    cur_slot=0;assert(loot_quaff(msg) && sv.mp==20 && have(W0));
    cur_slot=1;sv.seed=888;assert(give(L_NECTAR));
    assert(use(L_NECTAR,msg) && sv.mp==30 && !have(L_NECTAR));
    assert(give(L_NECTAR));sv.mp=40;
    assert(!use(L_NECTAR,msg) && have(L_NECTAR));
    sv.rsv2[0]=2;sv.mp=40;
    assert(!loot_quaff(msg) && sv.rsv2[0]==2);
    assert(give(L_MANA));sv.mp=2;assert(loot_quaff(msg) && sv.mp==40 && have(L_MPOT)==1 && have(L_MANA));
    sv.mp=21;assert(loot_quaff(msg) && sv.mp==40 && have(L_MPOT)==1 && !have(L_MANA));
    sv.mp=17;menu(0,J_DOWN,J_A);assert(!have(L_MPOT) && sv.mp==40);
    sv.hp=80;assert(loot_eat(msg) && sv.hp==100 && !have(L_NECTAR));
    sv.gift=6;sv.hp=1;sv.potions=2;hp_calls=mp_calls=0;
    assert(loot_auto() && sv.hp==63 && sv.potions==1);
    assert(hp_calls==1 && !mp_calls);
    sv.hp=100;assert(!use(L_POTION,msg) && sv.potions==1);
    sv.potions=0;sv.seed=999;sv.gold=0;ensure();
    menu(3,J_B,0);
    assert(strstr(rows[5],"240") && colors[5][17]==TXT_RED);
    assert(strstr(rows[7],"120") && colors[7][17]==TXT_RED);
    assert(give(L_GEAR));*slot(L_GEAR)=99;bag_save();
    discounts=writes=0;menu(2,J_SELECT,J_B);
    assert(!have(L_GEAR) && sv.gold==99*243 && writes==1);
    assert(discounts==1);
    puts("One fame lookup for a 99-item station sale and both redraws PASS");
    *slot(L_GEAR)=99;sv.gold=0;menu(2,J_SELECT,J_LEFT);
    assert(have(L_GEAR)==99 && !sv.gold && strstr(rows[4],"243"));
    menu(2,J_A,J_B);assert(have(L_GEAR)==98 && sv.gold==243);
    sv.gold=0xffffffffUL;menu(2,J_A,J_B);
    assert(sv.gold==0xffffffffUL && have(L_GEAR)==98 && strstr(rows[14],"GOLD LIMIT"));
    assert(strstr(rows[1],"4294967295"));
    for(UINT8 item=0;item<12;item++)assert(give(item));
    menu(0,J_RIGHT,J_B);assert(strstr(rows[13],"ARMOR: HITS -3"));
    menu(0,J_RIGHT,J_LEFT);assert(strstr(rows[13],"WEAPON: BITE +3"));
    cur_slot=0;sv.seed=777;ensure();assert(have(W0) && !have(L_MANA) && !have(L_GEAR));
    puts("Slot isolation, healing, full-price labels, sales and undo PASS");
}
