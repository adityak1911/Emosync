#include "input_manager.h"
#include "led_manager.h"
#include "display_manager.h"
#include <vector>
#include <cassert>
uint32_t T=0;int PIN=0;uint32_t DUTY=0;bool OLED_UP=true;SerialT Serial;TwoWire Wire;uint8_t SHOWN[64][128];int FRAMES=0;
static std::vector<TouchEvent> run(InputManager&i,int pin,int ms){PIN=pin;std::vector<TouchEvent>e;while(ms--){T++;auto x=i.update();if(x!=TouchEvent::None)e.push_back(x);}return e;}
#define CHECK(c) do{bool ok_=(c);printf("%s  %s\n",ok_?"PASS":"FAIL",#c);if(!ok_)bad++;}while(0)
int main(){int bad=0;using E=TouchEvent;using V=std::vector<E>;
 for(uint32_t start:{0u,0xFFFFF800u}){ T=start; InputManager i;i.begin();
 CHECK(run(i,1,1500).empty()); CHECK(!i.isReady()); CHECK(run(i,0,200).empty()); CHECK(i.isReady());
 CHECK(run(i,1,20).empty()); CHECK(run(i,0,100).empty());
 CHECK((run(i,1,300)==V{E::Pressed})); CHECK((run(i,0,100)==V{E::ShortTouch}));
 CHECK((run(i,1,3000)==V{E::Pressed,E::LongTouch})); CHECK(run(i,0,100).empty());
 V e; for(int k=0;k<10;k++){for(auto x:run(i,k&1,5))e.push_back(x);} for(auto x:run(i,1,100))e.push_back(x); CHECK((e==V{E::Pressed})); run(i,0,100);}
 T=0;LedManager l;l.begin();uint32_t mn=1e9,mx=0;for(int k=0;k<5000;k++){T++;l.update();if(k<20)continue;if(DUTY<mn)mn=DUTY;if(DUTY>mx)mx=DUTY;}
 printf("LED duty %u..%u of 4095\n",mn,mx);CHECK(mn>0&&mx<=4095&&mx>3000);
 T=0;DisplayManager d;d.begin();CHECK(d.isOnline());
 for(int k=0;k<6000;k++){T++;d.update({(k/500)%2==1,99999u,99999u});}
 T=2900;d.update({true,3,1});T+=100;d.update({true,3,1});
 FILE*f=fopen("s.pbm","w");fprintf(f,"P1\n128 64\n");for(auto&r:SHOWN){for(int x:r)fprintf(f,"%d ",x);fprintf(f,"\n");}fclose(f);
 OLED_UP=false;for(int k=0;k<200;k++){T++;d.update({});}CHECK(!d.isOnline());OLED_UP=true;for(int k=0;k<2100;k++){T++;d.update({});}CHECK(d.isOnline());
 printf("failures %d\n",bad);return bad;}
