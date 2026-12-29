#pragma once
#include <Arduino.h>
struct TwoWire{uint8_t a; void begin(int,int,uint32_t){} void beginTransmission(uint8_t x){a=x;} int endTransmission(){return OLED_UP&&a==0x3C?0:2;}}; extern TwoWire Wire;
