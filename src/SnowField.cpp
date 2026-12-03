#include "SnowField.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace wintercore {
SnowField::SnowField(const SnowConfig&cfg):cfg_(cfg){SetConfig(cfg);}
void SnowField::SetConfig(const SnowConfig&c){cfg_=c;cfg_.cellSize=std::max(.05f,cfg_.cellSize);cfg_.maxDepth=std::max(0.0f,cfg_.maxDepth);cfg_.recoveryPerSecond=std::max(0.0f,cfg_.recoveryPerSecond);cfg_.maxCells=std::max(1u,cfg_.maxCells);cells_.reserve(cfg_.maxCells);}
std::size_t SnowField::KeyHash::operator()(const Key&k)const noexcept{std::uint64_t h=(std::uint64_t(std::uint32_t(k.x))<<32)|std::uint32_t(k.y);h^=h>>30;h*=0xbf58476d1ce4e5b9ULL;h^=h>>27;h*=0x94d049bb133111ebULL;h^=h>>31;return std::size_t(h);}
SnowField::Key SnowField::ToKey(float x,float y)const noexcept{return{std::int32_t(std::floor(x/cfg_.cellSize)),std::int32_t(std::floor(y/cfg_.cellSize))};}
void SnowField::Stamp(const Vec3&p,float radius,float compression,float flatten){if(radius<=0||compression<=0||cfg_.maxDepth<=0)return;int r=int(std::ceil(radius/cfg_.cellSize));Key center=ToKey(p.x,p.y);float rr=radius*radius;
 for(int oy=-r;oy<=r;++oy)for(int ox=-r;ox<=r;++ox){Key k{center.x+ox,center.y+oy};float dx=(float(k.x)+.5f)*cfg_.cellSize-p.x,dy=(float(k.y)+.5f)*cfg_.cellSize-p.y,d2=dx*dx+dy*dy;if(d2>rr)continue;
 auto it=cells_.find(k);if(it==cells_.end()){if(cells_.size()>=cfg_.maxCells)continue;it=cells_.emplace(k,Cell{cfg_.maxDepth,0}).first;}
 float falloff=1-std::sqrt(d2)/radius;it->second.depth=std::max(0.0f,it->second.depth-compression*std::max(0.0f,flatten)*falloff);it->second.age=0;}}
void SnowField::StampSegment(const Vec3&a,const Vec3&b,float spacing,float radius,float compression){float dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z,len=std::sqrt(dx*dx+dy*dy+dz*dz);int n=std::max(1,int(std::ceil(len/std::max(.05f,spacing))));for(int i=0;i<=n;++i){float t=float(i)/n;Stamp({a.x+dx*t,a.y+dy*t,a.z+dz*t},radius,compression);}}
void SnowField::Update(float dt){if(dt<=0)return;dt=std::min(dt,.25f);float add=cfg_.recoveryPerSecond*dt;for(auto it=cells_.begin();it!=cells_.end();){it->second.age+=dt;it->second.depth=std::min(cfg_.maxDepth,it->second.depth+add);if(it->second.depth>=cfg_.maxDepth-.0001f&&it->second.age>=cfg_.trackLifetimeSeconds)it=cells_.erase(it);else ++it;}}
float SnowField::DepthAt(const Vec3&p)const{auto it=cells_.find(ToKey(p.x,p.y));return it==cells_.end()?cfg_.maxDepth:std::clamp(it->second.depth,0.0f,cfg_.maxDepth);}
void SnowField::Clear(){cells_.clear();}
}
