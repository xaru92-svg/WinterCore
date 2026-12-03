#include "../include/SurfaceMesh.h"
#include <cassert>
int main(){
 wintercore::SnowConfig sc; sc.maxDepth=.2f; sc.cellSize=1.0f;
 wintercore::SnowField field(sc);
 wintercore::SurfaceMeshBuilder builder;
 wintercore::SurfaceMesh mesh;
 builder.Build({0,0,0},field,[](float,float,float&z){z=10.0f;return true;},mesh);
 assert(mesh.vertices.empty()); // no snow depth deformation does not create unsupported snow cells
 field.Stamp({0,0,10},1.0f,.1f);
 builder.Build({0,0,0},field,[](float,float,float&z){z=10.0f;return true;},mesh);
 assert(!mesh.vertices.empty());
 assert(mesh.indices.size()%6==0);
 assert(mesh.vertices.size()<=1800u*4u);
}
