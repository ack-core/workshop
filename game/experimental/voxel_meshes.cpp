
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
            _flameKnight = _api.scene->addVoxelMesh(data, frameOffsets, desc);
            _flameKnight->setPosition({ 0, 1, 10 });
            _wavesKnight = _api.scene->addVoxelMesh(data, frameOffsets, desc);
            _wavesKnight->setPosition({ 0, 1, -10 });
        });
        _knightEffect = _api.scene->addMeshEffect(1, R"(
            fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                float2 r = args.y * args.w / frame_rtBounds.xy;
                float2 d = 0.7071 * r;
                float1 near = cover(uv + float2(r.x, 0.0)) + cover(uv - float2(r.x, 0.0));
                near += cover(uv + float2(0.0, r.y)) + cover(uv - float2(0.0, r.y));
                near += cover(uv + d) + cover(uv - d);
                near += cover(uv + float2(d.x, -d.y)) + cover(uv + float2(-d.x, d.y));
                float1 halo = _min(near * 0.25, 1.0) * (1.0 - cover(uv));
                return _lerp(float4(color.rgb, 0), float4(1.0, 0.0, 0.0, 1.0), halo * args.x);
            }
        )");
        _flameEffect = _api.scene->addMeshEffect(2, R"(
            fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                float2 p = (uv - uvCenter) * frame_rtBounds.xy / args.w;
                float2 dir = _norm(p + float2(0.0001, 0.0001));
                float1 a = 1.5708 * _select(3.0 + dir.x, 1.0 - dir.x, dir.y >= 0.0);
                float1 h = args.y * args.w * (0.7 + 0.2 * _sin(a * 9.0 + args.x * 7.0) + 0.1 * _sin(a * 23.0 - args.x * 11.0));
                float1 sway = 0.5 * args.w * _sin(_len(p) * 0.15 - args.x * 4.0);
                float2 s = (float2(-dir.y, dir.x) * sway - dir * 0.25 * h) / frame_rtBounds.xy;
                float1 flame = 0.4 * cover(uv + s) + 0.3 * cover(uv + 2.0 * s) + 0.2 * cover(uv + 3.0 * s) + 0.1 * cover(uv + 4.0 * s);
                flame *= 1.0 - cover(uv);
                float4 fire = _lerp(float4(1.0, 0.1, 0.0, 1.0), float4(1.0, 0.9, 0.2, 1.0), flame);
                return _lerp(float4(color.rgb, 0), fire, flame);
            }
        )");
        _wavesEffect = _api.scene->addMeshEffect(3, R"(
            fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                float1 wave = _smooth(0.7, 1.0, _frac(wpos(uv).y * args.y - args.x * args.z)) * cover(uv);
                return _lerp(float4(color.rgb, 0), float4(0.2, 1.0, 0.3, 1.0), wave * 0.8);
            }
        )");
    }

    void VoxelMeshesContext::update(float dtSec) {
        _time += dtSec;
        if (_flameKnight) {
            _flameKnight->setEffect(2, {_time, 24.0f, 0.0f});
        }
        if (_wavesKnight) {
            _wavesKnight->setEffect(3, {_time, 0.5f, 2.5f});
        }
    }
}

