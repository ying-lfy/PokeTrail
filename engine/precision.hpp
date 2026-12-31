#pragma once
#include "pivot.hpp"
namespace trail {
struct CircleStats {
 int samples=0,badTop=0,badTurn=0,badDot=0,rev=0;
 float dx=0,dy=0,error=0,atBack=0,top=50,wander=0,peak=0,ang=0,maxFast=0;
 void run(int id,int s,int hz,float duration,float sign,float start,float r,bool noisy,bool quantize,float power){
  Pet m;m.cfg.theme=id;m.cfg.size=s;m.cfg.power=int(power);
  V center{667,516};
  int frames=int(round(duration*hz));
  float R=r*s,dt=1.f/hz;
  auto point=[&](float u){
   float a=start+sign*tau*u;
   if(noisy)a+=.135f*sin(3.f*a);
   V offset=dir(a)*R;
   if(noisy){
    offset.x=offset.x*1.13f+R*.048f*cos(6.f*a);
    offset.y=offset.y*.89f+R*.037f*sin(5.f*a);
   }
   if(quantize)offset={round(offset.x),round(offset.y)};
   return center+offset;
  };
  m.reset(point(0));float angle=0,sum=0;
  // The true bearing is measured from the animal's moving support point.
  // Retain the screen-space checks as well, including the top crossing.
  float gazeSum=0;
  V a{1.e5f,1.e5f},b=-a;
  for(int i=1;i<=2*frames;i++){
   V p=point(float(i)/frames);
   float last=m.path.yaw.a;
   // These two-lap measurements isolate gaze tracking during cooldown.
   if(duration<.88f)m.dizzy.age=Dizzy::duration+.01f;
   m.advance(p,dt);
   float step=wrap(m.path.yaw.a-last);
   if(m.tip.x!=p.x||m.tip.y!=p.y)badDot++;
   if(i<=frames)continue;
   angle+=step;
   V to=p-center;
   float err=abs(wrap(m.view.yaw-Pursuit::face(to)))/rad;
   sum+=err;peak=max(peak,err);
   gazeSum+=abs(wrap(m.view.yaw-Pursuit::face(p-m.path.feet)))/rad;
   if(step*sign>rad*1.25f)rev++;
   maxFast=max(maxFast,m.fast);
   if(to.y<0&&abs(to.x)<R*.135f){
    top=min(top,(m.anchor.y-m.tip.y)/s);
    atBack=max(atBack,abs(wrap(m.view.yaw-pi))/rad);
    if(m.anchor.y<=p.y||cos(m.view.yaw)>-.55f)badTop++;
   }
   a.x=min(a.x,m.anchor.x);a.y=min(a.y,m.anchor.y);b.x=max(b.x,m.anchor.x);b.y=max(b.y,m.anchor.y);
   if(i==frames*2){
    float ea=abs(angle+sign*tau)/rad;
    ang=max(ea,ang);
    if(ea>(noisy?26.f:15.f))badTurn++;
    wander=max(wander,gazeSum/frames);
   }
  }
  dx=max(dx,(b.x-a.x)/s);dy=max(dy,(b.y-a.y)/s);
  error=max(error,sum/frames);
  samples++;
 }
 void result(const char* which,bool compact){
  printf("%s %d sequences | worst XY %.3f %.3f | mean <=%.2f deg, peak %.2f | min top gap %.3f, max back error %.2f | bad turn %d max turn error %.2f | bad top %d, wrong pin %d | stutter steps %d fast %.2f\n",which,samples,dx,dy,error,peak,top,atBack,badTurn,ang,badTop,badDot,rev,maxFast);
  require(samples&&badTurn==0&&badDot==0&&badTop==0&&rev==0,"turn, hotspot, or upward-facing regression");
  printf("mean facing error from actual support %.2f deg\n",wander);
  require(top>.007f&&wander<17.f,"lost sight of pointer");
  if(compact)require(dx<.43f&&dy<.44f&&peak<26.f&&error<17.f&&maxFast<.34f,"sprinting through a close turn");
  else require(dx<1.23f&&dy<1.23f&&peak<70.f&&error<46.f,"excessive reach on a broad turn");
 }
};
inline void pivotQA(){
 CircleStats standard,freehand,different,tight;
 for(int id=0;id<6;id++)for(int s:{32,62,112})for(float sign:{1.f,-1.f}){
  for(int hz:{30,60,120,165})for(float duration:{.55f,1.05f,1.5f,3.0f})
   for(float start:{0.f,-pi*.5f,pi,pi*.5f})
    standard.run(id,s,hz,duration,sign,start,.5f,false,true,56);
  // Some users judge size by the width of the torso, excluding the tail.
  for(float r:{.28f,.33f,.372f})for(float duration:{.83f,1.35f,2.42f})
   tight.run(id,s,120,duration,sign,pi,r,false,true,56);
  for(float r:{.405f,.515f,.68f})
   for(float duration:{.9f,1.64f,2.62f}){
    freehand.run(id,s,120,duration,sign,pi*.5f,r,true,true,56);
    // 0% is now a deliberately slow walk, so the sweep starts where the
    // footing is still expected to keep up with a fast orbit.
    for(int power:{50,100})different.run(id,s,60,duration,sign,0,r,false,true,float(power));
   }
 }
 standard.result("body diameter",true);freehand.result("freehand",false);different.result("scale",false);tight.result("torso",false);
}

inline void circleSheet(){
 Paint g;Surface s;s.create(g,1480,1140);
 g.begin();g.clear(0xffffff,1);
 for(int id=0;id<Count;id++){
  Pet p; p.cfg.theme=id;p.cfg.size=95;
  V c{0,0};p.reset({-47.5f,0});
  for(int i=1;i<=400;++i){
   float a=pi+tau*float(i)/200;
   V point=c+dir(a)*47.5f;
   p.advance(point,1/120.f);
   if(i<200||i>=400||i%25)continue;
   int j=(i-200)/25;
   V pos{92.5f+185*j,116.f+190*id};
   g.rt->SetTransform(Matrix3x2F::Translation(pos.x,pos.y));
   R frame=rect(-91,-115,182,188);
   g.clip(frame);g.fill(frame,themes[id].paper);
   for(int t=0;t<40;t++)g.dot(c+dir(tau*t/40)*47.5f,.85f,themes[id].ink,.33f);
   p.paint(g,false,j);g.unclip();
  }
 }
 check(g.end());snap(L"../checks/grounded.png",s);
}
inline void exits(){
 float maxJerk=0,largest=0,maxTurn=0,maxDist=0,maxSide=0,forwardLag=0;
 int count=0,bad=0;
 for(int id=0;id<6;id++)for(int k=0;k<8;k++)for(int j=0;j<8;j++){
  Pet m;m.cfg.theme=id;V start{409,338};
  m.reset(start+V{-31,0});
  for(int i=1;i<=160+20*k;i++)m.advance(start+dir(pi+tau*i/160)*31,1/120.f);
  V from=m.tip,axis=dir(j*pi*.25f),old=m.path.feet,dp{},coast=m.path.feet;
  for(int i=1;i<=94;i++){
   float heading=m.path.yaw.a;
   m.advance(from+axis*(3.50f*i),1/120.f);
   V step=m.path.feet-old;
   maxTurn=max(maxTurn,abs(wrap(m.path.yaw.a-heading))/rad);
   maxJerk=max(maxJerk,(step-dp).len());largest=max(largest,step.len());
   maxDist=max(maxDist,(m.anchor-m.tip).len());maxSide=max(maxSide,abs((m.path.feet-coast).dot(axis.perp())));
   if((m.path.feet-coast).dot(axis)<8.f)forwardLag=max(forwardLag,i/120.f);
   dp=step;old=m.path.feet;
  }
  if(abs(wrap(m.path.yaw.a-Pursuit::face(axis)))>.08f||m.fast<.9f)bad++;
  for(int i=0;i<240;i++)m.advance(m.tip,1/120.f);
  if(m.anchor.x<m.tip.x+.38f*m.currentSize||m.pace>.01f||m.path.marching)bad++;
  count++;
 }
 printf("exit %d faults %d | peak step %.2f px accel %.2f | speed %.1f deg/frame lag %.2fs | distance %.1f cross %.1f\n",count,bad,largest,maxJerk,maxTurn,forwardLag,maxDist,maxSide);
 require(!bad&&largest<7&&maxJerk<2.4f&&forwardLag<.28f&&maxTurn<10.8f,"could not leave a turn and settle smoothly");
}

inline void startQA(){
 constexpr int hz=120;
 for(int start=0;start<4;++start){
  float worst[8]={},maxHeight=0,accel=0,err[8]={},maxYawStep=0,maxYawChange=0;
  for(int id=0;id<6;id++)for(int dirn:{1,-1})for(int duration:{96,180,288}){
   Pet p;p.cfg.theme=id;
   V c{210,260};float phase=pi*start*.5f;
   p.reset(c+dir(phase)*31);V base=p.path.feet,vel{};float yaw=p.view.yaw,turn=0;
   for(int i=1;i<=duration;i++){
    V target=c+dir(phase+dirn*tau*i/duration)*31;
    target={round(target.x),round(target.y)};
    p.advance(target,1.f/hz);
    V dv=p.path.feet-base;
    float angle=wrap(p.view.yaw-yaw)/rad;
    maxYawStep=max(maxYawStep,abs(angle));maxYawChange=max(maxYawChange,abs(angle-turn));
    yaw=p.view.yaw;turn=angle;
    accel=max(accel,(dv-vel).len());base=p.path.feet;vel=dv;
    if(i%(duration/8)==0){
     int f=i/(duration/8)-1;V ray=target-c;
     worst[f]=max(worst[f],(p.path.feet-c).len());
     err[f]=max(err[f],abs(wrap(Pursuit::face(ray)-p.view.yaw))/rad);
     if(ray.y< -30&&f>=2)maxHeight=max(maxHeight,p.tip.y-p.anchor.y);
    }
   }
  }
  printf("first %d, peak acceleration %.2f px: ",start,accel);
  for(int i=0;i<8;i++)printf("%.1fpx/%.0fdeg ",worst[i],err[i]);
  printf(" top wrong by %.2f\n",maxHeight);
  require(maxHeight<.01f && accel<1.f,"bad top alignment or position jump on first arc");
  // At entry tests from opposite sides must respect inertia. The centre
  // is unknown to the simulation, so a snap to it is itself a defect.
  require(maxYawStep<10.5f&&maxYawChange<2.8f,"angular jump during approach");
  require(worst[3]<31.f&&worst[7]<15.5f&&err[7]<30.f,"lost a close turn");
  if(start==2)require(worst[0]<6.f&&worst[1]<7.f,"jumped from resting position");
 }
}
}
