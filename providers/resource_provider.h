
#pragma once
#include "foundation/platform.h"
#include "foundation/rendering.h"

// TODO: preload prefab resources
// TODO: only texture lists needed. Remove all others

namespace resource {
    inline const char *PREFAB_BIN = "prefabs.bin";

    struct TextureInfo {
        std::uint32_t width;
        std::uint32_t height;
        foundation::RenderTextureFormat format;
    };
    
    struct MeshInfo {
        std::uint32_t sizeX;
        std::uint32_t sizeY;
        std::uint32_t sizeZ;
    };
    
    struct GroundInfo {
        std::uint32_t sizeX;
        std::uint32_t sizeY;
        std::uint32_t sizeZ;
    };

    struct GroundMapDescription {
        struct Vegetation {
            util::Description description;
            foundation::RenderTexturePtr texture;
            std::vector<std::pair<std::uint32_t, ByteDataPtr>> voxmesh;
            std::uint8_t mapIndex = 0;

            Vegetation() = default;
            Vegetation(Vegetation &&) = default;
            Vegetation &operator=(Vegetation &&) = default;
        };
        ByteDataPtr map;
        std::vector<Vegetation> vegetation;
    };
    
    // Interface provides methods to load resources in engine's format
    //
    class ResourceProvider {
    public:
        static std::shared_ptr<ResourceProvider> instance(
            const foundation::PlatformInterfacePtr &platform,
            const foundation::RenderingInterfacePtr &rendering
        );

        struct StatInfo {
            std::size_t texturesCount = 0;
            std::size_t cubeTexturesCount = 0;
            std::size_t meshesCount = 0;
            std::size_t groundsCount = 0;
            std::size_t emittersCount = 0;
            std::size_t descriptionsCount = 0;
            std::size_t prefabsCount = 0;
            std::size_t queuedCallsCount = 0;
        };

    public:
        // Get texture info
        // @texPath - path to file without extension
        // @return - info or nullptr
        //
        virtual const TextureInfo *getTextureInfo(const char *texPath) = 0;
        
        // Get mesh info
        // @voxPath - path to file without extension
        // @return - info or nullptr
        //
        virtual const MeshInfo *getMeshInfo(const char *voxPath) = 0;
        
        // Get ground info
        // @groundPath - path to file without extension
        // @return - info or nullptr
        //
        virtual const GroundInfo *getGroundInfo(const char *groundPath) = 0;
        
        // Asynchronously Load texture from file if it isn't loaded yet
        // @texturePath - path to file without extension
        // @return - texture object or nullptr
        //
        virtual void getOrLoadTexture(const char *texturePath, util::callback<void(const foundation::RenderTexturePtr &)> &&completion) = 0;

        // Asynchronously Load cube texture from file if it isn't loaded yet
        // @texturePath - path to file without extension. Image width must be 6 times its height. Faces from left to right: +x, -x, +y, -y, +z, -z
        // @return - texture object or nullptr
        //
        virtual void getOrLoadCubeTexture(const char *texturePath, util::callback<void(const foundation::RenderTexturePtr &)> &&completion) = 0;

        // Asynchronously load voxels with VTXMVOX layout from file if they aren't loaded yet
        // @meshPath - path to file without extension
        // @return - voxels of all frames (nullptr if not loaded) and first voxel index of every frame
        //
        virtual void getOrLoadVoxelMesh(const char *meshPath, util::callback<void(const foundation::RenderDataPtr &, const std::vector<std::uint32_t> &, const util::Description &)> &&completion) = 0;
        
        // Asynchronously load ground from file if it isn't loaded yet
        // @groundPath - path to file without extension
        // @return - primitives to construct ground object or nullptr's
        //
        virtual void getOrLoadGround(const char *groundPath, util::callback<void(const foundation::RenderDataPtr &, const foundation::RenderTexturePtr &, const resource::GroundMapDescription &)> &&completion) = 0;

        // Asynchronously Load emitter from txt file and textures if it isn't loaded yet
        // @descPath - path to file without extension
        // @return - description, map, texture to construct emitter or nullptrs. It's ok to return map and texture == nullptr - usable for editors
        //
        virtual void getOrLoadEmitter(const char *descPath, util::callback<void(const util::Description &, const foundation::RenderTexturePtr &, const foundation::RenderTexturePtr &)> &&completion) = 0;

        // Asynchronously Load description from txt file if it isn't loaded yet
        // @descPath - path to file without extension
        // @return - description (could be empty if nothing loaded)
        //
        virtual void getOrLoadDescription(const char *descPath, util::callback<void(const util::Description &)> &&completion) = 0;

        // Replace all prefabs with ones from prefabs binary
        // @data - prefabs binary
        // @length - binary length
        // @return - false if binary is invalid
        //
        virtual bool setPrefabsData(const std::uint8_t *data, std::size_t length) = 0;

        // Get prefab description
        // @prefabPath - path without extension
        // @return - description or nullptr
        //
        virtual auto getPrefab(const char *prefabPath) -> const std::unique_ptr<util::Description> & = 0;
        
        // Force removing resources from internal storages
        //
        virtual void removeTexture(const char *texturePath) = 0;
        virtual void removeCubeTexture(const char *texturePath) = 0;
        virtual void removeMesh(const char *meshPath) = 0;
        virtual void removeGround(const char *groundPath) = 0;
        virtual void removeEmitter(const char *configPath) = 0;
        virtual void removeDescription(const char *descPath) = 0;

        // Provider tracks resources life time and tries to free them
        //
        virtual void update(float dtSec) = 0;

        // Returns counters usable in statistics and testing
        //
        virtual auto getStatistics() const -> const StatInfo & = 0;

    public:
        virtual ~ResourceProvider() = default;
    };
    
    using ResourceProviderPtr = std::shared_ptr<ResourceProvider>;
}

