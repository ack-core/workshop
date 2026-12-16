#pragma once
#include <game/context.h>

namespace game {
    class VoxelMeshesContext : public Context {
    public:
        VoxelMeshesContext(API &&api);
        ~VoxelMeshesContext() override {}

        void init() override {}
        void update(float dtSec) override;

    private:
        const API _api;

        core::SceneInterface::VoxelMeshPtr _plane;
        core::SceneInterface::VoxelMeshPtr _ruins;
        core::SceneInterface::VoxelMeshPtr _debris;
        core::SceneInterface::VoxelMeshPtr _knight;
        core::SceneInterface::VoxelMeshPtr _effectKnight;
        core::SceneInterface::MeshEffectPtr _knightEffect;
        core::SceneInterface::VoxelMeshPtr _flameKnight;
        core::SceneInterface::MeshEffectPtr _flameEffect;
        core::SceneInterface::VoxelMeshPtr _wavesKnight;
        core::SceneInterface::MeshEffectPtr _wavesEffect;
        float _time = 0.0f;
    };
}

