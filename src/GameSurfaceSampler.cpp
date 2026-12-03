#include "GameSurfaceSampler.h"
#include <CWorld.h>
#include <CColPoint.h>
#include <CEntity.h>
#include <algorithm>
#include <cmath>
namespace wintercore {
bool GameSurfaceSampler::Sample(float x,float y,float originZ,CollisionSample&out)const{
 // Keep the ray close to the sampled actor. A very long ray can hit an upper
 // floor/bridge before reaching the road and leave the nearby snow mesh empty.
 const CVector from(x,y,originZ+10.0f);
 const CVector to(x,y,originZ-18.0f);
 CColPoint hit{};
 CEntity* entity=nullptr;
 if(!CWorld::ProcessLineOfSight(from,to,hit,entity,true,false,false,true,false,false,true,false))
  return false;
 // Accept walkable ground and shallow slopes; reject walls and undersides.
 if(hit.m_vecNormal.z<0.62f)return false;
 if(hit.m_vecPoint.z>originZ+7.0f||hit.m_vecPoint.z<originZ-17.0f)return false;
 out.position={hit.m_vecPoint.x,hit.m_vecPoint.y,hit.m_vecPoint.z};
 out.normal={hit.m_vecNormal.x,hit.m_vecNormal.y,hit.m_vecNormal.z};
 out.surfaceType=hit.m_nSurfaceTypeA;
 return true;
}
}
