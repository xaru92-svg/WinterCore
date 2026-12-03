#include "SnowField.h"
#include <algorithm>
#include <cmath>

namespace wintercore {

SnowField::SnowField(const SnowConfig& cfg) : cfg_(cfg) {
    if (cfg_.cellSize < 0.05f) cfg_.cellSize = 0.05f;
    cells_.reserve(cfg_.maxCells);
}

void SnowField::SetConfig(const SnowConfig& cfg) {
    cfg_ = cfg;
    cfg_.cellSize = std::max(0.05f, cfg_.cellSize);
    cfg_.maxDepth = std::max(0.0f, cfg_.maxDepth);
    if (cells_.bucket_count() < cfg_.maxCells) cells_.reserve(cfg_.maxCells);
}

std::size_t SnowField::KeyHash::operator()(const Key& k) const noexcept {
    const std::uint64_t a = static_cast<std::uint32_t>(k.x);
    const std::uint64_t b = static_cast<std::uint32_t>(k.y);
    std::uint64_t h = (a << 32) | b;
    h ^= h >> 30; h *= 0xbf58476d1ce4e5b9ULL;
    h ^= h >> 27; h *= 0x94d049bb133111ebULL;
    h ^= h >> 31;
    return static_cast<std::size_t>(h);
}

SnowField::Key SnowField::ToKey(float x, float y) const noexcept {
    const float s = std::max(0.05f, cfg_.cellSize);
    return { static_cast<std::int32_t>(std::floor(x / s)),
             static_cast<std::int32_t>(std::floor(y / s)) };
}

void SnowField::Stamp(const Vec3& p, float radius, float compression, float flatten) {
    if (radius <= 0.0f || compression <= 0.0f || cfg_.maxDepth <= 0.0f) return;
    const float cell = std::max(0.05f, cfg_.cellSize);
    const int r = static_cast<int>(std::ceil(radius / cell));
    const Key center = ToKey(p.x, p.y);
    const float rr = radius * radius;
    for (int oy = -r; oy <= r; ++oy) {
        for (int ox = -r; ox <= r; ++ox) {
            const Key k{center.x + ox, center.y + oy};
            const float cx = (static_cast<float>(k.x) + 0.5f) * cell;
            const float cy = (static_cast<float>(k.y) + 0.5f) * cell;
            const float dx = cx - p.x, dy = cy - p.y;
            const float d2 = dx*dx + dy*dy;
            if (d2 > rr) continue;
            const float falloff = 1.0f - std::sqrt(d2) / radius;
            Cell& c = cells_[k];
            c.depth = std::max(0.0f, c.depth - compression * flatten * falloff);
            c.age = 0.0f;
        }
    }
    while (cells_.size() > cfg_.maxCells && !cells_.empty()) {
        auto oldest = cells_.begin();
        for (auto it = cells_.begin(); it != cells_.end(); ++it)
            if (it->second.age > oldest->second.age) oldest = it;
        cells_.erase(oldest);
    }
}

void SnowField::Update(float dtSeconds) {
    if (dtSeconds <= 0.0f) return;
    const float recovery = cfg_.recoveryPerSecond * dtSeconds;
    for (auto it = cells_.begin(); it != cells_.end();) {
        Cell& c = it->second;
        c.age += dtSeconds;
        c.depth = std::min(cfg_.maxDepth, c.depth + recovery);
        if (c.depth >= cfg_.maxDepth - 0.0001f &&
            c.age >= cfg_.trackLifetimeSeconds) {
            it = cells_.erase(it);
        } else {
            ++it;
        }
    }
}

float SnowField::DepthAt(const Vec3& p) const {
    const Key k = ToKey(p.x, p.y);
    const auto it = cells_.find(k);
    if (it == cells_.end()) return cfg_.maxDepth;
    return std::clamp(it->second.depth, 0.0f, cfg_.maxDepth);
}

void SnowField::Clear() { cells_.clear(); }

} // namespace wintercore
