#include "SurfaceMesh.h"
#include <algorithm>
#include <cmath>
namespace wintercore {
void SurfaceMeshBuilder::SetConfig(const SurfaceMeshConfig& c){
 cfg_=c;
 cfg_.cellSize=std::clamp(cfg_.cellSize,0.5f,4.0f);
 cfg_.maxDistance=std::clamp(cfg_.maxDistance,8.0f,60.0f);
 cfg_.lift=std::clamp(cfg_.lift,0.002f,0.08f);
 cfg_.maxQuads=std::clamp(cfg_.maxQuads,64u,3000u);
}
}
