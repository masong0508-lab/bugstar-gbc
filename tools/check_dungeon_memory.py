#!/usr/bin/env python3
"""Run production dungeon generation, travel, bites and floor rewards with real bank separation.

The fixture catches cross-bank copies, two chests being conflated, revived split
parents, repeated floor rewards, lost potion variants, and stale expedition state.
Only graphics/audio and unrelated reward services are replaced; control flow,
generation, cache, combat, potion pickup and floor rewards come from the game.
"""
from pathlib import Path
import os
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
gen = (ROOT / "src/dungeon_gen.c").read_text()
dungeon = (ROOT / "src/dungeon.c").read_text()
spell = (ROOT / "src/spell.c").read_text()
save = (ROOT / "src/save.c").read_text()


def function(source, marker):
    match = re.search(re.escape(marker) + r"[^;{}]*\{", source)
    assert match, marker
    end = source.index("{", match.start()) + 1
    level = 1
    while level:
        level += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[match.start():end]


def statement(source, marker):
    start = source.index(marker)
    end = source.index("{", start) + 1
    level = 1
    while level:
        level += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


def plain(source):
    return re.sub(r"(?m)^#(?:include|pragma)[^\n]*\n", "", source)


prefix = r"""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t UINT8;
typedef uint16_t UINT16;
typedef uint32_t UINT32;
typedef int8_t INT8;
typedef int16_t INT16;
#define BANKED
#define DW 32
#define NROOM 8
#define NMON 10
#define WRAM_DMAP 0xD820
#define WRAM_TXT 0xDE20
#define WRAM_DG_CACHE 0xD400
#define WB_DG_CACHE 3
#define DG_BASE_FAMILY(k) ((k)&3)
#define LUCKY(x) (x)
enum {D_FLOOR,D_FLOOR2,D_WALL,D_FACE,D_DOWN,D_UP,D_CHEST,D_OPEN,D_CAGE,D_FREED,D_POTION,D_SHORT,D_SHUP,DG_NMT};
enum {K_SPIDER,K_BEETLE,K_WASP,K_SLIME,K_CRAWLER,K_GOLEM,K_MOTH,K_SPORE,K_SHADE,K_STINGER,K_CRAB,K_REAPER,K_QUEEN};
enum {DG_EXIT=1,DG_DOWN,DG_FAINT,DG_WIN,DG_TITLE,DG_UP,DG_DOWN2,DG_UP2};
enum {SFX_HIT,SFX_FIRE,SFX_DIE,SFX_COIN,SFX_FANFARE,SFX_PICK};
enum {BN_BEAST,BN_QUEEN,BN_ATTACK};
typedef struct {UINT16 x,y;UINT8 kind,hp,cool,flash,frame,alive;INT8 kx,ky;UINT8 st,t;INT8 lx,ly;} Mon;
typedef struct {UINT8 x,y,w,h;} Room;
static Room rooms[NROOM];
static Mon mon[NMON];
static UINT8 nrooms,depth,floors,kind,hell,pit,evt,lab,dn_x,dn_y;
static UINT16 bx,by,rng;
static UINT8 face,stop,atk,spell_byte;
UINT8 dg_clue_seen;
#define boss_clue_seen dg_clue_seen
extern UINT8 dg_revisit;
static struct {
    UINT32 seed,gold,xp;
    UINT16 level,hp,mp;
    UINT8 zone,star,cores,potions,friends,freed[8];
} sv;
static UINT8 banks[8][4096], bank=1;
static unsigned bank_switches;
static void wram_bank(UINT8 n){if(n<1||n>7)abort();bank=n;bank_switches++;}
#define WRAM_AT(addr,type) ((type *)(banks[bank]+((addr)-0xD000)))
#define dmap WRAM_AT(WRAM_DMAP,UINT8)
#define DM(x,y) dmap[((y)&31)*DW+((x)&31)]
#define EX_SPELL spell_byte
static const UINT8 solid_tab[DG_NMT]={0,0,1,1,0,0,1,1,1,1,0,0,0};
#define solid_mt(t) solid_tab[t]
static unsigned loot_rolls,clues,paid,parents,children,queen_kills,dialogues,queen_banners;
static char last_caption[110];
static UINT8 bite_power(void){return 30;}
static UINT8 hell_hp(UINT8 hp){return hp;}
static UINT8 bst_hp(UINT8 hp,UINT8 k,UINT8 w){(void)k;(void)w;return hp;}
static UINT16 hud_hpmax(UINT16 lv){(void)lv;return 100;}
static UINT16 hud_mpmax(UINT16 lv){(void)lv;return 50;}
static UINT16 loot_clover(UINT16 n){(void)n;return 0;}
static UINT8 loot_chest(UINT8 d,char *b){(void)d;loot_rolls++;strcpy(b,"LOOT");return 1;}
static void boss_evidence(UINT8 c){(void)c;clues++;}
static void gain_xp(UINT16 n){sv.xp+=n;}
static void bst_kill(UINT8 k,UINT8 w,UINT8 d){(void)w;(void)d;if(k==K_QUEEN)queen_kills++;}
static void kill_pay(Mon *m){paid++;if(m->st==9)children++;else parents++;}
static void ev_name(UINT8 e,char *b){(void)e;strcpy(b,"FLOOR EVENT");}
static void dlg_say(const char *a,const char *b){(void)a;if(strlen(b)>=110)abort();if(!strncmp(b,"FLOOR B",7))strcpy(last_caption,b);dialogues++;}
static void banner(UINT8 n){if(n==BN_QUEEN)queen_banners++;}
static void fx_add(UINT16 x,UINT16 y,UINT8 n,UINT8 p){(void)x;(void)y;(void)n;(void)p;}
static void sfx(UINT8 n){(void)n;}
static void shake(UINT8 n){(void)n;}
static void set_mt(UINT8 x,UINT8 y,UINT8 t){DM(x,y)=t;}
static char *scat(char *b,const char *s){strcpy(b,s);return b+strlen(s);}
static char *u16s(char *b,UINT16 n){sprintf(b,"%u",n);return b+strlen(b);}
void dg_trip_reset(void);
void dg_floor_left(void);
UINT8 dg_travel(UINT8 result);
UINT8 dg_stair_step(UINT8 tile,UINT8 *was_on);
void dg_floor_intro(void);
static void check(int ok,const char *expr,int line){
    if(!ok){fprintf(stderr,"Dungeon memory line %d, seed %lu B%u bank %u: %s\n",line,(unsigned long)sv.seed,depth,bank,expr);exit(1);}
}
#define CHECK(x) check(!!(x),#x,__LINE__)
"""

cases = r"""
static void canaries(void){
    CHECK(bank==1);
    for(unsigned b=0;b<8;b++)for(unsigned a=0;a<4096;a++){
        if(b==1&&((a>=0x820&&a<0xC20)||a>=0xE20))continue;
        if(b==3&&a>=0x400&&a<0xDD8)continue;
        CHECK(banks[b][a]==0xA7);
    }
}
static void fresh(void){
    memset(&sv,0,sizeof sv);sv.seed=0x2468ACE1u;sv.zone=3;sv.level=12;sv.hp=100;sv.mp=50;
    depth=1;floors=6;kind=0;hell=pit=0;spell_byte=0;face=stop=atk=0;
    loot_rolls=clues=paid=parents=children=queen_kills=dialogues=queen_banners=0;last_caption[0]=0;
    dg_trip_reset();CHECK(bank==1&&!dg_revisit&&!boss_clue_seen);
}
static void make(void){dg_make_floor();CHECK(bank==1);}
static void travel(UINT8 r){CHECK(dg_travel(r));CHECK(bank==1);make();}
static unsigned find_tiles(UINT8 t,UINT16 *out){
    unsigned n=0;for(UINT16 i=0;i<1024;i++)if(dmap[i]==t){if(n<16)out[n]=i;n++;}return n;
}
static void bite_at(UINT16 cell){
    bx=((cell&31)<<4)-8;by=((cell>>5)<<4)+8;face=0;do_bite();CHECK(bank==1);
}
static void two_chests(void){
    UINT16 a=0,b=0;UINT32 before;UINT16 saved_rng;
    fresh();depth=6;
    for(UINT32 seed=1;seed<4096&&!b;seed++){
        sv.seed=seed;dg_trip_reset();make();Room *r=&rooms[1];
        for(UINT8 y=r->y;y<r->y+r->h;y++)for(UINT8 x=r->x;x<r->x+r->w;x++)
            if(DM(x,y)==D_CHEST){if(!a)a=y*32+x;else b=y*32+x;}
        if(!b)a=0;
    }
    CHECK(a&&b&&a!=b);memset(mon,0,sizeof mon);
    before=sv.gold;bite_at(a);CHECK(sv.gold>before&&loot_rolls==1&&clues==1&&boss_clue_seen);
    before=sv.gold;saved_rng=rng;travel(DG_UP);CHECK(depth==5&&!dg_revisit);travel(DG_DOWN);
    CHECK(depth==6&&dg_revisit&&dmap[a]==D_OPEN&&dmap[b]==D_CHEST);
    CHECK(rng==saved_rng&&boss_clue_seen&&clues==1);
    bite_at(a);CHECK(sv.gold==before&&loot_rolls==1);
    bite_at(b);CHECK(sv.gold>before&&loot_rolls==2&&clues==1);
    before=sv.gold;travel(DG_UP);travel(DG_DOWN);bite_at(a);bite_at(b);
    CHECK(sv.gold==before&&loot_rolls==2&&dmap[a]==D_OPEN&&dmap[b]==D_OPEN);
    canaries();puts("Independent same-room chests, gold/loot and one-time queen clue PASS");
}
static void potions(void){
    UINT16 p[16];fresh();depth=2;
    for(UINT32 seed=1;seed<4096;seed++){sv.seed=seed;dg_trip_reset();make();if(find_tiles(D_POTION,p)>=2)break;}
    CHECK(find_tiles(D_POTION,p)>=2);sv.potions=9;rng=1;
    pickup(p[0]&31,p[0]>>5);CHECK(dmap[p[0]]==D_POTION&&sv.potions==9&&rng==1);
    travel(DG_DOWN);travel(DG_UP);CHECK(dmap[p[0]]==D_POTION);
    sv.potions=7;rng=1;pickup(p[0]&31,p[0]>>5);CHECK(dmap[p[0]]==D_FLOOR&&sv.potions==8);
    rng=2;pickup(p[1]&31,p[1]>>5);CHECK(dmap[p[1]]==D_FLOOR2&&sv.potions==9);
    travel(DG_DOWN);travel(DG_UP);
    CHECK(dmap[p[0]]==D_FLOOR&&dmap[p[1]]==D_FLOOR2&&sv.potions==9);
    canaries();puts("Full-bag retention and both consumed-potion floor variants PASS");
}
static void split_children(void){
    for(UINT8 species=K_SLIME;species<=K_SPORE;species+=K_SPORE-K_SLIME){
        Mon expected[NMON];fresh();depth=3;make();UINT16 x=mon[0].x,y=mon[0].y;
        memset(mon,0,sizeof mon);mon[0]=(Mon){.x=x,.y=y,.kind=species,.hp=5,.alive=1};
        bx=x-16;by=y;face=0;do_bite();CHECK(paid==1&&parents==1&&children==0);
        CHECK(mon[0].alive&&mon[0].st==9&&mon[0].kind==species);
        memcpy(expected,mon,sizeof mon);travel(DG_DOWN);travel(DG_UP);
        CHECK(!memcmp(expected,mon,sizeof mon)&&paid==1);
        bx=x-16;by=y;face=0;do_bite();CHECK(paid==3&&parents==1&&children==2);
        travel(DG_DOWN);travel(DG_UP);do_bite();CHECK(paid==3);
    }
    canaries();puts("Slime/spore children retain reused slots, HP and one-time parent rewards PASS");
}
static void six_floors(void){
    UINT8 maps[6][1024],clue[6];Mon actors[6][NMON];UINT16 rolls[6];
    fresh();make();
    for(UINT8 d=1;d<=6;d++){
        CHECK(depth==d&&!dg_revisit);
        UINT16 tiles[16];if(find_tiles(D_CHEST,tiles))dmap[tiles[0]]=D_OPEN;
        if(find_tiles(D_POTION,tiles))dmap[tiles[0]]=d&1?D_FLOOR:D_FLOOR2;
        for(UINT8 i=0;i<NMON;i++){
            mon[i].hp=10+d+i;mon[i].alive=(i+d)%3!=0;mon[i].st=i%2?9:1;
            mon[i].cool=3+d;mon[i].flash=d;mon[i].frame=i&1;mon[i].kx=-2;mon[i].ky=2;
            mon[i].t=111+d;mon[i].lx=-3;mon[i].ly=4;
        }
        clue[d-1]=boss_clue_seen=d&1;rolls[d-1]=rng=1000+d;
        memcpy(maps[d-1],dmap,1024);memcpy(actors[d-1],mon,sizeof mon);
        if(d<6)travel(DG_DOWN);else dg_floor_left();
    }
    for(UINT8 d=6;d>=1;d--){
        if(d<6)travel(DG_UP);else make();
        CHECK(depth==d&&dg_revisit&&bank==1);
        CHECK(!memcmp(maps[d-1],dmap,1024)&&!memcmp(actors[d-1],mon,sizeof mon));
        CHECK(rng==rolls[d-1]&&boss_clue_seen==clue[d-1]);
        if(d<6){CHECK(DM(bx>>4,(by-2)>>4)==D_DOWN);CHECK(!blocked(bx,by,5));}
    }
    for(UINT8 d=2;d<=6;d++){travel(DG_DOWN);CHECK(!memcmp(maps[d-1],dmap,1024));}
    canaries();puts("All six complete floor records, actor fields, RNG and safe ascending arrivals PASS");
}
static void one_time_events(void){
    static const UINT8 events[]={4,8,9,10,11,12};
    for(UINT8 i=0;i<6;i++){
        fresh();depth=2;make();evt=events[i];sv.hp=10;sv.mp=5;sv.potions=2;sv.gold=123;sv.xp=456;
        dg_floor_intro();CHECK(bank==1);
        switch(events[i]){
            case 4:CHECK(sv.hp==100&&sv.mp==50);break;
            case 8:CHECK(sv.potions==3);break;
            case 9:CHECK(sv.mp==50);break;
            case 10:CHECK(sv.hp==43);break;
            case 11:CHECK(sv.gold==163);break;
            case 12:CHECK(sv.xp==478);break;
        }
        UINT16 hp=sv.hp,mp=sv.mp;UINT8 pots=sv.potions;UINT32 gold=sv.gold,xp=sv.xp;
        unsigned spoken=dialogues;travel(DG_DOWN);travel(DG_UP);dg_floor_intro();
        CHECK(sv.hp==hp&&sv.mp==mp&&sv.potions==pots&&sv.gold==gold&&sv.xp==xp&&dialogues==spoken+1);
    }
    canaries();puts("Six reward-bearing floor events run once per expedition PASS");
}
static void queen_and_cage(void){
    UINT16 cages[16];fresh();depth=6;make();CHECK(find_tiles(D_CAGE,cages)==1);
    dg_floor_intro();CHECK(queen_banners==1&&strstr(last_caption,"SOMETHING BIG IS BREATHING DOWN HERE."));
    bite_at(cages[0]);CHECK(sv.friends==0&&dmap[cages[0]]==D_CAGE);
    for(UINT8 i=0;i<NMON-1;i++)mon[i].alive=0;
    mon[NMON-1].hp=1;bx=mon[NMON-1].x-16;by=mon[NMON-1].y;face=0;do_bite();
    CHECK(!mon[NMON-1].alive&&queen_kills==1);UINT32 gold=sv.gold;
    travel(DG_UP);travel(DG_DOWN);CHECK(!mon[NMON-1].alive&&mon[NMON-1].kind==K_QUEEN&&sv.gold==gold);
    dg_floor_intro();CHECK(queen_banners==1&&strstr(last_caption,"THE QUEEN IS DOWN.")&&strstr(last_caption,"BITE THE CAGE")&&!strstr(last_caption,"BREATHING"));
    bite_at(cages[0]);CHECK(sv.friends==1&&dmap[cages[0]]==D_FREED);
    dg_floor_left();make();dg_floor_intro();CHECK(strstr(last_caption,"YOUR FRIEND IS FREE.")&&queen_banners==1);
    bite_at(cages[0]);CHECK(sv.friends==1&&dmap[cages[0]]==D_FREED&&queen_kills==1);
    canaries();puts("Defeated queen and freed cage cannot repay or respawn on return PASS");
}
static void lifetime_and_modes(void){
    UINT16 chest[16];UINT8 prior[2520],on;
    fresh();depth=6;make();CHECK(!dg_revisit);travel(DG_UP);CHECK(depth==5&&!dg_revisit);
    travel(DG_DOWN);CHECK(depth==6&&dg_revisit);
    fresh();depth=6;make();CHECK(find_tiles(D_CHEST,chest)>0);dmap[chest[0]]=D_OPEN;boss_clue_seen=1;
    dg_floor_left();dg_trip_reset();make();CHECK(!dg_revisit&&!boss_clue_seen&&dmap[chest[0]]==D_CHEST);
    fresh();make();dg_floor_left();memcpy(prior,banks[3]+0x400,sizeof prior);
    hell=1;floors=99;depth=4;make();CHECK(!dg_revisit&&!boss_clue_seen);dg_floor_left();
    on=0;CHECK(dg_stair_step(D_UP,&on)==DG_EXIT&&!dg_travel(DG_UP));
    hell=0;pit=1;floors=2;depth=1;make();CHECK(!dg_revisit);dg_floor_left();
    on=0;CHECK(dg_stair_step(D_UP,&on)==DG_EXIT&&!dg_travel(DG_DOWN));
    CHECK(!memcmp(prior,banks[3]+0x400,sizeof prior));pit=0;floors=6;
    depth=0;CHECK(!dg_travel(DG_UP));depth=7;CHECK(!dg_travel(DG_DOWN));
    depth=1;CHECK(!dg_travel(DG_UP));depth=6;CHECK(!dg_travel(DG_DOWN));
    CHECK(!memcmp(prior,banks[3]+0x400,sizeof prior));
    for(UINT8 d=1;d<=6;d++){
        depth=d;on=1;CHECK(!dg_stair_step(D_DOWN,&on)&&on==1);
        CHECK(!dg_stair_step(D_FLOOR,&on)&&on==0);
        CHECK(dg_stair_step(D_UP,&on)==(d==1?DG_EXIT:DG_UP));
        on=1;CHECK(!dg_stair_step(D_UP,&on));CHECK(!dg_stair_step(D_FLOOR2,&on));
        CHECK(dg_stair_step(D_DOWN,&on)==DG_DOWN);
    }
    canaries();puts("Portal-first ascent, fresh expeditions, mode isolation, depth bounds and no-bounce latch PASS");
}
static void shortcut_pairs(void){
    unsigned pairs=0, skipped=0;
    for(UINT32 seed=1;seed<=160;seed++){
        for(UINT8 d=2;d<=4;d++){
            UINT16 cells[16]; UINT8 on=1;
            fresh(); sv.seed=seed; depth=d; make();
            unsigned n=find_tiles(D_SHORT,cells);
            CHECK(n==(unsigned)has_short(d));
            if(!n){ CHECK(!dg_travel(DG_DOWN2)); skipped++; continue; }
            UINT16 source=cells[0];
            CHECK(!blocked((source%32)*16+8,(source/32)*16+12,5));
            CHECK(!dg_stair_step(D_SHORT,&on));
            CHECK(!dg_stair_step(D_FLOOR,&on)&&!on);
            CHECK(dg_stair_step(D_SHORT,&on)==DG_DOWN2);
            UINT8 map[1024]; Mon actors[NMON];
            memcpy(map,dmap,sizeof map); memcpy(actors,mon,sizeof mon);
            UINT16 before_rng=rng;
            unsigned before=bank_switches;
            CHECK(dg_travel(DG_DOWN2)&&depth==d+2);
            CHECK(bank_switches-before<=72); /* actual bank-switch budget */
            make();
            CHECK(!dg_revisit && find_tiles(D_SHUP,cells)==1);
            CHECK(DM(bx>>4,(by-2)>>4)==D_SHUP && !blocked(bx,by,5));
            on=1; CHECK(!dg_stair_step(D_SHUP,&on));
            CHECK(!dg_stair_step(D_FLOOR2,&on));
            CHECK(dg_stair_step(D_SHUP,&on)==DG_UP2);
            before=bank_switches; travel(DG_UP2);
            CHECK(bank_switches-before<=150);
            CHECK(depth==d&&dg_revisit&&DM(bx>>4,(by-2)>>4)==D_SHORT);
            CHECK((by-2)/16*32+bx/16==source);
            CHECK(!memcmp(map,dmap,sizeof map)&&!memcmp(actors,mon,sizeof mon)&&rng==before_rng);
            pairs++;
        }
    }
    CHECK(pairs>90&&skipped>90);
    fresh(); depth=1; make(); CHECK(!dg_travel(DG_UP2)&&!dg_travel(DG_DOWN2));
    depth=6; make(); CHECK(!dg_travel(DG_DOWN2));
    hell=1; CHECK(!dg_travel(DG_UP2));
    hell=0; pit=1; CHECK(!dg_travel(DG_UP2));
    canaries();
    printf("Paired shortcut travel, exact restoration and batched bank budget: %u pairs, %u non-shortcut floors PASS\n",pairs,skipped);
}
/* Independent pre-optimization four-corner reference. The new fixture
   exercises actual production blocked() and its complete tile table. */
static UINT8 legacy_blocked(UINT16 x,UINT16 y,UINT8 r){
    return solid_mt(ground_at(x-r,y-3)) || solid_mt(ground_at(x+r-1,y-3)) ||
           solid_mt(ground_at(x-r,y)) || solid_mt(ground_at(x+r-1,y));
}
static void collision_parity(void){
    unsigned n=0,same=0;
    const UINT8 rad[]={3,5,12};
    wram_bank(1);
    for(unsigned pat=0;pat<4;pat++){
        for(unsigned i=0;i<DW*DW;i++) dmap[i]=pat==0?0:pat==1?2:(i*(pat+7)+(i>>5))%DG_NMT;
        for(unsigned r=0;r<3;r++) for(int y=-2;y<=514;y++) for(int x=-12;x<=524;x++){
            CHECK(blocked((UINT16)x,(UINT16)y,rad[r])==legacy_blocked((UINT16)x,(UINT16)y,rad[r]));
            n++;
        }
    }
    for(unsigned r=0;r<3;r++)for(int y=3;y<512;y++)for(int x=rad[r];x<=512-rad[r];x++)
        if(((x-rad[r])>>4)==((x+rad[r]-1)>>4)&&((y-3)>>4)==(y>>4))same++;
    CHECK(n==3331548u && same==239616u);
    canaries();
    printf("Collision parity: %u boxes, %u valid single-metatile placements PASS\n",n,same);
}
int main(void){
    memset(banks,0xA7,sizeof banks);
    two_chests();potions();split_children();six_floors();one_time_events();queen_and_cage();lifetime_and_modes();shortcut_pairs();collision_parity();
    printf("GBC dungeon memory: real bank arrays, six 420-byte records and %u bank switches PASS\n",bank_switches);
    return 0;
}
"""

parts = [prefix,
         function(save, "UINT32 world_seed("),
         function(save, "UINT8 world_freed("),
         function(spell, "UINT8 ev_roll("),
         function(spell, "void floor_intro("),
         plain((ROOT / "src/lab.c").read_text()),
         plain(gen),
         function(dungeon, "static UINT8 ground_at("),
         function(dungeon, "static UINT8 blocked("),
         function(dungeon, "static void mon_spawn("),
         function(dungeon, "static void do_bite("),
         "static void pickup(UINT8 ox,UINT8 oy){" + statement(dungeon, "if(sv.potions < 9 && DM(ox, oy) == D_POTION)") + "}",
         cases]

# Exercise the actual expedition caller separately. These boundary stubs record
# ordering; the cache/travel implementations and their bank effects run above.
# Each result really reaches dungeon_run's common cleanup, including a portal.
caller_prefix = r"""
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
typedef uint8_t UINT8; typedef uint16_t UINT16; typedef uint32_t UINT32;
#define BANKED
enum {DG_EXIT=1,DG_DOWN,DG_FAINT,DG_WIN,DG_TITLE,DG_UP,DG_DOWN2,DG_UP2};
static struct {UINT8 star,zone;UINT16 level,hp;UINT32 gold;} sv;
static struct {UINT8 diff,faint;} opt;
static UINT8 kind,floors,depth,inv,atk,face,portal_go;
static UINT8 dirty,portal_floor,want_portal,route[3],plays,resets,travels,feats,wins,dialogs;
static void dg_trip_reset(void){dirty=0;resets++;}
static UINT32 world_seed(UINT8 star){return star;}
static UINT8 world_kind(UINT32 seed){return seed;}
static UINT8 portal_take(void){assert(!dirty&&resets==1);return portal_floor;}
static int play_floor(void){
    assert(plays<3&&resets==1);
    if(!plays)assert(!dirty&&depth==(portal_floor?portal_floor:1));
    else assert(dirty);
    dirty=1;
    if(plays==2)portal_go=want_portal;
    return route[plays++];
}
static UINT8 dg_travel(UINT8 r){
    travels++;
    if(r==DG_DOWN){depth++;return 1;}
    if(r==DG_UP){depth--;return 1;}
    return 0;
}
static void move_sprite(UINT8 i,UINT8 x,UINT8 y){(void)i;(void)x;(void)y;assert(!dirty&&resets==2);}
static UINT8 shop_clover(void){return 0;}
static UINT16 hud_hpmax(UINT16 n){(void)n;return 100;}
static void dlg_say(const char *n,const char *t){(void)n;(void)t;assert(!dirty&&resets==2);dialogs++;}
static void dungeon_won(UINT8 k){(void)k;assert(!dirty&&resets==2);wins++;}
static void feats_check(void){assert(!dirty&&resets==2);feats++;}
"""
caller_cases = r"""
int main(void){
    const UINT8 endings[5]={DG_EXIT,DG_FAINT,DG_WIN,DG_TITLE,DG_EXIT};
    for(UINT8 c=0;c<5;c++){
        dirty=0xA7;plays=resets=travels=feats=wins=dialogs=0;
        sv.star=0;sv.zone=3;sv.level=12;sv.hp=0;sv.gold=100;opt.diff=opt.faint=1;
        want_portal=c==4;portal_floor=want_portal?6:0;
        route[0]=want_portal?DG_UP:DG_DOWN;route[1]=want_portal?DG_DOWN:DG_UP;route[2]=endings[c];
        assert(dungeon_run()==endings[c]);
        assert(!dirty&&resets==2&&plays==3&&travels==3&&feats==1);
        assert(wins==(endings[c]==DG_WIN));
        assert(dialogs==(endings[c]==DG_FAINT||(endings[c]==DG_EXIT&&!want_portal)));
        if(endings[c]==DG_FAINT)assert(sv.hp==50&&sv.gold==75);
    }
    puts("Actual dungeon_run: entry and EXIT/FAINT/WIN/TITLE/PORTAL cleanup ordering PASS");
    return 0;
}
"""
with tempfile.TemporaryDirectory(prefix="gbc-dungeon-memory-") as tmp:
    for name, code in (("memory", "\n".join(parts)),
                       ("caller", caller_prefix + function(dungeon, "int dungeon_run(") + caller_cases)):
        source = Path(tmp) / (name + ".c")
        executable = Path(tmp) / name
        source.write_text(code)
        subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra",
                        "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        str(source), "-o", str(executable)], check=True)
        subprocess.run([str(executable)], check=True, env=os.environ)
