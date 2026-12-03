#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <plugin.h>
#include <memory>
#include <cmath>
#include <string>
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <vector>
#include <cstring>
#include <rwcore.h>
#include <rwplcore.h>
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
 HMODULE g_moduleHandle=nullptr;
 std::unique_ptr<SnowField> g_snow;
 SnowWeather g_weather;
 GameSurfaceSampler g_surfaceSampler;
 SurfaceMeshBuilder g_meshBuilder;
 SurfaceMesh g_surfaceMesh;
 std::vector<RwIm3DVertex> g_renderVertices;
 CVector g_meshCenter{};
 bool g_meshReady=false,g_meshAttempted=false,g_surfaceBuildLogged=false,g_renderWarningLogged=false;
 unsigned int g_meshBuildAt=0;
 bool g_drawLogged=false,g_worldDrawLogged=false,g_processLogged=false,g_playerSurfaceWarned=false,g_vehicleSurfaceWarned=false;
 RuntimeConfig g_config;
 bool g_initialized=false,g_enabled=true,g_menuOpen=false;
 CVector g_lastPlayerPos{},g_lastVehiclePos{};
 bool g_havePlayerPos=false,g_haveVehiclePos=false;
 float g_playerCarry=0.0f,g_vehicleCarry=0.0f;
 unsigned int g_playerStep=0;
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
 std::string ModuleDirectory(){
  char path[MAX_PATH]{};
  DWORD length=g_moduleHandle?GetModuleFileNameA(g_moduleHandle,path,MAX_PATH):0;
  if(length==0||length>=MAX_PATH)length=GetModuleFileNameA(nullptr,path,MAX_PATH);
  std::string directory(path,length<MAX_PATH?length:0);
  const auto slash=directory.find_last_of("\\/");
  if(slash!=std::string::npos)directory.resize(slash+1);else directory.clear();
  return directory;
 }
 std::string ConfigPath(){return ModuleDirectory()+"WinterCore.ini";}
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
  // Upgrade the previous preview's default F11 setting to F12.
  if(g_config.menuKey==0x7A){
   g_config.menuKey=0x7B;
   if(!SaveConfig(path,g_config))LogWrite(LogLevel::Warning,"config","Could not migrate ToggleMenuKey from F11 to F12");
   else LogWrite(LogLevel::Info,"config","Migrated ToggleMenuKey from F11 to F12");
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
 
 void RebuildWorldSnow(const CVector& anchor){
  SurfaceMeshConfig cfg;
  cfg.cellSize=1.5f;
  cfg.maxDistance=18.0f;
  cfg.lift=0.022f;
  cfg.maxQuads=460;
  g_meshBuilder.SetConfig(cfg);

  // Adjacent quads share sample points. Cache them so each grid corner needs only one raycast.
  std::unordered_map<std::uint64_t,float> heights;
  heights.reserve(900);
  auto sample=[&](float x,float y,float& z)->bool{
   const std::int32_t qx=static_cast<std::int32_t>(std::lround(x*100.0f));
   const std::int32_t qy=static_cast<std::int32_t>(std::lround(y*100.0f));
   const std::uint64_t key=(std::uint64_t(static_cast<std::uint32_t>(qx))<<32)|
                            std::uint32_t(qy);
   const auto found=heights.find(key);
   if(found!=heights.end()){
    if(!std::isfinite(found->second))return false;
    z=found->second;return true;
   }
   CollisionSample hit{};
   if(!g_surfaceSampler.Sample(x,y,anchor.z,hit)){
    heights.emplace(key,std::numeric_limits<float>::quiet_NaN());
    return false;
   }
   heights.emplace(key,hit.position.z);
   z=hit.position.z;
   return true;
  };

  g_meshBuilder.Build({anchor.x,anchor.y,anchor.z},*g_snow,sample,g_surfaceMesh);
  g_renderVertices.clear();
  g_renderVertices.reserve(g_surfaceMesh.vertices.size());
  for(const auto& source:g_surfaceMesh.vertices){
   RwIm3DVertex v{};
   v.objVertex.x=source.position.x;
   v.objVertex.y=source.position.y;
   v.objVertex.z=source.position.z;
   v.objNormal.x=0.0f;v.objNormal.y=0.0f;v.objNormal.z=1.0f;
   v.color=source.color;
   v.u=0.0f;v.v=0.0f;
   g_renderVertices.push_back(v);
  }
  g_meshCenter=anchor;
  g_meshReady=!g_surfaceMesh.indices.empty()&&!g_renderVertices.empty();
  g_meshBuildAt=CTimer::m_snTimeInMilliseconds;
  g_meshAttempted=true;
  if(g_meshReady&&!g_surfaceBuildLogged){
   char message[128];
   std::snprintf(message,sizeof(message),"World snow mesh created: %u quads, %u sampled points",
      static_cast<unsigned>(g_surfaceMesh.indices.size()/6),
      static_cast<unsigned>(heights.size()));
   LogWrite(LogLevel::Info,"render",message);
   g_surfaceBuildLogged=true;
  }
 }

 void DrawWorldSnow(){
  if(!g_enabled||!g_meshReady||g_renderVertices.empty()||g_surfaceMesh.indices.empty())return;
  RwRaster* oldRaster=nullptr;
  RwBool oldAlpha=FALSE,oldZWrite=TRUE;
  RwBlendFunction oldSrc=rwBLENDSRCALPHA,oldDst=rwBLENDINVSRCALPHA;
  const bool haveRaster=RwRenderStateGet(rwRENDERSTATETEXTURERASTER,&oldRaster)!=FALSE;
  const bool haveAlpha=RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE,&oldAlpha)!=FALSE;
  const bool haveZWrite=RwRenderStateGet(rwRENDERSTATEZWRITEENABLE,&oldZWrite)!=FALSE;
  const bool haveSrc=RwRenderStateGet(rwRENDERSTATESRCBLEND,&oldSrc)!=FALSE;
  const bool haveDst=RwRenderStateGet(rwRENDERSTATEDESTBLEND,&oldDst)!=FALSE;

  RwRaster* noRaster=nullptr;
  RwBool alpha=TRUE,zWrite=FALSE;
  RwBlendFunction src=rwBLENDSRCALPHA,dst=rwBLENDINVSRCALPHA;
  RwRenderStateSet(rwRENDERSTATETEXTURERASTER,&noRaster);
  RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE,&alpha);
  RwRenderStateSet(rwRENDERSTATEZWRITEENABLE,&zWrite);
  RwRenderStateSet(rwRENDERSTATESRCBLEND,&src);
  RwRenderStateSet(rwRENDERSTATEDESTBLEND,&dst);

  const RwUInt32 flags=rwIM3D_VERTEXXYZ|rwIM3D_VERTEXRGBA;
  void* transformed=RwIm3DTransform(g_renderVertices.data(),
      static_cast<RwUInt32>(g_renderVertices.size()),nullptr,flags);
  if(transformed){
   RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST,
      reinterpret_cast<RwImVertexIndex*>(g_surfaceMesh.indices.data()),
      static_cast<RwInt32>(g_surfaceMesh.indices.size()));
   RwIm3DEnd();
  }else if(!g_renderWarningLogged){
   LogWrite(LogLevel::Warning,"render","RwIm3DTransform returned null; world snow mesh is not drawable");
   g_renderWarningLogged=true;
  }

  if(haveRaster)RwRenderStateSet(rwRENDERSTATETEXTURERASTER,&oldRaster);
  if(haveAlpha)RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE,&oldAlpha);
  if(haveZWrite)RwRenderStateSet(rwRENDERSTATEZWRITEENABLE,&oldZWrite);
  if(haveSrc)RwRenderStateSet(rwRENDERSTATESRCBLEND,&oldSrc);
  if(haveDst)RwRenderStateSet(rwRENDERSTATEDESTBLEND,&oldDst);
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
  CFont::PrintString(x,y,"WINTERCORE  |  F12 - CLOSE");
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
 void OnWorldDraw(){
  Initialize();
  if(!g_initialized)return;
  if(!g_worldDrawLogged){
   LogWrite(LogLevel::Info,"callback","renderSceneEvent received");
   g_worldDrawLogged=true;
  }
  DrawWorldSnow();
 }
 void OnDraw(){
  Initialize();
  if(!g_initialized)return;
  // Accept the menu hotkey from the render callback too, as a fallback if gameProcessEvent is not reached.
  if(KeyPressed(g_config.menuKey,g_menuKeyWasDown))g_menuOpen=!g_menuOpen;
  if(!g_drawLogged){
   LogWrite(LogLevel::Info,"callback","drawingEvent received");
   g_drawLogged=true;
  }
  DrawSnow();
  DrawMenu();
 }
 void OnGameProcess(){
  Initialize();
  if(!g_processLogged){
   LogWrite(LogLevel::Info,"callback","gameProcessEvent received");
   g_processLogged=true;
  }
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
  CPed* ped=FindPlayerPed();
  if(ped){
   CVector p=ped->GetPosition();
   CollisionSample ground{};
   const bool onGround=g_surfaceSampler.Sample(p.x,p.y,p.z,ground);
   if(onGround){
    CVector grounded(ground.position.x,ground.position.y,ground.position.z);
    if(g_config.tracks&&g_havePlayerPos){
     const float dx=grounded.x-g_lastPlayerPos.x,dy=grounded.y-g_lastPlayerPos.y;
     const float d=std::sqrt(dx*dx+dy*dy);
     g_playerCarry+=d;
     if(g_playerCarry>=.42f&&d>.001f){
      // Alternating left/right foot impressions, offset perpendicular to the walking direction.
      const float side=(g_playerStep++&1u)?-1.0f:1.0f;
      const float offset=std::max(.04f,g_config.snow.playerRadius*.48f);
      const Vec3 foot{grounded.x-(dy/d)*offset*side,
                      grounded.y+(dx/d)*offset*side,grounded.z};
      g_snow->Stamp(foot,std::max(.07f,g_config.snow.playerRadius*.52f),
                    g_config.snow.playerCompression);
      g_playerCarry=0.0f;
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
    if(g_config.tracks&&g_haveVehiclePos){
     const float dx=grounded.x-g_lastVehiclePos.x,dy=grounded.y-g_lastVehiclePos.y;
     const float d=std::sqrt(dx*dx+dy*dy);
     g_vehicleCarry+=d;
     if(g_vehicleCarry>=.45f&&d>.001f){
      // Stamp two narrow wheel paths instead of one wide center groove.
      const float offset=std::max(.25f,g_config.snow.vehicleRadius*.82f);
      const float nx=-dy/d,ny=dx/d;
      const Vec3 prevLeft{g_lastVehiclePos.x+nx*offset,g_lastVehiclePos.y+ny*offset,g_lastVehiclePos.z};
      const Vec3 prevRight{g_lastVehiclePos.x-nx*offset,g_lastVehiclePos.y-ny*offset,g_lastVehiclePos.z};
      const Vec3 curLeft{grounded.x+nx*offset,grounded.y+ny*offset,grounded.z};
      const Vec3 curRight{grounded.x-nx*offset,grounded.y-ny*offset,grounded.z};
      const float tireRadius=std::max(.10f,g_config.snow.vehicleRadius*.24f);
      g_snow->StampSegment(prevLeft,curLeft,.22f,tireRadius,g_config.snow.vehicleCompression);
      g_snow->StampSegment(prevRight,curRight,.22f,tireRadius,g_config.snow.vehicleCompression);
      g_vehicleCarry=0.0f;
     }
    }
    g_lastVehiclePos=grounded;g_haveVehiclePos=true;g_vehicleSurfaceWarned=false;
   }else{
    g_haveVehiclePos=false;
    if(!g_vehicleSurfaceWarned){LogWrite(LogLevel::Warning,"surface","Vehicle ground collision sample unavailable; wheel-track stamping paused");g_vehicleSurfaceWarned=true;}
   }
  }else g_haveVehiclePos=false;
  const bool haveAnchor=g_havePlayerPos||g_haveVehiclePos;
  const CVector anchor=g_havePlayerPos?g_lastPlayerPos:(g_haveVehiclePos?g_lastVehiclePos:CVector{});
  if(haveAnchor){
   const float moved=Distance2D(anchor,g_meshCenter);
   const unsigned int now=CTimer::m_snTimeInMilliseconds;
   if(!g_meshAttempted||moved>0.75f||now-g_meshBuildAt>=1500u)RebuildWorldSnow(anchor);
  }else{
   g_meshReady=false;g_meshAttempted=false;
  }
  g_weather.SetLevel(g_config.snowfall);
  g_weather.Update(dt,{anchor.x,anchor.y,anchor.z});
 }

namespace {
 struct WinterCoreEvents {
  WinterCoreEvents() {
   plugin::Events::gameProcessEvent += OnGameProcess;
   plugin::Events::renderSceneEvent += OnWorldDraw;
   plugin::Events::drawingEvent += OnDraw;
   wintercore::LogWrite(wintercore::LogLevel::Info,"events","Game-process, world-render and drawing callbacks registered");
  }
 } g_winterCoreEvents;
}
} // namespace

static void WriteWinterCoreBootMarker(HMODULE module){
 char modulePath[MAX_PATH]{};
 const DWORD length=GetModuleFileNameA(module,modulePath,MAX_PATH);
 char logPath[MAX_PATH]{};
 if(length>0&&length<MAX_PATH){
  size_t dirLength=std::strlen(modulePath);
  while(dirLength>0&&modulePath[dirLength-1]!='\\'&&modulePath[dirLength-1]!='/')--dirLength;
  const char name[]="WinterCore_boot.log";
  if(dirLength+sizeof(name)<=MAX_PATH){
   std::memcpy(logPath,modulePath,dirLength);
   std::memcpy(logPath+dirLength,name,sizeof(name));
  }
 }
 HANDLE file=INVALID_HANDLE_VALUE;
 if(logPath[0]){
  file=CreateFileA(logPath,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
                   nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 }
 if(file==INVALID_HANDLE_VALUE){
  char tempPath[MAX_PATH]{};
  const DWORD tempLength=GetTempPathA(MAX_PATH,tempPath);
  const char name[]="WinterCore_boot.log";
  if(tempLength>0&&tempLength+sizeof(name)<=MAX_PATH){
   std::memcpy(tempPath+tempLength,name,sizeof(name));
   file=CreateFileA(tempPath,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
                    nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
  }
 }
 if(file!=INVALID_HANDLE_VALUE){
  static const char message[]="WinterCore: DLL_PROCESS_ATTACH; ASI loaded by Windows loader\r\n";
  DWORD written=0;
  WriteFile(file,message,static_cast<DWORD>(sizeof(message)-1),&written,nullptr);
  CloseHandle(file);
 }else{
  OutputDebugStringA("WinterCore: DLL_PROCESS_ATTACH; unable to create boot log\n");
 }
}

BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID){
 if(reason==DLL_PROCESS_ATTACH){
  g_moduleHandle=instance;
  DisableThreadLibraryCalls(instance);
  WriteWinterCoreBootMarker(instance);
 }
 return TRUE;
}
