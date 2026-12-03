#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <plugin.h>
#include <memory>
#include <cmath>
#include <string>
#include <algorithm>
#include <cstdio>
#include "CFont.h"
#include "CSprite2d.h"
#include "CTimeCycle.h"
#include "SnowField.h"
#include "SnowWeather.h"
#include "RuntimeConfig.h"
#include "Logger.h"
#include "GameSurfaceSampler.h"

namespace {
 using namespace wintercore;
 std::unique_ptr<SnowField> g_snow;
 SnowWeather g_weather;
 GameSurfaceSampler g_surfaceSampler;
 bool g_drawLogged=false,g_playerSurfaceWarned=false,g_vehicleSurfaceWarned=false;
 RuntimeConfig g_config;
 bool g_initialized=false,g_enabled=true,g_menuOpen=false;
 CVector g_lastPlayerPos{},g_lastVehiclePos{};
 bool g_havePlayerPos=false,g_haveVehiclePos=false;
 float g_playerCarry=0.0f,g_vehicleCarry=0.0f;
 bool g_menuKeyWasDown=false,g_upWasDown=false,g_downWasDown=false,g_enterWasDown=false,g_escWasDown=false;
 float g_savedAmbientBlue=0.0f,g_savedAmbientGreen=0.0f,g_savedAmbientRed=0.0f;
 bool g_timecycleSaved=false;
 int g_menuSelected=0;
 bool g_leftWasDown=false,g_rightWasDown=false;

 struct Flake { float x,y,speed,size,phase; };
 Flake g_flakes[180]{};
 bool g_flakesReady=false;
 unsigned int g_rng=0x6D2B79F5u;
 unsigned int Rand(){g_rng^=g_rng<<13;g_rng^=g_rng>>17;g_rng^=g_rng<<5;return g_rng;}
 float Rand01(){return float(Rand()&0x00FFFFFFu)/16777216.0f;}
 float Distance2D(const CVector&a,const CVector&b){float x=a.x-b.x,y=a.y-b.y;return std::sqrt(x*x+y*y);}
 std::string ConfigPath(){
  char path[MAX_PATH]{};GetModuleFileNameA(nullptr,path,MAX_PATH);
  std::string s(path);auto p=s.find_last_of("\\/");
  if(p!=std::string::npos)s.resize(p+1);else s.clear();
  return s+"WinterCore.ini";
 }
 bool KeyPressed(int key,bool&wasDown){
  bool down=(GetAsyncKeyState(key)&0x8000)!=0;
  bool pressed=down&&!wasDown;wasDown=down;return pressed;
 }
 void InitFlakes(){
  if(g_flakesReady)return;
  float w=float(std::max(640,RsGlobal.maximumWidth));
  float h=float(std::max(480,RsGlobal.maximumHeight));
  for(auto&f:g_flakes){f.x=Rand01()*w;f.y=Rand01()*h;f.speed=28.f+Rand01()*62.f;f.size=.7f+Rand01()*1.5f;f.phase=Rand01()*6.28f;}
  g_flakesReady=true;
 }
 void Initialize(){
  if(g_initialized)return;
  const std::string path=ConfigPath();
  std::string dir=path;
  const auto slash=dir.find_last_of("\\/");
  if(slash!=std::string::npos)dir.resize(slash+1);else dir.clear();
  LogInit(dir);
  LogWrite(LogLevel::Info,"startup","WinterCore initialization started");
  if(!LoadConfig(path,g_config)){
   LogWrite(LogLevel::Warning,"config","WinterCore.ini not found or unreadable; writing defaults");
   if(!SaveDefaultConfig(path))LogWrite(LogLevel::Error,"config","Failed to create WinterCore.ini");
  }
  LogWrite(LogLevel::Info,"config","Configuration loaded");
  g_initialized=true;
  g_snow.reset(new SnowField(g_config.snow));
  LogWrite(LogLevel::Info,"snowfield","Snow field allocated");
  g_weather.SetLevel(g_config.snowfall);
  g_enabled=g_config.enabled;
  g_savedAmbientBlue=CTimeCycle::m_BrightnessAddedToAmbientBlue;
  g_savedAmbientGreen=CTimeCycle::m_BrightnessAddedToAmbientGreen;
  g_savedAmbientRed=CTimeCycle::m_BrightnessAddedToAmbientRed;
  g_timecycleSaved=true;
  LogWrite(LogLevel::Info,"startup","Initialization complete");
 }
 void ApplyWinterTimecycle(){
  if(!g_timecycleSaved)return;
  if(g_enabled&&g_config.blueWinter){
   CTimeCycle::m_BrightnessAddedToAmbientBlue=g_savedAmbientBlue+0.10f;
   CTimeCycle::m_BrightnessAddedToAmbientGreen=g_savedAmbientGreen+0.025f;
   CTimeCycle::m_BrightnessAddedToAmbientRed=g_savedAmbientRed-0.015f;
  }else{
   CTimeCycle::m_BrightnessAddedToAmbientBlue=g_savedAmbientBlue;
   CTimeCycle::m_BrightnessAddedToAmbientGreen=g_savedAmbientGreen;
   CTimeCycle::m_BrightnessAddedToAmbientRed=g_savedAmbientRed;
  }
 }
 void DrawSnow(){
  if(!g_enabled||g_config.snowfall==SnowfallLevel::Off)return;
  InitFlakes();
  const float w=float(std::max(640,RsGlobal.maximumWidth));
  const float h=float(std::max(480,RsGlobal.maximumHeight));
  int count=g_config.snowfall==SnowfallLevel::Light?55:(g_config.snowfall==SnowfallLevel::Medium?105:165);
  const float dt=std::clamp(CTimer::ms_fTimeStep/50.0f,0.0f,0.08f);
  for(int i=0;i<count;++i){
   auto&f=g_flakes[i];
   f.y+=f.speed*dt;
   f.x+=std::sin(f.phase+f.y*.012f)*12.0f*dt+7.0f*dt;
   if(f.y>h+3.0f){f.y=-3.0f;f.x=Rand01()*w;}
   if(f.x>w+3.0f)f.x=-3.0f;
   if(f.x<-3.0f)f.x=w+3.0f;
   const unsigned char a=static_cast<unsigned char>(125+Rand()%90);
   const float sz=f.size;
   CSprite2d::DrawRect(CRect(f.x,f.y,f.x+sz,f.y+sz),CRGBA(225,235,248,a));
  }
 }
 void DrawMenu(){
  if(!g_menuOpen)return;
  const float x=32.0f,y=90.0f;
  CFont::SetBackground(true,false);
  CFont::SetBackgroundColor(CRGBA(8,14,24,210));
  CFont::SetScale(.32f,.85f);
  CFont::SetFontStyle(FONT_GOTHIC);
  CFont::SetProportional(true);
  CFont::SetDropShadowPosition(1);
  CFont::SetColor(CRGBA(225,238,255,255));
  CFont::SetOrientation(ALIGN_LEFT);
  CFont::SetWrapx(520.0f);
  CFont::PrintString(x,y,"WINTERCORE  |  F11 - CLOSE");
  CFont::SetColor(CRGBA(130,190,255,255));
  CFont::PrintString(x,y+24,"UP/DOWN: SELECT   LEFT/RIGHT: ADJUST");
  CFont::SetColor(CRGBA(235,240,248,255));
  char line[128];
  std::snprintf(line,sizeof(line),"%s Effect: %s",g_menuSelected==0?">":" ",g_enabled?"ON":"OFF");CFont::PrintString(x,y+54,line);
  const char*levels[]={"Off","Light","Medium","Heavy"};
  std::snprintf(line,sizeof(line),"%s Visual snowfall: %s",g_menuSelected==1?">":" ",levels[static_cast<int>(g_config.snowfall)]);CFont::PrintString(x,y+78,line);
  std::snprintf(line,sizeof(line),"%s Blue Winter: %s",g_menuSelected==2?">":" ",g_config.blueWinter?"ON":"OFF");CFont::PrintString(x,y+102,line);
  std::snprintf(line,sizeof(line),"%s Footprints/tracks: %s",g_menuSelected==3?">":" ",g_config.tracks?"ON":"OFF");CFont::PrintString(x,y+126,line);
  std::snprintf(line,sizeof(line),"%s Static snow height: %.2f m",g_menuSelected==4?">":" ",g_config.snow.maxDepth);CFont::PrintString(x,y+150,line);
  CFont::SetColor(CRGBA(160,190,220,220));
  CFont::PrintString(x,y+178,"Manual snow depth - weather does not change it.");
  CFont::SetBackground(false,false);
 }
 void OnDraw(){
  if(!g_initialized)return;
  if(!g_drawLogged){LogWrite(LogLevel::Info,"render","Drawing callback is running");g_drawLogged=true;}
  DrawSnow();
  DrawMenu();
 }
 void OnGameProcess(){
  Initialize();
  if(!g_snow)return;
  if(KeyPressed(g_config.menuKey,g_menuKeyWasDown))g_menuOpen=!g_menuOpen;
  if(g_menuOpen){
   bool configChanged=false;
   if(KeyPressed(VK_UP,g_upWasDown))g_menuSelected=(g_menuSelected+4)%5;
   if(KeyPressed(VK_DOWN,g_downWasDown))g_menuSelected=(g_menuSelected+1)%5;
   if(KeyPressed(VK_ESCAPE,g_escWasDown))g_menuOpen=false;
   if(KeyPressed(VK_RETURN,g_enterWasDown)){
    if(g_menuSelected==0)g_enabled=!g_enabled;
    else if(g_menuSelected==1)g_config.snowfall=static_cast<SnowfallLevel>((static_cast<int>(g_config.snowfall)+1)%4);
    else if(g_menuSelected==2)g_config.blueWinter=!g_config.blueWinter;
    else if(g_menuSelected==3)g_config.tracks=!g_config.tracks;
    configChanged=true;
   }
   if(KeyPressed(VK_LEFT,g_leftWasDown)&&g_menuSelected==4){g_config.snow.maxDepth=std::max(0.0f,g_config.snow.maxDepth-0.01f);configChanged=true;}
   if(KeyPressed(VK_RIGHT,g_rightWasDown)&&g_menuSelected==4){g_config.snow.maxDepth=std::min(0.35f,g_config.snow.maxDepth+0.01f);configChanged=true;}
   if(configChanged){
    g_snow->SetConfig(g_config.snow);
    g_config.enabled=g_enabled;
    if(!SaveConfig(ConfigPath(),g_config))LogWrite(LogLevel::Error,"config","Failed to save WinterCore.ini");
    else LogWrite(LogLevel::Info,"config","Settings saved");
   }
  }else{
   g_upWasDown=g_downWasDown=g_enterWasDown=g_escWasDown=g_leftWasDown=g_rightWasDown=false;
  }
  ApplyWinterTimecycle();
  if(!g_enabled)return;
  const float dt=std::clamp(CTimer::ms_fTimeStep/50.0f,0.0f,.1f);
  g_snow->Update(dt);
  if(!g_config.tracks){g_havePlayerPos=false;g_haveVehiclePos=false;return;}
  CPed* ped=FindPlayerPed();
  if(ped){
   CVector p=ped->GetPosition();
   CollisionSample ground{};
   const bool onGround=g_surfaceSampler.Sample(p.x,p.y,p.z,ground);
   if(onGround){
    CVector grounded(ground.position.x,ground.position.y,ground.position.z);
    if(g_havePlayerPos){
     float d=Distance2D(grounded,g_lastPlayerPos);g_playerCarry+=d;
     if(g_playerCarry>=.18f){
      g_snow->StampSegment({g_lastPlayerPos.x,g_lastPlayerPos.y,g_lastPlayerPos.z},{grounded.x,grounded.y,grounded.z},
        .12f,g_config.snow.playerRadius,g_config.snow.playerCompression);
      g_playerCarry=0;
     }
    }
    g_lastPlayerPos=grounded;g_havePlayerPos=true;g_playerSurfaceWarned=false;
   }else{
    g_havePlayerPos=false;
    if(!g_playerSurfaceWarned){LogWrite(LogLevel::Warning,"surface","Player ground collision sample unavailable; footprint stamping paused");g_playerSurfaceWarned=true;}
   }
  }else g_havePlayerPos=false;
  CVehicle* vehicle=FindPlayerVehicle(-1,false);
  if(vehicle){
   CVector p=vehicle->GetPosition();
   CollisionSample ground{};
   if(g_surfaceSampler.Sample(p.x,p.y,p.z,ground)){
    CVector grounded(ground.position.x,ground.position.y,ground.position.z);
    if(g_haveVehiclePos){
     float d=Distance2D(grounded,g_lastVehiclePos);g_vehicleCarry+=d;
     if(g_vehicleCarry>=.45f){
      g_snow->StampSegment({g_lastVehiclePos.x,g_lastVehiclePos.y,g_lastVehiclePos.z},{grounded.x,grounded.y,grounded.z},
        .22f,g_config.snow.vehicleRadius,g_config.snow.vehicleCompression);
      g_vehicleCarry=0;
     }
    }
    g_lastVehiclePos=grounded;g_haveVehiclePos=true;g_vehicleSurfaceWarned=false;
   }else{
    g_haveVehiclePos=false;
    if(!g_vehicleSurfaceWarned){LogWrite(LogLevel::Warning,"surface","Vehicle ground collision sample unavailable; wheel-track stamping paused");g_vehicleSurfaceWarned=true;}
   }
  }else g_haveVehiclePos=false;
  const CVector anchor=g_havePlayerPos?g_lastPlayerPos:(g_haveVehiclePos?g_lastVehiclePos:CVector{});
  g_weather.SetLevel(g_config.snowfall);
  g_weather.Update(dt,{anchor.x,anchor.y,anchor.z});
 }

namespace {
 struct WinterCoreEvents {
  WinterCoreEvents() {
   plugin::Events::gameProcessEvent += OnGameProcess;
   plugin::Events::drawingEvent += OnDraw;
   wintercore::LogWrite(wintercore::LogLevel::Info,"events","Game-process and drawing callbacks registered");
  }
 } g_winterCoreEvents;
}
