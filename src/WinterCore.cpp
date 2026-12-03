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
 bool g_cursorVisible=false,g_mouseWasDown=false,g_sliderDirty=false;
 int g_dragSlider=0;
 unsigned int g_lastMeshDiagnosticAt=0;
 unsigned int g_lastSimulationFrame=0;
 bool g_hasSimulationFrame=false,g_simulationFallbackLogged=false;

 struct Flake { float x,y,speed,size,phase; };
 Flake g_flakes[240]{};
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
 void SetMenuCursorVisible(bool visible){
  if(visible){
   // Query and restore the cursor counter first, so repeated frames do not accumulate show-count.
   int count=ShowCursor(FALSE)+1;
   ShowCursor(TRUE);
   for(int i=0;count<0&&i<16;++i)count=ShowCursor(TRUE);
   g_cursorVisible=true;
   SetCursor(LoadCursor(nullptr,IDC_ARROW));
  }else if(g_cursorVisible){
   int count=ShowCursor(FALSE);
   for(int i=0;count>=0&&i<256;++i)count=ShowCursor(FALSE);
   g_cursorVisible=false;
  }
 }
 bool ReadMenuMouse(float& x,float& y){
  HWND window=GetForegroundWindow();
  if(!window)return false;
  DWORD processId=0;
  GetWindowThreadProcessId(window,&processId);
  if(processId!=GetCurrentProcessId())return false;
  RECT client{};
  if(!GetClientRect(window,&client))return false;
  const int width=client.right-client.left,height=client.bottom-client.top;
  if(width<=0||height<=0)return false;
  POINT point{};
  if(!GetCursorPos(&point)||!ScreenToClient(window,&point))return false;
  x=float(point.x)*float(std::max(640,RsGlobal.maximumWidth))/float(width);
  y=float(point.y)*float(std::max(480,RsGlobal.maximumHeight))/float(height);
  return true;
 }
 bool Hit(float px,float py,float x,float y,float w,float h){
  return px>=x&&px<=x+w&&py>=y&&py<=y+h;
 }
 void DrawUiRect(float x,float y,float w,float h,const CRGBA& color){
  CSprite2d::DrawRect(CRect(x,y,x+w,y+h),color);
 }
 void DrawUiText(float x,float y,const char* value,const CRGBA& color,float scale=.28f){
  CFont::SetColor(color);
  CFont::SetScale(scale,.78f);
  CFont::SetFontStyle(FONT_SUBTITLES);
  CFont::SetProportional(true);
  CFont::SetDropShadowPosition(1);
  CFont::SetOrientation(ALIGN_LEFT);
  CFont::PrintString(x,y,value);
 }
 void DrawUiText(float x,float y,const wchar_t* value,const CRGBA& color,float scale=.28f){
  char converted[512]{};
  if(WideCharToMultiByte(1251,0,value,-1,converted,sizeof(converted),nullptr,nullptr)>0)
   DrawUiText(x,y,converted,color,scale);
 }
 void SaveUiSettings(){
  g_config.enabled=g_enabled;
  if(g_snow)g_snow->SetConfig(g_config.snow);
  if(!SaveConfig(ConfigPath(),g_config))LogWrite(LogLevel::Error,"config","Failed to save settings from mouse GUI");
  else LogWrite(LogLevel::Info,"config","Mouse GUI settings saved");
 }
 void InitFlakes(){
  if(g_flakesReady)return;
  float w=float(std::max(640,RsGlobal.maximumWidth));
  float h=float(std::max(480,RsGlobal.maximumHeight));
  for(auto&f:g_flakes){f.x=Rand01()*w;f.y=Rand01()*h;f.speed=28.f+Rand01()*62.f;f.size=1.1f+Rand01()*2.2f;f.phase=Rand01()*6.28f;}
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
  cfg.cellSize=0.85f;
  cfg.maxDistance=18.0f;
  cfg.lift=0.025f;
  cfg.maxQuads=1800;
  g_meshBuilder.SetConfig(cfg);

  // Adjacent quads share sample points. Cache them so each grid corner needs only one raycast.
  std::unordered_map<std::uint64_t,float> heights;
  heights.reserve(900);
  unsigned int validSamples=0,failedSamples=0;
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
    ++failedSamples;
    heights.emplace(key,std::numeric_limits<float>::quiet_NaN());
    return false;
   }
   ++validSamples;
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
   v.color=static_cast<RwUInt32>(source.color);
   v.u=0.0f;v.v=0.0f;
   g_renderVertices.push_back(v);
  }
  g_meshCenter=anchor;
  g_meshReady=!g_surfaceMesh.indices.empty()&&!g_renderVertices.empty();
  g_meshBuildAt=CTimer::m_snTimeInMilliseconds;
  g_meshAttempted=true;
  const unsigned int now=CTimer::m_snTimeInMilliseconds;
  if((g_meshReady&&!g_surfaceBuildLogged)||(!g_meshReady&&now-g_lastMeshDiagnosticAt>=5000u)){
   char message[192];
   std::snprintf(message,sizeof(message),"Snow surface mesh: ready=%u quads=%u samples_ok=%u samples_missed=%u cells=%u",
      g_meshReady?1u:0u,static_cast<unsigned>(g_surfaceMesh.indices.size()/6),validSamples,failedSamples,
      static_cast<unsigned>(g_snow->CellCount()));
   LogWrite(g_meshReady?LogLevel::Info:LogLevel::Warning,"render",message);
   g_lastMeshDiagnosticAt=now;
   if(g_meshReady)g_surfaceBuildLogged=true;
  }
 }

 void DrawWorldSnow(){
  if(!g_enabled||!g_meshReady||g_renderVertices.empty()||g_surfaceMesh.indices.empty())return;
  RwRaster* oldRaster=nullptr;
  RwBool oldAlpha=FALSE,oldZWrite=TRUE,oldZTest=TRUE;
  RwCullMode oldCull=rwCULLMODECULLBACK;
  RwBlendFunction oldSrc=rwBLENDSRCALPHA,oldDst=rwBLENDINVSRCALPHA;
  const bool haveRaster=RwRenderStateGet(rwRENDERSTATETEXTURERASTER,&oldRaster)!=FALSE;
  const bool haveAlpha=RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE,&oldAlpha)!=FALSE;
  const bool haveZWrite=RwRenderStateGet(rwRENDERSTATEZWRITEENABLE,&oldZWrite)!=FALSE;
  const bool haveZTest=RwRenderStateGet(rwRENDERSTATEZTESTENABLE,&oldZTest)!=FALSE;
  const bool haveCull=RwRenderStateGet(rwRENDERSTATECULLMODE,&oldCull)!=FALSE;
  const bool haveSrc=RwRenderStateGet(rwRENDERSTATESRCBLEND,&oldSrc)!=FALSE;
  const bool haveDst=RwRenderStateGet(rwRENDERSTATEDESTBLEND,&oldDst)!=FALSE;

  RwRaster* noRaster=nullptr;
  RwBool alpha=TRUE,zWrite=FALSE,zTest=TRUE;
  RwCullMode cull=rwCULLMODECULLNONE;
  RwBlendFunction src=rwBLENDSRCALPHA,dst=rwBLENDINVSRCALPHA;
  RwRenderStateSet(rwRENDERSTATETEXTURERASTER,&noRaster);
  RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE,&alpha);
  RwRenderStateSet(rwRENDERSTATEZWRITEENABLE,&zWrite);
  RwRenderStateSet(rwRENDERSTATEZTESTENABLE,&zTest);
  RwRenderStateSet(rwRENDERSTATECULLMODE,&cull);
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
  if(haveZTest)RwRenderStateSet(rwRENDERSTATEZTESTENABLE,&oldZTest);
  if(haveCull)RwRenderStateSet(rwRENDERSTATECULLMODE,&oldCull);
  if(haveSrc)RwRenderStateSet(rwRENDERSTATESRCBLEND,&oldSrc);
  if(haveDst)RwRenderStateSet(rwRENDERSTATEDESTBLEND,&oldDst);
 }

 void DrawSnow(){
  if(!g_enabled||g_config.snowfall==SnowfallLevel::Off)return;
  InitFlakes();
  const float w=float(std::max(640,RsGlobal.maximumWidth));
  const float h=float(std::max(480,RsGlobal.maximumHeight));
  int count=g_config.snowfall==SnowfallLevel::Light?85:(g_config.snowfall==SnowfallLevel::Medium?155:230);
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
   CSprite2d::DrawRect(CRect(f.x,f.y,f.x+sz,f.y+sz),CRGBA(236,243,250,a));
   if(sz>2.65f){const float arm=sz*.62f;CSprite2d::DrawRect(CRect(f.x+sz*.42f,f.y-arm*.18f,f.x+sz*.58f,f.y+sz+arm*.18f),CRGBA(236,243,250,static_cast<unsigned char>(a*.72f)));}
  }
 }
 void DrawMenu(){
  if(!g_menuOpen){
   SetMenuCursorVisible(false);
   g_mouseWasDown=false;g_dragSlider=0;
   return;
  }
  SetMenuCursorVisible(true);
  float mx=-1000.0f,my=-1000.0f;
  const bool haveMouse=ReadMenuMouse(mx,my);
  const bool mouseDown=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
  const bool mousePressed=mouseDown&&!g_mouseWasDown;
  const bool mouseReleased=!mouseDown&&g_mouseWasDown;
  g_mouseWasDown=mouseDown;

  const float px=24.0f,py=24.0f,pw=438.0f,ph=420.0f;
  const float rowX=px+14.0f,rowW=pw-28.0f;
  const float row0=py+70.0f,row1=py+106.0f,row2=py+142.0f;
  const float depthY=py+178.0f,rateY=py+224.0f;
  const float tracksY=py+270.0f,blueY=py+306.0f,clearY=py+342.0f,closeY=py+378.0f;
  const float sliderX=px+190.0f,sliderW=145.0f;
  bool changed=false;

  if(KeyPressed(VK_ESCAPE,g_escWasDown)){
   g_menuOpen=false;SetMenuCursorVisible(false);return;
  }
  auto over=[&](float x,float y,float width,float height){
   return haveMouse&&Hit(mx,my,x,y,width,height);
  };
  if(mousePressed){
   if(over(rowX,row0,rowW,31.0f)){g_enabled=!g_enabled;changed=true;}
   else if(over(rowX,row1,rowW,31.0f)){
    g_config.snowfall=static_cast<SnowfallLevel>((static_cast<int>(g_config.snowfall)+1)%4);
    changed=true;
   }else if(over(rowX,row2,rowW,31.0f)){
    g_config.snow.accumulationEnabled=!g_config.snow.accumulationEnabled;changed=true;
   }else if(over(sliderX,depthY+23.0f,sliderW,13.0f)){
    g_dragSlider=1;g_sliderDirty=true;
   }else if(over(sliderX,rateY+23.0f,sliderW,13.0f)){
    g_dragSlider=2;g_sliderDirty=true;
   }else if(over(rowX,tracksY,rowW,31.0f)){g_config.tracks=!g_config.tracks;changed=true;}
   else if(over(rowX,blueY,rowW,31.0f)){g_config.blueWinter=!g_config.blueWinter;changed=true;}
   else if(over(rowX,clearY,rowW,31.0f)){
    if(g_snow)g_snow->Clear();
    g_havePlayerPos=g_haveVehiclePos=false;g_meshAttempted=false;g_meshReady=false;
    LogWrite(LogLevel::Info,"snowfield","Snow tracks cleared from mouse GUI");
   }else if(over(rowX,closeY,rowW,30.0f)){
    g_menuOpen=false;SetMenuCursorVisible(false);
   }
  }
  if(mouseDown&&g_dragSlider!=0&&haveMouse){
   const float t=std::clamp((mx-sliderX)/sliderW,0.0f,1.0f);
   if(g_dragSlider==1)g_config.snow.maxDepth=.03f+t*.32f;
   else g_config.snow.accumulationPerSecond=.00005f+t*.00245f;
   if(g_snow)g_snow->SetConfig(g_config.snow);
   g_sliderDirty=true;
  }
  if(mouseReleased){
   if(g_sliderDirty){changed=true;g_sliderDirty=false;}
   g_dragSlider=0;
  }
  if(changed)SaveUiSettings();

  CFont::SetBackground(false,false);
  DrawUiRect(px+4.0f,py+5.0f,pw,ph,CRGBA(0,0,0,125));
  DrawUiRect(px,py,pw,ph,CRGBA(7,13,22,238));
  DrawUiRect(px,py,pw,48.0f,CRGBA(20,39,62,250));
  DrawUiRect(px,py+46.0f,pw,2.0f,CRGBA(104,177,235,255));
  DrawUiText(px+16.0f,py+12.0f,L"\u0057\u0049\u004e\u0054\u0045\u0052\u0043\u004f\u0052\u0045\u0020\u0020\u007c\u0020\u0020\u041d\u0410\u0421\u0422\u0420\u041e\u0419\u041a\u0418",CRGBA(238,246,255,255),.34f);
  DrawUiText(px+16.0f,py+31.0f,L"\u0046\u0031\u0032\u003a\u0020\u041e\u0422\u041a\u0420\u042b\u0422\u042c\u0020\u002f\u0020\u0417\u0410\u041a\u0420\u042b\u0422\u042c\u0020\u0020\u0020\u0020\u041a\u041b\u0418\u041a\u003a\u0020\u0418\u0417\u041c\u0415\u041d\u0418\u0422\u042c\u0020\u0020\u0020\u0020\u041f\u041e\u041b\u0417\u0423\u041d\u041a\u0418\u003a\u0020\u041f\u0415\u0420\u0415\u0422\u0410\u0421\u041a\u0418\u0412\u0410\u0422\u042c",CRGBA(143,190,228,255),.19f);

  auto drawRow=[&](float y,const wchar_t* label,const wchar_t* value,bool hot){
   DrawUiRect(rowX,y,rowW,31.0f,hot?CRGBA(34,66,94,245):CRGBA(17,29,43,238));
   DrawUiText(rowX+10.0f,y+8.0f,label,CRGBA(222,232,244,255),.25f);
   DrawUiText(rowX+rowW-125.0f,y+8.0f,value,hot?CRGBA(151,213,255,255):CRGBA(176,207,232,255),.25f);
  };
  const wchar_t* onOffOn=L"\u0412\u041a\u041b";
  const wchar_t* onOffOff=L"\u0412\u042b\u041a\u041b";
  const wchar_t* levels[]={L"\u0412\u042b\u041a\u041b",L"\u041b\u0401\u0413\u041a\u0418\u0419",L"\u0421\u0420\u0415\u0414\u041d\u0418\u0419",L"\u0421\u0418\u041b\u042c\u041d\u042b\u0419"};
  char value[64]{};
  drawRow(row0,L"\u042d\u0444\u0444\u0435\u043a\u0442\u0020\u043c\u043e\u0434\u0430",g_enabled?onOffOn:onOffOff,over(rowX,row0,rowW,31.0f));
  drawRow(row1,L"\u0418\u043d\u0442\u0435\u043d\u0441\u0438\u0432\u043d\u043e\u0441\u0442\u044c\u0020\u0441\u043d\u0435\u0433\u043e\u043f\u0430\u0434\u0430",levels[static_cast<int>(g_config.snowfall)],over(rowX,row1,rowW,31.0f));
  drawRow(row2,L"\u041d\u0430\u043a\u043e\u043f\u043b\u0435\u043d\u0438\u0435\u0020\u0441\u043d\u0435\u0433\u0430",g_config.snow.accumulationEnabled?onOffOn:onOffOff,over(rowX,row2,rowW,31.0f));

  DrawUiRect(rowX,depthY,rowW,42.0f,CRGBA(17,29,43,238));
  DrawUiText(rowX+10.0f,depthY+5.0f,L"\u041c\u0430\u043a\u0441\u0438\u043c\u0430\u043b\u044c\u043d\u0430\u044f\u0020\u0442\u043e\u043b\u0449\u0438\u043d\u0430",CRGBA(222,232,244,255),.24f);
  std::snprintf(value,sizeof(value),"%.0f cm",g_config.snow.maxDepth*100.0f);
  DrawUiText(sliderX+sliderW+10.0f,depthY+5.0f,value,CRGBA(176,207,232,255),.23f);
  DrawUiRect(sliderX,depthY+26.0f,sliderW,6.0f,CRGBA(55,72,88,255));
  const float depthT=std::clamp((g_config.snow.maxDepth-.03f)/.32f,0.0f,1.0f);
  DrawUiRect(sliderX,depthY+26.0f,sliderW*depthT,6.0f,CRGBA(107,185,246,255));
  DrawUiRect(sliderX+sliderW*depthT-4.0f,depthY+22.0f,8.0f,14.0f,CRGBA(225,241,255,255));

  DrawUiRect(rowX,rateY,rowW,42.0f,CRGBA(17,29,43,238));
  DrawUiText(rowX+10.0f,rateY+5.0f,L"\u0421\u043a\u043e\u0440\u043e\u0441\u0442\u044c\u0020\u043d\u0430\u043a\u043e\u043f\u043b\u0435\u043d\u0438\u044f",CRGBA(222,232,244,255),.24f);
  std::snprintf(value,sizeof(value),"%.1f cm/min",g_config.snow.accumulationPerSecond*6000.0f);
  DrawUiText(sliderX+sliderW+10.0f,rateY+5.0f,value,CRGBA(176,207,232,255),.23f);
  DrawUiRect(sliderX,rateY+26.0f,sliderW,6.0f,CRGBA(55,72,88,255));
  const float rateT=std::clamp((g_config.snow.accumulationPerSecond-.00005f)/.00245f,0.0f,1.0f);
  DrawUiRect(sliderX,rateY+26.0f,sliderW*rateT,6.0f,CRGBA(107,185,246,255));
  DrawUiRect(sliderX+sliderW*rateT-4.0f,rateY+22.0f,8.0f,14.0f,CRGBA(225,241,255,255));

  drawRow(tracksY,L"\u0421\u043b\u0435\u0434\u044b\u0020\u0438\u0020\u043a\u043e\u043b\u0435\u044f",g_config.tracks?onOffOn:onOffOff,over(rowX,tracksY,rowW,31.0f));
  drawRow(blueY,L"\u0425\u043e\u043b\u043e\u0434\u043d\u0430\u044f\u0020\u0446\u0432\u0435\u0442\u043e\u043a\u043e\u0440\u0440\u0435\u043a\u0446\u0438\u044f",g_config.blueWinter?onOffOn:onOffOff,over(rowX,blueY,rowW,31.0f));
  drawRow(clearY,L"\u041e\u0447\u0438\u0441\u0442\u0438\u0442\u044c\u0020\u0441\u043b\u0435\u0434\u044b",L"\u0421\u0411\u0420\u041e\u0421",over(rowX,clearY,rowW,31.0f));
  DrawUiRect(rowX,closeY,rowW,30.0f,over(rowX,closeY,rowW,30.0f)?CRGBA(49,102,148,255):CRGBA(26,53,78,255));
  DrawUiText(rowX+rowW*.5f-42.0f,closeY+8.0f,L"\u0421\u041e\u0425\u0420\u0410\u041d\u0418\u0422\u042c\u0020\u0418\u0020\u0417\u0410\u041a\u0420\u042b\u0422\u042c",CRGBA(245,249,255,255),.25f);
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
 void RunSimulation();
 void OnDraw(){
  Initialize();
  if(!g_initialized)return;
  if(!g_drawLogged){
   LogWrite(LogLevel::Info,"callback","drawingEvent received");
   g_drawLogged=true;
  }
  // The installed game build does not always dispatch gameProcessEvent. The
  // drawing callback is confirmed to run, so drive simulation here as a fallback.
  if(!g_simulationFallbackLogged){
   LogWrite(LogLevel::Warning,"callback","Simulation fallback active: updating snow from drawingEvent");
   g_simulationFallbackLogged=true;
  }
  RunSimulation();
  if(KeyPressed(g_config.menuKey,g_menuKeyWasDown))g_menuOpen=!g_menuOpen;
  DrawSnow();
  DrawMenu();
 }
 void RunSimulation(){
  Initialize();
  if(!g_initialized)return;
  const unsigned int frame=CTimer::m_snTimeInMilliseconds;
  if(g_hasSimulationFrame&&frame==g_lastSimulationFrame)return;
  g_hasSimulationFrame=true;
  g_lastSimulationFrame=frame;
  if(!g_snow)return;
  if(KeyPressed(g_config.menuKey,g_menuKeyWasDown))g_menuOpen=!g_menuOpen;
  if(!g_menuOpen)g_escWasDown=false;
  ApplyWinterTimecycle();
  if(!g_enabled)return;
  const float dt=std::clamp(CTimer::ms_fTimeStep/50.0f,0.0f,.1f);
  g_snow->Update(dt);
  if(g_config.snow.accumulationEnabled&&g_config.snowfall!=SnowfallLevel::Off){
   float snowfallMultiplier=g_config.snowfall==SnowfallLevel::Light?0.35f:
      (g_config.snowfall==SnowfallLevel::Medium?1.0f:1.85f);
   g_snow->Accumulate(dt,g_config.snow.accumulationPerSecond*snowfallMultiplier);
  }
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
 void OnGameProcess(){
  if(!g_processLogged){
   LogWrite(LogLevel::Info,"callback","gameProcessEvent received");
   g_processLogged=true;
  }
  RunSimulation();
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
