// SPDX-License-Identifier: GPL-3.0-or-later
#include <Hamun/World/GameObject.hpp>
#include <Hamun/World/SceneGraph.hpp>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {
bool Near(double a,double b,double e=1e-7) { return std::abs(a-b)<=e; }
int Fail(const char* message) { std::cerr<<"FAIL: "<<message<<'\n'; return 1; }
}

int main()
{
    using namespace Hamun::World;
    World world;
    GameObject root=GameObject::Create(world,"Root");
    GameObject child=GameObject::Create(world,"Child",root.Id());
    GameObject grandchild=GameObject::Create(world,"Grandchild",child.Id());
    if (!root || !child || !grandchild || world.EntityCount()!=3)
        return Fail("GameObject creation and parent assignment");

    root.Transform()->position.local.x=10.0f;
    root.Transform()->scale={2.0f,2.0f,2.0f};
    child.Transform()->position.local.x=1.0f;
    grandchild.Transform()->position.local.x=2.0f;
    if (!child.SetMesh({"Assets/scene.gltf",0}) ||
        !child.SetMaterial({{0.25f,0.5f,0.75f,1.0f},0.2f,0.8f}))
        return Fail("component assignment");
    if (!child.Record()->mesh || !child.Record()->material)
        return Fail("component visibility");
    if (!child.RemoveMesh() || child.RemoveMesh() ||
        !child.SetMesh({"Assets/scene.gltf",1}) ||
        !child.RemoveMaterial())
        return Fail("component removal and reassignment");

    SceneGraph graph(world);
    std::vector<SceneNodeSnapshot> nodes;
    std::string error;
    if (!graph.BuildSnapshot(nodes,&error)) return Fail(error.c_str());
    if (nodes.size()!=3) return Fail("snapshot entity count");
    if (nodes[0].id!=root.Id() || nodes[1].id!=child.Id() ||
        nodes[2].id!=grandchild.Id())
        return Fail("parent-before-child order");
    if (nodes[0].depth!=0 || nodes[1].depth!=1 || nodes[2].depth!=2)
        return Fail("hierarchy depths");
    if (!Near(nodes[1].worldMatrix[12],12.0) ||
        !Near(nodes[2].worldMatrix[12],16.0))
        return Fail("nested translation and parent scale");

    World rotatedWorld;
    GameObject rotatedRoot=GameObject::Create(rotatedWorld,"RotatedRoot");
    GameObject rotatedChild=GameObject::Create(rotatedWorld,"RotatedChild",rotatedRoot.Id());
    rotatedRoot.Transform()->rotationDegrees[2]=90.0f;
    rotatedChild.Transform()->position.local.x=1.0f;
    SceneGraph rotatedGraph(rotatedWorld);
    std::vector<SceneNodeSnapshot> rotated;
    if (!rotatedGraph.BuildSnapshot(rotated,&error) ||
        !Near(rotated[1].worldMatrix[12],0.0) ||
        !Near(rotated[1].worldMatrix[13],1.0))
        return Fail("parent rotation composition");

    World largeWorld;
    GameObject farObject=GameObject::Create(largeWorld,"FarObject");
    farObject.Transform()->position.cellX=1000000000LL;
    farObject.Transform()->position.local.x=5.0f;
    SceneGraph largeGraph(largeWorld);
    std::vector<SceneNodeSnapshot> farNodes;
    if (!largeGraph.BuildSnapshot(farNodes,&error) ||
        !Near(farNodes[0].worldMatrix[12],256000000005.0,1e-3))
        return Fail("large-world double precision");

    World invalidWorld;
    GameObject invalidA=GameObject::Create(invalidWorld,"A");
    GameObject invalidB=GameObject::Create(invalidWorld,"B",invalidA.Id());
    if (invalidA.SetParent(invalidB.Id()))
        return Fail("World cycle prevention");
    invalidB.Record()->parent=999999;
    SceneGraph invalidGraph(invalidWorld);
    std::vector<SceneNodeSnapshot> untouched(1);
    if (invalidGraph.BuildSnapshot(untouched,&error) ||
        untouched.size()!=1 || error.empty())
        return Fail("missing parent validation");
    invalidB.Record()->parent=invalidA.Id();
    invalidA.Record()->parent=invalidB.Id();
    if (invalidGraph.BuildSnapshot(untouched,&error))
        return Fail("SceneGraph cycle validation");
    invalidB.Record()->parent=invalidA.Id();
    invalidA.Transform()->scale[0]=std::numeric_limits<float>::quiet_NaN();
    if (invalidGraph.BuildSnapshot(untouched,&error))
        return Fail("non-finite transform validation");

    World lifetimeWorld;
    GameObject lifetimeRoot=GameObject::Create(lifetimeWorld,"LifetimeRoot");
    GameObject lifetimeChild=GameObject::Create(lifetimeWorld,"LifetimeChild",lifetimeRoot.Id());
    if (!lifetimeRoot.Destroy() || lifetimeRoot.IsValid() ||
        lifetimeChild.IsValid() || lifetimeWorld.EntityCount()!=0)
        return Fail("recursive destruction and stale handles");

    std::cout<<"Hamun SceneGraph/GameObject tests: OK\n";
    return 0;
}
