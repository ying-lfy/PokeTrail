#pragma once
#include "settlecheck.hpp"
namespace trail {
inline void orbitQA(){
 for(int id=0;id<Count;id++){
  for(float period:{.282f,.397f,.603f,1.04f}){
   int falls=0,drops=0,cases=0,interrupted=0,late=0;
   float turn=0,maxJerk=0,maxStep=0,left=100,total=0,holdDrift=0,bodySpin=0;
   for(int hz:{60,120,165})for(int direction:{1,-1})for(int n=0;n<6;n++){
    float radius=n%3==0?.374f:n%3==1?.5f:.702f;
    Pet m;m.cfg.size=n%2==0?42:86;m.cfg.theme=id;
    float size=float(m.cfg.size),dt=1.f/hz;
    V mid{460,320},point=mid+V{-size*radius,0};
    m.reset(point);
    if(n==5)m.event(Event::Down);
    float how=0,up=0,hit=-1,worst=0,wind=0,angle=0;
    V last=m.anchor,step{},stop{};bool once=false;
    for(int k=1;k<hz*(period*3.1f+2.4f);k++){
     float t=k*dt,u=min(t/period,3.06f);
     float a=(u*tau+.043f*sin(3*tau*u))*direction;
     V r=dir(pi+a)*radius;r.y*=.957f;
     V p=mid+r*size;
     if(n%2)p={round(p.x),round(p.y)};
     if(n==5&&k==int(hz*(period*3.09f)))m.event(Event::Up);
     if(hit>0&&n==4&&t>hit+.48f&&!once){
      m.event(Event::Down);m.event(Event::Up);interrupted++;once=true;
     }
     float prev=m.view.yaw,old=m.view.roll;
     m.advance(p,dt);
     require(m.tip.x==p.x&&m.tip.y==p.y,"hotspot shifted when dizzy");
     angle=wrap(m.view.yaw-prev);
     auto& d=m.dizzy;
     if(d.active()&&d.age>=0&&hit<0){falls++;hit=t;left=min(left,abs(wind)/tau);total+=t/period;}
     if(hit<0&&u<3.f)wind+=angle;
     if(d.active()){
      how=max(how,d.down);
      V dx=m.anchor-last;
      maxStep=max(maxStep,dx.len()/size);
      maxJerk=max(maxJerk,(dx-step).len()/size);
      turn=max(turn,abs(angle)/dt);
      if(d.exit==0&&d.age>.61f&&d.age<1.45f){
       if(up>0)holdDrift=max(holdDrift,(m.anchor-stop).len()/size);
       else stop=m.anchor;
       up+=dt;bodySpin=max(bodySpin,abs(angle)/dt);
      }
      if(d.down>.85f)worst=max(worst,abs(m.view.fall));
     }
     step=m.anchor-last;last=m.anchor;
    }
    if(how>.94f&&(id==Karp||worst>1.25f))drops++;
    if(m.dizzy.active()||abs(m.view.roll)>.37f||abs(m.view.fall)>.001f)late++;
    if(period<.88f&&n!=5&&hit<0)printf("miss #%d %.3f r%.3f %dHz dir=%d\n",id,period,radius,hz,direction);
    if((period>.88f||n==5)&&hit>=0)printf("false #%d at %.3f r%.2f\n",n,period,radius);
    cases++;
   }
   const int expected=period<.88f?30:0;
   printf("circle #%d %.3fs: %d/%d touched %d fell %d early exits %d late, %.2f laps, min %.2f body turns, %.1f rad/s hold %.2f, shift %.3f jerk %.3f steady %.3f\n",
    id,period,falls,cases,drops,interrupted,late,total/max(1,falls),left,turn,bodySpin,maxStep,maxJerk,holdDrift);
   require(falls==expected&&drops==expected&&late==0&&maxJerk<.07f&&holdDrift<.055f&&bodySpin<.6f,"turn recognition or recovery");
  }
 }
}
inline void holdQA(){
 for(int id=0;id<Count;id++){
  float worst=0,change=0,osc=0,minLength=10,maxLength=0,projection=0,peak=0,spin=0;
  for(int hz:{60,120,240})for(int size:{32,62,112}){
   Pet m;m.cfg.theme=id;m.cfg.size=size;
   V c{320,420};float dt=1.f/hz;
   m.reset(c);m.event(Event::Down);
   for(int k=0;k<8;k++){
    V d=dir(pi/4*k);V start=m.tip;
    for(int n=1;n<=hz*.73f;n++){
     float t=dt*n;
     V pos=start+d*(size*6.6f*min(t,.55f));
     float previous=m.view.yaw;
     m.advance(pos,dt);
     require((pos-m.tip).len2()==0,"left-drag offset");
     float rate=wrap(m.view.yaw-previous)/dt;
     change=max(change,abs(rate));
     if(t>.40f){
      float err=abs(wrap(m.view.yaw-Pursuit::face(d)));
      worst=max(worst,err/rad);
      V r=(m.tip-m.anchor)/float(size);
      projection=max(projection,abs(wrap(Pursuit::face(r)-Pursuit::face(d)))/rad);
      minLength=min(minLength,r.len());maxLength=max(maxLength,r.len());
      require(m.dragging&&m.hang>.985f,"drag pose released");
     }
    }
   }
   V goal=m.tip+V{float(size)*.5f,0};
   for(int j=0;j<hz*3;j++){
    float u=float(j)/hz;
    V p=goal+dir(pi+tau*u)*(.5f*float(size));
    float previous=m.view.yaw;
    m.advance(p,dt);
    if(j>hz)osc+=wrap(m.view.yaw-previous);
    require(!m.dizzy.active(),"dragging induced dizziness");
   }
   spin=max(spin,abs(abs(osc)-2*tau));osc=0;
   m.event(Event::Up);
   for(int i=0;i<hz;i++)m.advance(m.tip,dt);
   require(m.gripWeight.x<.0001f,"hand did not release");
  }
  printf("hold #%d bearing %.1f deg, rate %.1f rad/s, contact %.1f deg, radius %.2f-%.2f, lost %.2f rad on two circles\n",id,worst,change,projection,minLength,maxLength,spin);
  require(worst<2.f&&change<19&&projection<24.f&&minLength>.245f&&maxLength<.86f&&spin<.31f,
      "held cursor, orientation or grip position");
 }
}
inline void playQA(){
 for(float period:{.203f,.275f,.361f,.438f,.555f,.721f,1.04f})for(float radius:{.3f,.476f,.737f,1.03f}){
  int hits=0,errors=0,total=0,count=0;
  float biggest=0,angle=0,peak=0,slow=100;
  for(int id=0;id<Count;id++)for(int hz:{60,144})for(int direction:{1,-1})for(int branch=0;branch<2;branch++){
   Pet m;m.cfg.theme=id;float size=65;m.cfg.size=65;
   V point{400,400};m.reset(point);
   if(branch==1)for(int k=0;k<hz*.7f;k++)m.advance(m.tip+V{5*size/hz,0},1.f/hz);
   V mid=branch?m.tip:m.anchor;
   V r=m.tip-mid;
   float start=branch?.25f*pi:r.angle();
   float dt=1.f/hz,sum=0,high=0,maxDrift=0;
   bool triggered=false;
   for(int i=1;i<=int((period*3.58f+.48f)*hz);++i){
    float t=i*dt,u=min(3.58f,t/period);
    float a=start+direction*(u*tau+.12f*sin(tau*u*2));
    V p=mid+dir(a)*(size*radius*(1+.088f*sin(2.3f*tau*u)));
    p.y=mid.y+(p.y-mid.y)*.92f;
    float prev=m.view.yaw;
    m.advance({round(p.x),round(p.y)},dt);
    if(m.dizzy.active()&&m.dizzy.age>=.12f){
     if(!triggered){
      if(period>.88f&&hits<3)printf("false #%d %dHz dir %d branch %d time %.3fs radius %.3f\n",id,hz,direction,branch,t,radius);
      hits++;angle+=abs(sum)/tau;slow=min(slow,abs(sum)/tau);peak=max(peak,high);biggest=max(biggest,maxDrift);
     }
     triggered=true;
    }
    if(!triggered){
     sum+=wrap(m.view.yaw-prev);
     if(u>1.16f&&!m.dizzy.active())maxDrift=max(maxDrift,(m.path.feet-mid).len()/size);
     high=max(high,abs(wrap(m.view.yaw-prev))/dt);
    }
    if((m.tip-V{round(p.x),round(p.y)}).len2()>.01f)errors++;
   }
   total++;
  }
  printf("off-centre %.3fs r%.3f %d/%d triggered, avg/min turns %.2f/%.2f peak %.2f centre %.2f, marker %d\n",period,radius,hits,total,angle/max(1,hits),slow,peak,biggest,errors);
  require(errors==0&&hits==(period<.88f?total:0),"rapid or slow off-centre winding");
 }
}
inline void interruptQA(){
 for(int id=0;id<Count;id++){
  int count=0;float peak=0,vel=0,ang=0,delta=0,blink=0,which=0,accTime=0;
  for(int offset:{6,21,32,48,69,107,145})for(int kind=0;kind<4;kind++){
   Pet p;p.cfg.theme=id;p.cfg.size=62;p.reset({386,480});V mid=p.path.feet;
   int hit=0;Pulse test;
   V from{};
   for(int j=1;j<344;j++){
    float t=j/120.f;
    V q=mid+dir(pi+tau*t/.361f)*31.f;
    if(hit&&j>=hit+offset){
     if(j==hit+offset){
      from=q;
      if(kind==1)p.event(Event::Wheel,-1);
      if(kind==0||kind==2)p.event(Event::Down);
      if(kind==2)p.event(Event::Up);
     }
     if(kind==0&&j==hit+offset+42)p.event(Event::Up);
     float d=(j-hit-offset)/120.f;
     q=from+V{1,-.3f}*((kind==0||kind==3)?min(335.f,870.f*d):0.f);
    }
    p.advance(q,1.f/120);
    if(!hit&&p.dizzy.active()){hit=j;count++;}
    if(hit)test.add(p,(j-hit)/120.f);
   }
   require(!p.dizzy.active(),"fall did not recover");
   if(test.ddd.peak>peak){peak=test.ddd.peak;blink=test.ddd.stamp;which=kind*1000.f+offset;}
   vel=max(vel,test.dr.peak);ang=max(ang,test.heading.peak);
   if(test.ddAngle.peak>delta){delta=test.ddAngle.peak;accTime=test.ddAngle.stamp;}
  }
  printf("interrupt #%d x%d jerk %.2f at %.2f variant %.0f, shift %.2f px, turn %.2f deg, change %.2f deg at %.2f\n",id,count,peak,blink,which,vel,ang,delta,accTime);
  require(count==28&&peak<3.4f&&ang<23&&delta<7.f,"interruption jerk or incomplete recovery");
 }
}
inline void stepQA(){
 // Count impulses, then project the skinned contact of each planted foot
 // to verify the two feet take turns supporting the moving torso.
 for(int id=0;id<=Ember;id++){
  float worst=0,slip=0,dx=0,delay=0,stepDown=0;
  int clips=0,shortest=20,smallest=10;
  for(int hz:{60,120,240})for(int size:{40,62,112})for(int power:{56,100}){
   Pet p;p.cfg.theme=id;p.cfg.size=size;p.cfg.power=power;
   p.reset({380,450});float dt=1.f/hz;
   for(int i=0;i<hz;i++)p.advance(p.tip+V{float(size)*6.75f*dt,0},dt);
   int small=0,steps=0,prev=-1;bool up[2]{};
   constexpr int legs[][2]={{47,51},{29,33},{52,57},{39,43}};
   V before=p.anchor,prior[2]={};
   float distance=0,fixed=0,lastHeight=0,a0=0,highest=0;
   Pulse pulse;
   for(int j=1;j<=2*hz;j++){
    p.advance(p.tip,dt);float t=j*dt;
    if(t>.5f){
     pulse.add(p,t-.5f);
     dx=max(dx,(p.anchor-before).len()/size/dt);
    }
    V feet[2];float velocity[2];
    for(int k=0;k<2;k++){
     feet[k]=surfaceCenter(p,legs[id][k]);
     velocity[k]=abs(feet[k].x-prior[k].x);
     prior[k]=feet[k];
     float u=p.view.detail.toe[k].z;
     if(!up[k]&&u>.027f){
      up[k]=true;
      if(t<.6f)small++;
      else {
       steps++;
       require(prev!=k,"repeated same foot");
       prev=k;
      }
     }
     if(up[k]&&u<.011f)up[k]=false;
    }
    if(t>.78f&&t<1.53f){
     distance+=abs(p.anchor.x-before.x);
     fixed+=min(velocity[0],velocity[1]);
     highest=max(highest,abs(p.anchor.y-before.y)/size/dt);
    }
    before=p.anchor;
   }
   worst=max(worst,pulse.ddd.peak*62.f/size);
   slip=max(slip,fixed/max(1.f,distance));stepDown=max(stepDown,highest);
   shortest=min(shortest,steps);smallest=min(smallest,small);
   clips++;
  }
  require(shortest>=5&&smallest==2&&slip<.43f&&stepDown<.53f&&worst<1.42f,"lost contact during sidestep");
  printf("steps #%d x%d: settling %d, parking %d, contact drift %.3f, speed %.2f vertical %.2f, jerk %.2f\n",
        id,clips,smallest,shortest,slip,dx,stepDown,worst);
 }
}
inline void shellQA(){
 float minimum=99,maximum=0;
 for(int hz:{60,120,144,240})for(int sign:{-1,1}){
  Pet p;p.cfg.theme=Turtle;p.reset({400,250});p.event(Event::Wheel,float(sign));
  float yaw=p.view.yaw;bool seen=false;
  for(int j=0;j<=hz;j++){
   p.advance(p.tip,1.f/hz);
   float turn=sign*wrap(p.view.yaw-yaw)/rad;
   if(!seen&&p.view.detail.withdraw>.57f){
    seen=true;minimum=min(minimum,turn);maximum=max(maximum,p.view.detail.withdraw);
   }
  }
  require(seen,"no intermediate tuck");
 }
 printf("shell is already turning %.1f deg before %.2f retraction\n",minimum,maximum);
 require(minimum>9.f&&maximum<.74f,"rotation waited for retraction");
}
inline void quietQA(){
 for(int id=0;id<Count;id++){
  Pet a,b;a.cfg.theme=b.cfg.theme=id;a.reset({240,310});b.reset(a.tip);
  a.event(Event::Down);b.event(Event::Down);
  for(int k=0;k<190;k++){
   a.advance(a.tip,1.f/120);
   b.advance(k<61?b.tip:b.tip+V{4.f,-3.f},1.f/120);
  }
  float error=0;
  if(id!=Karp){
   for(int j=0;j<model(id).nb;j++){
    auto u=a.rig.pose[j],v=b.rig.pose[j];
    error=max(error,(u.pos-v.pos).len());
    auto q=u.rot,r=v.rot;
    error=max(error,1-abs(q.x*r.x+q.y*r.y+q.z*r.z+q.w*r.w));
   }
   require(error<.0012f,"holding and dragging changed the underlying pose");
  }
  a.reset({300,320});
  float ear=0,tail=0,fin=0,step=0;int left=-1,right=-1,n=0;
  for(int k=0;k<1530;k++){
   a.advance(a.tip,1.f/120);auto& d=a.view.detail;
   if(k>=10*120)continue;
   ear=max(ear,abs(d.flick[0]-d.flick[1]));
   if(abs(d.flick[0])>.095f&&left<0)left=k;
   if(abs(d.flick[1])>.095f&&right<0)right=k;
   tail=max(tail,abs(d.curl[1]));fin=max(fin,abs(d.fin));
   for(auto toe:d.toe)step=max(step,toe.z);
   n+=a.activeDetail();
  }
  printf("idle #%d pose diff %.6f ears %.2f at %d/%d tail %.2f fin %.2f paw %.3f high refresh %.2f\n",
        id,error,ear,left,right,tail,fin,step,n/1200.f);
  if(id==Pika||id==Bulb||id==Mew)require(ear>.13f&&left>=0&&right>=0&&left!=right,"missing independent left and right ear actions");
  if(id!=Bulb)require(tail>.04f,"missing idle tail wave");
  if(id==Karp)require(fin>.25f,"missing fin movement");
  if(id<=Ember)require(step>.034f,"missing toe accent");
  require(a.nap>1.f&&n<725,"idle or sleep did not settle");
 }
}
}
