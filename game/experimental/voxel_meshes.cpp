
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
            _effectKnight->setEffect(1);
        });
        _knightEffect = _api.scene->addMeshEffect(1);
    }
}

