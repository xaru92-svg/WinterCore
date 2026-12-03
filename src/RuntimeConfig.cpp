#include "RuntimeConfig.h"
#include <fstream>
#include <algorithm>
#include <cstdlib>
#include <cerrno>
namespace wintercore {
static std::string Trim(std::string s){
 auto a=s.find_first_not_of(" \t\r\n");
 if(a==std::string::npos)return{};
 auto b=s.find_last_not_of(" \t\r\n");
 return s.substr(a,b-a+1);
}
static bool ParseFloat(const std::string& value,float& out){
 char* end=nullptr;errno=0;float v=std::strtof(value.c_str(),&end);
 if(end==value.c_str()||errno==ERANGE)return false;
 while(*end==' '||*end=='\t')++end;
 if(*end!='\0')return false;
 out=v;return true;
}
static bool ParseIntAutoBase(const std::string& value,int& out){
 char* end=nullptr;errno=0;long v=std::strtol(value.c_str(),&end,0);
 if(end==value.c_str()||errno==ERANGE||v<1||v>255)return false;
 while(*end==' '||*end=='\t')++end;
 if(*end!='\0')return false;
 out=static_cast<int>(v);return true;
}
bool LoadConfig(const std::string&path,RuntimeConfig&c){
 std::ifstream in(path);if(!in)return false;
 std::string line,section;
 while(std::getline(in,line)){
  line=Trim(line);
  if(line.empty()||line[0]==';'||line[0]=='#')continue;
  if(line.front()=='['&&line.back()==']'){section=line.substr(1,line.size()-2);continue;}
  auto eq=line.find('=');if(eq==std::string::npos)continue;
  std::string k=Trim(line.substr(0,eq)),v=Trim(line.substr(eq+1));
  if(section=="Controls"&&k=="ToggleMenuKey"){
   int key=0;if(ParseIntAutoBase(v,key))c.menuKey=key;
   continue;
  }
  float f=0;if(!ParseFloat(v,f))continue;
  if(section=="General"){
   if(k=="Enabled")c.enabled=f!=0;
   else if(k=="SnowDepth")c.snow.maxDepth=std::clamp(f,0.f,1.f);
   else if(k=="CellSize")c.snow.cellSize=std::clamp(f,.05f,5.f);
   else if(k=="RecoveryPerSecond")c.snow.recoveryPerSecond=std::clamp(f,0.f,.1f);
   else if(k=="AccumulationEnabled")c.snow.accumulationEnabled=f!=0;
   else if(k=="AccumulationPerSecond")c.snow.accumulationPerSecond=std::clamp(f,0.f,.01f);
   else if(k=="MaxCells")c.snow.maxCells=std::clamp(static_cast<unsigned>(std::max(0.f,f)),1000u,500000u);
  }else if(section=="Tracks"){
   if(k=="PlayerRadius")c.snow.playerRadius=std::clamp(f,.05f,2.f);
   else if(k=="VehicleRadius")c.snow.vehicleRadius=std::clamp(f,.1f,5.f);
   else if(k=="PlayerCompression")c.snow.playerCompression=std::clamp(f,0.f,1.f);
   else if(k=="VehicleCompression")c.snow.vehicleCompression=std::clamp(f,0.f,1.f);
   else if(k=="TrackLifetimeSeconds")c.snow.trackLifetimeSeconds=std::clamp(f,1.f,3600.f);
  }else if(section=="Weather"){
   if(k=="Snowfall")c.snowfall=static_cast<SnowfallLevel>(std::clamp(static_cast<int>(f),0,3));
   else if(k=="BlueWinter")c.blueWinter=f!=0;
  }
 }
 return true;
}
bool SaveDefaultConfig(const std::string&path){
 std::ofstream o(path);if(!o)return false;
 o<<"[General]\nEnabled=1\nSnowDepth=0.14\nCellSize=0.50\nRecoveryPerSecond=0.00012\nAccumulationEnabled=1\nAccumulationPerSecond=0.00055\nMaxCells=60000\n\n"
  <<"[Tracks]\nPlayerRadius=0.24\nVehicleRadius=0.58\nPlayerCompression=0.035\nVehicleCompression=0.075\nTrackLifetimeSeconds=240\n\n"
  <<"[Weather]\nSnowfall=1\nBlueWinter=1\n\n[Controls]\nToggleMenuKey=0x7B\n";
 return bool(o);
}

bool SaveConfig(const std::string&path,const RuntimeConfig&c){
 std::ofstream o(path);if(!o)return false;
 o<<"[General]\nEnabled="<<(c.enabled?1:0)<<"\nSnowDepth="<<c.snow.maxDepth
  <<"\nCellSize="<<c.snow.cellSize<<"\nRecoveryPerSecond="<<c.snow.recoveryPerSecond
  <<"\nAccumulationEnabled="<<(c.snow.accumulationEnabled?1:0)<<"\nAccumulationPerSecond="<<c.snow.accumulationPerSecond
  <<"\nMaxCells="<<c.snow.maxCells<<"\n\n[Tracks]\nPlayerRadius="<<c.snow.playerRadius
  <<"\nVehicleRadius="<<c.snow.vehicleRadius<<"\nPlayerCompression="<<c.snow.playerCompression
  <<"\nVehicleCompression="<<c.snow.vehicleCompression<<"\nTrackLifetimeSeconds="<<c.snow.trackLifetimeSeconds
  <<"\n\n[Weather]\nSnowfall="<<static_cast<int>(c.snowfall)<<"\nBlueWinter="<<(c.blueWinter?1:0)
  <<"\n\n[Controls]\nToggleMenuKey=0x"<<std::hex<<c.menuKey<<"\n";
 return bool(o);
}
}