#pragma once
#include <Adafruit_GFX.h>
#include <Wire.h>
#define SSD1306_WHITE 1
#define SSD1306_SWITCHCAPVCC 2
extern uint8_t SHOWN[64][128]; extern int FRAMES;
struct Adafruit_SSD1306:Adafruit_GFX{uint8_t b[64][128];Adafruit_SSD1306(int w,int h,TwoWire*,int,uint32_t,uint32_t):Adafruit_GFX(w,h){}
bool begin(int,int,bool,bool){return true;} void clearDisplay(){memset(b,0,sizeof b);} void display(){memcpy(SHOWN,b,sizeof b);FRAMES++;}
void drawPixel(int16_t x,int16_t y,uint16_t c)override{if(x<0||y<0||x>127||y>63){printf("OUT OF BOUNDS %d %d\n",x,y);return;}b[y][x]=c;}};
