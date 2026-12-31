#pragma once
#include "pursuit.hpp"
#include "render.hpp"
#include "forms.hpp"
namespace trail {
// Measure the pointer in screen space. A chasing pet can be outside the
// loop on the first lap, so its moving feet must never define the centre.
// All samples are local, in logical pixels. No change to the live hotspot.
struct Winding {
 struct Point {V p;float dt=0,yaw=0;};
 struct Arc {V center;float radius=0,laps=0,yaw=0,age=0;};
 static constexpr float horizon=1.22f,threshold=1.455f;
 static constexpr int capacity=128;
 array<Point,capacity> points{};
 int next=0,count=0;
 float quiet=0,elapsed=0,turn=0;
 Arc arc;
 void clear(){next=count=0;quiet=elapsed=turn=0;arc={};}
 const Point& back(int n)const{return points[(next-1-n+capacity)%capacity];}
 bool add(V p,float dt,float motion,float speed,float size){
  quiet=motion>.0001f?0:quiet+dt;
  if(quiet>.163f||motion>max(360.f,5.f*size)){clear();return false;}
  elapsed+=dt;turn+=speed*dt;
  if(elapsed<.010f||motion<=.0001f)return false;
  points[next]={p,elapsed,turn};
  count=min(count+1,capacity);next=(next+1)%capacity;
  elapsed=turn=0;arc={};
  float age=0,yaw=0,length=0,check=.155f;
  V lo=p,hi=p;
  float limit=max(224.f,3.45f*size);
  // Examine overlapping suffixes. A long straight stroke before the
  // gesture should neither count towards it nor hide a tight second lap.
  for(int n=1;n<count;n++){
   auto& b=back(n-1);V a=back(n).p;
   age+=b.dt;yaw+=b.yaw;
   if(age>horizon)break;
   lo.x=min(lo.x,a.x);lo.y=min(lo.y,a.y);hi.x=max(hi.x,a.x);hi.y=max(hi.y,a.y);
   length+=(a-b.p).len();
   if(n<8||age<check)continue;
   V axes=(hi-lo)*.5f,center=lo+axes;
   float large=max(axes.x,axes.y),small=min(axes.x,axes.y);
   if(large>limit)break;
   if(large<10.f||small<max(6.4f,.318f*large)||length<.675f*pi*(axes.x+axes.y))continue;
   if(n+1<count&&age+back(n).dt<=horizon)check=age+.042f;
   // Use the handedness of a complete orbit, not the speed of a few
   // samples near the nose. Normalize the two axes for elliptical loops.
   V prev{};float angle=0,travel=0,radius=0,area=0;
   int innerCount=0;float inside=2;
   // A stroke through the centre can create half a turn in a single
   // report. Limit its angular contribution relative to this window.
   float maxRate=3.7f*tau*threshold/age;
   for(int j=n;j>=0;j--){
    V offset=back(j).p-center;
    V ray{offset.x/axes.x,offset.y/axes.y};
    radius=max(radius,offset.len2());
    inside=min(inside,ray.len2());
    if(ray.len2()<.058f)innerCount++;
    if(j!=n){
     float cross=ray.perp().dot(prev);
     float da=atan2(cross,prev.dot(ray));
     float span=.061f+maxRate*back(j).dt;
     area+=cross;angle+=clamp(da,-span,span);travel+=abs(da);
    }
    prev=ray;
   }
   float laps=abs(angle)/tau;
   if(laps<.70f||laps<=abs(arc.laps)||inside<.026f||innerCount>n/10||abs(angle)<.81f*travel||abs(area)<.48f*abs(angle))continue;
   arc={center,sqrt(radius),angle/tau,yaw,age};
   if(laps>=threshold)return true;
  }
  return false;
 }
};
// Estimate the short-lived support point for a very fast, sustained turn.
// The fit uses only recent pointer samples, never corrects the hotspot, and
// is rejected on straight strokes, reversals, tiny tremors and slow arcs.
struct RapidTurn{
 struct Point{V p;float dt;};
 array<Point,44> q{};
 int first=0,count=0;float duration=0,delay=0;
 Damped interest;
 V center{};
 float score(V dot,V feet,float size,float dt){
  delay+=dt;
  if(delay<.0061f)return -1;
  while(count&&(duration+delay>.269f||count==int(q.size()))){
   duration-=q[first].dt;first=(first+1)%q.size();count--;
  }
  q[(first+count)%q.size()]={dot,delay};duration+=delay;delay=0;count++;
  if(count<5||duration<.099f)return 0;
  V v[44],mean{};
  for(int i=0;i<count;i++){
   v[i]=(q[(first+i)%q.size()].p-dot)/size;mean+=v[i];
  }
  mean=mean/float(count);
  float xx=0,xy=0,yy=0;V rhs{};
  for(int i=0;i<count;i++){
   V d=v[i]-mean;
   xx+=d.x*d.x;xy+=d.x*d.y;yy+=d.y*d.y;
   rhs+=d*(.5f*d.len2());
  }
  float det=xx*yy-xy*xy;
  if(det<.047f*sq(xx+yy)||xx+yy<.009f*count)return 0;
  V offset{(yy*rhs.x-xy*rhs.y)/det,(xx*rhs.y-xy*rhs.x)/det};
  V mid=mean+offset;
  float r2=(xx+yy)/count+offset.len2();
  if(r2<sq(.21f)||r2>sq(1.43f))return 0;
  V aiming=dot+mid*size;
  if((aiming-feet).len2()>sq(1.24f*size))return 0;
  float area=0,all=0,spread=0;
  V last{};
  for(int i=0;i<count;i++){
   V d=v[i]-mid;
   float da=last.perp().dot(d);
   area+=da;all+=abs(da);spread+=sq(d.len2()-r2);
   last=d;
  }
  float span=abs(area)/r2,speed=span/max(.02f,duration-q[first].dt);
  float error=sqrt(spread/count)/r2;
  float weight=smooth(2.02f,3.22f,span)*smooth(11.58f,14.64f,speed)*
               smooth(.74f,.94f,abs(area)/max(1.e-5f,all))*(1-smooth(.21f,.42f,error));
  if(weight>.0001f){
   if(interest.x<.001f)center=aiming;
   else center=mix(center,aiming,1-exp(-dt*26.f));
  }
  return weight;
 }
 float goal=0;Damped assist;
 void sample(V dot,V feet,float size,float dt,bool off){
  if(off){
   count=first=0;delay=duration=goal=0;
  }else{
   float x=score(dot,feet,size,dt);
   if(x>=0)goal=x;
  }
  interest.to(goal,goal>interest.x?51.f:62.f,.96f,dt);
  float radius=(dot-center).len()/size;
  float error=(feet-center).len()/size;
  // A normal pet-sized turn already has a natural support. Correct it
  // only if the stroke is tight, wide or substantially off-centre.
  float needed=max(smooth(.065f,.19f,error),smooth(.045f,.163f,abs(radius-.49f)));
  assist.to(needed,37.f,.98f,dt);
 }
 float amount(V dot,float size)const{
  return sat(assist.x)*sat(interest.x)*(1-smooth(1.42f,1.75f,(center-dot).len()/size));
 }
};
struct Dizzy {
 RapidTurn search;
 Winding turns;
 Damped alignment;
 V spot,center,guide;
 float age=10,side=1,exit=1,heading=0,down=0,lock=0,hold=0,lights=0;
 float leadTime=0,carry=0,support=0,radius=0;
 vector<Vec> contactPoints;
 Damped contactY;
 bool hasContact=false;
 bool interrupted=false;
 static constexpr float duration=2.08f;
 // The fallen pose is held until the rise begins here: down is at its peak
 // for age .486..1.53 and up starts climbing at 1.53. A roster swap on this
 // beat lands between the two actions, so neither one is cut in half.
 static constexpr float handover=1.53f;
 bool active()const{return age<duration&&exit<1.f;}
 void interrupt(){turns.clear();if(active())interrupted=true;}
 void advance(const Pursuit& p,V dot,V diff,float size,float dt,bool busy){
  age=min(10.f,age+dt*(active()?1-ease(exit):1.f));
  search.sample(dot,p.feet,size,dt,busy||p.stillAge>.037f);
  if(!active()){
   if(age<duration+.78f||busy)turns.clear();
   else if(turns.add(dot,dt,diff.len(),p.yaw.v,size)){
    const auto& a=turns.arc;
    side=signf(a.laps);heading=-side*.19f;
    // Even if the marker laps the pet, let the body finish the turn
    // under its own momentum before losing balance.
    leadTime=clamp((tau*1.29f-side*a.yaw)/17.38f,.151f,.445f);
    age=-leadTime;exit=0;interrupted=false;
    spot=a.center;radius=a.radius;turns.clear();hasContact=false;
   }
  }
  // Start shifting the weight towards the support point only after
  // a convincing, fast first lap. Preserve the usual close-range gaze.
  float aim=0;
  if(active()){
   if(exit>0||busy||interrupted||(dot-spot).len()>max(2.25f*size,1.68f*radius+.57f*size))
    exit=sat(exit+dt*(busy||interrupted?6.9f:4.8f));
   if(exit>0&&(dot-spot).len()>size*1.35f)
    spot+=(p.feet-spot)*(1-exp(-dt*12.f));
   guide=spot;aim=(1-ease(exit))*(1-smooth(1.48f,1.98f,age));
  }else if(turns.arc.age>0&&turns.quiet<.046f){
   const auto& a=turns.arc;
   float laps=abs(a.laps);
   aim=smooth(.71f,1.02f,laps)*smooth(1.11f,1.34f,laps/a.age);
   aim*=max(smooth(.15f,.38f,(a.center-p.feet).len()/size),smooth(.57f,.83f,a.radius/size));
   if(aim>.0001f)guide=alignment.x<.001f?a.center:mix(guide,a.center,1-exp(-dt*27.f));
  }
  alignment.to(aim,aim>alignment.x?29.f:33.f,.968f,dt);
  float weight=sat(alignment.x);
  float local=search.amount(dot,size)*(1-weight);
  support=local+weight;center=mix(search.center,guide,weight/max(.00001f,support));
  if(!active()){down=hold=lock=lights=carry=0;return;}
  float fade=1-ease(exit);
  carry=side*fade*smooth(.0f,.068f,leadTime)*smooth(-leadTime,.057f-leadTime,age)*(1-smooth(-.027f,.051f,age));
  float fall=smooth(.158f,.486f,age);
  float up=smooth(1.53f,1.998f,age);
  hold=fade*smooth(0,.187f,age)*(1-smooth(1.533f,2.072f,age));
  down=fade*fall*(1-up);
  lock=fade*smooth(.024f,.19f,age)*(1-smooth(1.539f,1.97f,age));
  lights=fade*smooth(.116f,.355f,age)*(1-smooth(1.465f,1.81f,age));
 }
 void pose(const Rig& m,Pose& q,int id)const{
  if(!active()||hold<.00001f)return;
  if(id==Karp){
   m.sample(q,0,.24f,down);return;
  }
  // A brief search for balance, then the knees buckle. Let the head
  // and soft extremities follow the torso, reversing the timing on rise.
  m.sample(q,511,.105f+.5f*smooth(.0f,1.89f,age),hold*(1-down)*.64f);
  const auto& rest=forms(id).rest[side>0];
  for(int i=0;i<m.nb;i++){
   int tag=m.bones[i].tag;
   bool late=tag==4||tag==5||tag==12;
   bool neck=tag==1||tag==10;
   float delay=late?.115f:neck?.05f:0;
   float flop=smooth(.127f+delay,.434f+delay,age);
   float push=smooth(1.525f+delay*.8f,1.953f+delay*.43f,age);
   if(id==Turtle&&tag==5){
    // Sweep the tail clear before the shell tips onto its back.
    float across=smooth(.094f,.323f,age)*(1-smooth(1.803f,2.054f,age));
    q[i]=mix(q[i],rest[i],across*(1-ease(exit)));continue;
   }
   q[i]=mix(q[i],rest[i],flop*(1-push)*hold);
  }
  float lift=smooth(1.653f,1.833f,age)*(1-smooth(1.866f,2.036f,age))*(1-ease(exit));
  if(lift>.0001f){
   const auto& rise=forms(id).rise[side>0];
   for(int i=0;i<m.nb;i++)if(id!=Turtle||m.bones[i].tag!=5)q[i]=mix(q[i],rise[i],lift*.79f);
  }
  m.sample(q,281,.35f,down,2);
 }
 void apply(View& v,V& anchor,float size,int id,const Pose& q,float dt){
  if(!active()||hold<.00001f)return;
  float h=hold,fade=1-ease(exit);
  float load=at(age,.157f,.071f)*h;
  float toss=smooth(.16f,.494f,age);
  float fall=toss*(.44f+.56f*toss)*fade;
  float brace=at(age,1.568f,.089f)*h;
  float stand=smooth(1.589f,1.987f,age);
  float landed=fall*(1-stand);
  constexpr float turnOver[]={.054f,.636f,.15f,.102f,.195f,.817f};
  v.yaw-=side*turnOver[id]*landed;
  float hit=at(age,.493f,.046f)*h;
  float rebound=at(age,.591f,.064f)*h;
  float settle=at(age,.69f,.065f)*h;
  auto& d=v.detail;
  v.headYaw=mix(v.headYaw,.127f*side*sin(age*17.f)*(1-.88f*down),h);
  d.headRoll+=side*(.10f*sin(17.f*age)*h*(1-.92f*down)+.072f*rebound-.09f*brace);
  d.headPitch+=.11f*load+.094f*hit-.067f*rebound+.19f*brace;
  d.step*=1-h;d.beat*=1-h;
  v.tailYaw*=1-h;v.tailLift*=1-h;
  v.roll*=1-h;
  v.stretch*=1-h;
  if(id==Karp){
   // It already lies on a flank. A last reflex flick raises one edge,
   // then weight comes to rest on the curved side of the body.
   v.closed=v.closed||down>.79f;
   v.axle={0,1,0};
   v.fall=side*(.53f*at(age,.333f,.099f)*h-.14f*hit+.09f*rebound+.067f*landed-.17f*brace);
   d.slap=mix(d.slap,.79f*sin(age*27.f)*(1-.955f*down),h);
   d.fin+=.83f*load-.43f*hit+.27f*rebound;
  }else{
   constexpr float towardBack[]={.647f,.878f,.205f,.658f,.652f};
   constexpr float angle[]={1.715f,2.063f,1.385f,1.793f,1.746f};
   constexpr float height[]={.344f,.385f,.428f,.361f,.319f};
   float x=towardBack[id];
   v.axle={-x,side*sqrt(1-x*x),0};
   v.fall=angle[id]*landed-.165f*load+.071f*hit-
          (id==Turtle?.158f:.072f)*rebound+.023f*settle+.062f*brace;
   v.pitch=mix(v.pitch,mix(.31f,height[id],down),h);
   d.earPitch+=.127f*hit-.171f*rebound+.073f*settle;
   d.earTilt-=side*(.145f*down+.179f*hit-.065f*rebound);
   d.earBend+=.18f*rebound-.141f*settle;
   // A tiny overlap of the paws and a gradual tail settle after contact.
   float loose=at(age,.633f,.153f)*h;
   d.paw+=side*(.34f*loose+.71f*brace);
   for(int i=0;i<7;i++){
    float t=age-.498f-.022f*i;
    d.lift[i]+=.084f*sin(t*25)*at(t,.105f,.133f)*h;
    d.curl[i]+=side*.036f*sin(t*21)*at(t,.12f,.183f)*h;
   }
   // Residual motion has much less energy than the impact. Let the
   // two feet paddle in opposition on a shell, and one ear twitch.
   float after=at(age,.86f,.198f)*down;
   if(id==Turtle){
    float rollOver=at(age,.36f,.131f)+at(age,1.763f,.145f);
    d.curl[0]+=side*.56f*rollOver*fade;
    d.lift[0]+=.22f*rollOver*fade;
    d.paddle=after*.221f*sin(25*age);
    v.fall+=.036f*after*sin(19*age);
   }else if(id==Pika||id==Bulb||id==Mew){
    d.flick[side<0]+=.158f*after*sin(26*age);
    d.after[side<0]+=.138f*after*sin(26*age-1.1f);
   }else if(id==Ember)d.curl[3]+=.136f*after*sin(19*age);
   d.headPitch+=.023f*down*sin(6*age);
   v.dazed=smooth(.67f,.96f,down);
  }
  fit(v,id,q,h,landed,hit);
  float offset=v.floorZ*v.zoom*cos(v.pitch)/themes[id].unit;
  if(!hasContact){contactY={offset};hasContact=true;}
  else if(!interrupted&&exit<=0)contactY.to(offset,89.f,.89f,dt);
  v.contact*=1-smooth(0,.82f,exit);
  offset=contactY.x;
  // Maintain a consistent floor through impact. A small amount of
  // soft tissue compression absorbs the last bit of downward momentum.
  constexpr float baseline[]={.138f,.151f,.159f,.147f,.188f,.056f};
  constexpr float shift[]={.136f,.105f,.147f,.132f,.126f,.043f};
  float dx=side*(shift[id]*landed-.039f*load+.016f*hit-.014f*brace);
  float dy=baseline[id]+offset+.016f*hit-.012f*rebound+.003f*settle;
  if(id==Mew)dy-=.168f*(1-landed);
  if(id==Karp)dy-=.053f*at(age,.342f,.095f);
  anchor=mix(anchor,spot+V{dx,dy}*size,h);
 }
 void fit(View& v,int id,const Pose& q,float h,float landed,float hit){
  auto& d=v.detail;
  // Evaluate the actual skinned support points along world up. The
  // changing lowest limb sets center height. A shallow contact band
  // supplies the centre and width of the soft footprint in perspective.
  const auto& m=model(id);
  Projection camera(v,id);
  Mat bones[maxBones];m.skin(q,bones,v.headYaw,v.tailYaw,v.tailLift,d);
  float unit=themes[id].unit;
  float low=unit*10.f;
  contactPoints.clear();
  for(int j:m.support){
   const auto& a=m.vertices[j];
   Vec p{};
   for(int k=0;k<4&&a.w[k];k++)p+=bones[a.bone[k]].point(a.pos)*a.w[k];
   p=p-camera.center;
   float z=camera.up.dot(p);
   low=min(low,z);contactPoints.push_back({camera.x.dot(p),camera.back.dot(p),z});
  }
  float mass=0,sx=0,sy=0,xx=0;
  for(auto p:contactPoints){
   float k=sq(max(0.f,1-(p.z-low)/(.152f*unit)));
   mass+=k;sx+=p.x*k;sy+=p.y*k;xx+=sq(p.x)*k;
  }
  mass=max(.001f,mass);sx/=mass;sy/=mass;
  float spread=sqrt(max(.0f,xx/mass-sq(sx)));
  float scale=v.zoom/unit,cp=cos(v.pitch),sp=sin(v.pitch);
  v.floorZ=low;v.contact=h;
  float offset=low*scale*cp;
  v.shade={sx*scale*.67f,-offset-sp*sy*scale*.67f+.015f*landed};
  v.span=clamp(.198f+1.68f*spread*scale+.026f*landed,.232f,.58f);
  v.shadow=h*(.46f+.42f*landed+.12f*hit);
 }
};
}
