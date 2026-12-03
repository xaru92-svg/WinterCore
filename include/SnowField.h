#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace wintercore {

struct Vec3 {
    float x{}, y{}, z{};
};

struct SnowConfig {
    float maxDepth = 0.18f;
    float cellSize = 0.35f;
    float recoveryPerSecond = 0.0015f;
    float playerRadius = 0.24f;
    float vehicleRadius = 0.58f;
    float playerCompression = 0.055f;
    float vehicleCompression = 0.12f;
    float trackLifetimeSeconds = 240.0f;
    std::uint32_t maxCells = 60000;
};

class SnowField {
public:
    explicit SnowField(const SnowConfig& cfg = {});
    void SetConfig(const SnowConfig& cfg);
    void Stamp(const Vec3& p, float radius, float compression, float flatten = 1.0f);
    void Update(float dtSeconds);
    float DepthAt(const Vec3& p) const;
    std::size_t CellCount() const noexcept { return cells_.size(); }
    void Clear();

private:
    struct Key {
        std::int32_t x, y;
        bool operator==(const Key& o) const noexcept { return x == o.x && y == o.y; }
    };
    struct KeyHash {
        std::size_t operator()(const Key& k) const noexcept;
    };
    struct Cell {
        float depth = 0.0f;
        float age = 0.0f;
    };

    Key ToKey(float x, float y) const noexcept;
    SnowConfig cfg_;
    std::unordered_map<Key, Cell, KeyHash> cells_;
};

} // namespace wintercore
