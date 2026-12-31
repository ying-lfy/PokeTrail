#include "desktop.hpp"
#include "studio.hpp"
#include "upgrade.hpp"
#include "login.hpp"

namespace trail {
constexpr const wchar_t* appClass=L"PokeTrail.Desktop.2.0.1";
constexpr UINT trayMessage=WM_APP+28,restoreMessage=WM_APP+30;
constexpr int hotID=517;
inline wstring folder(){
 PWSTR tmp=nullptr;
 if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DEFAULT,nullptr,&tmp)))return L"";
 auto r=wstring(tmp)+L"\\PokeTrail";CoTaskMemFree(tmp);return r;
}
struct PreferencesFile {
 wstring dir;
 bool saved=false;
 PreferencesFile():dir(folder()){}
 Settings load()const{
  Settings cfg;
  FILE* f=dir.empty()?nullptr:_wfopen((dir+L"\\settings.ini").c_str(),L"rb");
  if(!f)return cfg;
  int size,speed,theme,outline,effects,nap,keep,night;
  if(fscanf(f,"PokeTrail 1\nsize=%d\nspeed=%d\nspecies=%d\noutline=%d\neffects=%d\nnap=%d\nkeep=%d\nnight=%d",
       &size,&speed,&theme,&outline,&effects,&nap,&keep,&night)==8){
   cfg.size=clamp(size,Smallest,Biggest);cfg.power=clamp(speed,0,100);cfg.theme=clamp(theme,0,Count-1);
   cfg.outline=outline!=0;cfg.keep=keep!=0;cfg.effects=effects!=0;cfg.nap=nap!=0;cfg.night=night!=0;
   // Optional tail added after 2.0.1 shipped. An older settings.ini simply
   // stops after night= and keeps the documented default.
   int autoSwitch=0;
   if(fscanf(f,"\nauto=%d",&autoSwitch)==1)cfg.autoSwitch=autoSwitch!=0;
  }
  fclose(f);return cfg;
 }
 bool write(const Settings& s)const{
  if(dir.empty())return false;
  CreateDirectoryW(dir.c_str(),nullptr);
  auto temp=dir+L"\\settings.tmp",file=dir+L"\\settings.ini";
  auto f=_wfopen(temp.c_str(),L"wb");if(!f)return false;
  auto n=fprintf(f,"PokeTrail 1\nsize=%d\nspeed=%d\nspecies=%d\noutline=%d\neffects=%d\nnap=%d\nkeep=%d\nnight=%d\nauto=%d\n",
   s.size,s.power,s.theme,int(s.outline),int(s.effects),int(s.nap),int(s.keep),int(s.night),int(s.autoSwitch));
  return !fclose(f)&&n>0&&MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
 }
};
inline float windowScale(HMONITOR monitor){
 UINT dpi=96,dpiY=96;
 GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dpi,&dpiY);
 MONITORINFO info{sizeof(info)};GetMonitorInfoW(monitor,&info);auto& r=info.rcWork;
 return min(dpi/96.f,min((r.right-r.left-24)/W,(r.bottom-r.top-24)/H));
}
class App {
 HWND wnd=nullptr;
 CursorPair original;
 WindowDots localDots;
 Desktop desktop;
 Studio u;
 Paint g;
 ComPtr<ID2D1HwndRenderTarget> target;
 PreferencesFile config;
 LoginLink login;
 void setLogin(){
  bool on=!u.login;
  bool ok=login.set(on);
  u.login=login.enabled();
  if(!ok||u.login!=on){
   show();u.tell(L"登录项未能更改。请检查启动文件夹和程序路径",5);return;
  }
  if(on){dirty=true;write();}
  u.tell(on?L"下次登录时，自动在后台启用当前伙伴":L"已关闭登录时自动启用",3.2f);
 }
 NOTIFYICONDATAW ni{};
 float scale=1;
 bool tray=false,closing=false,tracked=false,dirty=false;
 bool hasFocus=false,presenting=false;
 UINT taskCreated=0;
 double tickAt=0,next=0,saveAt=0,rendered=0,lastInput=0,displayHz=120,trayClickAt=0;
 int errors=0;
 Handle timer=preciseTimer();
 Handle locks[std::size(editions)];
 static LRESULT CALLBACK windowProc(HWND h,UINT msg,WPARAM w,LPARAM l){
  auto* self=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);
  if(msg==WM_NCCREATE){
   self=(App*)((CREATESTRUCT*)l)->lpCreateParams;self->wnd=h;
   SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)self);
  }
  if(self)return self->handle(msg,w,l);return DefWindowProcW(h,msg,w,l);
 }
 void write(){if(dirty){dirty=false;if(!config.write(u.cfg))u.tell(L"无法写入本机设置，本次仍可使用");}}
 void save(){
  desktop.configure(u.cfg);dirty=true;saveAt=seconds()+.4;
 }
 void setupTray(){
  ni.cbSize=sizeof(ni);ni.hWnd=wnd;ni.uID=1;
  ni.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP|NIF_SHOWTIP;ni.uCallbackMessage=trayMessage;
  ni.hIcon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,
   GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
  wcscpy_s(ni.szTip,u.active?L"PokéTrail 2.0.1 · 桌面指针已启用 · 单击暂停":L"PokéTrail 2.0.1 · 桌面指针已暂停 · 单击启用");
  tray=!!Shell_NotifyIconW(NIM_ADD,&ni);
  if(tray){ni.uVersion=NOTIFYICON_VERSION_4;Shell_NotifyIconW(NIM_SETVERSION,&ni);}
 }
 // A short, quiet status bubble for the tray click. The panel stays reachable
 // from the right-click menu, so a flip never has to open a window.
 void balloon(const wchar_t* text){
  if(!tray)return;
  wcscpy_s(ni.szInfoTitle,L"PokéTrail");
  wcscpy_s(ni.szInfo,text);
  ni.dwInfoFlags=NIIF_NOSOUND;
  ni.uFlags|=NIF_INFO;Shell_NotifyIconW(NIM_MODIFY,&ni);ni.uFlags&=~NIF_INFO;
 }
 void updateTray(){
  if(!tray)return;
  wstring text=u.active?L"PokéTrail 2.0.1 · 桌面指针已启用 · 单击暂停":L"PokéTrail 2.0.1 · 桌面指针已暂停 · 单击启用";
  if(u.hotkeyWorks)text+=L"  "+u.hotkey;
  wcscpy_s(ni.szTip,text.c_str());Shell_NotifyIconW(NIM_MODIFY,&ni);
 }
 void popup(){
  HMENU menu=CreatePopupMenu();
  AppendMenuW(menu,MF_STRING,1,L"打开伙伴面板");
  auto txt=wstring(u.active?L"暂停桌面指针":L"启用桌面指针")+(u.hotkeyWorks?L"\t"+u.hotkey:L"");
  AppendMenuW(menu,MF_STRING,2,txt.c_str());
  HMENU pets=CreatePopupMenu();
  for(int i=0;i<Count;++i)AppendMenuW(pets,MF_STRING|(i==u.cfg.theme?MF_CHECKED:0),20+i,themes[i].cn);
  AppendMenuW(menu,MF_POPUP,UINT_PTR(pets),L"切换伙伴");
  AppendMenuW(menu,MF_STRING|(u.cfg.keep?MF_CHECKED:0),3,L"保留系统指针");
  AppendMenuW(menu,MF_STRING|(u.cfg.autoSwitch?MF_CHECKED:0),6,L"转晕后自动换伙伴");
  u.login=login.enabled();
  AppendMenuW(menu,MF_STRING|(u.login?MF_CHECKED:0),5,L"登录时自动启用");
  AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,4,L"退出并还原指针");
  SetMenuDefaultItem(menu,1,FALSE);
  POINT p{};GetCursorPos(&p);SetForegroundWindow(wnd);
  int code=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY|TPM_BOTTOMALIGN,p.x,p.y,0,wnd,nullptr);
  DestroyMenu(menu);PostMessageW(wnd,WM_NULL,0,0);
  if(code==5)setLogin();if(code==1)show();if(code==2)toggle();if(code==3)u.act(ToggleKeep);if(code>=20&&code<26)u.select(code-20);if(code==4)PostMessageW(wnd,WM_CLOSE,0,0);
  if(code==6){u.cfg.autoSwitch=!u.cfg.autoSwitch;u.change();}
 }
 void show(){
  if(IsIconic(wnd))ShowWindow(wnd,SW_RESTORE);
  else ShowWindow(wnd,SW_SHOWNORMAL);
  SetForegroundWindow(wnd);next=0;tickAt=seconds();
 }
 void minimize(){
  write();if(tray)ShowWindow(wnd,SW_HIDE);else ShowWindow(wnd,SW_MINIMIZE);
 }
 void bindKeys(){
  if(u.hotkeyWorks)UnregisterHotKey(wnd,hotID);
  u.hotkey=L"Ctrl + Alt + F10";
  u.hotkeyWorks=!!RegisterHotKey(wnd,hotID,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F10);
  if(!u.hotkeyWorks){
   u.hotkeyWorks=!!RegisterHotKey(wnd,hotID,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F11);
   u.hotkey=L"Ctrl + Alt + F11";
  }
 }
 // An earlier instance can keep serving the desktop during preview. Only the
 // explicitly labelled switch button may request its normal, saving exit.
 // Never signal another copy, a guard process or another installation.
 bool reserveCursor(bool switchButton){
  if(locks[0].h)return true;
  if(HWND previous=earlierWindow()){
   if(!switchButton||!u.replacing){
    u.replacing=true;show();u.tell(L"请在面板右下角切换到 2.0.1",3);return false;
   }
   switch(leaveEarlierVersion(previous)){
    case OldExit::Other:u.tell(L"请先退出其他位置的 PokéTrail，再启用新版",5);return false;
    case OldExit::Waiting:u.tell(L"旧版还在退出，请稍后再试",5);return false;
    case OldExit::Done:break;
   }
   dirty=true;write();
  }
  for(size_t j=0;j<std::size(editions);j++)if(!reserveEarlier(locks[j],editions[j].mutex)){
   for(auto& lock:locks)lock.reset();
   u.tell(L"旧版仍在运行，请先从托盘退出",4);return false;
  }
  if(u.replacing){
   u.replacing=false;original.load();bindKeys();updateTray();
  }
  return true;
 }
 void toggle(bool switchButton=false){
  bool b=!desktop.requested();
  if(b){
   if(HWND w=FindWindowW(L"Lumos.Q.Overlay",nullptr);w&&IsWindowVisible(w)){
    show();u.tell(L"请先暂停 Lumos 魔杖，避免两个指针同时跟随。",5);return;
   }
   if(!reserveCursor(switchButton))return;
   if(!u.hotkeyWorks)bindKeys();
  }
  u.tell(b?L"正在启用桌面指针…":L"正在还原指针…",2);
  desktop.configure(u.cfg);desktop.enable(b);
 }
 void cursor(){
  int h=u.hover;
  if(!u.inside()){if(GetCapture()==wnd)SetCursor(original.arrow);return;}
  u.nativePin=false;
  if(u.live()&&u.pointerArea()&&!u.cfg.keep){
   auto pin=localDots.get(u.cfg.theme,u.link(),u.pet.letter.frame());
   u.nativePin=pin!=nullptr;
   SetCursor(pin?pin:original.arrow);return;
  }
  if(u.cfg.keep&&resizePin(u.edgeKind())){SetCursor(original.edges[edgeIndex(u.edgeKind())]);return;}
  if(u.onText()&&u.cfg.keep){SetCursor(original.beam);return;}
  HCURSOR c=original.arrow;
  if(h==SizeBar||h==StrengthBar||u.pressed==SizeBar||u.pressed==StrengthBar)c=original.edges[0];
  else if(h!=TitleBar&&h!=None&&h!=Backdrop&&h!=Stage)c=original.link;
  SetCursor(c?c:LoadCursorW(nullptr,IDC_ARROW));
 }
 void useKeys(WPARAM key){
  bool shift=GetKeyState(VK_SHIFT)<0;
  if(key==VK_ESCAPE){
   if(desktop.requested())toggle();else u.keyboard=false;
  }else if(key==VK_TAB)u.keyboardStep(shift);
  else if(key>='1'&&key<='6'){
   u.select(int(key-'1'));if(u.keyboard)u.focus=First+u.cfg.theme;
  }else if(key==VK_SPACE||key==VK_RETURN){
   if(u.keyboard&&u.focus)u.act(u.focus);else if(u.live()){u.pet.event(Event::Down);u.pet.event(Event::Up);}
   else u.select(u.cfg.theme);
  }else if(key==VK_LEFT||key==VK_RIGHT||key==VK_UP||key==VK_DOWN){
   int d=(key==VK_LEFT||key==VK_DOWN)?-1:1;
   if(u.keyboard&&(u.focus==SizeBar||u.focus==StrengthBar)){
    if(u.focus==SizeBar)u.cfg.size=clamp(u.cfg.size+d*(shift?8:2),Smallest,Biggest);
    else u.cfg.power=clamp(u.cfg.power+d*(shift?10:2),0,100);
    u.change();
   }else{
    u.select((u.cfg.theme+d+Count)%Count);if(u.keyboard)u.focus=First+u.cfg.theme;
   }
  }
  if(u.pointerArea())cursor();
 }
 void render(){
  if(presenting||!IsWindowVisible(wnd)||IsIconic(wnd))return;
  presenting=true;
  try{
   RECT r{};GetClientRect(wnd,&r);if(r.right<2||r.bottom<2){presenting=false;return;}
   if(!target){
    auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
    auto win=D2D1::HwndRenderTargetProperties(wnd,SizeU(r.right,r.bottom),D2D1_PRESENT_OPTIONS_IMMEDIATELY);
    check(g.factory->CreateHwndRenderTarget(props,win,&target));g.set(target.Get());
   }
   double now=seconds();float dt=(float)clamp(now-tickAt,.00025,.08);
   const int prior=u.pet.letter.frame();bool wasLive=u.live();
   tickAt=now;u.tick(dt);
   if((prior!=u.pet.letter.frame()||wasLive!=u.live())&&u.pointerArea()&&u.live()&&u.inside()){
    // Finish the local morph at rest, including during text selection.
    // Never overwrite the cursor of a window which covers the preview.
    POINT where{};
    if(GetCapture()==wnd||(GetCursorPos(&where)&&WindowFromPoint(where)==wnd))cursor();
   }
   g.begin(scale);u.render(g);check(g.end());errors=0;rendered=now;
  }catch(...){
   g.set(nullptr);target.Reset();errors++;
   if(errors>2&&!closing){
    closing=true;desktop.shutdown();
    MessageBoxW(wnd,L"无法建立 3D 绘制环境。请检查图形驱动，重新打开 PokéTrail。",L"PokéTrail",MB_OK|MB_ICONERROR);
    PostMessageW(wnd,WM_CLOSE,0,0);
   }
  }
  presenting=false;
 }
 LRESULT handle(UINT msg,WPARAM w,LPARAM l){
  if(taskCreated&&taskCreated==msg){setupTray();return 0;}
  auto coord=[&](){return V{GET_X_LPARAM(l)/scale,GET_Y_LPARAM(l)/scale};};
  switch(msg){
  case WM_CREATE:{
   u.replacing=earlierWindow()!=nullptr;
   u.hotkeyWorks=false;if(!u.replacing)bindKeys();
   setupTray();taskCreated=RegisterWindowMessageW(L"TaskbarCreated");
   DWORD corner=2;DwmSetWindowAttribute(wnd,33,&corner,sizeof(corner));
   MARGINS margins{1,1,1,1};DwmExtendFrameIntoClientArea(wnd,&margins);
   return 0;
  }
  case WM_NCCALCSIZE:if(w)return 0;break;
  case WM_NCHITTEST:{
   POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(wnd,&p);
   if(u.which({p.x/scale,p.y/scale})==TitleBar)return HTCAPTION;
   return HTCLIENT;
  }
  case WM_NCLBUTTONDBLCLK:return 0;
  case WM_DISPLAYCHANGE:case WM_EXITSIZEMOVE:
   displayHz=monitorHz(MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST));next=0;break;
  case WM_DPICHANGED:{
   RECT* n=(RECT*)l;auto monitor=MonitorFromRect(n,MONITOR_DEFAULTTONEAREST);scale=windowScale(monitor);displayHz=monitorHz(monitor);
   SetWindowPos(wnd,nullptr,n->left,n->top,int(round(W*scale)),int(round(H*scale)),SWP_NOACTIVATE|SWP_NOZORDER);
   next=0;return 0;
  }
  case WM_ACTIVATE:
   hasFocus=LOWORD(w)!=WA_INACTIVE;
   if(hasFocus)u.login=login.enabled();else u.cancel();next=0;break;
  case WM_SIZE:
   if(w!=SIZE_MINIMIZED&&target){
    if(FAILED(target->Resize(SizeU(LOWORD(l),HIWORD(l))))){g.set(nullptr);target.Reset();}
   }
   next=0;return 0;
  case WM_ERASEBKGND:return 1;
  case WM_PAINT:{
   PAINTSTRUCT ps;BeginPaint(wnd,&ps);EndPaint(wnd,&ps);next=0;return 0;
  }
  case WM_SETCURSOR:
   if(LOWORD(l)==HTCLIENT){
    POINT p{};GetCursorPos(&p);ScreenToClient(wnd,&p);
    V here{p.x/scale,p.y/scale};u.point(here);
    cursor();return TRUE;
   }
   if(LOWORD(l)==HTCAPTION){
    POINT p{};GetCursorPos(&p);ScreenToClient(wnd,&p);u.point({p.x/scale,p.y/scale});
    SetCursor(original.arrow);return TRUE;
   }
   break;
  case WM_MOUSEMOVE:{
   if(!tracked){TRACKMOUSEEVENT tr{sizeof(tr),TME_LEAVE,wnd,0};TrackMouseEvent(&tr);tracked=true;}
   u.point(coord());cursor();
    if(seconds()-lastInput>.58)next=0;
    lastInput=seconds();return 0;
  }
  case WM_MOUSELEAVE:
   tracked=false;if(GetCapture()!=wnd)u.point({-999,-999});return 0;
  case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:
  case WM_LBUTTONDBLCLK:case WM_RBUTTONDBLCLK:case WM_MBUTTONDBLCLK:{
   int b=msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK?1:msg==WM_RBUTTONDOWN||msg==WM_RBUTTONDBLCLK?2:3;
   tickAt=max(tickAt,seconds()-.009);u.press(coord(),b,msg==WM_LBUTTONDBLCLK);
   if(u.pressed!=None||u.live())SetCapture(wnd);
   cursor();next=0;lastInput=seconds();return 0;
  }
  case WM_LBUTTONUP:case WM_RBUTTONUP:case WM_MBUTTONUP:{
   int b=msg==WM_LBUTTONUP?1:msg==WM_RBUTTONUP?2:3;u.release(coord(),b);
   if(GetCapture()==wnd&&!u.leftHeld&&!u.rightHeld&&!u.midHeld)ReleaseCapture();
   if(IsWindowVisible(wnd))cursor();next=0;lastInput=seconds();return 0;
  }
  case WM_CAPTURECHANGED:if(u.pressed||u.leftHeld||u.midHeld||u.rightHeld)u.cancel();break;
  case WM_MOUSEWHEEL:case WM_MOUSEHWHEEL:{
   POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(wnd,&p);
   u.point({p.x/scale,p.y/scale});u.wheel(float(GET_WHEEL_DELTA_WPARAM(w))/WHEEL_DELTA);
   next=0;lastInput=seconds();return 0;
  }
  case WM_KEYDOWN:useKeys(w);next=0;lastInput=seconds();return 0;
  case WM_HOTKEY:if(w==hotID)toggle();return 0;
  case WM_SYSCOMMAND:if((w&0xfff0)==SC_MINIMIZE){minimize();return 0;}break;
  case trayMessage:{
   int code=LOWORD(l);
   if(code==NIN_SELECT||code==NIN_KEYSELECT||code==WM_LBUTTONUP){
    // A single physical click can arrive as more than one of these codes.
    // Flip once per gesture, otherwise the two calls cancel each other out.
    double now=seconds();
    if(now-trayClickAt>.25){trayClickAt=now;toggle();}
   }
   if(code==WM_CONTEXTMENU)popup();
   return 0;
  }
  case DizzyDone:
   // The desktop thread already switched its own roster and passes the new
   // index; mirror it here so the saved preferences and the panel agree.
   if(u.cfg.autoSwitch&&int(w)!=u.cfg.theme){
    u.cfg.theme=int(w);
    u.change();
   }
   return 0;
  case restoreMessage:show();return 0;
  case StateChanged:{
   bool before=u.active;u.active=w!=0;
   int err=int(l)>>1;bool keep=!!(l&1);
   if(!u.active&&!desktop.requested()){
    original.load();
    POINT pt{};
    if(GetCapture()==wnd||(GetCursorPos(&pt)&&WindowFromPoint(pt)==wnd))cursor();
   }
   if(err==5){
    u.tell(L"指针还原未完成，请在鼠标属性中重新应用指针方案",8);
    if(!IsWindowVisible(wnd))show();
   }else if(!u.active&&err){
    u.tell(L"桌面渲染暂时不可用，请重新启用",5);
    if(!IsWindowVisible(wnd))show();
   }else if(u.active&&keep&&!u.cfg.keep)u.tell(L"已启用跟随模式，保留原指针",5);
   else if(u.active&&err==2)u.tell(L"已启用，部分滚动输入可能不可用",5);
   else if(u.active&&!before)u.tell(L"桌面已启用，可最小化到托盘",2.3f);
   else if(!u.active&&before)u.tell(L"已暂停，系统指针已还原");
   if(u.active!=before)balloon(u.active?L"桌面指针已启用":L"桌面指针已暂停");
   updateTray();next=0;return 0;
  }
  case WM_QUERYENDSESSION:write();desktop.enable(false);return TRUE;
  case WM_ENDSESSION:if(w){desktop.shutdown();write();}return 0;
  case WM_CLOSE:closing=true;DestroyWindow(wnd);return 0;
  case WM_DESTROY:
   desktop.shutdown();write();if(tray)Shell_NotifyIconW(NIM_DELETE,&ni);
   if(u.hotkeyWorks)UnregisterHotKey(wnd,hotID);
   PostQuitMessage(0);return 0;
  }
  return DefWindowProcW(wnd,msg,w,l);
 }
public:
 int run(HINSTANCE instance,bool atLogin){
  u.login=login.enabled();
  if(atLogin&&(!u.login||earlierWindow()))return 0;
  u.onLogin=[this](){setLogin();};
  library.load();localDots.prepare();u.cfg=config.load();
  u.pet.dblTime=clamp(GetDoubleClickTime()*.001f,.2f,.81f);
  u.onSwitch=[this](){toggle(true);};u.onChange=[this](){save();};
  u.ui=[&](int){minimize();};
  WNDCLASSEXW wc{sizeof(wc)};
  wc.lpfnWndProc=windowProc;wc.style=CS_DBLCLKS|CS_DROPSHADOW;
  wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));wc.hInstance=instance;wc.lpszClassName=appClass;
  wc.hIconSm=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,16,16,LR_SHARED);
  if(!RegisterClassExW(&wc))return 1;
  POINT p={};GetCursorPos(&p);auto monitor=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);
  MONITORINFO info{sizeof(info)};GetMonitorInfoW(monitor,&info);auto r=info.rcWork;
  displayHz=monitorHz(monitor);scale=windowScale(monitor);int w=int(round(W*scale)),h=int(round(H*scale));
  HWND hwnd=CreateWindowExW(WS_EX_APPWINDOW,appClass,L"PokéTrail 2.0.1 · 宝可梦 3D 指针",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,
     (r.left+r.right-w)/2,(r.top+r.bottom-h)/2,w,h,nullptr,nullptr,instance,this);
  if(!hwnd)return 2;
  desktop.configure(u.cfg);desktop.start(hwnd);
  if(atLogin){
   toggle();
   if(!desktop.requested())show();
   else if(!tray)ShowWindow(wnd,SW_SHOWMINNOACTIVE);
  }else{
   show();
   // Apply the pointer as soon as the app opens, so a previous session's
   // choice does not have to be re-enabled by hand every time.
   toggle();
  }
  tickAt=seconds();lastInput=tickAt;
  MSG m;
  while(true){
   int n=0;
   while(n++<320&&PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
    if(m.message==WM_QUIT)return int(m.wParam);
    TranslateMessage(&m);DispatchMessageW(&m);
   }
   double now=seconds();
   if(dirty&&now>saveAt)write();
   bool visible=IsWindowVisible(wnd)&&!IsIconic(wnd);
   if(visible&&now>=next){
    render();
    double fps=u.playing||(u.previous&&u.pet.dizzy.active())||u.pressed||now-lastInput<.58||(u.live()&&(u.pet.idle<1.10f||u.pet.anim.type!=Act::None||u.pet.wheel.active()||u.pet.path.movingHome||u.pet.letter.changing()||u.pet.activeDetail()))?
                displayHz:(hasFocus||u.live()?60.:24.);
    double span=1/fps;
    next=(abs(next-now)<span*.46?next:now)+span;
   }
   double delay=visible?next-seconds():(dirty?.45:86400.);
   if(delay>.00008){
    if(timer.h){
     armTimer(timer,delay);HANDLE one[]={timer};
     MsgWaitForMultipleObjectsEx(1,one,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }else MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(ceil(delay*1000)),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
   }
  }
 }
};
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int){
 using namespace trail;
 int count=0;LPWSTR* a=CommandLineToArgvW(GetCommandLineW(),&count);
 if(a&&count==4&&!wcscmp(a[1],L"--restore-on-exit")){
  DWORD pid=wcstoul(a[2],nullptr,10),token=wcstoul(a[3],nullptr,10);LocalFree(a);
  return watchCursor(pid,token);
 }
 bool atLogin=a&&count==2&&!wcscmp(a[1],LoginLink::flag);
 if(a)LocalFree(a);
 Handle one(CreateMutexW(nullptr,TRUE,L"Local\\PokeTrail.Desktop.2.0.1"));
 if(one.h&&GetLastError()==ERROR_ALREADY_EXISTS){
  if(atLogin)return 0;
  HWND old=FindWindowW(appClass,nullptr);
  if(old){DWORD pid=0;GetWindowThreadProcessId(old,&pid);AllowSetForegroundWindow(pid);PostMessageW(old,restoreMessage,0,0);}
  return 0;
 }
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 int result=0;
 try{App app;result=app.run(h,atLogin);}
 catch(const std::exception&){MessageBoxW(nullptr,L"无法初始化 3D 绘制环境，请检查系统图形组件。",L"PokéTrail",MB_OK|MB_ICONWARNING);result=2;}
 CoUninitialize();return result;
}
