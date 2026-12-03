#include "Logger.h"
#include <windows.h>
#include <cstdio>
#include <ctime>
#include <string>
#include <cstring>
namespace wintercore {
namespace {
 FILE* g_file=nullptr;
 CRITICAL_SECTION g_lock;
 bool g_lockReady=false;
 std::string g_path;
 const long kMaxLogBytes=1024L*1024L;
 FILE* OpenAppend(const std::string& path){
  FILE* file=nullptr;
  if(fopen_s(&file,path.c_str(),"ab")!=0)return nullptr;
  return file;
 }
 const char* LevelName(LogLevel l){switch(l){case LogLevel::Warning:return "WARN";case LogLevel::Error:return "ERROR";default:return "INFO";}}
 void RotateIfNeeded(){
  if(!g_file)return;
  long size=ftell(g_file);
  if(size<kMaxLogBytes)return;
  fclose(g_file);g_file=nullptr;
  std::string old=g_path+".1";
  DeleteFileA(old.c_str());
  MoveFileA(g_path.c_str(),old.c_str());
  g_file=OpenAppend(g_path);
 }
}
void LogInit(const std::string& dir){
 if(!g_lockReady){InitializeCriticalSection(&g_lock);g_lockReady=true;}
 EnterCriticalSection(&g_lock);
 if(g_file){fclose(g_file);g_file=nullptr;}
 g_path=dir+"WinterCore.log";
 g_file=OpenAppend(g_path);
 if(!g_file){
  char tempPath[MAX_PATH]{};
  const DWORD length=GetTempPathA(MAX_PATH,tempPath);
  const char name[]="WinterCore.log";
  if(length>0&&length+sizeof(name)<=MAX_PATH){
   std::memcpy(tempPath+length,name,sizeof(name));
   g_path=tempPath;
   g_file=OpenAppend(g_path);
  }
 }
 if(g_file){
  SYSTEMTIME t;GetLocalTime(&t);
  fprintf(g_file,"\n[%04u-%02u-%02u %02u:%02u:%02u] --- WinterCore session start ---\n",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
  fprintf(g_file,"[INFO] [logger] Log file: %s\n",g_path.c_str());
  fflush(g_file);
 }
 LeaveCriticalSection(&g_lock);
}
void LogWrite(LogLevel level,const char* component,const char* message){
 if(!g_lockReady)return;
 EnterCriticalSection(&g_lock);
 if(g_file){
  SYSTEMTIME t;GetLocalTime(&t);
  fprintf(g_file,"[%02u:%02u:%02u.%03u] [%s] [%s] %s\n",t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,LevelName(level),component?component:"core",message?message:"");
  fflush(g_file);RotateIfNeeded();
 }
 LeaveCriticalSection(&g_lock);
}
void LogShutdown(){
 if(!g_lockReady)return;
 EnterCriticalSection(&g_lock);
 if(g_file){fputs("--- WinterCore session end ---\n",g_file);fclose(g_file);g_file=nullptr;}
 LeaveCriticalSection(&g_lock);
}
}
