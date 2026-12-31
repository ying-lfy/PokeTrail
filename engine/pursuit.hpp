#pragma once
#include "spring.hpp"
namespace trail {
// A turn has momentum even when the target crosses the antipode. Limit the
// torque smoothly rather than stopping and restarting at a new angle.
struct Heading{
 float a=0,v=0,filtered=0;
 static float distance(float from,float to,float bias){
  float d=wrap(to-from);
  if(abs(d)>pi-.205f&&d*bias<0)d-=signf(d)*tau;
  return d;
 }
 void drive(float target,float w,float limit,float dt,float bias,float orbit){
  float d=distance(a,target,abs(v)>1.05f?v:bias);
  {
   float gain=1-exp(-dt*85.f);
   // Filter the direction of the torque, including when the target
   // passes behind us. Preserve angular speed across the wrap boundary.
   filtered+=wrap(d-filtered)*gain;
   filtered=wrap(filtered);
   d=distance(0,filtered,abs(v)>1.05f?v:bias);
  }
  float reach=1.82f*limit/w;
  float r=d/max(.1f,reach);
  float torque=d/sqrt(sqrt(1+sq(r*r)));
  Damped step{a,v};
  step.to(a+torque,w,.91f,dt);
  // Torque is finite even if the marker crosses the nose in a single
  // sample. A smooth saturation avoids a discontinuity at the limit.
  float dv=step.v-v,maxDelta=dt*(231.f+8.35f*limit);
  float next=v+dv/sqrt(sqrt(1+sq(sq(dv/maxDelta))));
  // Redirect a fast swipe through the turn, without a one-frame whip
  // when the target has crossed the back of the head.
  float start=15.2f+14.f*orbit;
  if(abs(next)>start){
   float u=abs(next)-start;
   next=signf(next)*(start+u/sqrt(1+sq(u/3.15f)));
  }
  float amount=(next+v)*(.5f*dt);
  filtered=wrap(filtered-amount);a=wrap(a+amount);v=next;
 }
};
struct Pursuit {
 Heading yaw;
 Chase spring;
 Damped engagement,nod,bank,followThrough,camera,height,restSide,rotor,tug,turnForce;
 // Stop, observe, then transfer weight around the front support. The
 // turn is interruptible; it never owns or filters the pointer itself.
 static constexpr float pause=.685f;
 // Travel ceilings in logical pixels per second, deliberately independent of
 // the body size: changing the companion's size must not change how fast it
 // travels across the desktop. The top of the range is where the footing
 // stops lagging a real pointer at all, so the whole slider stays readable.
 static constexpr float slowest=120.f,fastest=30000.f;
 // Ceiling for the parking arc, in the same absolute units.
 static constexpr float settleSpeed=450.f;
 V origin,stance,landing;
 float settleHeight=0;
 float attention=0,parkTime=0,parkDuration=1,fromYaw=0,arc=0,stepAmount=0,plant=0;
 bool movingHome=false;
 static V fore(float a,int id){
  constexpr float reach[]={.252f,.271f,.260f,.232f,.293f,.315f};
  return {sin(a)*reach[id],cos(a)*reach[id]*.58f};
 }
 void stepAside(int id,V mouse,V dest,float size){
  movingHome=true;origin=mouse;stance=(guide-mouse)/size;parkTime=0;
  fromYaw=yaw.a;arc=Heading::distance(fromYaw,restYaw,-sin(fromYaw));
  float distance=(dest-guide).len()/size;
  stepAmount=sat(max(distance*1.18f,abs(arc)/2.25f));
  landing=(dest-mouse)/size;settleHeight=height.x;
  // The parking arc must never double as a cross-screen sprint. If the
  // footing was still on its way to the pointer, stretching the arc in
  // proportion to the distance keeps one steady walking speed.
  parkDuration=max(.445f+.352f*stepAmount+(id==Bulb?.032f:0)*stepAmount+.045f*sat((abs(arc)-1.75f)/pi),
                   (dest-guide).len()/settleSpeed);
 }
 // Integrate a cosine acceleration ramp into a constant walking speed.
 // Keeping this space curve separate from time lets both the stance foot
 // and the body sample the same trajectory at their own contact times.
 static float walkTime(float u){
  constexpr float b=.225f;
  bool rampOut=u>.5f;
  float x=sat(rampOut?1-u:u);
  float s=(x<b?.5f*(x-b/pi*sin(pi*x/b)):x-b*.5f)/(1-b);
  return rampOut?1-s:s;
 }
 float angleAt(float u)const{return fromYaw+arc*walkTime(u);}
 V plan(int id,float u)const{
  float t=walkTime(u);
  V line=mix(stance,landing,t);
  V bow=mix(fore(fromYaw,id),fore(fromYaw+arc,id),t)-fore(fromYaw+arc*t,id);
  return line+V{bow.x*.62f,bow.y*.135f};
 }
 float progress()const{return sat(parkTime/parkDuration);}
 V guide,feet,shift,lag,worldVelocity,evidence,priorRay,moveVelocity;
 float restYaw=0,steps=0,cam=0,glance=0,sweep=0,lean=0,angular=0,travelling=0,sustained=0;
 float stillAge=1,stride=0,coast=0,energy=0,softReturn=1,activity=0,focus=0;
 bool chasing=false,marching=false;
 static float face(V v){return atan2(v.x,v.y);}
 static float rise(int id){
  constexpr float value[]={.283f,.276f,.225f,.282f,.181f,.306f};
  return value[id];
 }
 static V home(int id,V side){
  constexpr float x[]={.50f,.535f,.577f,.508f,.50f,.576f};
  return {x[id]*side.x,side.y<0?-(rise(id)+.086f):.485f};
 }
 static float idleFacing(int id,V side){
  return -(themes[id].standYaw+(id==Karp?6.f:id==Mew?-6.f:0))*rad*side.x;
 }
 V offset()const{return shift;}
 void reset(int id,V side,V p,float size){
  restYaw=yaw.a=idleFacing(id,side);
  shift=home(id,side);
  restSide.x=side.y>0?.485f+rise(id)+.086f:0.f;
  guide=feet=p+V{shift.x,restSide.x}*size;
 }
 // Integrate in physical seconds. No pattern recognition, saved mouse
 // paths or separate arc/straight modes. The character has a world-space
 // footing. The pointer can move within reach without moving that footing.
 void update(int id,V side,V p,V dp,float size,float dt,float tightness,bool drag,float sleepy=0,float faceRest=0,V center={},float searching=0,float carryTurn=0){
  const V initial=feet;
  int parts=max(1,int(ceil(dt*240.f)));
  const float h=dt/parts;
  V step=dp/float(parts);
  const float distance=dp.len();
  if(distance>.0001f){
   stillAge=0;
   if(movingHome&&(p-origin).len()>.043f*size)movingHome=false;
  }
  if(drag)movingHome=false;
  restYaw=idleFacing(id,side);
  V rest=home(id,side);
  float relative=distance/(size*dt);
  V motion=dp/dt;
  if(relative>42)motion*=42/relative;
  for(int i=1;i<=parts;i++){
   V mouse=p-step*float(parts-i),last=guide;
   moveVelocity=mix(moveVelocity,motion,1-exp(-h*22));
   activity=follow(activity,min(30.f,moveVelocity.len()/size),20,h);
   if(distance<=.0001f)stillAge=min(5.f,stillAge+h);
   evidence=evidence*exp(-h*(3.1f+9.f*softReturn))+step;
   float span=evidence.len()/size;
   float deliberate=smooth(.025f,.083f,span);
   float lengthRate=deliberate*max(0.f,moveVelocity.len()/size-.046f);
   stride=min(.56f,(stride+h*lengthRate)*exp(-h*(.18f+22.f*smooth(.058f,.215f,stillAge))));
   float force=max(smooth(.060f,.45f,span),smooth(.065f,.425f,stride));
   // Fast intentional strokes should engage the eyes before the feet.
   // Velocity alone is insufficient, e.g. a single high-DPI report.
   float onset=smooth(.058f,.213f,span)*smooth(.98f,2.65f,activity);
   force+=(1-force)*onset*.84f;
   // Continuous weight on the same bearing and attraction. Small sensor
   // noise cannot start a run. Sustained slow movement can.
   if(distance>.0001f)coast=follow(coast,smooth(.5f,5.1f,steps),12.f,h);
   float linger=mix(.091f,.016f,coast);
   float release=smooth(linger,linger+.208f,stillAge);
   energy=max(force,energy*exp(-h*(.28f+14.f*release)));
   softReturn=follow(softReturn,release,release>softReturn?36.f:95.f,h);
   engagement.to(energy*(1-release),45.f,.96f,h);
   focus=sat(engagement.x);
   // Ignore isolated sub-pixel corrections. A sustained stroke keeps
   // its bearing while the legs wind down and the ears come to rest.
   attention=max(attention,smooth(.13f,.94f,focus));
   restSide.to(side.y>0?.485f+rise(id)+.086f:0.f,19.f,.96f,h);
   V destination=mouse+V{rest.x,restSide.x}*size;
   // Park beside the pointer only once the footing has actually arrived.
   // Beginning the arc from far away drags the body across the desktop
   // in a fraction of a second, whatever the follow speed is set to.
   bool arrived=(guide-mouse).len()<=size*1.02f;
   if(!movingHome&&!drag&&arrived&&stillAge>=pause&&attention>.014f)
    stepAside(id,mouse,destination,size);
   if(movingHome){
    parkTime+=h;
    attention*=1.f-smooth(.35f,.99f,progress())*(1-exp(-h*11.f));
   }
   float plantGoal=movingHome?stepAmount*smooth(.0f,.148f,progress())*(1-smooth(.895f,1.053f,parkTime/parkDuration)):0;
   plant=follow(plant,plantGoal,28.f,h);
   float observe=movingHome?0.f:attention;
   // Every path below nudges the footing. Record where this sub-step began
   // and bound the total travel once they have all been applied, so a long
   // stroke is always walked at one speed instead of jumped.
   V guideBefore=guide;
   // Cubic-ish spacing: the lower half of the slider is all visibly slow and
   // the upper half ramps towards the old unbounded response.
   const float top=slowest*pow(fastest/slowest,pow(tightness,1.3f));
   // A soft reach constraint carries the contact point along a stroke.
   // Its direction is the actual ray to the pointer, even on a reversal.
   V pull=mouse-guide;
   float gap=pull.len(),norm=gap/size;
   float vertical=gap>.01f?smooth(.30f,.91f,-pull.y/gap):0;
   // The slack in the lead is smallest when walking straight and slowly.
   // A lateral gesture chiefly turns the head rather than dragging the feet.
   float traction=smooth(.68f,.999f,pull.unit().dot(moveVelocity.unit()));
   float effort=smooth(.16f,.76f,activity)*(1-smooth(1.22f,2.83f,activity));
   float ahead=smooth(.83f,.975f,evidence.unit().dot(moveVelocity.unit()));
   tug.to(traction*effort*ahead*focus*smooth(.104f,.26f,span),20.f,.98f,h);
   float range=.50f-.268f*sat(tug.x)*(1-.89f*vertical);
   if(searching>.001f&&!movingHome){
    range+=searching*max(0.f,(mouse-center).len()/size+.14f-range);
    guide+=(center-guide)*(1-exp(-h*searching*23.6f));
   }
   // Even within comfortable reach, allow a little weight transfer so
   // that a gentle nudge never leaves the character planted indefinitely.
   float carry=.54f*focus*smooth(.07f,.34f,activity);
   guide+=pull*(min(1.f,.365f/max(.01f,norm))*carry*h);
   // Keep the parking pose stable even when resting above an edge.
   range+=softReturn*max(.0f,(destination-mouse).len()/size-.482f);
   if(gap>range*size){
    float excess=gap-range*size;
    float softness=1-exp(-h*(24+155*smooth(0,.248f,excess/size)));
    guide+=pull*((excess/gap)*softness);
   }
   bool settled=false;
   if(movingHome){
    guide=mouse+plan(id,progress())*size;
    if(parkTime>parkDuration+.20f){movingHome=false;attention=0;}
   }else if(!drag){
    settled=true;
    // Let momentum close the last few pixels, leaving the character on
    // its incoming side. Micro corrections settle through a weak spring.
    float close=smooth(.036f,.178f,stillAge)*observe*(1-smooth(.19f,.31f,stillAge));
    float margin=mix(.391f,.493f,vertical);
    if(norm>margin)guide+=pull*((norm-margin)/norm*(1-exp(-h*close*12.f)));
    guide+=(destination-guide)*(1-exp(-h*17.5f*softReturn*(1-observe)));
   }
   // One soft ceiling for the whole sub-step. Below it every easing above
   // behaves exactly as authored; above it the footing saturates towards the
   // cap set by the follow speed, so the body never gains speed just because
   // the pointer left it far behind.
   if(settled){
    V moved=guide-guideBefore;
    float travel=moved.len(),cap=top*h;
    if(travel>0)guide=guideBefore+moved*(cap/sqrt(sq(cap)+sq(travel)));
   }
   lag=spring.sample(guide-last,h,tightness,size);
   feet=guide+lag;
   float speed=V{spring.x.v,spring.y.v}.len()/size;
   steps=follow(steps,min(speed,32.f),23.f,h);
   travelling=follow(travelling,smooth(.20f,1.60f,steps),15.f,h);
   // On a 165/240 Hz display the same mouse sample can appear twice.
   // Extrapolate only the gaze for those few milliseconds of report age.
   // The live hotspot, support positions and hit testing stay untouched.
   float held=min(stillAge,.006f)*(1-smooth(.007f,.036f,stillAge));
   V ray=(mouse-feet+moveVelocity*(1.08f*held*smooth(1.1f,4.75f,activity)))/size;
   float length=ray.len();
   // Near the centre let the gaze pass through the front, avoiding
   // the undefined bearing of a zero-length ray.
   // Look ahead while the pointer approaches the face. Keep the true
   // gaze on the marker for crosswise travel and on the far side of a turn.
   V direction=moveVelocity.unit();
   float closing=smooth(.05f,.82f,-direction.dot(ray.unit()));
   float advance=smooth(.58f,3.9f,activity)*closing*(1-smooth(.41f,1.31f,length));
   float proximity=1-smooth(.028f,.198f,length);
   float anticipation=proximity+(1-proximity)*advance;
   V forward=moveVelocity*(.071f/size);
   V looking=ray+forward*(anticipation/sqrt(1+sq(forward.len()/.52f)));
   float front=smooth(-.85f,-.29f,direction.y);
   looking.y+=(.06f+.148f*front)*anticipation+.142f*advance*(1-smooth(.21f,.58f,length))+.142f*(1-focus)*(1-observe);
   float goal=face(looking);
   // Estimate angular motion from the measured ray only. Differentiating
   // a predicted gaze here would feed anticipation into itself.
   float delta=priorRay.len2()>.00001f?wrap(face(ray)-face(priorRay)):0;
   float omega=clamp(delta/h,-32.f,32.f)*smooth(.060f,.204f,length);
   priorRay=ray;
   angular=follow(angular,omega,19,h);
   sustained=follow(sustained,angular,19.f,h);
   // Use the current input tangent for the torque budget. The slower
   // velocity estimate deliberately lags on a tight turn.
   V tangent=distance>.0001f?motion.unit():direction;
   float tangential=1-smooth(.31f,.91f,abs(tangent.dot(ray.unit())));
   float continuous=smooth(6.8f,12.1f,abs(sustained));
   float turning=smooth(5.8f,18.f,.45f*abs(sustained)+.55f*abs(angular))*smooth(.160f,.430f,length);
   turning*=.24f+.76f*max(tangential,continuous);
   rotor.to(turning,25.f,1.f,h);
   float rapid=sat(rotor.x);
   float pref=abs(sin(yaw.a))>.15f?-sin(yaw.a):side.x*signf(cos(yaw.a));
   float intent=max(focus*(1-.77f*softReturn),observe);
   // Preserve the same gaze through a small pause without pushing the
   // character back to its resting angle when the hand slows to a walk.
   float lead=mix(.065f,.041f,rapid)*smooth(.052f,.191f,length)*(1-.78f*advance);
   goal+=lead*angular*smooth(.15f,1.1f,activity);
   float toRest=Heading::distance(yaw.a,restYaw,pref);
   float toGoal=Heading::distance(yaw.a,goal,abs(yaw.v)>1.f?yaw.v:pref);
   float target=yaw.a+mix(toRest,toGoal,intent);
   if(movingHome){
    target=angleAt((parkTime+.038f)/parkDuration);
   }
   if(abs(carryTurn)>.0001f){
    float w=abs(carryTurn);
    target=yaw.a+mix(Heading::distance(yaw.a,target,pref),signf(carryTurn)*.895f,w);
    continuous=max(continuous,w);rapid=max(rapid,w);
   }
   if(sleepy>.00001f){
    float bearing=Heading::distance(yaw.a,faceRest,pref);
    target=yaw.a+mix(Heading::distance(yaw.a,target,pref),bearing,sleepy);
    rapid*=1-sleepy;
   }
   constexpr float pace[]={12.9f,12.4f,11.9f,12.6f,12.2f,12.0f};
   float drive=smooth(.71f,2.31f,abs(wrap(target-yaw.a)));
   turnForce.to(drive*max(travelling,focus),32.f,.90f,h);
   float urge=sat(turnForce.x)*(1-rapid);
   float limit=pace[id]+rapid*17.9f+urge*5.8f;
   if(id==Bulb&&drag){
    // Turning about the extended tips gives a long lever arm.
    // Cushion sharp reversals while leaving continuous orbits alone.
    float back=smooth(-.24f,.23f,-cos(yaw.a));
    limit=mix(limit,7.23f,back*(1-smooth(.21f,.74f,rapid)));
   }
   yaw.drive(target,mix(18.9f,26.8f,intent)+rapid*24.8f+urge*2.8f,
             limit,h,pref,
             continuous*max(smooth(.56f,.91f,rapid),smooth(13.45f,15.1f,abs(sustained))));
   float angularVelocity=clamp(yaw.v/11.4f,-1.20f,1.20f);
   float error=clamp(wrap(target-yaw.a),-.99f,.99f);
   nod.to(.62f*angularVelocity+.50f*error,40.f,.91f,h);
   glance=nod.x;
   followThrough.to(angularVelocity,16.f,.75f,h);sweep=followThrough.x;
   bank.to(angularVelocity,21.f,.82f,h);lean=bank.x;
   float regard=movingHome?attention*(1-ease(progress())):observe;
   camera.to(max(focus,max(regard*.74f,travelling*.76f)),18.f,.94f,h);
   cam=sat(camera.x);
   float low=max(0.f,rise(id)+(id==Mew?.084f:0)-.58f*length);
   height.to(movingHome?settleHeight*(1-walkTime(progress())):low*max(focus,regard*.81f),13.f,1.f,h);
  }
  worldVelocity=(feet-initial)/dt;
  chasing=focus>.13f;
  marching=!chasing&&steps>.23f;
  shift=(feet-p)/size-V{0,rise(id)-height.x+.086f*(1-cam)};
 }
};
}
