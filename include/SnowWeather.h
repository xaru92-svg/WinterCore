#pragma once
#include "SnowField.h"
#include <cstddef>
#include <cstdint>
namespace wintercore {
enum class SnowfallLevel:std::uint8_t{Off=0,Light=1,Medium=2,Heavy=3};
struct SnowParticle{Vec3 position,velocity;float life=0;};
class SnowWeather{
public:
 void SetLevel(SnowfallLevel v)noexcept{level_=v;} SnowfallLevel Level()const noexcept{return level_;}
 void SetWind(float x,float y)noexcept{windX_=x;windY_=y;}
 void Update(float dt,const Vec3& camera);
 const SnowParticle* Particles()const noexcept{return particles_;} std::size_t Count()const noexcept{return count_;}
 float AccumulationRate()const noexcept;
private:
 static constexpr std::size_t Capacity=700; SnowParticle particles_[Capacity]{};std::size_t count_=0;
 float spawnAccumulator_=0,windX_=.8f,windY_=.2f;std::uint32_t rng_=0xA341316Cu;SnowfallLevel level_=SnowfallLevel::Medium;
 std::uint32_t Random()noexcept;float Random01()noexcept;
};
}