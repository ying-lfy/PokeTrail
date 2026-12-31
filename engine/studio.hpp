#pragma once
#include "draw.hpp"
namespace trail {
constexpr float W=720,H=634;
enum Control{
 None,Backdrop,TitleBar,Stage,Minimize,ThemeMode,
 SizeBar,StrengthBar,ToggleOutline,ToggleEffects,ToggleKeep,ToggleNap,Apply,ShowDizzy,ToggleLogin,
 First=20,Last=First+5
};
struct Palette{
 C bg,ink,gray,muted,outline,cell,track,off,accent,paper,deep;
};
inline Palette palette(int id,bool night){
 auto& t=themes[id];
 if(night)return {0x191b20,0xf6f5f7,0xb7b9c2,0x999ca6,0x383b42,0x26292f,0x393c44,0x484c54,
  t.accent,blend(0x202126,t.ink,.31f),blend(t.paper,t.accent,.32f)};
 return {0xfdfdfd,0x22242a,0x60626c,0x797e88,0xe9e9ed,0xf3f4f6,0xe7e8eb,0xc9cbd2,t.accent,blend(t.paper,t.accent,.14f),t.ink};
}
inline void ball(Paint& g,V origin,float r,C stroke,C top,C bottom,float angle=-.31f){
 auto a=dir(angle),b=a.perp();
 g.dot(origin,r,stroke);
 for(int k=0;k<2;k++){
  V points[34];
  for(int i=0;i<=32;i++){
   float f=(k?pi:0)+i*pi/32;
   points[i]=origin+(a*cos(f)+b*sin(f))*r*.794f;
  }
  g.shape(points,33,k?top:bottom,1,1,true);
 }
 g.line(origin-a*(r*.89f),origin+a*(r*.89f),stroke,1,r*.182f);
 g.dot(origin,r*.405f,stroke);
 g.dot(origin,r*.235f,White);
}
inline void arrowGlyph(Paint& g,V p,C c,float s=1){
 auto a=[&](float x,float y){return p+V{x,y}*s;};
 g.path({a(-6,-7),a(7,.9f),a(1.6f,2),a(-1.4f,7.5f),a(-6,-7)},c,1,1.65f*s,true);
}
inline void shadow(Paint& g,V p,float w,float h,C c,float a){
 for(int i=0;i<5;i++){
  float k=1-.117f*i;g.rt->FillEllipse({p,w*k,h*k},g.ink(c,a*.22f));
 }
}
struct Studio{
 Settings cfg;Pet pet;Mannerisms idleLife;
 bool login=false,replacing=false,active=false,hotkeyWorks=true,keyboard=false,leftHeld=false,rightHeld=false,midHeld=false,nativePin=false;
 int hover=None,pressed=None,focus=None;
 V mouse{-999,-999};
 wstring hotkey=L"Ctrl + Alt + F10",toast;
 std::function<void()> onSwitch,onChange,onLogin;
 std::function<void(int)> ui;
 float toastAge=0,time=0,selectAge=3,arrival=0,liveEase=0,heroTime=0,bounce=0;
 int heroId=-1;
 float lastScale=0;
 bool previous=false;
 bool wasDizzy=false;
 int dizzyId=-1;
 // One swap per fall; re-armed only when a new tumble starts below the beat.
 bool fired=false;
 std::array<Body,Count> thumbs;
 std::array<float,Count> pop{};
 std::array<float,5> switches{};
 Body hero;int cachedHero=-1;
 wstring shownState,pendingState;float candidateAge=0;
 R box(int id)const{
  if(id>=First&&id<=Last)return rect(24.f+114*(id-First),330,102,97);
  switch(id){
  case ShowDizzy:return rect(438,11,116,34);
  case ThemeMode:return rect(566,10,38,36);
  case Minimize:return rect(660,9,38,37);
  case Stage:return rect(24,56,672,258);
  case SizeBar:return rect(24,469,316,31);
  case StrengthBar:return rect(380,469,316,31);
  case ToggleOutline:return rect(24,507,115,40);
  case ToggleEffects:return rect(151,507,115,40);
  case ToggleNap:return rect(277,507,115,40);
  case ToggleKeep:return rect(403,507,136,40);
  case ToggleLogin:return rect(549,507,147,40);
  case Apply:return rect(492,573,204,46);
  case TitleBar:return rect(0,0,W,55);
  default:return rect(0,0,W,H);
  }
 }
 int which(V p)const{
  if(!contains(box(Backdrop),p))return None;
  for(int i:{Minimize,ThemeMode,ShowDizzy,TitleBar,Stage,SizeBar,StrengthBar,ToggleOutline,ToggleEffects,ToggleKeep,ToggleNap,ToggleLogin,Apply})
   if(contains(box(i),p))return i;
  for(int i=First;i<=Last;i++)if(contains(box(i),p))return i;
  return Backdrop;
 }
 bool inside()const{return contains(box(Backdrop),mouse);}
 // Preview playback feeds a path to this panel's ordinary Pet. It has
 // no connection to Desktop, the system cursor or the user's preferences.
 bool playing=false;
 float demoTime=0,away=0;
 static constexpr float demoLength=4.62f;
 static V demoPoint(float t,V mid,float size){
  // The marker starts and ends near the pet's left paw. Ease the wrist
  // into two quick turns and leave enough time to see it stand up.
  float u=(t-.22f)/1.17f;
  float theta=pi-2*tau*Pursuit::walkTime(clamp(u,0.f,1.f));
  V v=dir(theta);v.y*=.89f;
  return mid+v*(size*.566f);
 }
 void demo(bool start){
  playing=start;demoTime=away=0;previous=false;arrival=0;
  if(!start)return;
  pet.cfg=cfg;pet.cfg.keep=false;pet.cfg.size=119;
  pet.screen=box(Stage);
  pet.reset(demoPoint(0,{360,197},float(pet.cfg.size)));
  shownState=pendingState=L"快速绕圈";candidateAge=0;
 }
 bool live()const{return !playing&&(pressed==Stage||(hover==Stage&&pressed==None));}
 bool pointerArea()const{return inside()&&contains(box(Stage),mouse);}
 bool link()const{return false;}
 // The text sample also gives all four sizing directions a real
 // draggable edge. Its bounds are kept in this session only.
 R sample=rect(512,273,156,32),startSample{};
 V gripCorner{},startDrag{};
 bool resizing()const{return gripCorner.len2()>0;}
 V edgeAt(V p)const{
  if(!contains(inset(sample,-4.6f),p))return {};
  float x=abs(p.x-sample.left)<5.0f?-1.f:abs(p.x-sample.right)<5.f?1.f:0;
  float y=abs(p.y-sample.top)<5.0f?-1.f:abs(p.y-sample.bottom)<5.f?1.f:0;
  if(x||y){
   if(abs(p.x-sample.left)<9)x=-1;if(abs(p.x-sample.right)<9)x=1;
   if(abs(p.y-sample.top)<9)y=-1;if(abs(p.y-sample.bottom)<9)y=1;
  }
  return {x,y};
 }
 Pin edgeKind()const{
  if(!live())return Pin::Dot;
  V v=resizing()?gripCorner:edgeAt(mouse);
  if(v.x&&v.y)return v.x==v.y?Pin::Backslash:Pin::Slash;
  return v.x?Pin::Horizontal:v.y?Pin::Vertical:Pin::Dot;
 }
 bool onText()const{return live()&&edgeKind()==Pin::Dot&&contains(sample,mouse);}
 void sizeSample(V p){
  V d=p-startDrag;
  if(gripCorner.x<0)sample.left=clamp(startSample.left+d.x,418.f,sample.right-144);
  if(gripCorner.x>0)sample.right=clamp(startSample.right+d.x,sample.left+144,681.f);
  if(gripCorner.y<0)sample.top=clamp(startSample.top+d.y,193.f,sample.bottom-29);
  if(gripCorner.y>0)sample.bottom=clamp(startSample.bottom+d.y,sample.top+29,306.f);
 }
 void tell(wstring s,float duration=2.35f){toast=move(s);toastAge=duration;}
 void change(){if(onChange)onChange();}
 void dragValue(){
  if(pressed!=SizeBar&&pressed!=StrengthBar)return;
  auto r=box(pressed);
  float v=sat((mouse.x-r.left-7)/(width(r)-14));
  int& val=pressed==SizeBar?cfg.size:cfg.power;
  int goal=int(round(pressed==SizeBar?mix(float(Smallest),float(Biggest),v):100*v));
  if(val!=goal){val=goal;change();}
 }
 void select(int i){
  if(!valid(i))return;
  if(cfg.theme==i){if(playing){demo(true);return;}bounce=.52f;heroTime=0;return;}
  cfg.theme=i;selectAge=0;heroTime=0;bounce=0;idleLife={};
  if(playing)demo(true);
  else{pet.cfg=cfg;pet.screen=box(Stage);pet.reset(mouse);}
  change();
 }
 void act(int id){
  if(id>=First&&id<=Last){select(id-First);return;}
  switch(id){
  case ShowDizzy:if(pressed!=Stage)demo(true);return;
  case Minimize:if(ui)ui(id);return;
  case ToggleLogin:if(onLogin)onLogin();return;
  case Apply:if(onSwitch)onSwitch();return;
  case ThemeMode:cfg.night=!cfg.night;break;
  case ToggleOutline:cfg.outline=!cfg.outline;break;
  case ToggleKeep:cfg.keep=!cfg.keep;break;
  case ToggleEffects:cfg.effects=!cfg.effects;break;
  case ToggleNap:cfg.nap=!cfg.nap;break;
  default:return;
  }
  change();
 }
 void point(V p){
  mouse=p;hover=which(p);
  if(resizing()&&leftHeld)sizeSample(p);
  if(pressed==SizeBar||pressed==StrengthBar)dragValue();
 }
 void press(V p,int b,bool dbl){
  keyboard=false;point(p);
  if(playing&&hover==Stage)demo(false);
  if(b==1)leftHeld=true;if(b==2)rightHeld=true;if(b==3)midHeld=true;
  if(live()){
   if(!previous||!pet.initial){pet.cfg=cfg;pet.screen=box(Stage);pet.reset(p);}
   if(b==1){gripCorner=edgeAt(p);startDrag=p;startSample=sample;}
   if(dbl&&b==1){pet.previousDown=p;pet.previousAge=.15f;}
   pet.eventAt(b==1?Event::Down:b==2?Event::Right:Event::Middle,0,p);pressed=Stage;
   previous=true;arrival=.11f;return;
  }
  if(b!=1)return;pressed=hover;dragValue();
 }
 void release(V p,int b){
  point(p);
  if(b==1){leftHeld=false;gripCorner={};}if(b==2)rightHeld=false;if(b==3)midHeld=false;
  int old=pressed;
  if(pressed==Stage){
   pet.eventAt(b==1?Event::Up:b==2?Event::RightUp:Event::MiddleUp,0,p);
   if(!leftHeld&&!rightHeld&&!midHeld)pressed=None;
   return;
  }
  if(b==1){
   pressed=None;if(hover==old&&old!=None&&old!=SizeBar&&old!=StrengthBar)act(old);
  }
 }
 void wheel(float v){
  if(playing&&hover==Stage)demo(false);
  if(live()){
   if(!previous){pet.cfg=cfg;pet.screen=box(Stage);pet.reset(mouse);previous=true;}
   pet.event(Event::Wheel,v);
  }else if(hover>=First&&hover<=Last)select((cfg.theme+(v>0?-1:1)+Count)%Count);
  else if(hover==SizeBar||hover==StrengthBar){
   int changeBy=v>0?2:-2;
   if(hover==SizeBar)cfg.size=clamp(cfg.size+changeBy,Smallest,Biggest);
   else cfg.power=clamp(cfg.power+changeBy,0,100);
   change();
  }
 }
 void cancel(){
  keyboard=false;pressed=None;leftHeld=rightHeld=midHeld=false;gripCorner={};
  point({-999,-999});previous=false;
 }
 void keyboardStep(bool reverse){
  const int list[]={First,First+1,First+2,First+3,First+4,Last,SizeBar,StrengthBar,ToggleOutline,ToggleEffects,ToggleNap,ToggleKeep,ToggleLogin,Apply,ShowDizzy,ThemeMode,Minimize};
  int n=int(std::size(list)),idx=0;
  if(keyboard){
   for(int i=0;i<n;++i)if(list[i]==focus)idx=i;
   idx=(idx+(reverse?-1:1)+n)%n;
  }else idx=cfg.theme;
  focus=list[idx];keyboard=true;
 }
 void tick(float dt){
  // Rotate the roster between the tumble and the rise of a preview fall.
  bool dizzyNow=pet.dizzy.active();
  if(pet.dizzy.age<Dizzy::handover)fired=false;
  bool tumbled=wasDizzy&&!fired&&(pet.dizzy.age>=Dizzy::handover||!dizzyNow);
  if(tumbled){
   fired=true;
   if(!playing&&dizzyId==cfg.theme&&cfg.autoSwitch){
    // The incoming companion plays the rise from the same fallen pose.
    pet.handoverAge=pet.dizzy.age;
    pet.handoverSide=pet.dizzy.side;
    select((cfg.theme+1)%Count);
   }
  }
  wasDizzy=dizzyNow;dizzyId=cfg.theme;
  time+=dt;heroTime+=dt;selectAge+=dt;toastAge-=dt;bounce=max(0.f,bounce-dt);
  bool start=heroId<0;heroId=cfg.theme;
  int cur=cfg.theme;
  for(int i=0;i<Count;++i)pop[i]=follow(pop[i],hover==First+i?1.f:0.f,19,dt);
  bool flags[]={cfg.outline,cfg.effects,cfg.nap,cfg.keep,login};
  for(int i=0;i<5;++i)switches[i]=start?float(flags[i]):follow(switches[i],float(flags[i]),24,dt);
  if(playing){
   demoTime+=dt;
   if(demoTime>=demoLength)demo(false);
   else{
    pet.cfg.night=cfg.night;pet.cfg.outline=cfg.outline;pet.cfg.effects=cfg.effects;
    V target=demoPoint(demoTime,{360,197},float(pet.cfg.size));
    pet.advance(target,dt);
    shownState=pet.dizzy.active()?state():demoTime<1.46f?L"快速绕圈":L"回过神";
   }
  }
  bool testing=live();
  away=testing?0:min(1.f,away+dt);
  // A large loop may brush the title or the row of thumbnails. Let
  // the live pose continue briefly at the rim, without capturing input
  // from any controls. Finish a tumble even after leaving the stage.
  bool rim=!playing&&!testing&&previous&&pressed==None&&
    (pet.dizzy.active()||(away<.17f&&pet.path.activity>1.15f));
  idleLife.tick(cfg.theme,heroTime,dt,0);
  if(testing||rim){
   R area=box(Stage);pet.screen=area;pet.cfg=cfg;
   V p{clamp(mouse.x,area.left,area.right),clamp(mouse.y,area.top,area.bottom)};
   if(rim&&!inside())p=pet.tip;
   if(!previous||!pet.initial||pet.id!=cur){pet.reset(p);arrival=0;}
   arrival+=dt;
   bool text=onText();Pin edge=edgeKind();
   pet.advance(p,dt,false,text||resizePin(edge),false,text,edge);
   // Motion is continuous. Avoid flickering captions on a short
   // transition through walk speed or a momentary change in heading.
   auto next=state();
   if(next!=pendingState){pendingState=next;candidateAge=0;}
   candidateAge+=dt;
   if(!previous||shownState.empty()||candidateAge>.102f||pet.anim.type!=Act::None||pet.dragging)
    shownState=pendingState;
  }else arrival=0;
  previous=testing||rim;
  bool visible=previous||(playing&&demoTime<demoLength-.298f);
  liveEase=follow(liveEase,visible?1.f:0.f,visible?23.f:14.f,dt);
 }
 void title(Paint& g,const Palette& c){
  ball(g,{37,28},12.6f,c.ink,0xff5347,cfg.night?0x383c44:White);
  g.text(L"PokéTrail",{60,27.5f},19.3f,c.ink,1,Paint::Roman);
  g.text(L"2.0.1",{151,29.1f},12,c.muted,1,Paint::Number);
  {
   R r=box(ShowDizzy);V b=middle(r);
   bool hot=hover==ShowDizzy;
   if(hot&&pressed==ShowDizzy)r=inset(r,1.f);
   g.fill(r,hot?blend(c.paper,c.accent,.28f):c.paper,1,17);
   V a=b+V{-34.f,0.f};
   g.poly({a+V{-3.7f,-5.15f},a+V{4.6f,0},a+V{-3.7f,5.15f}},c.deep,1);
   g.text(playing?L"再看一次":L"转晕彩蛋",{b.x+8.f,b.y-.6f},13.4f,c.deep,1,Paint::Title,.5f);
  }
  for(auto k:{ThemeMode,Minimize}){
   V p=middle(box(k));
   if(hover==k)g.fill(around(p,17,16),c.track,1,9);
   C ink=c.ink;
   if(k==ThemeMode){
    if(cfg.night){
     g.circle(p,4.3f,ink,1,1.5f);
     for(int i=0;i<8;++i){V v=dir(i*pi/4);g.line(p+v*7,p+v*8.7f,ink,1,1.5f,true);}
    }else{
     g.bez(p+V{-.8f,-7.6f},p+V{-10,-6.3f},p+V{-9.6f,7.8f},p+V{.2f,7.8f},ink,1,1.54f);
     g.bez(p+V{.2f,7.8f},p+V{4.1f,7.8f},p+V{6.8f,5.2f},p+V{7.45f,2.45f},ink,1,1.54f);
     g.bez(p+V{7.45f,2.45f},p+V{1.9f,3.1f},p+V{-3.6f,-2.6f},p+V{-.8f,-7.6f},ink,1,1.54f);
     g.star(p+V{4.8f,-4.9f},3.68f,ink,1,0,.85f,.27f);
    }
   }
   if(k==Minimize)g.line(p-V{5.5f,0},p+V{5.5f,0},ink,1,1.58f,true);
  }
  g.line({633.5f,19},{633.5f,37},c.outline);
 }
 void field(Paint& g,R area,const Palette& c){
  D2D1_GRADIENT_STOP stops[]={{0.f,ColorF(blend(c.paper,cfg.night?0x221f27:White,cfg.night?.22f:.39f))},{1.f,ColorF(c.paper)}};
  ComPtr<ID2D1GradientStopCollection> s;check(g.rt->CreateGradientStopCollection(stops,2,&s));
  ComPtr<ID2D1LinearGradientBrush> b;
  check(g.rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({area.left,area.top},{area.right,area.bottom}),s.Get(),&b));
  g.rt->FillRoundedRectangle({area,21,21},b.Get());
  float old=g.opacity;
  g.opacity=old*mix(1,.19f,liveEase);
  V p{496,184};float radius=107;float a=-.31f+.037f*sin(time*.75f)+.135f*exp(-selectAge*6);
  V d=dir(a);C ink=White;float alpha=cfg.night?.057f:.39f;
  g.circle(p,radius,ink,alpha,11);
  g.circle(p,34,ink,alpha,10);
  g.line(p+d*39,p+d*(radius-5.3f),ink,alpha,11);
  g.line(p-d*39,p-d*(radius-5.3f),ink,alpha,11);
  g.dot(p,18.f,ink,alpha*.74f);
  g.star({345,134+sin(time*2)*2},9.3f,c.deep,.76f,0,.72f,.18f);
  g.star({612,97+cos(time*2)*2},12,White,.97f,0,.73f,.17f);
  g.star({632,111+cos(time*2)*2},4.5f,c.deep,.72f,0,.79f,.2f);
  g.star({629,256+cos(time*2)},6.1f,c.deep,.69f,0,.8f,.175f);
  g.opacity=old;
 }
 V heroView(Paint& g,const Palette& c){
  int i=cfg.theme;auto& t=themes[i];auto& m=model(i);
  float incoming=1-smooth(.0f,.24f,selectAge);
  C ink=cfg.night?c.ink:0x252329;
  float titleX=58+incoming*5;
  wchar_t num[32];swprintf_s(num,L"No. %04d",t.dex);
  g.text(num,{titleX+1,105},15.f,c.deep,.92f,Paint::Number,0,.7f);
  g.text(t.cn,{titleX-1,150},38.f,ink,1,Paint::Title);
  g.text(t.en,{titleX,192},22.f,ink,.73f,Paint::Number);
  arrowGlyph(g,{titleX+8,266},ink,.97f);
  g.text(hover==ShowDizzy?L"松开按键，朝同一方向快画两圈":L"移入这里，试试跟随",{titleX+26,265.4f},13.6f,ink,.84f,Paint::Medium);
  const float heights[]={198,187,201,199,196,215};
  const float heroX[]={471,488,498,487,489,500};
  const float angle[]={31,31,30,39,19,52};
  bool fish=i==Karp;
  float size=heights[i]*(1-.113f*incoming);
  V p{heroX[i]+incoming*17,184};
  p.y+=i==Bulb?6.f:fish?4.f:0.f;
  float floating=i==Mew?9.f:0.f;
  p.y+=floating*(sin(heroTime*2.37f)-.82f);
  Pose q;int base=0;float u=cycle(heroTime/max(.7f,m.clip(base).duration));
  m.sample(q,base,u);
  float blink=cycle((heroTime+.45f)/3.67f);
  float blinkMix=smooth(.0f,.015f,blink)*(1-smooth(.023f,.044f,blink));
  if(i==Mew)m.sample(q,30,cycle(heroTime*.55f),.245f+.057f*sin(heroTime*1.41f));
  if(!fish&&blinkMix>.0001f)m.sample(q,281,.35f,blinkMix,2);
  if(i==Pika||i==Turtle||i==Bulb)m.sample(q,550,i==Turtle?.45f:.65f,.64f+.07f*sin(time*3.25f),3);
  float play=cycle((heroTime+1.2f)/8.2f);
  if(!fish&&play>.61f&&play<.87f){
   float f=(play-.61f)/.26f;
   m.sample(q,base+560,f,smooth(0,.16f,f)*(1-smooth(.74f,.99f,f))*(i==Mew?.212f:.88f));
  }
  if(!fish&&bounce>0){
   float f=1-bounce/.52f;
   constexpr float bounceWeight[]={.52f,.225f,.30f,.54f,.141f};
   m.sample(q,base+550,f,bounceWeight[i]*sq(sin(pi*f)));
   p.y-=sq(sin(pi*f))*5.5f;
  }
  View v;v.yaw=(-angle[i]+5.f*sin(heroTime*1.19f)-incoming*16)*rad;
  v.pitch=(i==Mew?.005f:.069f)+.019f*cos(heroTime);
  v.fire=heroTime;v.rim=cfg.outline?3.52f:0;v.roll=i==Mew?.05f*cos(heroTime*2):fish?.061f*sin(heroTime*2.22f):0;
  if(fish){fishView(v);v.yaw=-1.04f+.09f*sin(heroTime*1.76f);}
  idleLife.apply(v,i,.71f);
  shadow(g,{490,274},80-floating*.47f,9.5f,cfg.night?0x060609:c.deep,cfg.night?.52f:.22f);
  if(!live()||cachedHero!=i||!hero.W){
   hero.render(i,q,v,size,min(g.scale,1.55f));
   cachedHero=i;
  }
  hero.draw(g,p,8);return p;
 }
 wstring state()const{
  if(pet.wheel.active())return cfg.theme==Turtle?L"缩壳":cfg.theme==Karp?L"翻身":L"滚动";
  if(pet.dizzy.active())return pet.dizzy.age>1.54f?L"回过神":pet.dizzy.age<.09f?L"原地打转":L"转晕了";
  if(resizePin(edgeKind()))return L"调整大小";
  if(onText())return L"文本选择";
  if(pet.nap>0)return L"打盹";
  if(pet.down&&pet.held>.27f){
   if(cfg.theme==Ember)return L"双手抓住";
   if(cfg.theme==Bulb)return L"藤鞭抓住";
   if(cfg.theme==Pika&&cfg.effects)return L"脸颊放电";
  }
  if(pet.dragging)return L"拖动";
  if(pet.down&&pet.held>.28f)return L"按住";
  switch(pet.anim.type){
  case Act::Dizzy:return L"晕乎乎";
  case Act::Happy:return cfg.theme==Mew?L"连踢两下":L"双击";
  case Act::Glance:return L"张望";
  case Act::Look:return L"右键";
  case Act::Press:return cfg.theme==Mew?L"踢一脚":L"点击";
  case Act::Jump:return cfg.theme==Karp?L"拍尾":L"跳跃";
  case Act::Drop:return L"落地";
  case Act::Wake:return L"醒来";
  default:break;
  }
  if(pet.path.chasing && pet.path.travelling<.35f && abs(pet.path.yaw.v)>1.55f)return L"转身";
  if(pet.path.movingHome)return cfg.theme>=Mew?L"转身":L"挪步";
  if(cfg.theme==Karp)return L"扑腾";
  if(pet.pace<.13f)return cfg.theme==Mew?L"悬停":L"待机";
  if(cfg.theme==Mew)return L"飞行";
  if(pet.sprint.x>.46f)return L"冲刺";
  return pet.fast<.42f?L"散步":L"奔跑";
 }
 void preview(Paint& g,const Palette& c){
  auto stage=box(Stage);field(g,stage,c);g.clip(stage);
  float old=g.opacity;
  if(liveEase<.995f){
   g.opacity=old*(1-smooth(0,.725f,liveEase));
   if(g.opacity>.003f)heroView(g,c);
  }
  if(liveEase>.01f&&pet.initial){
   g.opacity=old*smooth(.22f,.91f,liveEase);
   g.dot({50,82},4,c.accent);g.circle({50,82},4.6f,c.deep,.66f,1);
   g.text(wstring(cfg.colors().cn)+L"   /   "+shownState,{63,82},13,c.deep,1,Paint::Medium);
   if(playing){
    g.text(L"松开鼠标按键，绕着伙伴朝同一方向快速画两圈",{360,288},13.4f,c.deep,.94f,Paint::Medium,.5f);
   }else{
    g.text(L"单击    双击    长按拖动    右键    滚轮    晃动    快绕两圈",{48,289},12.5f,c.deep,.83f,Paint::Medium);
    R r=sample;float u=pet.letter.u;
    float y=middle(r).y;
    g.fill(r,c.bg,.59f,9.f);
    g.frame(inset(r,.5f),c.deep,.26f+.45f*u,1.f,9.f);
    g.text(L"Aa",{r.left+13,y},13,c.deep,.94f,Paint::Title);
    g.line({r.left+38,y-7},{r.left+38,y+7},c.deep,.25f,1);
    g.text(L"文本与边缘体验",{(r.left+r.right+29)*.5f,y},12.1f,c.deep,.89f,Paint::Medium,.5f);
    for(float length:{4.f,7.25f})
     g.line({r.right-4.5f-length,r.bottom-4.5f},{r.right-4.5f,r.bottom-4.5f-length},c.deep,.44f,1,true);
   }
   g.opacity=old*smooth(.0f,.82f,liveEase);pet.paint(g,!playing&&(nativePin||!live()),7);
  }
  g.opacity=old;g.unclip();
 }
 void gallery(Paint& g,const Palette& c){
  bool redo=abs(g.scale-lastScale)>.001f;lastScale=g.scale;
  for(int i=0;i<Count;++i){
   R r=box(First+i);V mid=middle(r);auto& t=themes[i];bool selected=cfg.theme==i;
   float a=pop[i];auto& art=thumbs[i];
   bool cached=!redo&&art.W!=0;
   if(!cached){
    Pose q;model(i).sample(q,0,.15f);
    if(i==Pika||i==Turtle)model(i).sample(q,550,i==Pika?.65f:.42f,.8f,3);
    View v;v.pitch=i==Mew?.02f:.094f;
    const float yaw[]={28,28,31,32,18,51};
    const float lengths[]={54,52,56,55,56,61};
    v.yaw=-yaw[i]*rad;v.rim=1.4f;
    if(i==Karp){fishView(v);v.yaw=-1.11f;}
    art.render(i,q,v,lengths[i],g.scale);
   }
   C bg=selected?blend(c.bg,c.paper,cfg.night?.85f:.67f):blend(c.cell,cfg.night?0x393c44:0xe6e8eb,a);
   g.fill(r,bg,1,14);
   if(selected)g.frame(inset(r,.95f),c.ink,1,1.88f,13.2f);
   float offset[]={-5,-1,0,-3,-3,0};
   V at{mid.x+offset[i],mid.y-12+float(i==Bulb||i==Karp)*1.5f-2.0f*a};
   art.draw(g,at,i,1.f,cached);
   g.text(t.cn,{mid.x,407.5f},13.5f,c.ink,selected?1.f:.86f,selected?Paint::Title:Paint::Sans,.5f);
   if(selected){
    V p{r.right-14,r.top+14};g.dot(p,7.25f,c.ink);
    g.path({p+V{-3.f,-.1f},p+V{-.65f,2.33f},p+V{3.42f,-2.03f}},c.bg,1,1.36f);
   }
  }
 }
 void slider(Paint& g,int key,const wchar_t* title,const wstring& label,float v,const Palette& c){
  R r=box(key);g.text(title,{r.left,458},14.3f,c.ink,1,Paint::Medium);
  g.text(label,{r.right,458},14.f,c.gray,1,Paint::Number,1);
  float x=mix(r.left+7,r.right-7,v),y=middle(r).y;
  g.fill(rect(r.left,y-2.5f,width(r),5),c.track,1,2.5f);
  g.fill(rect(r.left,y-2.5f,x-r.left,5),c.ink,1,2.5f);
  V p{x,y};if(hover==key||pressed==key)g.dot(p,13,c.ink,.095f);
  g.dot(p+V{0,1.0f},8.7f,Black,.13f);g.dot(p,8.5f,c.ink);
  g.dot(p,5.8f,c.accent);
 }
 void toggle(Paint& g,int key,int idx,const wchar_t* text,const Palette& c){
  R r=box(key);float u=switches[idx],y=middle(r).y;
  auto b=rect(r.left,y-9,32,18);if(hover==key)g.fill(inset(b,-3.3f),c.ink,.065f,12);
  g.fill(b,blend(c.off,c.ink,u),1,9);
  V pin{mix(r.left+9,r.left+23,u),y};
  g.dot(pin,6.35f,blend(White,c.bg,u));
  g.text(text,{r.left+43,y-.25f},13.35f,c.ink,1,Paint::Medium);
 }
 void footer(Paint& g,const Palette& c){
  g.line({24,557.5f},{696,557.5f},c.outline);
  bool hovering=hover==Apply;
  R r=box(Apply);if(pressed==Apply&&hovering)r=inset(r,1.05f);
  V b=middle(r);C fill=c.ink;
  g.fill(r,hovering?blend(fill,c.accent,.12f):fill,1,13);
  V pos=b-V{62,0};
  if(active){for(float d:{-1.f,1.f})g.line(pos+V{3.f*d,-5.3f},pos+V{3.f*d,5.3f},c.bg,1,2.38f,true);}
  else arrowGlyph(g,pos,c.bg,1.12f);
  g.text(active?L"暂停桌面指针":replacing?L"退出旧版并启用":L"启用桌面指针",{b.x+12,b.y-.5f},15.5f,c.bg,1,Paint::Title,.5f);
  if(toastAge>0){g.text(toast,{25,596},13.8f,c.ink,min(1.f,toastAge*6),Paint::Medium);return;}
  g.dot({31,596},4.1f,active?0x2bb778:c.muted);
  float x=45;
  g.text(active?L"桌面已启用":L"仅在此处预览",{x,596},13.35f,c.gray,1,Paint::Medium);
  if(replacing){
   g.line({152.5f,588},{152.5f,604},c.outline);
   g.text(L"旧版正在运行，切换后沿用当前设置",{170,596},13.35f,c.gray,1,Paint::Medium);
  }else if(hotkeyWorks){
   g.line({152.5f,588},{152.5f,604},c.outline);
   g.text(L"快捷开关",{174,596},13.35f,c.gray,1,Paint::Medium);
   g.fill(rect(241,583,124,26),c.cell,1,7);
   g.text(hotkey,{303,595.5f},13,c.gray,1,Paint::Number,.5f);
  }
 }
 void render(Paint& g){
  const auto c=palette(cfg.theme,cfg.night);
  g.clear(c.bg,1);title(g,c);preview(g,c);gallery(g,c);
  slider(g,SizeBar,L"伙伴大小",std::to_wstring(cfg.size)+L" px",float(cfg.size-Smallest)/(Biggest-Smallest),c);
  slider(g,StrengthBar,L"跟随速度",std::to_wstring(cfg.power)+L"%",cfg.strength(),c);
  toggle(g,ToggleOutline,0,L"白色描边",c);toggle(g,ToggleEffects,1,L"互动特效",c);
  toggle(g,ToggleNap,2,L"自动打盹",c);toggle(g,ToggleKeep,3,L"保留系统指针",c);
  toggle(g,ToggleLogin,4,L"登录时自动启用",c);
  footer(g,c);
  if(keyboard&&focus)g.frame(inset(box(focus),-3.5f),0x468cf5,1,1.7f,12);
 }
};
}
