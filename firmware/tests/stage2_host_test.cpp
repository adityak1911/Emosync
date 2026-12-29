#include "display_manager.h"
#include "face_animation.h"
#include <set>
uint32_t T=0;int PIN=0;uint32_t DUTY=0;bool OLED_UP=true;SerialT Serial;TwoWire Wire;uint8_t SHOWN[64][128];int FRAMES=0;
#define CHECK(c) do{bool ok_=(c);printf("%s  %s\n",ok_?"PASS":"FAIL",#c);if(!ok_)bad++;}while(0)
DisplayManager d; 
static int lit(){int n=0;for(auto&r:SHOWN)for(int x:r)n+=x;return n;}
static void step(FaceAnimation&f){T++;f.updateFaceAnimation();if(d.beginFrame()){f.draw(d.canvas());d.endFrame();}}
static void save(FILE*o){fwrite(SHOWN,1,sizeof SHOWN,o);}
int main(){int bad=0;using E=Emotion;d.begin();
 FILE*o=fopen("poses.raw","wb");
 for(int e=0;e<10;e++){FaceAnimation f;f.begin();f.setExpression(E(e));for(int k=0;k<1200;k++)step(f);while(f.isBlinking())step(f);save(o);}fclose(o);
 o=fopen("anim.raw","wb");{FaceAnimation f;f.begin();int n=0;for(int e=0;e<=10;e++){f.setExpression(E(e%10));for(int k=0;k<2000;k++){int b=FRAMES;step(f);if(FRAMES!=b&&(n++%2==0))save(o);}}}fclose(o);
 // long run on every expression, across the millis() wrap: never empty, never out of bounds
 {T=0xFFFFFFFFu-60000;FaceAnimation f;f.begin();int mn=9999,blinks=0;bool was=false;for(int e=0;e<10;e++){f.setExpression(E(e));for(int k=0;k<30000;k++){step(f);if(lit()<mn)mn=lit();if(f.isBlinking()&&!was)blinks++;was=f.isBlinking();}}
  printf("min lit pixels %d, blinks in 300 s: %d\n",mn,blinks);CHECK(mn>15);CHECK(blinks>50&&blinks<160);}
 {FaceAnimation f;f.begin();std::set<int>seen;int changes=0;E last=E::Neutral;for(int k=0;k<600000;k++){step(f);if(f.shownExpression()!=last){changes++;last=f.shownExpression();seen.insert(int(last));}}
  printf("10 min idle: %d changes, %zu expressions\n",changes,seen.size());CHECK(changes>=26&&changes<=60);CHECK(seen.size()==5);}
 {FaceAnimation f;f.begin();f.setExpression(E::Sad);FaceAnimation::Step s[]={{E::Surprised,500},{E::Happy,3000}};f.playReaction(s,2);
  for(int k=0;k<300;k++)step(f);CHECK(f.shownExpression()==E::Surprised);for(int k=0;k<300;k++)step(f);CHECK(f.shownExpression()==E::Happy);CHECK(f.lastingExpression()==E::Sad);
  for(int k=0;k<3000;k++)step(f);CHECK(f.shownExpression()==E::Sad);CHECK(!f.isReacting());}
 // smoothness: largest picture change between two frames in a transition vs a hard cut
 printf("failures %d\n",bad);return bad;}
