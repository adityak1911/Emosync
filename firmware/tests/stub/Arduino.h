#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cmath>
#include <string>
#define ARDUINO 10819
#define HIGH 1
#define LOW 0
#define INPUT_PULLDOWN 9
#define INPUT_PULLUP 5
#define PROGMEM
#define F(x) x
typedef bool boolean; typedef uint8_t byte;
#include <cstdlib>
inline long random(long a,long b){return a+rand()%(b-a);}
inline long random(long a){return rand()%a;}
extern uint32_t T; extern int PIN; extern uint32_t DUTY; extern bool OLED_UP;
inline uint32_t millis(){return T;}
inline void pinMode(int,int){} inline int digitalRead(int){return PIN;}
inline bool ledcAttach(int,int,int){return true;} inline bool ledcWrite(int,uint32_t d){DUTY=d;return true;}
struct __FlashStringHelper; 
struct String{std::string s; const char*c_str()const{return s.c_str();} unsigned length()const{return s.size();}};
struct Print{ virtual size_t write(uint8_t)=0; virtual ~Print(){} void print(const char*s){while(*s)write(*s++);} void print(char c){write(c);} void print(uint32_t v){char b[16];snprintf(b,16,"%u",v);print(b);} };
struct SerialT{ void println(const char*s){puts(s);} void printf(const char*f,...){va_list a;va_start(a,f);vprintf(f,a);va_end(a);} }; extern SerialT Serial;
