// SPDX-License-Identifier: GPL-3.0-or-later
#include <Hamun/World/SceneGraph.hpp>
#include <cmath>
#include <numbers>
#include <unordered_map>
#include <utility>

namespace Hamun::World {
namespace {
using Matrix = std::array<double, 16>;

Matrix Identity() noexcept
{
    return {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
}

Matrix Multiply(const Matrix& a, const Matrix& b) noexcept
{
    Matrix result{};
    for (std::size_t row=0; row<4; ++row)
        for (std::size_t column=0; column<4; ++column)
            for (std::size_t k=0; k<4; ++k)
                result[row*4+column] += a[row*4+k]*b[k*4+column];
    return result;
}

bool FiniteTransform(const TransformComponent& t) noexcept
{
    if (!std::isfinite(t.position.local.x) ||
        !std::isfinite(t.position.local.y) ||
        !std::isfinite(t.position.local.z))
        return false;
    for (float v : t.rotationDegrees)
        if (!std::isfinite(v)) return false;
    for (float v : t.scale)
        if (!std::isfinite(v)) return false;
    return true;
}

Matrix LocalMatrix(const TransformComponent& t) noexcept
{
    constexpr double rad = std::numbers::pi_v<double> / 180.0;
    const double x=t.rotationDegrees[0]*rad;
    const double y=t.rotationDegrees[1]*rad;
    const double z=t.rotationDegrees[2]*rad;
    const double cx=std::cos(x), sx=std::sin(x);
    const double cy=std::cos(y), sy=std::sin(y);
    const double cz=std::cos(z), sz=std::sin(z);

    Matrix scale=Identity();
    scale[0]=t.scale[0]; scale[5]=t.scale[1]; scale[10]=t.scale[2];

    // Transposed elementary rotations for row-vector multiplication.
    Matrix rx=Identity();
    rx[5]=cx; rx[6]=sx; rx[9]=-sx; rx[10]=cx;
    Matrix ry=Identity();
    ry[0]=cy; ry[2]=-sy; ry[8]=sy; ry[10]=cy;
    Matrix rz=Identity();
    rz[0]=cz; rz[1]=sz; rz[4]=-sz; rz[5]=cz;

    Matrix translation=Identity();
    translation[12]=t.position.X();
    translation[13]=t.position.Y();
    translation[14]=t.position.Z();

    return Multiply(Multiply(Multiply(Multiply(scale,rx),ry),rz),translation);
}
} // namespace

bool SceneGraph::BuildSnapshot(
    std::vector<SceneNodeSnapshot>& output,
    std::string* error) const
{
    const auto& entities=world_.Entities();
    const std::size_t count=entities.size();
    std::unordered_map<EntityId,std::size_t> indices;
    indices.reserve(count);

    for (std::size_t i=0;i<count;++i) {
        if (entities[i].id==InvalidEntity) {
            if (error) *error="SceneGraph contains an invalid entity ID";
            return false;
        }
        if (!indices.emplace(entities[i].id,i).second) {
            if (error) *error="SceneGraph contains duplicate entity IDs";
            return false;
        }
        if (!FiniteTransform(entities[i].transform)) {
            if (error) *error="SceneGraph contains a non-finite transform";
            return false;
        }
    }

    std::vector<unsigned char> state(count,0);
    std::vector<Matrix> matrices(count);
    std::vector<std::size_t> depths(count,0), order;
    order.reserve(count);

    // Iterative parent-chain traversal avoids recursion on deep hierarchies.
    for (std::size_t start=0;start<count;++start) {
        if (state[start]==2) continue;
        std::vector<std::size_t> path;
        std::size_t current=start;
        while (true) {
            if (state[current]==2) break;
            if (state[current]==1) {
                if (error) *error="SceneGraph hierarchy contains a cycle";
                return false;
            }
            state[current]=1;
            path.push_back(current);
            const EntityId parent=entities[current].parent;
            if (parent==InvalidEntity) break;
            const auto found=indices.find(parent);
            if (found==indices.end()) {
                if (error) *error="SceneGraph entity references a missing parent";
                return false;
            }
            current=found->second;
        }

        for (auto it=path.rbegin();it!=path.rend();++it) {
            const std::size_t index=*it;
            const EntityRecord& entity=entities[index];
            const Matrix local=LocalMatrix(entity.transform);
            if (entity.parent==InvalidEntity) {
                matrices[index]=local;
                depths[index]=0;
            } else {
                const std::size_t parentIndex=indices.at(entity.parent);
                if (state[parentIndex]!=2) {
                    if (error) *error="SceneGraph parent was not resolved";
                    return false;
                }
                matrices[index]=Multiply(local,matrices[parentIndex]);
                depths[index]=depths[parentIndex]+1;
            }
            state[index]=2;
            order.push_back(index);
        }
    }

    std::vector<SceneNodeSnapshot> snapshot;
    snapshot.reserve(count);
    for (std::size_t index:order) {
        const auto& entity=entities[index];
        snapshot.push_back({entity.id,entity.parent,depths[index],matrices[index]});
    }
    output=std::move(snapshot);
    if (error) error->clear();
    return true;
}
} // namespace Hamun::World
