
#include "voxel_meshes.h"

namespace game {
    VoxelMeshesContext::VoxelMeshesContext(API &&api) : _api(std::move(api)) {
        _api.scene->setEnvironment({0.65f, 0.65f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 0.8f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        _api.resources->getOrLoadVoxelMesh("meshes/voxplane", [this](const foundation::RenderDataPtr &data, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
            _plane = _api.scene->addVoxelMesh(data, frameOffsets, desc);
            _plane->setPosition({-32, 0, -32});
        });
        _api.resources->getOrLoadVoxelMesh("meshes/ruins", [this](const foundation::RenderDataPtr &data, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
            _ruins = _api.scene->addVoxelMesh(data, frameOffsets, desc);
            _ruins->setPosition({-20, 0, -20});
        });
        _api.resources->getOrLoadVoxelMesh("meshes/debris", [this](const foundation::RenderDataPtr &data, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
            _debris = _api.scene->addVoxelMesh(data, frameOffsets, desc);
            _debris->setPosition({5, 0, 5});
        });
        _api.resources->getOrLoadVoxelMesh("meshes/knight", [this](const foundation::RenderDataPtr &data, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
            _knight = _api.scene->addVoxelMesh(data, frameOffsets, desc);
            _knight->setPosition({ 0, 1, 0 });
            _effectKnight = _api.scene->addVoxelMesh(data, frameOffsets, desc);
            _effectKnight->setPosition({ 10, 1, 0 });
            _effectKnight->setEffect(1, {0.8f, 6.0f, 0.0f});
        });
        _knightEffect = _api.scene->addMeshEffect(1, R"(
            fndef effect(float4 color, float2 uv, float3 args) -> float4 {
                float2 r = args.y / frame_rtBounds.xy;
                float2 d = 0.7071 * r;
                float1 near = cover(uv + float2(r.x, 0.0)) + cover(uv - float2(r.x, 0.0));
                near += cover(uv + float2(0.0, r.y)) + cover(uv - float2(0.0, r.y));
                near += cover(uv + d) + cover(uv - d);
                near += cover(uv + float2(d.x, -d.y)) + cover(uv + float2(-d.x, d.y));
                float1 halo = _min(near * 0.25, 1.0) * (1.0 - cover(uv));
                return _lerp(color, float4(1.0, 0.0, 0.0, 1.0), halo * args.x);
            }
        )");
    }
}

