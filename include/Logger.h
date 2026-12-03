#pragma once
#include <string>
namespace wintercore {
enum class LogLevel { Info, Warning, Error };
void LogInit(const std::string& gameDirectory);
void LogWrite(LogLevel level,const char* component,const char* message);
void LogShutdown();
}
