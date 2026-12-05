#include "../android/app/src/main/cpp/menu.h"
#include <cassert>
#include <cstdio>
int main(){
 SettingsMenu m;float initial=m.settings.width;
 m.input(false,0x20,0);assert(!m.open&&m.settings.width==initial);
 m.input(true,0xc08,1);assert(m.open&&!m.armed);
 m.input(true,0x20,1.1);assert(m.settings.width==initial);
 m.input(true,0,1.2);assert(m.armed);
 m.input(true,0x20,1.3);assert(m.settings.width>initial);
 float once=m.settings.width;m.input(true,0x20,1.4);assert(m.settings.width==once);
 m.input(true,0x20,1.8);assert(m.settings.width>once);
 m.input(true,0,2);m.input(true,0x2000,2.1);assert(m.closeRequested);
 m.input(false,0x20,2.2);assert(!m.open&&!m.closeRequested);
 for(int i=0;i<1000;i++){m.input(true,0,3+i);m.input(true,0x20,3.1+i);}assert(m.settings.width==7);
 m.settings={-4,9,-9,4,-1};m.settings.clamp();assert(m.settings.width==1&&m.settings.distance==6&&m.settings.height==-2&&m.settings.curve==1&&m.settings.volume==0);
 // New settings preserve the exclusive input gate, cycling and reset behavior.
 m=SettingsMenu{};m.input(true,0,0);
 auto press=[&](uint32_t buttons,double time){m.input(true,0,time);m.input(true,buttons,time+.01);};
 press(0x10,1);assert(m.selected==10);press(0x40,2);assert(m.selected==0);
 m.selected=5;press(0x80,3);assert(m.settings.environment==2);press(0x4000,4);assert(m.settings.environment==0);
 m.selected=7;press(0x20,5);assert(m.settings.lightMode==1);press(0x4000,6);assert(m.settings.lightMode==0);
 m.selected=6;for(int i=0;i<30;i++)press(0x80,7+i);assert(m.settings.intensity==0);
 m.selected=8;for(int i=0;i<60;i++)press(0x20,40+i);assert(m.settings.hue==1);
 m.settings.distance=5;m.settings.height=1;m.settings.width=4;m.selected=9;press(0x4000,101);
 assert(m.recenter&&m.settings.distance==2.5f&&m.settings.height==0&&m.settings.width==4);
 m.selected=10;press(0x4000,102);assert(m.closeRequested);
 m.input(false,0x20,103);assert(!m.open&&!m.closeRequested);float hue=m.settings.hue;m.input(false,0x80,104);assert(m.settings.hue==hue);
 puts("Menu tests passed: exclusive gate, release-to-arm, repeat, close, bounds, ambient modes, light, reset");
}
