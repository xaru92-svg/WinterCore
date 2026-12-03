#pragma once
#include "SnowField.h"
#include "SnowWeather.h"
#include <string>
namespace wintercore {
struct RuntimeConfig{bool enabled=true,blueWinter=true,tracks=true;SnowConfig snow;SnowfallLevel snowfall=SnowfallLevel::Medium;int menuKey=0x7A;};
bool LoadConfig(const std::string&path,RuntimeConfig&out);
bool SaveDefaultConfig(const std::string&path);\nbool SaveConfig(const std::string&path,const RuntimeConfig&config);
}