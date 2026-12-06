#pragma bank 37
/* BUGSTAR GBC - the dungeon's floor maker, split out of dungeon.c so bank 5 has room (it was over by 591 bytes).
   Same code as before; it shares the dungeon's state through dungeon_int.h. */
#include <gb/gb.h>
#include <string.h>
#include "wram.h"
#include "save.h"
#include "spell.h"
#include "lab.h"
#include "wild.h"
#include "dungeon_int.h"
#include "dungeon.h"
#include "dialog.h"
#include "text.h"
#include "fx.h"
#include "menus.h"

/* Campaign floors are regenerated from their seed, then restored without
   touching SRAM. Fleet drawing owns bank 3 D000..D23F; the six records below
   occupy D400..DDD7. Never copy between two switchable WRAM pointers: pack
   bank-1 cells into a byte before selecting bank 3, and reverse on restore. */
#define DG_MEMORY_FLOORS 6
typedef struct {
    UINT8 tiles[256];
    Mon actors[NMON];
    UINT16 roll;
    UINT8 clue_seen, visited;
} DgFloorMemory;
#define DG_MEMORY WRAM_AT(WRAM_DG_CACHE, DgFloorMemory)
typedef char dg_record_size[(sizeof(DgFloorMemory) == 420) ? 1 : -1];
typedef char dg_cache_bound[(WRAM_DG_CACHE >= 0xD240 && WRAM_DG_CACHE + sizeof(DgFloorMemory) * DG_MEMORY_FLOORS <= 0xE000) ? 1 : -1];
UINT8 dg_revisit;
static UINT8 dg_arrive;                                      /* previous travel result; 0 for initial entry */
static UINT8 memory_ok(void){ return !hell && !pit && depth && depth <= floors && floors <= DG_MEMORY_FLOORS; }

/* Both endpoints use the same depth hash. No RNG calls, cache fields or
   extra fixed-RAM variables. In the original backup an occupied endpoint
   could vanish on one floor but not its partner. Always reserve a fallback
   in the monster-free first room, distinct from the ordinary UP and spawn. */
static UINT8 has_short(UINT8 d){
    UINT16 h;
    if(hell || pit || floors > DG_MEMORY_FLOORS || d < 2 || d + 2 > floors) return 0;
    h = (UINT16)world_seed(sv.star) ^ ((UINT16)d * 0x5A3Du) ^ ((UINT16)sv.zone << 9) ^ 0x71C3u;
    h ^= h >> 7; h = (UINT16)(h * 0x2D3Bu); h ^= h >> 5;
    return (h % 3) == 0;
}
static void stairs_extra(void){
    Room *first = &rooms[0];
    UINT8 x,y,i;
    if(!memory_ok()) return;
    if(depth > 3 && has_short(depth - 2))
        DM(first->x, first->y + 1) = D_SHUP;
    if(!has_short(depth)) return;
    /* Prefer the archived penultimate room. Only use unoccupied floor,
       never overwrite a chest, potion, cage, ordinary stair or actor. */
    if(nrooms >= 3){
        Room *r = &rooms[nrooms - 2];
        for(y = r->y + 1; y + 1 < r->y + r->h; y++)
            for(x = r->x + 1; x + 1 < r->x + r->w; x++){
                if(DM(x,y) != D_FLOOR && DM(x,y) != D_FLOOR2) continue;
                for(i = 0; i < NMON; i++)
                    if(mon[i].alive && (mon[i].x >> 4) == x && (mon[i].y >> 4) == y) break;
                if(i == NMON){ DM(x,y) = D_SHORT; return; }
            }
    }
    DM(first->x + first->w - 1, first->y + 1) = D_SHORT;
}

void dg_trip_reset(void) BANKED {
    dg_arrive = dg_revisit = boss_clue_seen = 0;
    wram_bank(WB_DG_CACHE); memset(DG_MEMORY, 0, sizeof(DgFloorMemory) * DG_MEMORY_FLOORS); wram_bank(1);
}
void dg_floor_left(void) BANKED {
    DgFloorMemory *m; UINT16 i; UINT8 j, k, bits, t, packed[8];
    wram_bank(1); if(!memory_ok()) return;
    wram_bank(WB_DG_CACHE); m = &DG_MEMORY[depth - 1]; wram_bank(1);
    /* Pack eight bytes while bank 1 is mapped, then write the group in
       bank 3. This replaces 256 bank round trips with 32. */
    for(i = 0; i < 256; i += 8){
        for(k = 0; k < 8; k++){
            bits = 0;
            for(j = 0; j < 4; j++){
                t = dmap[((i + k) << 2) + j];
                t = (t == D_OPEN || t == D_FREED) ? 1 : t == D_FLOOR ? 2 : t == D_FLOOR2 ? 3 : 0;
                bits |= t << (j << 1);
            }
            packed[k] = bits;
        }
        wram_bank(WB_DG_CACHE); memcpy(m->tiles + i, packed, sizeof packed); wram_bank(1);
    }
    wram_bank(WB_DG_CACHE);
    memcpy(m->actors, mon, sizeof mon); m->roll = rng; m->clue_seen = boss_clue_seen; m->visited = 1;
    wram_bank(1);
}
static void floor_restore(void){
    DgFloorMemory *m; UINT16 i, cell; UINT8 j, k, bits, old, t, packed[8];
    wram_bank(1); if(!memory_ok()) return;
    wram_bank(WB_DG_CACHE); m = &DG_MEMORY[depth - 1]; dg_revisit = m->visited;
    if(dg_revisit){ memcpy(mon, m->actors, sizeof mon); rng = m->roll; boss_clue_seen = m->clue_seen; }
    wram_bank(1);
    if(dg_revisit) for(i = 0; i < 256; i += 8){
        wram_bank(WB_DG_CACHE); memcpy(packed, m->tiles + i, sizeof packed); wram_bank(1);
        for(k = 0; k < 8; k++){
            bits = packed[k];
            for(j = 0; j < 4; j++, bits >>= 2){
                cell = ((i + k) << 2) + j; old = dmap[cell]; t = bits & 3;
                if(t == 1){ if(old == D_CHEST) dmap[cell] = D_OPEN; else if(old == D_CAGE) dmap[cell] = D_FREED; }
                else if(old == D_POTION && t >= 2) dmap[cell] = t == 2 ? D_FLOOR : D_FLOOR2;
            }
        }
    }
    if(dg_arrive == DG_UP && dn_x != 255){ bx = ((UINT16)dn_x << 4) + 8; by = ((UINT16)dn_y << 4) + 12; }
    else if(dg_arrive == DG_DOWN2 || dg_arrive == DG_UP2){
        UINT8 target = dg_arrive == DG_DOWN2 ? D_SHUP : D_SHORT;
        for(i = 0; i < DW * DW; i++) if(dmap[i] == target){
            bx = ((i & 31u) << 4) + 8; by = ((i >> 5) << 4) + 12; break;
        }
    }
}
UINT8 dg_travel(UINT8 result) BANKED {
    wram_bank(1);
    if(!memory_ok()) return 0;
    switch(result){
        case DG_DOWN: if(depth >= floors) return 0; break;
        case DG_UP: if(depth <= 1) return 0; break;
        case DG_DOWN2: if(!has_short(depth)) return 0; break;
        case DG_UP2: if(depth <= 3 || !has_short(depth - 2)) return 0; break;
        default: return 0;
    }
    dg_floor_left();
    dg_arrive = result;
    if(result == DG_UP) depth--;
    else if(result == DG_UP2) depth -= 2;
    else if(result == DG_DOWN2) depth += 2;
    else depth++;
    return 1;
}
UINT8 dg_stair_step(UINT8 tile, UINT8 *was_on) BANKED {
    if(tile != D_DOWN && tile != D_UP && tile != D_SHORT && tile != D_SHUP){ *was_on = 0; return 0; }
    if(*was_on) return 0;
    if(tile == D_SHORT) return memory_ok() && has_short(depth) ? DG_DOWN2 : 0;
    if(tile == D_SHUP) return memory_ok() && depth > 3 && has_short(depth - 2) ? DG_UP2 : 0;
    if(tile == D_DOWN) return DG_DOWN;
    return !hell && !pit && depth > 1 ? DG_UP : DG_EXIT;
}
void dg_floor_intro(void) BANKED {
    char *b, *d;
    if(pit) return;
    wram_bank(1); b = WRAM_AT(WRAM_TXT, char);
    if(depth == floors && mon[NMON - 1].alive) banner(BN_QUEEN);
    d = scat(b, "FLOOR B"); d = u16s(d, depth); d = scat(d, " OF "); d = u16s(d, floors);
    if(depth == floors){
        if(mon[NMON - 1].alive) scat(d, ". SOMETHING BIG IS BREATHING DOWN HERE.");
        else {
            Room *r = &rooms[nrooms - 1]; d = scat(d, ". THE QUEEN IS DOWN. ");
            scat(d, DM(r->x + r->w / 2, r->y + 1) == D_FREED ? "YOUR FRIEND IS FREE." : "BITE THE CAGE TO FREE YOUR FRIEND.");
        }
    }
    dlg_say(0, b);
    if(!dg_revisit) floor_intro(evt);
}

static UINT8 rnd8(void){ rng ^= rng << 7; rng ^= rng >> 9; rng ^= rng << 8; return (UINT8)rng; }
static UINT8 rndn(UINT8 n){ return n ? (UINT8)(((UINT16)rnd8() * n) >> 8) : 0; }
/* ------------------------------------------------------------ making a floor */
static void carve(UINT8 x, UINT8 y){ if(x > 0 && y > 0 && x < DW - 1 && y < DW - 1 && (DM(x, y) == D_WALL)) DM(x, y) = (rnd8() & 3) ? D_FLOOR : D_FLOOR2; }
void dg_make_floor(void) BANKED {
    UINT8 i, t, x, y, a, b, qx=255, qy=255;
    dg_revisit = boss_clue_seen = 0;
    rng = (UINT16)world_seed(sv.star) ^ ((UINT16)depth * 0x3C1Bu) ^ ((UINT16)sv.zone << 11) ^ 0x2B7Du; if(!rng) rng = 1;
    memset(dmap, D_WALL, DW * DW);
    nrooms = 0;
    lab = !pit && depth > 1 && depth < floors && !(rnd8() & 3);
#ifdef TEST_LAB
    lab = !pit;
#endif
    if(lab){ lab_make(dmap, (UINT8 *)rooms, rng, D_WALL, D_FLOOR, D_FLOOR2); nrooms = 5; }
    if(pit){ Room *r = &rooms[0]; r->x = 8; r->y = 9; r->w = 16; r->h = 13; nrooms = 1; for(y = r->y; y < r->y + r->h; y++) for(x = r->x; x < r->x + r->w; x++) carve(x, y); }
    for(t = 0; !pit && !lab && t < 60 && nrooms < NROOM; t++){                    /* rooms: place them where they do not touch */
        Room r; UINT8 ok = 1;
        r.w = 4 + rndn(5); r.h = 4 + rndn(4); r.x = 1 + rndn(DW - 2 - r.w); r.y = 2 + rndn(DW - 3 - r.h);
        for(i = 0; i < nrooms && ok; i++){ Room *o = &rooms[i];
            if(r.x < o->x + o->w + 2 && o->x < r.x + r.w + 2 && r.y < o->y + o->h + 2 && o->y < r.y + r.h + 2) ok = 0; }
        if(!ok) continue;
        rooms[nrooms++] = r;
        for(y = r.y; y < r.y + r.h; y++) for(x = r.x; x < r.x + r.w; x++) carve(x, y);
    }
    /* A rare failed room-placement run must not put DOWN/CAGE over UP
       or select an uninitialised rooms[1]. Make a distant spare chamber. */
    if(!pit && !lab && nrooms < 2){
        Room *r = &rooms[1];
        r->x = rooms[0].x + rooms[0].w/2 < 16 ? 25 : 2;
        r->y = rooms[0].y + rooms[0].h/2 < 16 ? 25 : 2;
        r->w = r->h = 5;
        for(y = r->y; y < r->y+r->h; y++) for(x = r->x; x < r->x+r->w; x++) carve(x,y);
        nrooms = 2;
    }
    for(i = 1; !pit && !lab && i < nrooms; i++){                         /* corridors: each room to the one before, an L shape */
        UINT8 x0 = rooms[i - 1].x + rooms[i - 1].w / 2, y0 = rooms[i - 1].y + rooms[i - 1].h / 2, x1 = rooms[i].x + rooms[i].w / 2, y1 = rooms[i].y + rooms[i].h / 2;
        a = x0 < x1 ? x0 : x1; b = x0 < x1 ? x1 : x0; for(x = a; x <= b; x++) carve(x, y0);
        a = y0 < y1 ? y0 : y1; b = y0 < y1 ? y1 : y0; for(y = a; y <= b; y++) carve(x1, y);
    }
    for(y = DW - 2; y > 0; y--) for(x = 0; x < DW; x++)           /* a wall with floor below shows its face */
        if(DM(x, y) == D_WALL && (DM(x, y + 1) == D_FLOOR || DM(x, y + 1) == D_FLOOR2)) DM(x, y) = D_FACE;
    { Room *r = &rooms[0]; DM(r->x + r->w / 2, r->y + 1) = D_UP; bx = ((UINT16)(r->x + r->w / 2) << 4) + 8; by = ((UINT16)(r->y + 3) << 4) - 2; }
    dn_x = 255;
    evt = (pit || depth == floors) ? 0 : lab ? 7 : ev_roll(depth);
    if(pit){ memset(mon, 0, sizeof mon); return; }
    { Room *r = &rooms[nrooms - 1];
      if(depth < floors){ dn_x = r->x + r->w / 2; dn_y = r->y + r->h / 2; DM(dn_x, dn_y) = D_DOWN; }
      else {                                                       /* the last floor: a caged friend, guarded */
          DM(r->x + r->w / 2, r->y + 1) = D_CAGE;
          qx=r->x+r->w/2; qy=r->y+r->h/2+1; /* keep queen's actual cell clear */
      } }
    for(i = 1; i < nrooms; i++){                                  /* chests and potions */
        Room *r = &rooms[i];
        if(evt == 1 || rndn(3) == 0){ x = r->x + 1 + rndn(r->w - 2); y = r->y + 1 + rndn(r->h - 2); if((x!=qx || y!=qy) && (DM(x, y) == D_FLOOR || DM(x, y) == D_FLOOR2)) DM(x, y) = D_CHEST; }
        if(rndn(5) == 0){ x = r->x + rndn(r->w); y = r->y + rndn(r->h); if((x!=qx || y!=qy) && (DM(x, y) == D_FLOOR || DM(x, y) == D_FLOOR2)) DM(x, y) = D_POTION; }
    }
    /* The queen's first defeat must be preceded by a discoverable record.
       Put a real chest on a dry interior tile in room 1, never the final
       cage/queen cell. Existing D_CHEST visuals and bite collision are reused:
       no extra tiles, actors, per-frame cost or save-format changes. */
    if(depth == floors && !hell && nrooms > 1 && !world_freed(sv.star)){
        Room *r = &rooms[1]; UINT8 placed = 0;
        for(y = r->y + 1; y + 1 < r->y + r->h && !placed; y++){
            for(x = r->x + 1; x + 1 < r->x + r->w; x++){
                if((x!=qx || y!=qy) && (DM(x, y) == D_FLOOR || DM(x, y) == D_FLOOR2)){
                    DM(x, y) = D_CHEST; placed = 1; break;
                }
            }
        }
    }
    memset(mon, 0, sizeof mon);                                    /* monsters: in every room but the first */
    for(i = 0, t = 0; t < 40 && i < (depth==floors ? NMON-1 : NMON); t++){
        Room *r = &rooms[1 + rndn(nrooms - 1)]; Mon *m = &mon[i];
        /* New enemy families begin on floor 2; all twelve can appear from
           floor 3 (and in deep endless caves). Keep the actor cap at ten. */
        UINT8 k = rndn((depth >= 3 || hell) ? K_QUEEN : depth >= 2 ? K_SHADE : 4);
        x = r->x + rndn(r->w); y = r->y + rndn(r->h);
        if(DM(x, y) != D_FLOOR && DM(x, y) != D_FLOOR2) continue;
        if(x==qx && y==qy) continue; /* don't spawn under the queen */
        /* A tiny scan over at most nine previous actors, generation-only.
           Keep enemies individually visible and avoid stacked first hits. */
        for(a=0; a<i; a++) if((mon[a].x>>4)==x && (mon[a].y>>4)==y) break;
        if(a<i) continue;
        m->x = ((UINT16)x << 4) + 8; m->y = ((UINT16)y << 4) + 12; m->kind = k; m->alive = 1;
        { UINT16 hp = ((k & 3) == K_BEETLE ? 8 : (k & 3) == K_WASP ? 3 : (k & 3) == K_SLIME ? 5 : 4) + (UINT16)depth * 2 + (UINT16)sv.zone * 3;
          if(k >= K_CRAWLER) hp += k == K_GOLEM ? 10 : k == K_REAPER ? 8 : 3;
          if(evt == 5) hp += hp / 2;
          if(hp > 250) hp = 250;                 /* prevent overflow in deep hell caves */
          m->hp = (UINT8)hp;
          if(hell) m->hp = hell_hp(m->hp);
          m->hp = bst_hp(m->hp, k, kind);
        }
        i++;
        if(i >= (UINT8)(4 + depth * 2 + (evt == 3 ? 3 : 0) - (evt == 6 ? 3 : 0))) break;
    }
    if(depth == floors && nrooms > 1){                             /* the queen waits by the cage */
        Mon *m = &mon[NMON - 1];
        memset(m, 0, sizeof *m); m->kind = K_QUEEN; m->alive = 1; m->x = ((UINT16)qx << 4) + 8; m->y = ((UINT16)qy << 4) + 8;
        m->hp = sv.zone >= 8 ? 250 : 40 + sv.zone * 25;
    }
    stairs_extra();
    floor_restore();
}

