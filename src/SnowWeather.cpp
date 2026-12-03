#include "SnowWeather.h"
#include <algorithm>
namespace wintercore {
std::uint32_t SnowWeather::Random()noexcept{rng_^=rng_<<13;rng_^=rng_>>17;rng_^=rng_<<5;return rng_;}
float SnowWeather::Random01()noexcept{return float(Random()&0x00FFFFFFu)/float(0x01000000u);}
float SnowWeather::AccumulationRate()const noexcept{switch(level_){case SnowfallLevel::Light:return .00025f;case SnowfallLevel::Medium:return .00065f;case SnowfallLevel::Heavy:return .0012f;default:return 0;}}
void SnowWeather::Update(float dt,const Vec3&cam){if(dt<=0)return;dt=std::min(dt,.1f);float rate=level_==SnowfallLevel::Off?0:(level_==SnowfallLevel::Light?90:(level_==SnowfallLevel::Medium?240:480));spawnAccumulator_+=rate*dt;
 while(spawnAccumulator_>=1&&count_<Capacity){spawnAccumulator_-=1;auto&p=particles_[count_++];p.position={cam.x+(Random01()-.5f)*42,cam.y+(Random01()-.5f)*42,cam.z+8+Random01()*18};p.velocity={windX_+(Random01()-.5f)*.7f,windY_+(Random01()-.5f)*.7f,-(3+Random01()*4)};p.life=0;}
 for(std::size_t i=0;i<count_;){auto&p=particles_[i];p.position.x+=p.velocity.x*dt;p.position.y+=p.velocity.y*dt;p.position.z+=p.velocity.z*dt;p.life+=dt;if(p.position.z<cam.z-2||p.life>9)particles_[i]=particles_[--count_];else ++i;}
}
}