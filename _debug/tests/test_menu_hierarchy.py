"""Exercise actual nested settings navigation, WEB rendering and the APPS icon."""
from pathlib import Path
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parents[2]
menu=(root/'platformio/toern_menu.ino').read_text()
ui=(root/'platformio/toern_ui.ino').read_text()
def function(source,prefix):
    start=source.index(prefix);end=source.index('{',start)+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]
def case_body(number):
    start=menu.index(f'    case {number}:',menu.index('FLASHMEM void drawMainSettingStatus('))
    text=function(menu,menu[start:menu.index('\n',start)])
    return text[text.index('{')+1:text.rfind('}')]
definitions=menu[menu.index('struct MenuPage {'):menu.index('// SWAP uses playable')]
defines='\n'.join(line for line in menu.splitlines() if line.startswith('#define ') and '_PAGES_COUNT ' in line and not line.startswith('#define MODE_'))
group_cases=menu[menu.index('        case 61:',menu.index('FLASHMEM void switchMenu(')):menu.index('        case 17:',menu.index('        case 61:',menu.index('FLASHMEM void switchMenu(')))]
helpers='\n'.join(function(menu,prefix) for prefix in [
    'FLASHMEM void clearAllSubmenus()', 'FLASHMEM bool inAnySubmenu()',
    'FLASHMEM bool exitActiveSubmenuToParentPage()', 'FLASHMEM int getCurrentMenuMainSetting()',
    'static inline CRGB currentMenuParentTextColor() {',
])
icons='\n'.join(function(ui,prefix) for prefix in [
    'static inline void drawIcon7x12_P(', 'FLASHMEM void showIconsAt(', 'FLASHMEM void showIcons(',
])
code=r'''
#include "toern_app_api.h"
#include "icons.h"
#include <cassert>
#include <string>
#include <vector>
DEFINES
Mode menu={"MENU",{},{},{},{}};Mode *currentMode=&menu;
unsigned maxX=32,maxY=16;
bool inLookSubmenu=false,inRecsSubmenu=false,inMidiSubmenu=false,inVolSubmenu=false,inEtcSubmenu=false;
int currentMenuPage=5,currentLookPage=0,currentRecsPage=0,currentMidiPage=0,currentVolPage=0,currentEtcPage=0;
unsigned invalidations=0,redraws=0;
struct {int value=0;void writeCounter(int32_t n){value=n;}} Encoder[4];
void invalidateEnc3RangeCache(){++invalidations;}void menuRequestFullRedraw(){++redraws;}
DEFINITIONS
CRGB menuTextColorFromCol(uint8_t n){return CRGB(n,0,0);}
HELPERS
void openGroup(int menuPosition){switch(menuPosition){GROUP_CASES}}
bool connected=false;bool sdSerialServerClientConnected(){return connected;}
std::vector<std::string> labels;
void drawMenuText(const char *text,int x,int,CRGB){assert(x>=1);labels.push_back(text);}
void drawMenuValue(const char *text,int x,int y,CRGB c){drawMenuText(text,x,y,c);}
void renderWeb(){switch(49){case 49:{WEB}}}
void renderAdvanced(){switch(62){case 62:{ADVANCED}}}
unsigned pixels=0;
void light(int x,int y,CRGB){assert(x>=1&&x<=(int)maxX&&y>=1&&y<=(int)maxY);++pixels;}
ICONS
int main(){
 for(const auto &page:lookPages)assert(std::string(page.name)!="CONTROL");
 currentLookPage=LOOK_PAGES_COUNT-1;inLookSubmenu=true;
 assert(std::string(lookPages[currentLookPage].name)=="ADVANCED"&&getCurrentMenuMainSetting()==62);
 openGroup(62);assert(!inLookSubmenu&&inEtcSubmenu&&currentEtcPage==0);
 assert(currentSystemMenuGroup==SystemMenuGroup::Advanced&&getCurrentMenuMainSetting()==23);
 assert(currentMenuParentTextColor().r==6&&systemMenuParentPage()==5);
 for(const auto &page:advancedPages)assert(page.mainSetting!=52&&page.mainSetting!=62);
 assert(exitActiveSubmenuToParentPage());assert(!inAnySubmenu()&&currentMenuPage==5&&menu.pos[3]==5);
 openGroup(34);assert(currentSystemMenuGroup==SystemMenuGroup::Etc&&currentMenuParentTextColor().r==14);
 assert(std::string(etcPages[1].name)=="WEB"&&etcPages[1].mainSetting==49);
 assert(std::string(etcPages[3].name)=="CPU+MEM"&&etcPages[3].mainSetting==52);
 for(const auto &page:etcPages)assert(page.mainSetting!=62);
 currentEtcPage=3;assert(getCurrentMenuMainSetting()==52);
 for(unsigned width:{16u,32u}){
  maxX=width;labels.clear();connected=false;renderWeb();assert((labels==std::vector<std::string>{"WEB","WAIT"}));
  labels.clear();connected=true;renderWeb();assert((labels==std::vector<std::string>{"WEB","OK"}));
  labels.clear();renderAdvanced();assert(labels[0]=="ADVANCED");
  pixels=0;showIcons(ICON_APPS,UI_CYAN);assert(pixels>20);const auto count=pixels;
  showIconsAt(ICON_APPS,UI_CYAN,2,1);assert(pixels==2*count);
 }
 // Rounded symmetric user face: separated eyes and a lower U-shaped smile.
 for(unsigned y=0;y<7;++y)for(unsigned x=0;x<7;++x)assert(icon7x12_on_P(icon_apps,x,y)==icon7x12_on_P(icon_apps,6-x,y));
 assert(icon7x12_on_P(icon_apps,2,2)&&icon7x12_on_P(icon_apps,4,2)&&!icon7x12_on_P(icon_apps,3,2));
 assert(icon7x12_on_P(icon_apps,1,4)&&icon7x12_on_P(icon_apps,5,4)&&icon7x12_on_P(icon_apps,3,5));
}
'''
for key,value in [('DEFINES',defines),('DEFINITIONS',definitions),('HELPERS',helpers),('GROUP_CASES',group_cases),('WEB',case_body(49)),('ADVANCED',case_body(62)),('ICONS',icons)]:
    # Marker lines/braces avoid replacing the actual menu-label string literals.
    marker=key if key in ['WEB','ADVANCED','GROUP_CASES'] else key+'\n'
    replacement=value if key in ['WEB','ADVANCED','GROUP_CASES'] else value+'\n'
    if key in ['WEB','ADVANCED']:
        code=code.replace('{'+key+'}','{'+value+'}')
    else:code=code.replace(marker,replacement)
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp);(tmp/'test.cpp').write_text(code)
    (tmp/'pgmspace.h').write_text('#pragma once\n#include <stdint.h>\ninline uint8_t pgm_read_byte(const uint8_t *p){return *p;}\ninline uint16_t pgm_read_word(const uint16_t *p){return *p;}\n')
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',str(tmp),
                    '-I',str(root/'_debug/tests/fixtures/backing_track'),'-I',str(root/'platformio'),
                    str(tmp/'test.cpp'),'-o',str(tmp/'test')],check=True)
    subprocess.run([str(tmp/'test')],check=True)
print('PASS: SETT/ADVANCED entry clears parent flags, parent color/return, ETC RAM, WEB WAIT/OK, and smiley icon dispatch/bounds on both layouts.')
