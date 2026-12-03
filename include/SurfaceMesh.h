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
  const std::uint32_t cap=cfg_.maxQuads;
  for(int y=-radius;y<=radius && out.vertices.size()/4<cap;++y){
   for(int x=-radius;x<=radius && out.vertices.size()/4<cap;++x){
    const float cx=center.x+(x+0.5f)*cfg_.cellSize;
    const float cy=center.y+(y+0.5f)*cfg_.cellSize;
    const float dx=cx-center.x,dy=cy-center.y;
    if(dx*dx+dy*dy>cfg_.maxDistance*cfg_.maxDistance)continue;
    const float half=cfg_.cellSize*.5f;
    float z[4]{};
    const float px[4]={cx-half,cx+half,cx+half,cx-half};
    const float py[4]={cy-half,cy-half,cy+half,cy+half};
    bool valid=true;
    for(int k=0;k<4;++k)if(!sample(px[k],py[k],z[k])){valid=false;break;}
    if(!valid)continue;
    const auto mm=std::minmax_element(z,z+4);
    if(*mm.second-*mm.first>1.25f)continue;
    const float fade=1.0f-std::min(1.0f,std::sqrt(dx*dx+dy*dy)/cfg_.maxDistance);
    const std::uint8_t alpha=static_cast<std::uint8_t>(std::clamp(150.0f+fade*80.0f,0.0f,230.0f));
    const std::uint32_t color=0x00E8F0F8u|(std::uint32_t(alpha)<<24);
    const auto base=static_cast<std::uint16_t>(out.vertices.size());
    for(int k=0;k<4;++k){
     const float depth=field.DepthAt({px[k],py[k],z[k]});
     out.vertices.push_back({{px[k],py[k],z[k]+cfg_.lift+depth*.04f},color});
    }
    const std::uint16_t quad[]={base,static_cast<std::uint16_t>(base+1),static_cast<std::uint16_t>(base+2),base,static_cast<std::uint16_t>(base+2),static_cast<std::uint16_t>(base+3)};
    out.indices.insert(out.indices.end(),quad,quad+6);
   }
  }
 }
};
} // namespace wintercore
