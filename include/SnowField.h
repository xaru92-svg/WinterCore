#pragma once
#include <cstdint>
#include <cstddef>
#include <unordered_map>
namespace wintercore {
struct Vec3 { float x{}, y{}, z{}; };
struct SnowConfig {
 float maxDepth=0.18f,cellSize=0.35f,recoveryPerSecond=0.0015f;
 float playerRadius=0.24f,vehicleRadius=0.58f,playerCompression=0.055f,vehicleCompression=0.12f,trackLifetimeSeconds=240.0f;
 std::uint32_t maxCells=60000;
};
class SnowField {
public:
 explicit SnowField(const SnowConfig& cfg = {});
 void SetConfig(const SnowConfig& cfg);
 void Stamp(const Vec3& p,float radius,float compression,float flatten=1.0f);
 void StampSegment(const Vec3& from,const Vec3& to,float spacing,float radius,float compression);
 void Update(float dtSeconds);
 float DepthAt(const Vec3& p) const;
 float MaxDepth() const noexcept { return cfg_.maxDepth; }
 std::size_t CellCount() const noexcept{return cells_.size();}
 void Clear();
private:
 struct Key{std::int32_t x,y;bool operator==(const Key&o)const noexcept{return x==o.x&&y==o.y;}};
 struct KeyHash{std::size_t operator()(const Key&k)const noexcept;};
 struct Cell{float depth;float age;};
 Key ToKey(float x,float y)const noexcept;
 SnowConfig cfg_;
 std::unordered_map<Key,Cell,KeyHash> cells_;
};
}
