#ifndef DUNGEON_COMMANDS_H
#define DUNGEON_COMMANDS_H
#include <gb/gb.h>
enum { DC_RESUME, DC_SPELL, DC_CAST, DC_POTION, DC_EAT, DC_SYSTEM, DC_COUNT };
UINT8 dungeon_commands(void) BANKED;
void dungeon_item(UINT8 eat) BANKED;
void dungeon_arrival_caption(UINT8 depth, UINT8 floors) BANKED;
#endif
