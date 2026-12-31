#pragma once
#include "pursuit.hpp"
#include "scroll.hpp"
#include "ink.hpp"
#include "footwork.hpp"
#include "life.hpp"
#include "dizzy.hpp"
namespace trail {
enum class Event{ Down,Up,Right,RightUp,Middle,MiddleUp,Wheel };
enum class Act{ None,Press,Happy,Look,Dizzy,Drop,Jump,Glance,Wake };
struct Gesture{
 Act type=Act::None;float age=10,duration=1,direction=1;
 float phase()const{return sat(age/duration);}
};
struct Mark {V p;float age=0,scale=1;int type=0;};
struct Animation{
 Pose pose{},prior{},last{},stage{},published{};float change=0,fade=.064f;bool initial=false;
 void cut(float duration){
  if(initial){prior=published;change=duration;fade=duration;}
 }
 void resolve(float dt,int nb,bool reactive,float sprint){
  if(initial&&change>0){
   change=max(0.f,change-dt);
   float w=ease(1-change/fade);
   for(int i=0;i<nb;++i)pose[i]=mix(prior[i],pose[i],w);
  }
  if(!initial){
   published=stage=last=pose;
   initial=true;return;
  }
  if(dt<=0){pose=published;return;}
  // Smooth *local* animation keys, leaving the root tracker and cursor
  // independent. Integrate the ramp to stay consistent on 60/144/240 Hz.
  int steps=max(1,int(ceil(dt*220)));
  float k=1-exp(-dt*(reactive?58.f:90.f-27.f*sat(sprint))/steps);
  for(int i=0;i<nb;i++){
   for(int n=1;n<=steps;n++){
    Joint raw=n==steps?pose[i]:mix(last[i],pose[i],float(n)/steps);
    stage[i]=mix(stage[i],raw,k);
    published[i]=mix(published[i],stage[i],k);
   }
   last[i]=pose[i];pose[i]=published[i];
  }
 }
};
struct Pet{
 Settings cfg;R screen=rect(-1e5f,-1e5f,2e5f,2e5f);
 V tip,velocity,trail,previousDown,pressedAt,anchor,placed,aim{1,-1};
 Pursuit path;Damped side{1},turn{-1},bank;
 static constexpr float bulbFollow=128.f;
 Damped holdLagX,holdLagY,gripWeight,grabX,grabY,paceBlend,runBlend,beat,extension,gazePitch,sideCarry,tipCarry;
 // Six rigs, one simulation clock. Distal joints inherit a delayed
 // copy of their parent's motion so they can finish after the torso.
 WheelMotion wheel;Letter letter;Footwork feet;Mannerisms life;Dizzy dizzy;
 Damped recoil,freeBlend{1},sprint,tap,hoverLift,busyBlend,actionHeight,actionRoll,actionStretch,actionNear,flop;
 Heading rollFacing;
 Damped flex[7],pitchWave[7],earBase,earTip,earRoll,earTipRoll;
 bool gripping=false;
 float kickTime=4,secondKick=4;
 float held=0,rightAge=0,midAge=0,previousAge=10,dblTime=.42f;
 bool down=false,rightDown=false,middleDown=false,dragging=false,previousLink=false,isBusy=false;
 float time=0,idle=0,sinceGlance=6,linkAmount=0,opacity=1,speed=0,pace=0,fast=0;
 float precisionTime=0,clearTime=0;
 Damped detailFade,whip,brace,corner;bool fineFocus=false;
 float gait=0,fly=.32f,press=0,haul=0,hang=0,nap=0;
 float bounceAge=5,lastReverse=5,travel=0,reversed=0,stopTime=1;
 float clickAge=5,hoverAge=9,currentSize=DefaultSize;
 V lastDirection{1,0};int id=-1;bool initial=false;
 // A roster swap can inherit the tail of a fall: the next companion starts
 // from the same fallen pose and plays the rise instead of appearing upright.
 float handoverAge=-1,handoverSide=1;
 Gesture anim;Animation rig;View view;Body body;std::deque<Mark> sparks;
 void begin(Act a,float duration,float sign=1,float fade=.07f){
  rig.cut(fade);anim={a,0,duration,sign};
 }
 void rebase(V p,bool button=false){
  auto rect=screen;auto settings=cfg;float dbl=dblTime;
  float carryAge=handoverAge,carrySide=handoverSide;
  Body memory=move(body);*this=Pet{};body=move(memory);
  screen=rect;cfg=settings;dblTime=dbl;
  id=cfg.theme;currentSize=float(cfg.size);
  initial=true;tip=previousDown=pressedAt=p;down=button;
  if(carryAge>=0){
   // Resume mid-fall: hold and down are recomputed from age by compose(0),
   // so the very first drawn frame is already the fallen pose.
   dizzy.age=carryAge;dizzy.exit=0;dizzy.side=carrySide;
   dizzy.spot=dizzy.center=dizzy.guide=p;
  }
  constexpr float stepOff[]={.235f,.805f,.88f,.813f,.18f,.07f};
  gait=stepOff[id];beat.x=id==Mew?.6f:.36f;
  aim.x=side.x=p.x>screen.right-currentSize*1.05f?-1.f:1.f;
  aim.y=p.y<screen.top+currentSize*1.02f?1.f:-1.f;
  path.reset(id,aim,p,currentSize);turn.x=sin(path.yaw.a);time=.15f;compose(0);
 }
 void reset(V p){rebase(p);}
 void wake(){
  if(nap>.12f){
   rig.cut(.105f);
   if(nap>.96f)begin(Act::Wake,.5f,1,.058f);
  }
  nap=0;
  if(anim.type==Act::Glance){rig.cut(.118f);anim={};}
  idle=0;
 }
 void dotEffect(int kind,float weight,V point){
  if(!cfg.effects)return;
  while(sparks.size()>=3)sparks.pop_front();
  sparks.push_back({point,0,weight,kind});
 }
 void event(Event e,float amount=0){eventAt(e,amount,tip);}
 // A raw button report can precede the current display sample. Keep
 // contact effects at its location without rewinding the moving root.
 void eventAt(Event e,float amount,V point){
  if(!initial)return;wake();dizzy.interrupt();
  switch(e){
   case Event::Down:{
    if(down)break;
    bool dbl=previousAge<dblTime&&(point-previousDown).len2()<sq(13.f);
    down=true;held=0;dragging=false;pressedAt=point;clickAge=0;
    previousAge=dbl?10.f:0.f;previousDown=point;
    // A double click appends one kick. The stroke already in flight never
    // rewinds, and a single click never waits for a double-click timer.
    if(id==Mew){
     if(dbl){
      secondKick=max(.263f,kickTime+.006f);
      anim={Act::Happy,0,secondKick-kickTime+.296f,1};
     }else{
      kickTime=0;secondKick=4;
      begin(Act::Press,.33f,1,.038f);
     }
    }else if(dbl)begin(Act::Happy,.625f,1,.068f);
    else begin(Act::Press,id==Karp?.45f:.37f,1,.047f);
    dotEffect(dbl?1:0,dbl?1.15f:1.f,point);break;
   }
   case Event::Up:
    if(down&&(dragging||held>.36f)){
     begin(Act::Drop,.315f,1,.075f);dotEffect(0,.75f,point);previousAge=10;
    }
    down=dragging=false;break;
   case Event::Right:
    rightDown=true;rightAge=0;begin(Act::Look,.54f);
    dotEffect(2,.85f,point);break;
   case Event::RightUp:rightDown=false;break;
   case Event::Middle:
    middleDown=true;midAge=0;begin(Act::Jump,.59f);
    dotEffect(1,1.f,point);break;
   case Event::MiddleUp:middleDown=false;break;
   case Event::Wheel:
    wheel.add(amount,path.yaw.a+rollFacing.a);break;
  }
  compose(0);
 }
 // Pointer contact moves the pose a little closer; it never relocates the
 // fixed ground point. Idle stance and chase share this same projection.
 V footprint(float size,float stepNear=0,float carry=0)const{
  // The interaction cursor has no influence on the world-space pivot.
  V f=path.offset()*currentSize;
  // Reduce reach smoothly as the marker passes through the chest.
  // A hard cap on the reach produces a hitch when grabbing mid-turn.
  float d=size*stepNear;
  if(abs(d)>.0001f)f*=1-d/sqrt(f.len2()+sq(d/.35f)+sq(size*.135f));
  return f;
 }
 void steer(V delta,float dt){
  float size=currentSize,dist=delta.len();auto& species=themes[id];
  if(dist>.001f){
   wake();stopTime=0;
   V motion=delta/dist;float dot=lastDirection.dot(motion);
   if(dot<-.61f&&travel>max(24.f,size*.52f)&&dist/dt>245){
    if(lastReverse<.265f)reversed+=1;else reversed=1;
    travel=0;lastReverse=0;lastDirection=motion;
    if(reversed>=3&&bounceAge>2.55f&&!down&&!rightDown&&!dizzy.active()){
     begin(Act::Dizzy,1.18f);bounceAge=0;reversed=0;
    }
   }else if(dot<-.4f&&dist>2.8f){lastDirection=motion;travel=0;}
   else lastDirection=mix(lastDirection,motion,sat(dist/15)).unit();
   travel=min(125.f,travel+dist);
  }else stopTime+=dt;
  // Reserve a parking place. Use hysteresis near the two edges so tiny
  // corrections to the mouse don't make the resting character swap sides.
  float need=min(size*(dragging?1.36f:1.10f),width(screen)*.42f);
  if(tip.x>screen.right-need)aim.x=-1;
  else if(tip.x<screen.right-need-.14f*size||tip.x<screen.left+need)aim.x=1;
  if(tip.y<screen.top+size*1.05f)aim.y=1;
  else if(tip.y>screen.top+size*1.26f||tip.y>screen.bottom-size*1.04f)aim.y=-1;
  // Do not launch the side-step underneath an ongoing wheel stroke.
  bool engaged=wheel.active()||down||middleDown||rightDown;
  dizzy.advance(path,tip,delta,size,dt,engaged);
  if(dizzy.active()&&anim.type==Act::Dizzy){rig.cut(.08f);anim={};}
  engaged=engaged||dizzy.active();
  if(engaged&&!path.movingHome)path.stillAge=min(path.stillAge,.274f);
  path.update(id,aim,tip,delta,size,dt,cfg.strength(),down&&(dragging||held>.076f),dizzy.lock,dizzy.heading,
              dizzy.center,dizzy.support,dizzy.carry);
  float gripFrequency=id==Bulb?bulbFollow:148.f;
  holdLagX.track(delta.x,dt,gripFrequency,.94f);
  holdLagY.track(delta.y,dt,gripFrequency,.94f);
  feet.track(path,id,size,gait,dt,engaged,cfg.strength());
  trail=path.lag;
  velocity=path.worldVelocity;
  side.x=clamp(path.offset().x*2,-1.f,1.f);
  turn.x=sin(path.yaw.a);
  // The body responds to actual travel. A head turn alone cannot start
  // a sprint or unfold the whole flying pose.
  float pivot=smooth(1.2f,8.0f,abs(path.yaw.v))*path.cam;
  float groundSpeed=min(1850.f,V{path.spring.x.v,path.spring.y.v}.len());
  speed=follow(speed,groundSpeed,28.f,dt);
  float v=speed/size;
  bool cat=id==Mew,fish=id==Karp;
  float walk=smooth(.16f,1.34f,v);
  walk+=.45f*pivot*(1-walk);
  if(cat)walk=smooth(.24f,2.91f-.63f*path.plant,v)+.075f*pivot;
  if(fish)walk=smooth(.22f,2.34f,v)+.045f*pivot;
  float run=smooth(cat?2.5f:1.65f,cat?7.1f:4.48f,v)*(1-path.plant);
  sprint.to(smooth(4.3f,21.f,v)*(1-path.plant),29.f,.95f,dt);
  paceBlend.to(sat(walk),cat?18.7f:24.7f,.96f,dt);
  runBlend.to(run,cat?14.f:19.5f,.93f,dt);
  pace=sat(paceBlend.x);fast=sat(runBlend.x);
  // At walking speeds pace matches the authored contact distance. After
  // taking off, cadence continues to rise instead of stretching the stride
  // across the screen. Keep the phase running through every crossover.
  constexpr float stride[]={.60f,.40f,.50f,.60f,2.1f,1.333f};
  constexpr float top[]={5.96f,5.36f,5.71f,5.44f,2.20f,2.11f};
  constexpr float jog[]={2.24f,2.16f,2.34f,2.06f,1.f,1.f};
  float cap=top[id],step=max(1.54f*pivot,v*species.unit/stride[id]);
  step/=sqrt(1+sq(step/2.67f));
  float running=jog[id]+(top[id]-jog[id])*(1-exp(-.093f*max(0.f,v-4.0f)));
  float hz=max(.34f+pace*.55f,mix(step,running,fast));
  if(cat)hz=.53f+.29f*pace+.29f*fast+.65f*sprint.x;
  if(fish)hz=(.71f+.31f*pace+.34f*fast+.50f*sprint.x)*(1-.65f*smooth(0,1.16f,nap));
  beat.to(hz,29.f,.97f,dt);
  gait=cycle(gait+dt*clamp(beat.x,.1f,cap));
  fly=cycle(fly+dt*(.372f+pace*.198f+.088f*sprint.x));
  bank.to(clamp(path.spring.y.v/760.f,-1.f,1.f),13.8f,.83f,dt);
  float straight=cos(path.yaw.a);
  sideCarry.to(sq(straight)*path.cam,15.5f,.93f,dt);
  tipCarry.to(straight*sq(straight)*path.cam,15.f,.93f,dt);
  float up=(tip.y-path.feet.y)/size;
  gazePitch.to(clamp(up,-1.f,1.f)*path.focus,18.5f,.9f,dt);
  float impulse=clamp((groundSpeed-speed)/(size*6),-1.f,1.f);
  extension.to(impulse,22.f,.81f,dt);
  float yawVelocity=clamp(path.yaw.v/11.2f,-1.12f,1.12f);
  float angle=clamp(-.67f*bank.x*turn.x-.64f*extension.x,-1.f,1.f);
  int steps=max(1,int(ceil(dt*180.f)));
  float h=dt/steps;
  int links=cat?7:(id==Ember?6:(id==Bulb?0:3));
  for(int k=0;k<steps;k++){
   float bend=yawVelocity,lift=angle;
   for(int i=0;i<links;i++){
    float w=cat?48.f:(fish?51.f:43.f);
    flex[i].to(bend,w,.79f,h);
    pitchWave[i].to(lift,w-3.f,.81f,h);
    bend=flex[i].x;lift=pitchWave[i].x;
   }
   if(id==Pika||cat||id==Bulb){
    float stepPulse=.21f*pace*sin(tau*gait*2.f);
    earBase.to(-extension.x-.40f*fast+stepPulse,34.f,.64f,h);
    earTip.to(earBase.x,29.f,.64f,h);
    earRoll.to(-path.glance,35.f,.72f,h);
    earTipRoll.to(earRoll.x,28.f,.71f,h);
   }
  }
 }
 void advance(V p,float elapsed,bool link=false,bool precision=false,bool busy=false,bool text=false,Pin edge=Pin::Dot){
  if(!initial||cfg.theme!=id||elapsed>.32f){rebase(p,down);return;}
  V diff=p-tip;
  if(diff.len2()>sq(max(2600.f,currentSize*40))){rebase(p,down);return;}
  float dt=clamp(elapsed,.00015f,.115f);tip=p;
  currentSize=follow(currentSize,float(cfg.size),22,dt);
  time+=dt;if(time>14400)time-=14400;
  previousAge+=dt;clickAge+=dt;kickTime=min(4.f,kickTime+dt);lastReverse+=dt;
  hoverAge+=dt;sinceGlance+=dt;bounceAge+=dt;
  if(down)held+=dt;if(rightDown)rightAge+=dt;if(middleDown)midAge+=dt;
  bool still=diff.len2()<1e-5f&&!down&&!rightDown&&!middleDown;
  if(still)idle+=dt;
  if(down&&!dragging&&(p-pressedAt).len2()>sq(5.0f)&&held>.025f){dragging=true;rig.cut(.067f);}
  if(!previousLink&&link)hoverAge=0;
  previousLink=link;isBusy=busy;
  letter.advance(cfg.keep?Pin::Dot:text?Pin::Beam:edge,dt);
  // Crossing a line of text changes only the pointer. The character
  // stays the same size, on the same foot and on the same render clock.
  // Fade slightly after a deliberate dwell, not between glyphs or lines.
  bool fine=precision||text||resizePin(edge);
  precisionTime=fine?min(.5f,precisionTime+dt):0.f;
  clearTime=fine?0.f:min(.5f,clearTime+dt);
  if(precisionTime>.142f)fineFocus=true;
  if(clearTime>.121f)fineFocus=false;
  detailFade.to(fineFocus?(down?.57f:.30f):0.f,19.f,.989f,dt);
  opacity=1-sat(detailFade.x);
  linkAmount=follow(linkAmount,link?1.f:0.f,17,dt);
  anim.age+=dt;if(anim.age>=anim.duration)anim.type=Act::None;
  steer(diff,dt);
  life.tick(id,idle,dt,path.coast);
  float wave=smooth(0,.053f,clickAge)*(1-smooth(.103f,.25f,clickAge));
  tap.to(wave,68.f,.77f,dt);
  recoil.to(.177f*at(clickAge,.240f,.056f),57.f,.99f,dt);
  float pop=hoverAge<.30f?sq(sin(hoverAge/.30f*pi)):0.f;
  hoverLift.to(pop*(down?0:smooth(.14f,.31f,clickAge)),41.f,.95f,dt);
  if(cfg.nap&&idle>10.5f)nap=min(6.f,nap+dt);else if(nap>0)wake();
  if(idle>3.7f&&sinceGlance>5.7f&&anim.type==Act::None&&nap<=0&&(idle<6.9f||!cfg.nap)){
   begin(Act::Glance,id==Karp?1.44f:2.1f);sinceGlance=0;
  }
  float hold=down?smooth(.08f,.25f,held):0;
  press=follow(press,hold,24,dt);haul=follow(haul,dragging?1.f:0.f,dragging?14.f:16.f,dt);
  wheel.advance(dt,id);
  // Give the profile of the curled body its own angular inertia. The
  // underlying heading keeps tracking the pointer even while tucked.
  // Renewing a roll mid-recovery must not whip the camera back around.
  if(id==Pika||id==Mew||id==Ember){
   float weight=smooth(0,.72f,wheel.fold());
   int n=max(1,int(ceil(dt*240)));
   for(int i=1;i<=n;i++){
    float yaw=path.yaw.a-path.yaw.v*(dt*(n-i)/n);
    auto& r=rollFacing;
    float side=wheel.bearing*1.286f;
    float home=Heading::distance(r.a,0,r.v);
    float goal=Heading::distance(r.a,side-yaw,r.v);
    r.drive(r.a+mix(home,goal,weight),39.f,15.8f,dt/n,r.v,0.f);
   }
  }
  busyBlend.to(isBusy?1.f:0.f,18.f,.95f,dt);
  hang=follow(hang,dragging?1.f:hold,18,dt);
  if(id==Bulb)whip.to(dragging?1.f:hold,down?21.f:27.f,.982f,dt);
  gripWeight.to(dragging?1.f:(id==Bulb||id==Ember?hold:0.f),id==Bulb&&!down?22.f:27.f,.96f,dt);
  for(auto& spark:sparks)spark.age+=dt;
  while(!sparks.empty()&&(sparks.front().age>.38f||(sparks.front().p-tip).len2()>sq(245)))sparks.pop_front();
  compose(dt);
 }
 bool activeDetail()const{
  return dizzy.active()||(nap<.2f&&life.active());
 }
 float drawSize()const{return currentSize;}
 float reach()const{return tap.x+.055f*press;}
 // Find the visible palm (or mouth) in the live pose, before rasterising.
 // The outward direction and the contact point vary continuously, including
 // both front/back crossings. Only this relative offset has inertia.
 void placeGrip(float dt){
  if(gripWeight.x<.001f){gripping=false;return;}
  auto& m=model(id);Mat bones[maxBones];
  m.skin(rig.pose,bones,view.headYaw,view.tailYaw,view.tailLift,view.detail);
  Projection projection(view,id);
  V axis{sin(view.yaw),cos(view.yaw)};
  float unit=themes[id].unit,size=drawSize();
  if(id==Bulb){
   // Move the whole pet by the projected centre of its two closed tips.
   // Heading, pitch and gripWeight have their own springs. Filtering
   // the projected point again makes the grip slide during fast turns.
   Vec hand=bones[Vine::bulb].point(Vine::palm());
   V delta=projection.apply(hand,view)*(size/unit);
   float engaged=ease(sat(gripWeight.x))*(1-wheel.fold());
   // Predict only the whole body's short-lived translation. Adding
   // velocity cancels the spring's steady-state error on a straight
   // drag, while the acceleration term softens a sudden reversal.
   constexpr float predict=2*.94f/bulbFollow;
   V flex{holdLagX.x+predict*holdLagX.v,holdLagY.x+predict*holdLagY.v};
   flex=flex/sqrt(1+flex.len2()/sq(.102f*size));
   anchor=mix(anchor,tip-delta+flex,engaged);
   return;
  }
  V average{};float total=0;
  for(int index:m.grips){
   const auto& vert=m.vertices[index];Vec v{};
   for(int k=0;k<4&&vert.w[k];++k)v+=bones[vert.bone[k]].point(vert.pos)*vert.w[k];
   V a=projection.apply(v,view)/unit;
   float weight=exp(clamp(14.f*(a.x*axis.x+.66f*a.y*axis.y),-12.f,12.f));
   average+=a*weight;total+=weight;
  }
  V palm=average/max(.00001f,total);
  float w=sq(axis.x),pad=cfg.keep?10.f:5.8f;
  V grip{mix(.33f*axis.x,palm.x,smooth(.0f,.79f,w)*.84f),
         mix(.245f*axis.y+.045f,palm.y,.27f+.53f*w)};
  // Keep the marker ahead even when a short arm crosses the chest.
  // Tangential motion still comes from the animated fingertips.
  float depth=grip.dot(axis);
  // With a lowered head the cheek projects farther than the paw.
  // Ease the contact towards the muzzle in a side view.
  constexpr float reach[]={.521f,.495f,.568f,.238f,.238f,.238f};
  float minimum=mix(id==Pika?.312f:.238f,reach[id],smooth(.005f,id==Pika?.51f:.72f,w));
  float lead=.5f*(depth+minimum+sqrt(sq(depth-minimum)+.0013f));
  float offset=grip.dot(axis.perp());
  offset/=sqrt(sqrt(1+sq(sq(offset/.116f))));
  grip=axis*lead+axis.perp()*offset;
  if(id==Turtle)grip.y=mix(grip.y,.081f+.157f*axis.y,smooth(.308f,.764f,w)*.875f);
  V lag{holdLagX.x,holdLagY.x};
  lag=lag/sqrt(sqrt(1+sq(lag.len2()/sq(size*.34f))));
  if(id==Ember){
   // The hands converge in front of the chest. From behind the head
   // hides the far wrist, so keep the contact ahead of the snout.
   V center=projection.apply({0,-.218f-.010f*brace.x,.288f},view)/unit;
   grip=center+axis*max(.0f,.265f-center.dot(axis));
   lag*=.51f;
   pad=cfg.keep?3.1f:1.2f;
  }
  V destination=-(grip*size+axis*pad);
  if(!gripping){
   grabX={destination.x};grabY={destination.y};gripping=true;
  }
  int n=max(1,int(ceil(dt*200)));
  for(int i=0;i<n;++i){
   V gap=destination-V{grabX.x,grabY.x};
   float k=1.f/sqrt(1+sq(gap.len()/(size*.32f)));
   float rate=id==Ember?89.f:43.f;
   grabX.to(grabX.x+gap.x*k,rate,.95f,dt/n);
   grabY.to(grabY.x+gap.y*k,rate,.95f,dt/n);
  }
  anchor=mix(anchor,tip+lag+V{grabX.x,grabY.x},ease(sat(gripWeight.x))*(1-wheel.fold()));
 }
 void compose(float dt){
  const auto& m=model(id);const auto& t=themes[id];
  auto& pose=rig.pose;
  bool fish=id==Karp,cat=id==Mew;
  int base=0;
  float roll=wheel.fold();
  float size=drawSize(),f=anim.phase(),swing=sin(pi*f);
  float weight=smooth(0,.155f,f)*(1-smooth(.74f,1.f,f));
  float walking=pace*(1-feet.walking());
  float run=fast*walking,poke=reach();
  float ground=0,tilt=0,elongate=0,look=0,stepNear=0;
  float slap=0;
  float hScale=1-smooth(0,.8f,nap);
  if(fish){
   // The source has distinct land and swimming skeleton tracks. Every
   // gesture stays on the land loop, including drag, sleep and wake.
   m.sample(pose,0,gait);
   ground+=size*.047f;
   tilt=.031f*sin(3*tau*gait)*turn.x;
  }else{
  m.sample(pose,base,cycle((time+.1f)/max(1.f,m.clip(base).duration)));
  // The locomotion cycle is continuous across walk/run transitions.
  m.sample(pose,base+30,gait,walking);
  // Match the contacting foot when moving from walk into run.
  constexpr float offset[]={-.378f,.018f,.028f,.063f,0.f,0.f};
  m.sample(pose,base+100,cycle(gait+offset[id]),run);
  if(id==Turtle){ground-=size*.018f*walking*(sqrt(.0625f+sq(sin(gait*tau)))-.22f);tilt+=.032f*walking*sin(tau*gait);}
  if(id==Bulb)tilt+=.023f*sin(2*tau*gait)*run;
  if(id==Ember)ground-=size*.021f*run*sq(sin(tau*gait));
  if(cat){
   float wave=sin(fly*tau),banked=bank.x*turn.x;
   float flying=.92f-.54f*pace;
   ground+=size*((.014f+.030f*flying)*wave-.041f-.08f*pace-.022f*extension.x);
   tilt+=.33f*banked+.052f*cos(fly*tau)+.075f*extension.x*turn.x;
   look-=.065f*pace;
  }
  if(!cat){
   float surge=sat(sprint.x)*run;
   ground-=size*.010f*surge*sq(sin(tau*gait));
   tilt+=turn.x*.081f*surge;
   powerStride(id,pose,surge);
  }
  }
  // Species use different source actions, including different contact windows.
  // Initial down and release are separate, so a one-frame click is still visible.
  float travelHeight=ground,travelTilt=tilt,travelStretch=elongate;
  if(fish){
   // A quick tail slap, a pair of smaller slaps, a fin lift, or a
   // wriggle. Preserve the phase of the underlying flapping motion.
   switch(anim.type){
    case Act::Press:slap=1.07f*at(f,.30f,.18f)-.62f*at(f,.60f,.14f);break;
    case Act::Happy:slap=sin(2*tau*f)*1.31f*swing;break;
    case Act::Look:slap=.61f*swing;tilt+=.19f*swing*turn.x;break;
    case Act::Jump:slap=1.31f*sin(tau*f)*swing;ground-=.086f*size*swing;break;
    case Act::Drop:slap=-.86f*swing;elongate-=.084f*swing;break;
    case Act::Dizzy:slap=.97f*sin(tau*3*f)*swing;tilt+=.13f*slap;break;
    case Act::Wake:slap=sin(tau*f)*swing*.88f;break;
    case Act::Glance:slap=.48f*sin(2*tau*f)*swing;break;
    default:break;
   }
   slap+=.51f*sin(time*24.f)*hang;
   ground-=size*(.039f*slap+.021f*hang);
   tilt+=.114f*slap*turn.x;
   elongate+=.066f*slap;
  }else{
  if(cat&&(anim.type==Act::Press||anim.type==Act::Happy)){
   float kick=0;
   for(int i=0;i<(anim.type==Act::Happy?2:1);++i){
    float u=(kickTime-(i?secondKick:0.f))/.27f;
    float k=smooth(.033f,.369f,u)*(1-smooth(.47f,.985f,u));
    const auto& q=forms(id).kick[i];
    for(int j=20;j<35;j++)pose[j]=mix(pose[j],q[j],k);
    kick+=k;
   }
   ground-=size*.021f*kick;
   tilt-=.065f*turn.x*kick;
  }else switch(anim.type){
   case Act::Press:{
    const int trigger[]={460,461,410,400,450};
    const float beginAt[]={.09f,.04f,.17f,.265f,.25f};
    const float hitAt[]={.68f,.55f,.39f,.44f,.535f};
    float hit=smooth(0,.266f,f);
    float a=mix(beginAt[id],hitAt[id],hit)+smooth(.27f,1.f,f)*.24f;
    float power=smooth(0,.21f,f)*(1-smooth(.4f,.965f,f));
    if(id==Pika){
     float release=smooth(.29f,.57f,f);
     m.sample(pose,460,a,power);
     m.sample(pose,462,smooth(.36f,.99f,f)*.71f,power*release);
    }else m.sample(pose,trigger[id],a,power);
    break;
   }
   case Act::Happy:{
    m.sample(pose,id==Bulb?410:550,f,weight);
    ground-=size*.08f*swing;
    tilt+=.095f*sin(tau*f)*turn.x;
    break;
   }
   case Act::Look:{
    int action[]={340,560,320,560,560};
    m.sample(pose,action[id],f,weight);
    stepNear+=.078f*swing;
    tilt-=.096f*swing*turn.x;
    break;
   }
   case Act::Dizzy:
    m.sample(pose,511,cycle(f*1.44f),weight*(cat?.58f:1.f));
    tilt+=sin(f*4.5f*pi)*.205f*swing;
    ground+=size*.041f*weight;break;
   case Act::Drop:
    if(cat)m.sample(pose,462,f,weight);
    else m.sample(pose,155,f,weight);
    elongate-=.098f*at(f,.315f,.19f);
    ground+=size*.045f*at(f,.315f,.18f);
    break;
   case Act::Jump:{
    if(cat)m.sample(pose,30,cycle(gait+.22f*f),weight*.76f);
    else{
     m.sample(pose,150,smooth(.0f,.26f,f),weight);
     m.sample(pose,151,smooth(.16f,.71f,f),weight*smooth(.14f,.30f,f));
     m.sample(pose,155,smooth(.59f,1.f,f),weight*smooth(.53f,.75f,f));
    }
    float j=sat((f-.078f)/.74f);
    float lift=sq(sin(pi*j));
    ground-=size*(cat?.43f:.32f)*lift*(1.39f-.39f*lift);
    tilt+=.12f*sin(tau*f);
    break;
   }
   case Act::Glance:
    m.sample(pose,base+10,f,weight);break;
   case Act::Wake:
    m.sample(pose,base+282,mix(.18f,1.f,f),min(1.f,1.15f-f)*(1-.82f*pace));break;
   default:break;
  }
  if(hang>.001f){
   // Retain the same held pose when the pointer starts moving.
   // Only the grip point, facing and slight inertial lean change.
   if(id==Ember){
    auto& q=forms(Ember).grasp;
    float close=smooth(.50f,.965f,hang);
    for(int j=0;j<m.nb;j++){
     Joint grip=mix(q[0][j],q[1][j],close);
     pose[j]=mix(pose[j],mix(grip,q[2][j],close*sat(brace.x)),hang);
    }
   }else m.sample(pose,461,cycle(time*.97f),hang);
   ground=mix(ground,size*(cat?-.071f:-.043f),hang);
   tilt+=hang*clamp(.16f*trail.x/(size*.9f),-.21f,.21f);
  }
  if(nap>0){
   float sleepBlend=smooth(0,.315f,nap);
   if(nap<1.38f)m.sample(pose,base+280,sat(nap/1.38f),sleepBlend);
   else m.sample(pose,base+281,cycle((nap-1.38f)/3.6f),sleepBlend);
   if(cat)ground+=size*.137f*sleepBlend;
   stepNear-=.025f*sleepBlend;
  }
  if(!fish&&nap<=0&&hang<.1f&&anim.type==Act::None){
   float eye=cycle((time+.541f*id)/4.12f);
   float blink=smooth(.0f,.014f,eye)*(1-smooth(.019f,.037f,eye));
   if(blink>.001f)m.sample(pose,281,.35f,blink,2);
  }
  }
  dizzy.pose(m,pose,id);
  flop.to(slap,56.f,.9f,dt);
  // Resolve the additive parts of an interrupted action independently.
  // They keep their velocity when another click arrives before landing.
  actionHeight.to((ground-travelHeight)/size,54.f,.91f,dt);
  actionRoll.to(tilt-travelTilt,57.f,.95f,dt);
  actionStretch.to(elongate-travelStretch,58.f,.93f,dt);
  actionNear.to(stepNear,56.f,.96f,dt);
  ground=travelHeight+size*actionHeight.x;tilt=travelTilt+actionRoll.x;
  elongate=travelStretch+actionStretch.x;stepNear=actionNear.x;
  rig.resolve(dt,m.nb,anim.type!=Act::None||hang>.005f||nap>.001f,sprint.x);
  float pressPower=poke-recoil.x;
  const float reachByType[]={.143f,.125f,.104f,.143f,.139f,.115f};
  stepNear+=pressPower*reachByType[id]+hang*(id==Turtle||id==Bulb?.028f:.093f)+.028f*linkAmount*(1-.78f*path.cam);
  tilt+=pressPower*turn.x*-aim.y*(cat?.174f:.158f);
  elongate+=-.088f*poke+.151f*recoil.x;
  tilt+=turn.x*.037f*run;
  ground-=.054f*size*hoverLift.x*(1-.78f*path.cam);
  tilt+=busyBlend.x*.067f*sin(time*4);
  float moving=mix(path.cam, .69f+.21f*path.cam,haul);
  float idlePitch=cat?.093f:id==Bulb?.166f:.158f;
  const float high[]={.32f,.339f,.42f,.342f,.358f,.46f};
  view=View{};
  view.yaw=path.yaw.a-6*rad*linkAmount*turn.x*(1-moving)+rollFacing.a;
  float straight=cos(path.yaw.a),back=smooth(.0f,1.f,-straight);
  float pitch=high[id]-.051f*sq(turn.x)+back*(cat?.161f:.116f);
  view.pitch=mix(idlePitch,pitch,moving)+look;
  if(id==Bulb){
   // Look over the seed when facing away to keep the closed tips
   // visible beyond the snout. Both vines turn with the entire body.
   float overhead=mix(smooth(-.12f,.985f,-straight),sq(.5f-.5f*straight),.1f);
   float planted=ease(sat(gripWeight.x));
   float nx=min(tip.x-screen.left,screen.right-tip.x)/size;
   float ny=min(tip.y-screen.top,screen.bottom-tip.y)/size;
   V edge{signf(tip.x-middle(screen).x),signf(tip.y-middle(screen).y)};
   float cornerZone=(1-smooth(.07f,1.21f,nx))*(1-smooth(.07f,1.21f,ny));
   float goal=edge.x*(edge.y>0?46.f:137.25f)*rad;
   float diff=wrap(goal-view.yaw);
   cornerZone*=1-smooth(.26f,1.14f,abs(diff));
   brace.to(cornerZone,31.f,.99f,dt);
   corner.to(diff*cornerZone,33.f,.99f,dt);
   view.yaw+=planted*corner.x;
   float edgePitch=edge.y>0?.656f:1.239f;
   view.pitch=mix(view.pitch,mix(.407f+.695f*overhead,edgePitch,brace.x),planted);
   tilt+=planted*brace.x*(edge.y>0?.059f:-.039f)*edge.x;
  }
  if(id==Ember){
   // A view down the forearms leaves room for the hind feet at an
   // upper/lower display boundary. Blend this extra lean in over travel.
   float nx=(min(tip.x-screen.left,screen.right-tip.x)-2)/size;
   float ny=(min(tip.y-screen.top,screen.bottom-tip.y)-2)/size;
   V edge{signf(tip.x-middle(screen).x),signf(tip.y-middle(screen).y)};
   float reach=(1-smooth(.02f,1.27f,ny))*smooth(.10f,.61f,straight*edge.y);
   float border=reach*(1-smooth(.02f,.87f,nx))*smooth(-.12f,.44f,edge.x*turn.x);
   float toEdge=wrap(Pursuit::face(edge)-view.yaw);
   brace.to(reach,56,.98f,dt);corner.to(toEdge*border,49,.97f,dt);
   view.yaw+=hang*corner.x;
   float pitch=mix(.241f+.455f*sq(straight)+back*.54f,1.49f,brace.x);
   view.pitch=mix(view.pitch,pitch,hang);
  }
  view.roll=tilt+path.lean*straight*(cat?.198f:.098f)*(1-hang);
  view.headYaw=path.glance*(cat?.35f:fish?.067f:.326f)*(1-.55f*hang);
  // Keep depth readable while allowing the outer end to follow behind.
  float carry=sideCarry.x;
  if(id==Pika)carry=-.67f*carry;
  else carry*=cat?.414f:id==Ember?.43f:.105f;
  view.tailYaw=carry;
  view.tailLift=id==Pika?.222f*tipCarry.x:0;
  freeBlend.to((1-hang)*(1-.65f*weight)*(1-smooth(0,.2f,nap)),47,.98f,dt);
  float freeMotion=sat(freeBlend.x)*(1-dizzy.hold);
  auto& a=view.detail;
  a.headPitch=freeMotion*((cat?.156f:fish?.052f:.139f)*gazePitch.x-.081f*extension.x);
  if(cat)a.headPitch+=.062f*poke;
  a.headRoll=freeMotion*(cat?-.085f:-.048f)*path.lean;
  a.hips=freeMotion*(id==Karp?-.13f:-.064f)*path.sweep;
  a.earTilt=freeMotion*earRoll.x*(id==Pika?.145f:.051f);
  a.earEnd=freeMotion*earTipRoll.x*.113f;
  a.earPitch=freeMotion*earBase.x*(id==Pika?.18f:.07f);
  a.earBend=freeMotion*earTip.x*.14f;
  constexpr float yawScale[]={.125f,.154f,0,.153f,.217f,.208f};
  constexpr float bendScale[]={.084f,.094f,0,.076f,.134f,.078f};
  for(int i=0;i<7;i++){
   float amount=freeMotion*(1-.049f*i);
   a.curl[i]=-amount*yawScale[id]*flex[i].x;
   a.lift[i]=amount*bendScale[id]*pitchWave[i].x;
  }
  view.stretch=elongate-.020f*extension.x*(1-hang);
  view.rim=cfg.outline?clamp(1.08f+.0135f*size,1.45f,2.65f):0;
  view.vines=(id==Bulb&&anim.type==Act::Happy)?.74f*smooth(.023f,.254f,f)*(1-smooth(.394f,.692f,f)):0.f;
  view.closed=fish&&(nap>1.17f||anim.type==Act::Dizzy);
  view.fire=time;
  if(id==Pika&&cfg.effects){
   view.charge=smooth(.33f,.93f,hang)*(1-roll);
   view.chargeAge=held;
  }
  if(id==Bulb){
   view.snare=smooth(.039f,.96f,whip.x)*(1-roll);
  }
  float sideStep=path.plant*(1-hang);
  a.step=sideStep;
  if(id<=Ember){
   float power=freeMotion*(1-roll);
   feet.apply(a,power);
   view.roll+=feet.sway.x*.038f*power;
   a.headRoll-=feet.sway.x*.031f*power;
   ground-=size*.012f*feet.bob.x*power;
  }
  if(fish){
   fishView(view,pace);
   a.slap=flop.x;
   view.pitch+=.038f*flop.x;
  }
  life.apply(view,id,freeMotion*(1-roll)*(1-.65f*path.plant));
  if(roll>.00001f||wheel.active()){
   float angle=wheel.angle();
   rollPose(id,pose,view,roll,angle,wheel.bearing);
   if(id>Ember)a.step*=1-roll;
   float bounce=sq(sin(angle*.5f));
   constexpr float groundLevel[]={.069f,.062f,-.041f,.034f,-.042f,.043f};
   float toe=fish?.069f:id==Turtle?.021f:.016f;
   ground=mix(ground,size*(groundLevel[id]-toe*bounce),roll);
   stepNear*=1-roll;
  }
  V target=footprint(size,stepNear,hang);
  if(fish||cat)target.y+=ground;
  else target.y+=ground*hScale;
  anchor=tip+target;
  dizzy.apply(view,anchor,size,id,pose,dt);
  placeGrip(dt);
  float padX=size*(fish?.60f:.55f)+2,padY=size*(nap>.9f?.56f:.545f)+2;
  if(id==Ember||id==Bulb){
   // When the paws or vines reach a display edge, let the live
   // contour position the whole pet instead of the walking margin.
   float release=smooth(.06f,.92f,gripWeight.x)*(1-roll);
   padX*=1-release;padY*=1-release;
  }
  if(width(screen)>2*padX)anchor.x=clamp(anchor.x,screen.left+padX,screen.right-padX);
  if(height(screen)>2*padY)anchor.y=clamp(anchor.y,screen.top+padY,screen.bottom-padY);
 }
 R bounds()const{
  R r=around(anchor,drawSize()*1.32f+18);include(r,tip,14);
  if(haul>.001f)include(r,tip,drawSize()*1.74f+10);
  if((anchor-tip).len2()<sq(drawSize()*.88f))include(r,tip,drawSize()*1.86f+12);
  if(cfg.effects)for(auto& s:sparks)include(r,s.p,32);
  return r;
 }
 void paint(Paint& g,bool hardware=false,int slot=0);
};
}
