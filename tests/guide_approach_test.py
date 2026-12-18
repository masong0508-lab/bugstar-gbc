"""Check the production GBC goal row, including the last-step instruction."""
import subprocess
import tempfile
from pathlib import Path
p = Path(__file__).resolve().parents[1] / "src/guide.c"
s = p.read_text()
body = s[s.index("static UINT8 last_goal"):s.index("void guide_run")]
with tempfile.TemporaryDirectory() as d:
    path = Path(d) / "guide.c"
    path.write_text(r'''
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
typedef uint8_t UINT8;
typedef int8_t INT8;
typedef int16_t INT16;
#define BANKED
#define HUD_Y 128
#define TXT_GOLD 1
#define S_ARROW_UP "^"
#define S_ARROW_DN "v"
#define S_ARROW_L "<"
#define S_CURSOR ">"
UINT8 WY_REG=128;
static char actual[64];
static char *scat(char *p,const char *s){strcpy(p,s);return p+strlen(s);}
static char *u16s(char *p,UINT8 n){return p+sprintf(p,"%u",n);}
static void txt_win(int n){}
static void txt_line(int x,int y,const char *s,int n){assert(strlen(s)<=20);strcpy(actual,s);}
static void txt_color(int a,int b,int c,int d,int e){}
static void hud_pos(int y){WY_REG=y;}
''' + body + r'''
int main(void){
  guide_objective(0,3,-4,0,0);assert(!strcmp(actual,"DOOR: ^> 4 TILES"));
  guide_objective(0,-1,1,0,0);assert(!strcmp(actual,"DOOR: v< STEP ON"));
  guide_objective(1,0,1,0,1);assert(!strcmp(actual,"SHIP: v 1 TILE") && WY_REG==112);
  guide_objective(1,0,1,1,0);assert(!strcmp(actual,"SHIP: A TO BOARD") && WY_REG==120);
  guide_objective(0,-128,127,0,0);assert(!strcmp(actual,"DOOR: v< 128 TILES"));
}
''')
    exe = Path(d) / "guide"
    subprocess.run(["cc","-fsanitize=undefined","-o",exe,path],check=True)
    subprocess.run([exe],check=True)
    print("Close door prompt, ship action and wrapped range test passed")
