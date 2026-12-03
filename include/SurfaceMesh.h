#pragma once
#include "SnowField.h"
#include <vector>
#include <cstdint>
#include <algorithm>
#include <cmath>
namespace wintercore {
struct SurfaceVertex { Vec3 position; std::uint32_t color; };
struct SurfaceMeshConfig {
 float cellSize=1.0f;
 float maxDistance=35.0f;
 float lift=0.018f;
 std::uint32_t maxQuads=1800;
};
struct SurfaceMesh {
 std::vector<SurfaceVertex> vertices;
 std::vector<std::uint16_t> indices;
 void Clear(){vertices.clear();indices.clear();}
};
class SurfaceMeshBuilder {
public:
 explicit SurfaceMeshBuilder(const SurfaceMeshConfig& cfg = {}):cfg_(cfg){}
 void SetConfig(const SurfaceMeshConfig& cfg);
 // Builds a bounded camera/player-centred mesh from sampled ground heights.
 // Height callback is supplied by the game integration after collision queries.
 template<class HeightSampler>
 void Build(const Vec3& center,const SnowField& field,HeightSampler sample,SurfaceMesh& out) const {
  out.Clear();
  const int radius=static_cast<int>(cfg_.maxDistance/cfg_.cellSize);
  const int side=radius*2+1;
  const std::uint32_t cap=cfg_.maxQuads;
  for(int y=-radius;y<=radius && out.vertices.size()/4<cap;++y){
   for(int x=-radius;x<=radius && out.vertices.size()/4<cap;++x){
    const float wx=center.x+(x+0.5f)*cfg_.cellSize;
    const float wy=center.y+(y+0.5f)*cfg_.cellSize;
    const float dx=wx-center.x,dy=wy-center.y;
    if(dx*dx+dy*dy>cfg_.maxDistance*cfg_.maxDistance)continue;
    float groundZ=0.0f;
    if(!sample(wx,wy,groundZ))continue;
    const float depth=field.DepthAt({wx,wy,groundZ});
    if(depth<=0.002f)continue;
    const float z=groundZ+cfg_.lift+depth*0.08f;
    const float fade=1.0f-std::min(1.0f,std::sqrt(dx*dx+dy*dy)/cfg_.maxDistance);
    const std::uint8_t alpha=static_cast<std::uint8_t>(std::clamp(170.0f+fade*65.0f,0.0f,235.0f));
    const std::uint32_t color=0x00E8F0F8u|(std::uint32_t(alpha)<<24);
    const auto base=static_cast<std::uint16_t>(out.vertices.size());
    out.vertices.push_back({{wx-cfg_.cellSize*.5f,wy-cfg_.cellSize*.5f,z},color});
    out.vertices.push_back({{wx+cfg_.cellSize*.5f,wy-cfg_.cellSize*.5f,z},color});
    out.vertices.push_back({{wx+cfg_.cellSize*.5f,wy+cfg_.cellSize*.5f,z},color});
    out.vertices.push_back({{wx-cfg_.cellSize*.5f,wy+cfg_.cellSize*.5f,z},color});
    const std::uint16_t quad[]={base,static_cast<std::uint16_t>(base+1),static_cast<std::uint16_t>(base+2),base,static_cast<std::uint16_t>(base+2),static_cast<std::uint16_t>(base+3)};
    out.indices.insert(out.indices.end(),quad,quad+6);
   }
  }
 }
private:
 SurfaceMeshConfig cfg_;
};
}
