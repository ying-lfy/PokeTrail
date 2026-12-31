#pragma once
#ifndef TRAIL_PORTABLE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define OEMRESOURCE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite_1.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <shellscalingapi.h>
#endif
#include <algorithm>
#include <cstring>
#include <limits>
#include <cassert>
#include <numeric>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <deque>
#include <map>
#include <memory>
#ifndef TRAIL_PORTABLE
#include <mutex>
#include <thread>
#include <atomic>
#endif
#include <cstdio>
#include <stdexcept>
#include <functional>
#include <utility>
#include <cstddef>
#include <initializer_list>
#ifndef TRAIL_PORTABLE
#include <timeapi.h>
#include <mmreg.h>
#include <mmsystem.h>

#pragma comment(lib,"d2d1")
#pragma comment(lib,"dwrite")
#pragma comment(lib,"windowscodecs")
#pragma comment(lib,"user32")
#pragma comment(lib,"gdi32")
#pragma comment(lib,"shell32")
#pragma comment(lib,"shcore")
#pragma comment(lib,"dwmapi")
#pragma comment(lib,"ole32")
#pragma comment(lib,"winmm")
#pragma comment(lib,"advapi32")

#endif
#ifdef small
#undef small
#endif
namespace trail {
#ifndef TRAIL_PORTABLE
using Microsoft::WRL::ComPtr;
#endif
using std::vector;
using std::array;
using std::wstring;
using std::min;
using std::max;
using std::clamp;
using std::abs;
using std::sin;
using std::cos;
using std::sqrt;
using std::exp;
using std::pow;
using std::atan2;
using std::floor;
using std::round;
using std::move;
using std::hypot;
#ifdef TRAIL_PORTABLE
using BYTE=unsigned char;
struct R{float left,top,right,bottom;};
#else
using D2D1::Matrix3x2F;
using D2D1::Point2F;
using D2D1::SizeU;
using D2D1::RectF;
using D2D1::ColorF;
using R = D2D1_RECT_F;
#endif
using C = uint32_t;
[[noreturn]] inline void invalidData(const char* message){
#ifdef TRAIL_PORTABLE
 (void)message;__builtin_trap();
#else
 throw std::runtime_error(message);
#endif
}
constexpr float pi=3.14159265358979f, tau=pi*2, rad=pi/180;
#ifndef TRAIL_PORTABLE
inline void check(HRESULT hr){ if(FAILED(hr)){ char b[32]; sprintf_s(b,"Render error %08lX",(unsigned long)hr);throw std::runtime_error(b); } }
inline double seconds(){ static const double hz=[](){LARGE_INTEGER f;QueryPerformanceFrequency(&f);return double(f.QuadPart);}(); LARGE_INTEGER t;QueryPerformanceCounter(&t);return double(t.QuadPart)/hz; }
#endif
inline float sat(float a){return clamp(a,0.f,1.f);}
inline float sq(float a){return a*a;}
inline float mix(float a,float b,float t){return (b-a)*t+a;}
inline float ease(float t){return t*t*(3.f-2.f*t);}
inline float smooth(float a,float b,float t){return ease(sat((t-a)/(b-a)));}
inline float out3(float x){x=1-sat(x);return 1-x*x*x;}
inline float gauss(float x){return exp(-x*x);}
inline float at(float x,float c,float w){return gauss((x-c)/w);}
inline float follow(float value,float target,float rate,float dt){return mix(value,target,1-exp(-rate*dt));}
inline float wrap(float a){return a-tau*floor((a+pi)/tau);}
struct V {
 float x=0,y=0;
 V()=default;
 constexpr V(float a,float b):x(a),y(b){}
 V operator+(V b)const{return {x+b.x,y+b.y};}
 V operator-(V b)const{return {x-b.x,y-b.y};}
 V operator-()const{return {-x,-y};}
 V operator*(float t)const{return {x*t,y*t};}
 V operator/(float t)const{return {x/t,y/t};}
 V& operator+=(V b){x+=b.x;y+=b.y;return *this;}
 V& operator*=(float t){x*=t;y*=t;return *this;}
 float len2()const{return x*x+y*y;}
 float len()const{return sqrt(x*x+y*y);}
 V unit()const{return *this/max(0.00001f,len());}
 float dot(V b)const{return x*b.x+y*b.y;}
 V perp()const{return {-y,x};}
 float angle()const{return atan2(y,x);}
#ifndef TRAIL_PORTABLE
 operator D2D1_POINT_2F()const{return Point2F(x,y);}
#endif
};
inline V dir(float a){return {cos(a),sin(a)};}
inline V rot(V v,float a){auto d=dir(a);return d*v.x+d.perp()*v.y;}
inline V mix(V a,V b,float t){return a+(b-a)*t;}
inline float width(R r){return r.right-r.left;}
inline float height(R r){return r.bottom-r.top;}
inline R rect(float x,float y,float w,float h){return {x,y,x+w,y+h};}
inline V middle(R r){return {(r.left+r.right)*.5f,(r.top+r.bottom)*.5f};}
inline bool contains(R r,V p){return p.x>=r.left&&p.x<r.right&&p.y>=r.top&&p.y<r.bottom;}
inline R around(V p, float x,float y){return {p.x-x,p.y-y,p.x+x,p.y+y};}
inline R around(V p, float x){return around(p,x,x);}
inline R inset(R r,float a){return {r.left+a,r.top+a,r.right-a,r.bottom-a};}
inline void include(R& r,V p,float d){r={min(r.left,p.x-d),min(r.top,p.y-d),max(r.right,p.x+d),max(r.bottom,p.y+d)};}
struct Rng {
 unsigned seed=3765465u;
 uint32_t next(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
 float get(){return (next()>>8)*(1.f/16777216.f);}
 float range(float a,float b){return mix(a,b,get());}
};
inline int byte(float x){return int(clamp(x+.5f,0.f,255.f));}
inline C rgb(float r,float g,float b){return (byte(r)<<16)|(byte(g)<<8)|byte(b);}
inline C blend(C a,C b,float f){return rgb(mix(float(a>>16),float(b>>16),f),mix(float((a>>8)&255),float((b>>8)&255),f),mix(float(a&255),float(b&255),f));}
inline uint32_t pixel(C color,float a=1){a=sat(a);return (uint32_t(byte(a*255))<<24)|rgb((color>>16)*a,((color>>8)&255)*a,(color&255)*a);}
constexpr C Black=0x111111,White=0xffffff,Yellow=0xffd62c;
constexpr int Smallest=32,DefaultSize=62,Biggest=112,Count=6;
enum Species { Pika, Turtle, Bulb, Ember, Mew, Karp };
struct Theme{
 int dex;
 const wchar_t *cn,*en;
 C accent,paper,ink;
 float unit,center,standYaw,movingYaw,walk,run;
};
constexpr Theme themes[]={
 {25,L"皮卡丘",L"Pikachu",0xffcb20,0xfff1ba,0x895017,.52f,.237f,37,63,.72f,.385f},
 {7,L"杰尼龟",L"Squirtle",0x42bded,0xd3f1ff,0x195b80,.47f,.219f,34,58,.72f,.445f},
 {1,L"妙蛙种子",L"Bulbasaur",0x32cf9f,0xd2f4e3,0x146053,.825f,.347f,32,55,.68f,.38f},
 {4,L"小火龙",L"Charmander",0xff832d,0xffe3c6,0x91380e,.64f,.297f,37,60,.74f,.465f},
 {151,L"梦幻",L"Mew",0xfa90c0,0xffe1ef,0x9b3b73,.528f,.24f,28,54,1.36f,.75f},
 {129,L"鲤鱼王",L"Magikarp",0xff5740,0xffdcd4,0x9e3024,1.04f,.42f,48,57,.62f,.475f},
};
struct Settings{
 int theme=0,size=DefaultSize,power=56;
 bool keep=false,night=false,outline=true,effects=true,nap=true,autoSwitch=true;
 const Theme& colors()const{return themes[clamp(theme,0,Count-1)];}
 float strength()const{return power*.01f;}
};
inline float cycle(float t){return t-floor(t);}
inline float signf(float x){return x>=0?1.f:-1.f;}
inline bool valid(int i){return i>=0&&i<Count;}
}
