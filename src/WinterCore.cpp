#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <plugin.h>
#include <memory>
#include <cmath>
#include <string>
#include "SnowField.h"
#include "SnowWeather.h"
#include "RuntimeConfig.h"

namespace {
 std::unique_ptr<wintercore::SnowField> g_snow;
 wintercore::SnowWeather g_weather;
 wintercore::RuntimeConfig g_config;
 bool g_initialized=false,g_enabled=true;
 CVector g_lastPlayerPos{},g_lastVehiclePos{};
 bool g_havePlayerPos=false,g_haveVehiclePos=false;
 float g_playerCarry=0.0f,g_vehicleCarry=0.0f;
 bool g_f11WasDown=false;

 float Distance2D(const CVector&a,const CVector&b){float x=a.x-b.x,y=a.y-b.y;return std::sqrt(x*x+y*y);}
 std::string ConfigPath(){char path[MAX_PATH]{};GetModuleFileNameA(nullptr,path,MAX_PATH);std::string s(path);auto p=s.find_last_of("\\/");if(p!=std::string::npos)s.resize(p+1);else s.clear();return s+"WinterCore.ini";}
 void Initialize(){
  if(g_initialized)return;
  g_initialized=true;
  const std::string path=ConfigPath();
  if(!wintercore::LoadConfig(path,g_config))wintercore::SaveDefaultConfig(path);
  g_snow.reset(new wintercore::SnowField(g_config.snow));
  g_weather.SetLevel(g_config.snowfall);
  g_enabled=g_config.enabled;
 }
 void OnGameProcess(){
  Initialize();
  if(!g_snow)return;
  const bool f11=(GetAsyncKeyState(g_config.menuKey)&0x8000)!=0;
  if(f11&&!g_f11WasDown)g_enabled=!g_enabled;
  g_f11WasDown=f11;
  if(!g_enabled)return;

  // Plugin event is frame-driven. Clamp the simulation step to keep it stable.
  const float dt=1.0f/30.0f;
  g_snow->Update(dt);
  CPed* ped=FindPlayerPed();
  if(ped){
   CVector p=ped->GetPosition();
   if(g_havePlayerPos){
    float d=Distance2D(p,g_lastPlayerPos);g_playerCarry+=d;
    if(g_playerCarry>=0.18f){
     g_snow->StampSegment({g_lastPlayerPos.x,g_lastPlayerPos.y,g_lastPlayerPos.z},{p.x,p.y,p.z},
       0.12f,g_config.snow.playerRadius,g_config.snow.playerCompression);
     g_playerCarry=0;
    }
   }
   g_lastPlayerPos=p;g_havePlayerPos=true;
  }else g_havePlayerPos=false;

  CVehicle* vehicle=FindPlayerVehicle(-1,false);
  if(vehicle){
   CVector p=vehicle->GetPosition();
   if(g_haveVehiclePos){
    float d=Distance2D(p,g_lastVehiclePos);g_vehicleCarry+=d;
    if(g_vehicleCarry>=0.45f){
     g_snow->StampSegment({g_lastVehiclePos.x,g_lastVehiclePos.y,g_lastVehiclePos.z},{p.x,p.y,p.z},
       0.22f,g_config.snow.vehicleRadius,g_config.snow.vehicleCompression);
     g_vehicleCarry=0;
    }
   }
   g_lastVehiclePos=p;g_haveVehiclePos=true;
  }else g_haveVehiclePos=false;

  const CVector anchor=g_havePlayerPos?g_lastPlayerPos:(g_haveVehiclePos?g_lastVehiclePos:CVector{});
  g_weather.Update(dt,{anchor.x,anchor.y,anchor.z});
 }
}
BOOL APIENTRY DllMain(HMODULE hModule,DWORD reason,LPVOID){
 if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(hModule);plugin::Events::gameProcessEvent+=OnGameProcess;}
 return TRUE;
}
extern "C" __declspec(dllexport) const char* WinterCore_GetVersion(){return "WinterCore development build 0.2.0";}
