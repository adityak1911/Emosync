#pragma once
#include <Adafruit_GFX.h>
#include <Wire.h>
#define SH110X_WHITE 1
#define SH110X_BLACK 0
extern uint8_t SHOWN[64][128]; extern int FRAMES;
struct Adafruit_SH1106G:Adafruit_GFX{uint8_t b[64][128];Adafruit_SH1106G(int w,int h,TwoWire*,int,uint32_t,uint32_t):Adafruit_GFX(w,h){}
bool begin(int,bool){return true;} void clearDisplay(){memset(b,0,sizeof b);} void display(){memcpy(SHOWN,b,sizeof b);FRAMES++;}
void drawPixel(int16_t x,int16_t y,uint16_t c)override{if(x<0||y<0||x>127||y>63){printf("OUT OF BOUNDS %d %d\n",x,y);return;}b[y][x]=c;}};
