#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
struct ScreenSettings {
 float width=3.2f,distance=2.5f,height=0,curve=0,volume=.7f;
 float environment=0,intensity=.45f,lightMode=0,hue=.60f;
 void clamp(){width=std::clamp(width,1.f,7.f);distance=std::clamp(distance,1.f,6.f);height=std::clamp(height,-2.f,2.f);curve=std::clamp(curve,0.f,1.f);volume=std::clamp(volume,0.f,1.f);environment=std::clamp(std::round(environment),0.f,2.f);intensity=std::clamp(intensity,0.f,1.f);lightMode=std::clamp(std::round(lightMode),0.f,1.f);hue=std::clamp(hue,0.f,1.f);}
};
struct SettingsMenu {
 ScreenSettings settings;
 bool open=false,armed=false,recenter=false,closeRequested=false,dirty=true;
 int selected=0;uint32_t previous=0,repeated=0;double nextRepeat=0;
 void input(bool exclusivelyBlocked,uint32_t buttons,double now){
  constexpr uint32_t UP=0x10,RIGHT=0x20,DOWN=0x40,LEFT=0x80,CIRCLE=0x2000,CROSS=0x4000;
  if(!exclusivelyBlocked){if(open)dirty=true;open=false;armed=false;previous=0;repeated=0;closeRequested=false;return;}
  if(!open){open=true;armed=false;previous=buttons;dirty=true;}
  if(!armed){if(buttons==0){armed=true;previous=0;}return;}
  uint32_t edge=buttons&~previous;previous=buttons;
  if(edge&CIRCLE){closeRequested=true;return;}
  uint32_t direction=buttons&(UP|DOWN|LEFT|RIGHT);
  if(direction!=repeated){repeated=direction;nextRepeat=now+.4;}
  else if(direction&&now>=nextRepeat){edge|=direction;nextRepeat=now+.12;}
  if(edge&UP){selected=(selected+10)%11;dirty=true;}
  if(edge&DOWN){selected=(selected+1)%11;dirty=true;}
  int change=(edge&RIGHT?1:0)-(edge&LEFT?1:0);
  if(change){switch(selected){case 0:settings.width+=change*.1f;break;case 1:settings.distance+=change*.1f;break;case 2:settings.height+=change*.05f;break;case 3:settings.curve+=change*.05f;break;case 4:settings.volume+=change*.05f;break;case 5:settings.environment=std::fmod(settings.environment+change+3,3);break;case 6:settings.intensity+=change*.05f;break;case 7:settings.lightMode=1-settings.lightMode;break;case 8:settings.hue+=change*.025f;break;}settings.clamp();dirty=true;}
  if(edge&CROSS){if(selected==5){settings.environment=std::fmod(settings.environment+1,3);dirty=true;}if(selected==7){settings.lightMode=1-settings.lightMode;dirty=true;}if(selected==9){settings.distance=2.5f;settings.height=0;recenter=true;dirty=true;}if(selected==10)closeRequested=true;}
 }
};
