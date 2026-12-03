#include "GameSurfaceSampler.h"
#include <CWorld.h>
#include <CColPoint.h>
#include <CEntity.h>
#include <algorithm>
#include <cmath>
namespace wintercore {
bool GameSurfaceSampler::Sample(float x,float y,float originZ,CollisionSample&out)const{
 const CVector from(x,y,originZ+24.0f);
 const CVector to(x,y,originZ-42.0f);
 CColPoint hit{};
 CEntity* entity=nullptr;
 if(!CWorld::ProcessLineOfSight(from,to,hit,entity,true,false,false,true,false,true,true,false))
  return false;
 // Reject walls/steep roofs. This is intentionally conservative to avoid snow on facades.
 if(hit.m_vecNormal.z<0.78f)return false;
 if(hit.m_vecPoint.z>originZ+20.0f||hit.m_vecPoint.z<originZ-40.0f)return false;
 out.position={hit.m_vecPoint.x,hit.m_vecPoint.y,hit.m_vecPoint.z};
 out.normal={hit.m_vecNormal.x,hit.m_vecNormal.y,hit.m_vecNormal.z};
 out.surfaceType=hit.m_nSurfaceTypeA;
 return true;
}
}
