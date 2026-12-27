
#include "runner.h"

namespace test {
    bool resource_provider_non_uniquity_test(const API &api) {
        const resource::ResourceProviderPtr first = resource::ResourceProvider::instance(api.platform, api.rendering);
        const resource::ResourceProviderPtr second = resource::ResourceProvider::instance(api.platform, api.rendering);
        EXPECT_NOT_EQ(first, nullptr);
        EXPECT_NOT_EQ(second, nullptr);
        EXPECT_NOT_EQ(first, second);
        return true;
    }
}

namespace test {
    class resource_provider_texture_loading_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_texture_loading_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            const char *path = "resource_provider_tests/resource_provider_texture_loading_test";
            api.resourceProvider->getOrLoadTexture(path, [this](const foundation::RenderTexturePtr &texture) {
                _first = texture;
            });
            api.resourceProvider->getOrLoadTexture(path, [this](const foundation::RenderTexturePtr &texture) {
                _second = texture;
            });
        }
        bool testResult(const API &api) override {
            EXPECT_NOT_EQ(_first, nullptr);
            EXPECT_EQ(_first, _second);
            EXPECT_EQ(_first->getWidth(), 32);
            EXPECT_EQ(_first->getHeight(), 32);
            EXPECT_EQ(_first->getFormat(), foundation::RenderTextureFormat::RGBA8UN);
            return true;
        }

    private:
        foundation::RenderTexturePtr _first;
        foundation::RenderTexturePtr _second;
    };
}

namespace test {
    class resource_provider_texture_info_and_remove_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_texture_info_and_remove_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _info = api.resourceProvider->getTextureInfo(PATH);
            _unknownInfo = api.resourceProvider->getTextureInfo("resource_provider_tests/missing_texture");
            api.resourceProvider->getOrLoadTexture(PATH, [this, provider = api.resourceProvider](const foundation::RenderTexturePtr &first) {
                _first = first;
                provider->removeTexture(PATH);
                provider->getOrLoadTexture(PATH, [this](const foundation::RenderTexturePtr &reloaded) {
                    _reloaded = reloaded;
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_NOT_EQ(_info, nullptr);
            EXPECT_EQ(_info->width, 32);
            EXPECT_EQ(_info->height, 32);
            EXPECT_EQ(_info->format, foundation::RenderTextureFormat::RGBA8UN);
            EXPECT_EQ(_unknownInfo, nullptr);
            EXPECT_NOT_EQ(_first, nullptr);
            EXPECT_NOT_EQ(_reloaded, nullptr);
            EXPECT_NOT_EQ(_reloaded, _first);
            return true;
        }

    private:
        static constexpr const char *PATH = "resource_provider_tests/resource_provider_texture_loading_test";

        const resource::TextureInfo *_info = nullptr;
        const resource::TextureInfo *_unknownInfo = nullptr;
        foundation::RenderTexturePtr _first;
        foundation::RenderTexturePtr _reloaded;
    };
}

namespace test {
    class resource_provider_cube_texture_loading_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_cube_texture_loading_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            api.resourceProvider->getOrLoadCubeTexture(PATH, [this, provider = api.resourceProvider](const foundation::RenderTexturePtr &first) {
                _first = first;
                provider->getOrLoadCubeTexture(PATH, [this, provider](const foundation::RenderTexturePtr &second) {
                    _second = second;
                    provider->getOrLoadCubeTexture("resource_provider_tests/resource_provider_texture_loading_test", [this, provider](const foundation::RenderTexturePtr &invalid) {
                        _invalidLoaded = true;
                        _invalid = invalid;
                        provider->removeCubeTexture(PATH);
                        provider->getOrLoadCubeTexture(PATH, [this](const foundation::RenderTexturePtr &reloaded) {
                            _reloaded = reloaded;
                        });
                    });
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_NOT_EQ(_first, nullptr);
            EXPECT_EQ(_first, _second);
            EXPECT_EQ(_first->getWidth(), 4);
            EXPECT_EQ(_first->getHeight(), 4);
            EXPECT_EQ(_first->getFormat(), foundation::RenderTextureFormat::RGBA8UN);
            EXPECT_TRUE(_invalidLoaded);
            EXPECT_EQ(_invalid, nullptr);
            EXPECT_NOT_EQ(_reloaded, nullptr);
            EXPECT_NOT_EQ(_reloaded, _first);
            return true;
        }

    private:
        static constexpr const char *PATH = "resource_provider_tests/resource_provider_cube_texture_loading_test";

        foundation::RenderTexturePtr _first;
        foundation::RenderTexturePtr _second;
        foundation::RenderTexturePtr _invalid;
        foundation::RenderTexturePtr _reloaded;
        bool _invalidLoaded = false;
    };
}

namespace test {
    class resource_provider_description_loading_test: public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_description_loading_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            const char *path = "resource_provider_tests/resource_provider_description_loading_test";
            api.resourceProvider->getOrLoadDescription(path, [this, provider = api.resourceProvider, path](const util::Description &first) {
                _first = &first;
                provider->getOrLoadDescription(path, [this, provider](const util::Description &second) {
                    _second = &second;
                    provider->getOrLoadDescription("resource_provider_tests/missing_description", [this](const util::Description &missing) {
                        _missingLoaded = true;
                        _missingEmpty = missing.empty();
                    });
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_NOT_EQ(_first, nullptr);
            EXPECT_EQ(_first, _second);
            EXPECT_EQ(_first->size(), 3);
            EXPECT_EQ(_first->getInteger("i", 0), 7);
            EXPECT_EQ(_first->getString("s", ""), "abc");
            EXPECT_NOT_EQ(_first->getDescription("d"), nullptr);
            EXPECT_TRUE(_first->getDescription("d")->getBool("b", false));
            EXPECT_TRUE(_missingLoaded);
            EXPECT_TRUE(_missingEmpty);
            return true;
        }

    private:
        const util::Description *_first = nullptr;
        const util::Description *_second = nullptr;
        bool _missingLoaded = false;
        bool _missingEmpty = false;
    };
}

namespace test {
    class resource_provider_description_reload_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_description_reload_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _save(api, "v : integer = 1", [this, api] {
                api.resourceProvider->getOrLoadDescription(PATH, [this, api](const util::Description &) {
                    _save(api, "v : integer = 2", [this, api] {
                        api.resourceProvider->getOrLoadDescription(PATH, [this, api](const util::Description &cached) {
                            _cachedValue = cached.getInteger("v", 0);
                            api.resourceProvider->removeDescription(PATH);
                            api.resourceProvider->getOrLoadDescription(PATH, [this, api](const util::Description &reloaded) {
                                _reloadedValue = reloaded.getInteger("v", 0);
                                api.platform->saveFile(FILE, nullptr, 0, [](bool) {});
                            });
                        });
                    });
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_cachedValue, 1);
            EXPECT_EQ(_reloadedValue, 2);
            return true;
        }

    private:
        static constexpr const char *PATH = "resource_provider_tests/description_saved";
        static constexpr const char *FILE = "resource_provider_tests/description_saved.txt";

        static void _save(const API &api, const char *content, util::callback<void()> &&next) {
            api.platform->saveFile(FILE, reinterpret_cast<const std::uint8_t *>(content), std::strlen(content), [next = std::move(next)](bool) mutable {
                next();
            });
        }

        std::int64_t _cachedValue = 0;
        std::int64_t _reloadedValue = 0;
    };
}

namespace test {
    class resource_provider_voxel_mesh_loading_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_voxel_mesh_loading_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            api.resourceProvider->getOrLoadVoxelMesh(PATH, [this, provider = api.resourceProvider](const foundation::RenderDataPtr &first, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
                _first = first;
                _frameOffsets = frameOffsets;
                _config = desc.getInteger("v", 0);
                _info = provider->getMeshInfo(PATH);
                provider->getOrLoadVoxelMesh(PATH, [this, provider](const foundation::RenderDataPtr &second, const std::vector<std::uint32_t> &, const util::Description &) {
                    _second = second;
                    provider->getOrLoadVoxelMesh("resource_provider_tests/missing_voxel_mesh", [this, provider](const foundation::RenderDataPtr &missing, const std::vector<std::uint32_t> &missingOffsets, const util::Description &) {
                        _missingLoaded = true;
                        _missingEmpty = missing == nullptr && missingOffsets.empty();
                        provider->removeMesh(PATH);
                        provider->getOrLoadVoxelMesh(PATH, [this](const foundation::RenderDataPtr &reloaded, const std::vector<std::uint32_t> &, const util::Description &) {
                            _reloaded = reloaded;
                        });
                    });
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_NOT_EQ(_first, nullptr);
            EXPECT_EQ(_first->getVertexCount(), 3);
            EXPECT_EQ(_frameOffsets.size(), 2);
            EXPECT_EQ(_frameOffsets[0], 0);
            EXPECT_EQ(_frameOffsets[1], 1);
            EXPECT_EQ(_config, 3);
            EXPECT_NOT_EQ(_info, nullptr);
            EXPECT_EQ(_info->bbox.xmin, -1.5f);
            EXPECT_EQ(_info->bbox.ymin, -0.5f);
            EXPECT_EQ(_info->bbox.zmin, -2.5f);
            EXPECT_EQ(_info->bbox.xmax, 0.5f);
            EXPECT_EQ(_info->bbox.ymax, 2.5f);
            EXPECT_EQ(_info->bbox.zmax, 1.5f);
            EXPECT_EQ(_first, _second);
            EXPECT_TRUE(_missingLoaded);
            EXPECT_TRUE(_missingEmpty);
            EXPECT_NOT_EQ(_reloaded, nullptr);
            EXPECT_NOT_EQ(_reloaded, _first);
            return true;
        }

    private:
        static constexpr const char *PATH = "resource_provider_tests/resource_provider_voxel_mesh_loading_test";

        foundation::RenderDataPtr _first;
        foundation::RenderDataPtr _second;
        foundation::RenderDataPtr _reloaded;
        std::vector<std::uint32_t> _frameOffsets;
        const resource::MeshInfo *_info = nullptr;
        std::int64_t _config = 0;
        bool _missingLoaded = false;
        bool _missingEmpty = false;
    };
}

namespace test {
    class resource_provider_voxel_mesh_scale_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_voxel_mesh_scale_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            api.resourceProvider->getOrLoadVoxelMesh("resource_provider_tests/resource_provider_voxel_mesh_scale_test", [this](const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &) {
                _voxels = voxels;
                _frameOffsets = frameOffsets;
            });
        }
        bool testResult(const API &api) override {
            EXPECT_NOT_EQ(_voxels, nullptr);
            EXPECT_EQ(_voxels->getVertexCount(), 2);
            EXPECT_EQ(_frameOffsets.size(), 2);
            EXPECT_EQ(_frameOffsets[1], 1);
            return true;
        }

    private:
        foundation::RenderDataPtr _voxels;
        std::vector<std::uint32_t> _frameOffsets;
    };
}

namespace test {
    class resource_provider_emitter_loading_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_emitter_loading_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            using Texture = foundation::RenderTexturePtr;
            api.resourceProvider->getOrLoadEmitter(PATH, [this, provider = api.resourceProvider](const util::Description &desc, const Texture &map, const Texture &texture) {
                _value = desc.getInteger("v", 0);
                _map = map;
                _texture = texture;
                provider->getOrLoadEmitter(PATH, [this, provider](const util::Description &, const Texture &map, const Texture &) {
                    _cachedMap = map;
                    provider->getOrLoadEmitter("resource_provider_tests/missing_emitter", [this, provider](const util::Description &desc, const Texture &map, const Texture &texture) {
                        _missingLoaded = true;
                        _missingEmpty = desc.empty();
                        _missingMap = map;
                        _missingTexture = texture;
                        provider->removeEmitter(PATH);
                        provider->getOrLoadEmitter(PATH, [this](const util::Description &, const Texture &map, const Texture &) {
                            _reloadedMap = map;
                        });
                    });
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_value, 5);
            EXPECT_NOT_EQ(_map, nullptr);
            EXPECT_EQ(_map->getWidth(), 2);
            EXPECT_EQ(_map->getHeight(), 1);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_texture->getWidth(), 32);
            EXPECT_EQ(_cachedMap, _map);
            EXPECT_TRUE(_missingLoaded);
            EXPECT_TRUE(_missingEmpty);
            EXPECT_EQ(_missingMap, nullptr);
            EXPECT_EQ(_missingTexture, nullptr);
            EXPECT_NOT_EQ(_reloadedMap, nullptr);
            EXPECT_NOT_EQ(_reloadedMap, _map);
            return true;
        }

    private:
        static constexpr const char *PATH = "resource_provider_tests/resource_provider_emitter_loading_test";

        foundation::RenderTexturePtr _map;
        foundation::RenderTexturePtr _texture;
        foundation::RenderTexturePtr _cachedMap;
        foundation::RenderTexturePtr _missingMap;
        foundation::RenderTexturePtr _missingTexture;
        foundation::RenderTexturePtr _reloadedMap;
        std::int64_t _value = 0;
        bool _missingLoaded = false;
        bool _missingEmpty = false;
    };
}

namespace test {
    class resource_provider_ground_loading_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_ground_loading_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            using Mesh = foundation::RenderDataPtr;
            using Texture = foundation::RenderTexturePtr;
            _info = api.resourceProvider->getGroundInfo(PATH);
            api.resourceProvider->getOrLoadGround(PATH, [this, provider = api.resourceProvider](const Mesh &mesh, const Texture &texture, const resource::GroundMapDescription &desc) {
                _mesh = mesh;
                _texture = texture;
                _hasMap = desc.map != nullptr;
                _vgCount = desc.vegetation.size();
                if (_vgCount == 2 && desc.vegetation[1].voxmesh.size() == 1) {
                    _rowSize = desc.vegetation[0].description.getInteger("textureRowSize", 0);
                    _vgTexture = desc.vegetation[0].texture;
                    _vgMapIndex = desc.vegetation[1].mapIndex;
                    _vgVoxels = desc.vegetation[1].voxmesh[0].first;
                }
                provider->getOrLoadGround("resource_provider_tests/missing_ground", [this, provider](const Mesh &mesh, const Texture &texture, const resource::GroundMapDescription &) {
                    _missingLoaded = true;
                    _missingMesh = mesh;
                    _missingTexture = texture;
                    provider->removeGround(PATH);
                    provider->getOrLoadGround(PATH, [this](const Mesh &mesh, const Texture &, const resource::GroundMapDescription &) {
                        _reloaded = mesh;
                    });
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_NOT_EQ(_info, nullptr);
            EXPECT_EQ(_info->bbox.xmin, -0.5f);
            EXPECT_EQ(_info->bbox.ymin, -0.5f);
            EXPECT_EQ(_info->bbox.zmin, -0.5f);
            EXPECT_EQ(_info->bbox.xmax, 1.5f);
            EXPECT_EQ(_info->bbox.ymax, 0.5f);
            EXPECT_EQ(_info->bbox.zmax, 2.5f);
            EXPECT_EQ(api.resourceProvider->getGroundInfo("resource_provider_tests/missing_ground"), nullptr);
            EXPECT_NOT_EQ(_mesh, nullptr);
            EXPECT_EQ(_mesh->getVertexCount(), 4);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_texture->getWidth(), 2);
            EXPECT_EQ(_texture->getHeight(), 3);
            EXPECT_EQ(_texture->getFormat(), foundation::RenderTextureFormat::R8UN);
            EXPECT_TRUE(_hasMap);
            EXPECT_EQ(_vgCount, 2);
            EXPECT_EQ(_rowSize, 3);
            EXPECT_NOT_EQ(_vgTexture, nullptr);
            EXPECT_EQ(_vgTexture->getWidth(), 4);
            EXPECT_EQ(_vgMapIndex, 1);
            EXPECT_EQ(_vgVoxels, 1);
            EXPECT_TRUE(_missingLoaded);
            EXPECT_EQ(_missingMesh, nullptr);
            EXPECT_EQ(_missingTexture, nullptr);
            EXPECT_NOT_EQ(_reloaded, nullptr);
            EXPECT_NOT_EQ(_reloaded, _mesh);
            return true;
        }

    private:
        static constexpr const char *PATH = "resource_provider_tests/resource_provider_ground_loading_test";

        const resource::GroundInfo *_info = nullptr;
        foundation::RenderDataPtr _mesh;
        foundation::RenderDataPtr _missingMesh;
        foundation::RenderDataPtr _reloaded;
        foundation::RenderTexturePtr _texture;
        foundation::RenderTexturePtr _vgTexture;
        foundation::RenderTexturePtr _missingTexture;
        std::size_t _vgCount = 0;
        std::uint32_t _vgVoxels = 0;
        std::int64_t _rowSize = 0;
        std::uint8_t _vgMapIndex = 0;
        bool _hasMap = false;
        bool _missingLoaded = false;
    };
}

namespace test {
    class resource_provider_statistics_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_statistics_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _provider = resource::ResourceProvider::instance(api.platform, api.rendering);
            _provider->update(0.0f);
            _before = _provider->getStatistics();
            _provider->getOrLoadTexture(PATH, [](const foundation::RenderTexturePtr &) {});
            _provider->getOrLoadTexture(PATH, [this](const foundation::RenderTexturePtr &texture) {
                _second = texture;
            });
            _provider->update(0.0f);
            _queued = _provider->getStatistics().queuedCallsCount;
        }
        bool testResult(const API &api) override {
            _provider->update(0.0f);
            const resource::ResourceProvider::StatInfo after = _provider->getStatistics();
            EXPECT_EQ(_queued, 1);
            EXPECT_EQ(after.texturesCount, _before.texturesCount + 1);
            EXPECT_EQ(after.queuedCallsCount, 0);
            EXPECT_NOT_EQ(_second, nullptr);
            return true;
        }

    private:
        static constexpr const char *PATH = "resource_provider_tests/resource_provider_texture_loading_test";

        resource::ResourceProviderPtr _provider;
        resource::ResourceProvider::StatInfo _before;
        foundation::RenderTexturePtr _second;
        std::size_t _queued = 0;
    };
}

namespace test {
    class resource_provider_mixed_requests_queue_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_mixed_requests_queue_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            using Texture = foundation::RenderTexturePtr;
            const resource::ResourceProviderPtr &provider = api.resourceProvider;
            provider->removeTexture(TEXTURE);
            provider->removeCubeTexture(CUBE);
            provider->removeMesh(MESH);
            provider->removeEmitter(EMITTER);
            provider->removeDescription(DESCRIPTION);
            provider->getOrLoadTexture(TEXTURE, [this](const Texture &texture) {
                _texture = texture;
            });
            provider->getOrLoadCubeTexture(CUBE, [this](const Texture &texture) {
                _cube = texture;
            });
            provider->getOrLoadVoxelMesh(MESH, [this](const foundation::RenderDataPtr &, const std::vector<std::uint32_t> &frameOffsets, const util::Description &) {
                _frameOffsets = frameOffsets;
            });
            provider->getOrLoadEmitter(EMITTER, [this](const util::Description &, const Texture &map, const Texture &) {
                _emitterMap = map;
            });
            provider->getOrLoadDescription(DESCRIPTION, [this](const util::Description &desc) {
                _descValue = desc.getInteger("i", 0);
            });
            _completedInInit = _texture || _cube || _frameOffsets.size() || _emitterMap || _descValue;
        }
        bool testResult(const API &api) override {
            EXPECT_FALSE(_completedInInit);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_texture->getWidth(), 32);
            EXPECT_NOT_EQ(_cube, nullptr);
            EXPECT_EQ(_cube->getWidth(), 4);
            EXPECT_EQ(_frameOffsets.size(), 2);
            EXPECT_NOT_EQ(_emitterMap, nullptr);
            EXPECT_EQ(_emitterMap->getWidth(), 2);
            EXPECT_EQ(_descValue, 7);
            return true;
        }

    private:
        static constexpr const char *TEXTURE = "resource_provider_tests/resource_provider_texture_loading_test";
        static constexpr const char *CUBE = "resource_provider_tests/resource_provider_cube_texture_loading_test";
        static constexpr const char *MESH = "resource_provider_tests/resource_provider_voxel_mesh_loading_test";
        static constexpr const char *EMITTER = "resource_provider_tests/resource_provider_emitter_loading_test";
        static constexpr const char *DESCRIPTION = "resource_provider_tests/resource_provider_description_loading_test";

        foundation::RenderTexturePtr _texture;
        foundation::RenderTexturePtr _cube;
        foundation::RenderTexturePtr _emitterMap;
        std::vector<std::uint32_t> _frameOffsets;
        std::int64_t _descValue = 0;
        bool _completedInInit = false;
    };
}

namespace test {
    class resource_provider_missing_texture_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_missing_texture_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            const char *content = "not an image";
            api.platform->saveFile(FILE, reinterpret_cast<const std::uint8_t *>(content), std::strlen(content), [this, api](bool) {
                api.resourceProvider->getOrLoadTexture(MISSING, [this](const foundation::RenderTexturePtr &texture) {
                    _missingLoaded = true;
                    _missing = texture;
                });
                api.resourceProvider->getOrLoadTexture(INVALID, [this, api](const foundation::RenderTexturePtr &texture) {
                    _invalidLoaded = true;
                    _invalid = texture;
                    api.platform->saveFile(FILE, nullptr, 0, [](bool) {});
                });
                api.resourceProvider->getOrLoadTexture(VALID, [this](const foundation::RenderTexturePtr &texture) {
                    _valid = texture;
                });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_missingLoaded);
            EXPECT_EQ(_missing, nullptr);
            EXPECT_TRUE(_invalidLoaded);
            EXPECT_EQ(_invalid, nullptr);
            EXPECT_EQ(api.resourceProvider->getTextureInfo(MISSING), nullptr);
            EXPECT_EQ(api.resourceProvider->getTextureInfo(INVALID), nullptr);
            EXPECT_NOT_EQ(_valid, nullptr);
            EXPECT_EQ(_valid->getWidth(), 32);
            return true;
        }

    private:
        static constexpr const char *MISSING = "resource_provider_tests/missing_texture";
        static constexpr const char *INVALID = "resource_provider_tests/invalid_texture";
        static constexpr const char *FILE = "resource_provider_tests/invalid_texture.png";
        static constexpr const char *VALID = "resource_provider_tests/resource_provider_texture_loading_test";

        foundation::RenderTexturePtr _missing;
        foundation::RenderTexturePtr _invalid;
        foundation::RenderTexturePtr _valid;
        bool _missingLoaded = false;
        bool _invalidLoaded = false;
    };
}

namespace test {
    class resource_provider_all_types_statistics_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_all_types_statistics_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _provider = resource::ResourceProvider::instance(api.platform, api.rendering);
            _snapshot();
            _load(0);
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_stats.size(), 20);
            EXPECT_TRUE(_all(_stats[0], 0));
            EXPECT_EQ(_stats[0].prefabsCount, 0);
            EXPECT_EQ(_stats[0].queuedCallsCount, 0);
            EXPECT_EQ(_stats[1].texturesCount, 1);
            EXPECT_EQ(_stats[2].cubeTexturesCount, 1);
            EXPECT_EQ(_stats[3].meshesCount, 1);
            EXPECT_EQ(_stats[4].groundsCount, 1);
            EXPECT_EQ(_stats[5].emittersCount, 1);
            EXPECT_EQ(_stats[6].descriptionsCount, 1);
            EXPECT_TRUE(_all(_stats[6], 1));
            EXPECT_TRUE(_all(_stats[12], 1));
            EXPECT_TRUE(_all(_stats[18], 1));
            EXPECT_EQ(_stats[19].prefabsCount, 2);
            EXPECT_EQ(_stats[19].queuedCallsCount, 3);
            _provider->update(0.0f);
            EXPECT_EQ(_provider->getStatistics().queuedCallsCount, 0);
            EXPECT_EQ(_completed, 4);
            return true;
        }

    private:
        static constexpr const char *TEXTURE = "resource_provider_tests/resource_provider_texture_loading_test";
        static constexpr const char *CUBE = "resource_provider_tests/resource_provider_cube_texture_loading_test";
        static constexpr const char *MESH = "resource_provider_tests/resource_provider_voxel_mesh_loading_test";
        static constexpr const char *GROUND = "resource_provider_tests/resource_provider_ground_loading_test";
        static constexpr const char *EMITTER = "resource_provider_tests/resource_provider_emitter_loading_test";
        static constexpr const char *DESCRIPTION = "resource_provider_tests/resource_provider_description_loading_test";

        using Texture = foundation::RenderTexturePtr;
        using Offsets = std::vector<std::uint32_t>;

        static bool _all(const resource::ResourceProvider::StatInfo &s, std::size_t v) {
            return s.texturesCount == v && s.cubeTexturesCount == v && s.meshesCount == v && s.groundsCount == v && s.emittersCount == v && s.descriptionsCount == v;
        }
        void _snapshot() {
            _provider->update(0.0f);
            _stats.emplace_back(_provider->getStatistics());
        }
        void _load(std::size_t step) {
            if (step == 18) {
                return _queue();
            }
            if (step == 12) {
                _provider->removeTexture(TEXTURE);
                _provider->removeCubeTexture(CUBE);
                _provider->removeMesh(MESH);
                _provider->removeGround(GROUND);
                _provider->removeEmitter(EMITTER);
                _provider->removeDescription(DESCRIPTION);
            }
            const auto next = [this, step] {
                _snapshot();
                _load(step + 1);
            };
            switch (step % 6) {
                case 0: _provider->getOrLoadTexture(TEXTURE, [next](const Texture &) { next(); }); break;
                case 1: _provider->getOrLoadCubeTexture(CUBE, [next](const Texture &) { next(); }); break;
                case 2: _provider->getOrLoadVoxelMesh(MESH, [next](const foundation::RenderDataPtr &, const Offsets &, const util::Description &) { next(); }); break;
                case 3: _provider->getOrLoadGround(GROUND, [next](const foundation::RenderDataPtr &, const Texture &, const resource::GroundMapDescription &) { next(); }); break;
                case 4: _provider->getOrLoadEmitter(EMITTER, [next](const util::Description &, const Texture &, const Texture &) { next(); }); break;
                case 5: _provider->getOrLoadDescription(DESCRIPTION, [next](const util::Description &) { next(); }); break;
            }
        }
        void _queue() {
            std::vector<std::uint8_t> data = {'P', 'R', 'E', 'F', 'A', 'B', 'S', '!', 2, 0, 0, 0};
            for (const std::string str : {"prefabs/first", "i : integer = 1", "prefabs/second", "i : integer = 2"}) {
                const std::uint32_t size = std::uint32_t(str.length() + 5);
                data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&size), reinterpret_cast<const std::uint8_t *>(&size) + 4);
                data.insert(data.end(), str.begin(), str.end());
                data.push_back(0);
            }
            _provider->setPrefabsData(data.data(), data.size());
            _provider->removeTexture(TEXTURE);
            _provider->getOrLoadTexture(TEXTURE, [this](const Texture &) { _completed++; });
            _provider->getOrLoadCubeTexture(CUBE, [this](const Texture &) { _completed++; });
            _provider->getOrLoadVoxelMesh(MESH, [this](const foundation::RenderDataPtr &, const Offsets &, const util::Description &) { _completed++; });
            _provider->getOrLoadDescription(DESCRIPTION, [this](const util::Description &) { _completed++; });
            _snapshot();
        }

        resource::ResourceProviderPtr _provider;
        std::vector<resource::ResourceProvider::StatInfo> _stats;
        std::size_t _completed = 0;
    };
}

namespace test {
    bool resource_provider_prefabs_test(const API &api) {
        const resource::ResourceProviderPtr provider = resource::ResourceProvider::instance(api.platform, api.rendering);
        api.platform->setSuppressOutput(false, true);
        std::vector<std::uint8_t> data = {'P', 'R', 'E', 'F', 'A', 'B', 'S', '!', 2, 0, 0, 0};

        auto putString = [&data](const std::string &str) {
            const std::uint32_t size = std::uint32_t(str.length() + 5);
            data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&size), reinterpret_cast<const std::uint8_t *>(&size) + 4);
            data.insert(data.end(), str.begin(), str.end());
            data.push_back(0);
        };

        putString("prefabs/first");
        putString("i : integer = 7");
        putString("prefabs/second");
        putString("s : string = \"abc\"");

        EXPECT_TRUE(provider->setPrefabsData(data.data(), data.size()));
        EXPECT_NOT_EQ(provider->getPrefab("prefabs/first"), nullptr);
        EXPECT_EQ(provider->getPrefab("prefabs/first")->getInteger("i", 0), 7);
        EXPECT_NOT_EQ(provider->getPrefab("prefabs/second"), nullptr);
        EXPECT_EQ(provider->getPrefab("prefabs/second")->getString("s", ""), "abc");
        EXPECT_EQ(provider->getPrefab("prefabs/unknown"), nullptr);

        EXPECT_FALSE(provider->setPrefabsData(data.data(), 11));
        EXPECT_FALSE(provider->setPrefabsData(nullptr, data.size()));
        data[0] = 'X';
        EXPECT_FALSE(provider->setPrefabsData(data.data(), data.size()));
        EXPECT_NOT_EQ(provider->getPrefab("prefabs/first"), nullptr);
        return true;
    }
}

namespace test {
    bool resource_provider_prefabs_replace_test(const API &api) {
        const resource::ResourceProviderPtr provider = resource::ResourceProvider::instance(api.platform, api.rendering);
        api.platform->setSuppressOutput(false, true);

        auto makeData = [](const std::vector<std::string> &strings) {
            std::vector<std::uint8_t> data = {'P', 'R', 'E', 'F', 'A', 'B', 'S', '!', std::uint8_t(strings.size() / 2), 0, 0, 0};
            for (const std::string &str : strings) {
                const std::uint32_t size = std::uint32_t(str.length() + 5);
                data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&size), reinterpret_cast<const std::uint8_t *>(&size) + 4);
                data.insert(data.end(), str.begin(), str.end());
                data.push_back(0);
            }
            return data;
        };

        const std::vector<std::uint8_t> oldData = makeData({"prefabs/old", "i : integer = 1", "prefabs/shared", "i : integer = 2"});
        const std::vector<std::uint8_t> newData = makeData({"prefabs/shared", "i : integer = 3", "prefabs/new", "i : integer = 4"});

        EXPECT_TRUE(provider->setPrefabsData(oldData.data(), oldData.size()));
        EXPECT_TRUE(provider->setPrefabsData(newData.data(), newData.size()));
        EXPECT_EQ(provider->getPrefab("prefabs/old"), nullptr);
        EXPECT_NOT_EQ(provider->getPrefab("prefabs/shared"), nullptr);
        EXPECT_EQ(provider->getPrefab("prefabs/shared")->getInteger("i", 0), 3);
        EXPECT_NOT_EQ(provider->getPrefab("prefabs/new"), nullptr);
        EXPECT_EQ(provider->getPrefab("prefabs/new")->getInteger("i", 0), 4);
        return true;
    }
}

namespace test {
    class resource_provider_cube_texture_faces_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<resource_provider_cube_texture_faces_test>();
        }
        void init(const API &api) override {
            // Strip of six 4x4 faces (+x, -x, +y, -y, +z, -z), each face has distinct top and bottom halves
            // Screen columns are faces, top row samples directions tilted to the top halves, bottom row - to the bottom halves
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-0.1, 0.1][0.1, 0.1][-0.1, -0.1][0.1, -0.1]
                }
                const {
                    position : float4
                    direction : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_position.xy, 0.5, 1.0);
                }
                fssrc [cube] {
                    output_color[0] = _texcube(0, const_direction.xyz);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            api.resourceProvider->getOrLoadCubeTexture("resource_provider_tests/resource_provider_cube_texture_faces_test", [this](const foundation::RenderTexturePtr &texture) {
                _texture = texture;
            });
        }
        void updateAndDraw(const API &api) override {
            const math::vector4f directions[6][2] = {
                { { 1.0f, 0.5f, 0.0f, 0.0f }, { 1.0f, -0.5f, 0.0f, 0.0f } },
                { { -1.0f, 0.5f, 0.0f, 0.0f }, { -1.0f, -0.5f, 0.0f, 0.0f } },
                { { 0.0f, 1.0f, -0.5f, 0.0f }, { 0.0f, 1.0f, 0.5f, 0.0f } },
                { { 0.0f, -1.0f, 0.5f, 0.0f }, { 0.0f, -1.0f, -0.5f, 0.0f } },
                { { 0.0f, 0.5f, 1.0f, 0.0f }, { 0.0f, -0.5f, 1.0f, 0.0f } },
                { { 0.0f, 0.5f, -1.0f, 0.0f }, { 0.0f, -0.5f, -1.0f, 0.0f } },
            };
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::NEAREST } });
                for (int f = 0; f < 6; f++) {
                    for (int h = 0; h < 2; h++) {
                        const math::vector4f constants[2] = { { float(2 * f - 5) / 6.0f, 0.5f - float(h), 0.0f, 0.0f }, directions[f][h] };
                        rendering.applyShaderConstants(constants);
                        rendering.draw(1);
                    }
                }
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_texture, nullptr);

            auto pixelIs = [frame](int face, int half, int r, int g, int b) {
                const std::uint8_t *p = frame + ((128 + 256 * half) * foundation::TESTING_RENDER_WIDTH + (2 * face + 1) * 256 / 6) * 4;
                return p[0] == r && p[1] == g && p[2] == b;
            };

            EXPECT_TRUE(pixelIs(0, 0, 255, 0, 0));      // +x top
            EXPECT_TRUE(pixelIs(0, 1, 128, 0, 0));      // +x bottom
            EXPECT_TRUE(pixelIs(1, 0, 0, 255, 0));      // -x top
            EXPECT_TRUE(pixelIs(1, 1, 0, 128, 0));      // -x bottom
            EXPECT_TRUE(pixelIs(2, 0, 0, 0, 255));      // +y top
            EXPECT_TRUE(pixelIs(2, 1, 0, 0, 128));      // +y bottom
            EXPECT_TRUE(pixelIs(3, 0, 255, 255, 0));    // -y top
            EXPECT_TRUE(pixelIs(3, 1, 128, 128, 0));    // -y bottom
            EXPECT_TRUE(pixelIs(4, 0, 255, 0, 255));    // +z top
            EXPECT_TRUE(pixelIs(4, 1, 128, 0, 128));    // +z bottom
            EXPECT_TRUE(pixelIs(5, 0, 0, 255, 255));    // -z top
            EXPECT_TRUE(pixelIs(5, 1, 0, 128, 128));    // -z bottom
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
    };
}

namespace test {
    class resource_provider_texture_rgba8_texels_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<resource_provider_texture_rgba8_texels_test>();
        }
        void init(const API &api) override {
            // 4x4 texture, texel (x, y) is (85x, 85y, 16(4y + x), 255((x + y) % 2))
            // Top half of the screen shows texels rgb, bottom half shows texels alpha as gray
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 1.0][1.0, 1.0][-1.0, 0.0][1.0, 0.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    offset : float4
                    mode : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    float4 texel = _tex2d(0, input_uv);
                    output_color[0] = float4(texel.xyz * const_mode.x + texel.www * const_mode.y, 1.0);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            api.resourceProvider->getOrLoadTexture("resource_provider_tests/resource_provider_texture_rgba8_texels_test", [this](const foundation::RenderTexturePtr &texture) {
                _texture = texture;
            });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::NEAREST } });
                for (int half = 0; half < 2; half++) {
                    const math::vector4f constants[2] = { { 0.0f, -float(half), 0.0f, 0.0f }, { float(1 - half), float(half), 0.0f, 0.0f } };
                    rendering.applyShaderConstants(constants);
                    rendering.draw(1);
                }
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_texture->getFormat(), foundation::RenderTextureFormat::RGBA8UN);

            auto rowIs = [frame](int y, bool alpha) {
                for (int x = 0; x < 4; x++) {
                    const std::uint8_t *p = frame + ((256 * alpha + 64 * y + 32) * foundation::TESTING_RENDER_WIDTH + 128 * x + 64) * 4;
                    const int a = ((x + y) % 2) * 255;
                    if (alpha ? (p[0] != a || p[1] != a || p[2] != a) : (p[0] != 85 * x || p[1] != 85 * y || p[2] != 16 * (4 * y + x))) {
                        return false;
                    }
                }
                return true;
            };

            EXPECT_TRUE(rowIs(0, false));
            EXPECT_TRUE(rowIs(1, false));
            EXPECT_TRUE(rowIs(2, false));
            EXPECT_TRUE(rowIs(3, false));
            EXPECT_TRUE(rowIs(0, true));
            EXPECT_TRUE(rowIs(1, true));
            EXPECT_TRUE(rowIs(2, true));
            EXPECT_TRUE(rowIs(3, true));
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
    };
}

namespace test {
    class resource_provider_texture_lum8_texels_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<resource_provider_texture_lum8_texels_test>();
        }
        void init(const API &api) override {
            // 4x4 luminance texture, texel (x, y) gray level is 17(4y + x)
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 1.0][1.0, 1.0][-1.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            api.resourceProvider->getOrLoadTexture(PATH, [this](const foundation::RenderTexturePtr &texture) {
                _texture = texture;
            });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::NEAREST } });
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_texture->getWidth(), 4);
            EXPECT_EQ(_texture->getHeight(), 4);
            EXPECT_EQ(_texture->getFormat(), foundation::RenderTextureFormat::R8UN);
            EXPECT_EQ(api.resourceProvider->getTextureInfo(PATH)->format, foundation::RenderTextureFormat::R8UN);

            auto rowIs = [frame](int y) {
                for (int x = 0; x < 4; x++) {
                    if (frame[((128 * y + 64) * foundation::TESTING_RENDER_WIDTH + 128 * x + 64) * 4] != 17 * (4 * y + x)) {
                        return false;
                    }
                }
                return true;
            };

            EXPECT_TRUE(rowIs(0));
            EXPECT_TRUE(rowIs(1));
            EXPECT_TRUE(rowIs(2));
            EXPECT_TRUE(rowIs(3));
            return true;
        }

    private:
        static constexpr const char *PATH = "resource_provider_tests/resource_provider_texture_lum8_texels_test";

        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
    };
}

namespace test {
    class resource_provider_cube_texture_lum8_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<resource_provider_cube_texture_lum8_test>();
        }
        void init(const API &api) override {
            // Luminance strip of six 4x4 faces (+x, -x, +y, -y, +z, -z), face f gray level is 40(f + 1)
            // Screen columns sample face directions
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-0.1, 0.1][0.1, 0.1][-0.1, -0.1][0.1, -0.1]
                }
                const {
                    position : float4
                    direction : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_position.xy, 0.5, 1.0);
                }
                fssrc [cube] {
                    output_color[0] = _texcube(0, const_direction.xyz);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            api.resourceProvider->getOrLoadCubeTexture("resource_provider_tests/resource_provider_cube_texture_lum8_test", [this](const foundation::RenderTexturePtr &texture) {
                _texture = texture;
            });
        }
        void updateAndDraw(const API &api) override {
            const math::vector4f directions[6] = {
                { 1.0f, 0.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f, 0.0f },
                { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, -1.0f, 0.0f, 0.0f },
                { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, -1.0f, 0.0f },
            };
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::NEAREST } });
                for (int f = 0; f < 6; f++) {
                    const math::vector4f constants[2] = { { float(2 * f - 5) / 6.0f, 0.0f, 0.0f, 0.0f }, directions[f] };
                    rendering.applyShaderConstants(constants);
                    rendering.draw(1);
                }
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_texture->getWidth(), 4);
            EXPECT_EQ(_texture->getFormat(), foundation::RenderTextureFormat::R8UN);

            auto faceIs = [frame](int face) {
                return frame[(256 * foundation::TESTING_RENDER_WIDTH + (2 * face + 1) * 256 / 6) * 4] == 40 * (face + 1);
            };

            EXPECT_TRUE(faceIs(0));
            EXPECT_TRUE(faceIs(1));
            EXPECT_TRUE(faceIs(2));
            EXPECT_TRUE(faceIs(3));
            EXPECT_TRUE(faceIs(4));
            EXPECT_TRUE(faceIs(5));
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
    };
}

namespace test {
    class resource_provider_emitter_map_texels_and_shared_texture_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<resource_provider_emitter_map_texels_and_shared_texture_test>();
        }
        void init(const API &api) override {
            // Emitter map is 2x1: red and green texels
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 1.0][1.0, 1.0][-1.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            using Texture = foundation::RenderTexturePtr;
            const resource::ResourceProviderPtr &provider = api.resourceProvider;
            provider->removeEmitter(EMITTER);
            provider->getOrLoadTexture(TEXTURE, [this, provider](const Texture &texture) {
                _texture = texture;
                provider->getOrLoadEmitter(EMITTER, [this, provider](const util::Description &desc, const Texture &map, const Texture &texture) {
                    _map = map;
                    _emitterTexture = texture;
                    _texturePath = desc.getString("texture", "");
                    provider->removeTexture(TEXTURE);
                    provider->removeEmitter(EMITTER);
                    provider->getOrLoadEmitter(EMITTER, [this, provider](const util::Description &, const Texture &, const Texture &texture) {
                        _reloadedTexture = texture;
                        provider->getOrLoadTexture(TEXTURE, [this](const Texture &texture) {
                            _textureAfter = texture;
                        });
                    });
                });
            });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _map, foundation::SamplerType::NEAREST } });
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_map, nullptr);
            EXPECT_EQ(_map->getFormat(), foundation::RenderTextureFormat::RGBA8UN);

            auto pixelIs = [frame](int x, int r, int g) {
                const std::uint8_t *p = frame + (256 * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == 0;
            };

            EXPECT_TRUE(pixelIs(128, 255, 0));                  // first map texel is red
            EXPECT_TRUE(pixelIs(384, 0, 255));                  // second map texel is green
            EXPECT_EQ(_texturePath, TEXTURE);                   // emitter description references the texture
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_emitterTexture, _texture);               // emitter shares the cached texture
            EXPECT_NOT_EQ(_reloadedTexture, nullptr);
            EXPECT_NOT_EQ(_reloadedTexture, _texture);          // removed texture is loaded again
            EXPECT_EQ(_textureAfter, _reloadedTexture);         // reloaded emitter texture is the new cache entry
            return true;
        }

    private:
        static constexpr const char *EMITTER = "resource_provider_tests/resource_provider_emitter_loading_test";
        static constexpr const char *TEXTURE = "resource_provider_tests/resource_provider_texture_loading_test";

        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _map;
        foundation::RenderTexturePtr _texture;
        foundation::RenderTexturePtr _emitterTexture;
        foundation::RenderTexturePtr _reloadedTexture;
        foundation::RenderTexturePtr _textureAfter;
        std::string _texturePath;
    };
}

namespace test {
    class resource_provider_texture_unsupported_formats_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_texture_unsupported_formats_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            for (int i = 0; i < 2; i++) {
                api.resourceProvider->getOrLoadTexture(PATHS[i], [this, i](const foundation::RenderTexturePtr &texture) {
                    _rejected[i] = texture == nullptr;
                });
                api.resourceProvider->getOrLoadCubeTexture(PATHS[i], [this, i](const foundation::RenderTexturePtr &texture) {
                    _rejected[i + 2] = texture == nullptr;
                });
            }
            api.resourceProvider->getOrLoadTexture("resource_provider_tests/resource_provider_texture_rgba8_texels_test", [this](const foundation::RenderTexturePtr &texture) {
                _valid = texture;
            });
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_rejected[0]);
            EXPECT_TRUE(_rejected[1]);
            EXPECT_TRUE(_rejected[2]);
            EXPECT_TRUE(_rejected[3]);
            EXPECT_EQ(api.resourceProvider->getTextureInfo(PATHS[0]), nullptr);
            EXPECT_EQ(api.resourceProvider->getTextureInfo(PATHS[1]), nullptr);
            EXPECT_NOT_EQ(_valid, nullptr);
            EXPECT_EQ(_valid->getWidth(), 4);
            return true;
        }

    private:
        static constexpr const char *PATHS[2] = { "resource_provider_tests/resource_provider_texture_rgb8_strip", "resource_provider_tests/resource_provider_texture_rgba16_strip" };

        foundation::RenderTexturePtr _valid;
        bool _rejected[4] = {};
    };
}

namespace test {
    class resource_provider_invalid_files_base : public StepTestInterface {
    protected:
        using Bytes = std::vector<std::uint8_t>;
        using Texture = foundation::RenderTexturePtr;
        using Mesh = foundation::RenderDataPtr;
        using Offsets = std::vector<std::uint32_t>;

        static constexpr const char *VALID_TEXTURE = "resource_provider_tests/resource_provider_texture_loading_test";

        static void _put(Bytes &data, const std::string &str) {
            data.insert(data.end(), str.begin(), str.end());
        }
        static void _put(Bytes &data, std::uint32_t value, std::size_t count = 1) {
            for (std::size_t i = 0; i < count; i++) {
                data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&value), reinterpret_cast<const std::uint8_t *>(&value) + 4);
            }
        }
        void _start(const API &api) {
            api.platform->setSuppressOutput(true, true);
            _platform = api.platform;
            _provider = resource::ResourceProvider::instance(api.platform, api.rendering);
            _steps.emplace_back([this] {
                for (const auto &file : _files) {
                    _platform->saveFile(file.first.data(), nullptr, 0, [](bool) {});
                }
            });
            _save(0);
        }
        void _save(std::size_t index) {
            if (index == _files.size()) {
                return _next();
            }
            _platform->saveFile(_files[index].first.data(), _files[index].second.data(), _files[index].second.size(), [this, index](bool) {
                _save(index + 1);
            });
        }
        void _next() {
            if (_step < _steps.size()) {
                _steps[_step++]();
            }
        }
        const resource::ResourceProvider::StatInfo &_stats() {
            _provider->update(0.0f);
            return _provider->getStatistics();
        }

        foundation::PlatformInterfacePtr _platform;
        resource::ResourceProviderPtr _provider;
        std::vector<std::pair<std::string, Bytes>> _files;
        std::vector<std::function<void()>> _steps;
        std::size_t _step = 0;
    };
}

namespace test {
    class resource_provider_invalid_emitter_and_description_test : public resource_provider_invalid_files_base {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_invalid_emitter_and_description_test>();
        }
        void init(const API &api) override {
            const std::string editorDesc = "texture : string = \"resource_provider_tests/missing_texture\" v : integer = 9";
            Bytes editor;
            _put(editor, "EMTR");
            _put(editor, std::uint32_t(editorDesc.length() + 4));
            _put(editor, editorDesc);
            _put(editor, 0, 2);

            _files.emplace_back("resource_provider_tests/invalid_emitter_header.bin", Bytes { 'X', 'X', 'X', 'X', 0, 0, 0, 0 });
            _files.emplace_back("resource_provider_tests/invalid_emitter_editor.bin", std::move(editor));
            _files.emplace_back("resource_provider_tests/invalid_description.txt", Bytes { 'n', 'o', 't', ' ', 'd', 'e', 's', 'c' });
            _steps.emplace_back([this] {
                _provider->getOrLoadEmitter("resource_provider_tests/invalid_emitter_header", [this](const util::Description &desc, const Texture &map, const Texture &texture) {
                    _headerEmpty = desc.empty();
                    _headerMap = map;
                    _headerTexture = texture;
                    _next();
                });
            });
            _steps.emplace_back([this] {
                _provider->getOrLoadEmitter("resource_provider_tests/resource_provider_emitter_loading_test", [this](const util::Description &, const Texture &map, const Texture &) {
                    _validMap = map;
                    _next();
                });
            });
            _steps.emplace_back([this] {
                _provider->getOrLoadEmitter("resource_provider_tests/invalid_emitter_editor", [this](const util::Description &desc, const Texture &map, const Texture &texture) {
                    _editorValue = desc.getInteger("v", 0);
                    _editorMap = map;
                    _editorTexture = texture;
                    _editorLoaded = true;
                    _next();
                });
            });
            _steps.emplace_back([this] {
                _provider->getOrLoadTexture(VALID_TEXTURE, [this](const Texture &texture) {
                    _validTexture = texture;
                    _next();
                });
            });
            _steps.emplace_back([this] {
                _provider->getOrLoadDescription("resource_provider_tests/invalid_description", [this](const util::Description &desc) {
                    _descEmpty = desc.empty();
                    _descCount = _stats().descriptionsCount;
                    _next();
                });
            });
            _steps.emplace_back([this] {
                _provider->getOrLoadDescription("resource_provider_tests/resource_provider_description_loading_test", [this](const util::Description &desc) {
                    _validDescValue = desc.getInteger("i", 0);
                    _next();
                });
            });
            _start(api);
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_headerEmpty);
            EXPECT_EQ(_headerMap, nullptr);
            EXPECT_EQ(_headerTexture, nullptr);
            EXPECT_NOT_EQ(_validMap, nullptr);
            EXPECT_TRUE(_editorLoaded);
            EXPECT_EQ(_editorValue, 9);
            EXPECT_EQ(_editorMap, nullptr);
            EXPECT_EQ(_editorTexture, nullptr);
            EXPECT_NOT_EQ(_validTexture, nullptr);
            EXPECT_TRUE(_descEmpty);
            EXPECT_EQ(_descCount, 0);
            EXPECT_EQ(_validDescValue, 7);
            EXPECT_EQ(api.resourceProvider->getMeshInfo("resource_provider_tests/missing_voxel_mesh"), nullptr);
            return true;
        }

    private:
        Texture _headerMap;
        Texture _headerTexture;
        Texture _validMap;
        Texture _editorMap;
        Texture _editorTexture;
        Texture _validTexture;
        std::size_t _descCount = 1;
        std::int64_t _editorValue = 0;
        std::int64_t _validDescValue = 0;
        bool _headerEmpty = false;
        bool _editorLoaded = false;
        bool _descEmpty = false;
    };
}

namespace test {
    class resource_provider_invalid_ground_and_mesh_test : public resource_provider_invalid_files_base {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_invalid_ground_and_mesh_test>();
        }
        void init(const API &api) override {
            Bytes ground;
            _put(ground, "GROUND");
            ground.resize(16);
            _put(ground, 1, 3);                 // size
            _put(ground, 0);                    // vegetation description length
            _put(ground, 1, 2);                 // vertex and index count
            _put(ground, 0, 8);                 // vertex
            _put(ground, 0);                    // index
            _put(ground, 0);                    // vegetation entries count
            _put(ground, 96);                   // texture offset
            _put(ground, 8);                    // texture length
            _put(ground, 0, 2);                 // map offset and length
            _put(ground, "NOTAPNG!");

            Bytes version;
            _put(version, "VOX ");
            _put(version, 0x10, 7);

            _files.emplace_back("resource_provider_tests/invalid_ground_header.grd", Bytes(16, 'X'));
            _files.emplace_back("resource_provider_tests/invalid_ground_texture.grd", std::move(ground));
            _files.emplace_back("resource_provider_tests/invalid_mesh_header.vxm", Bytes(32, 'X'));
            _files.emplace_back("resource_provider_tests/invalid_mesh_version.vxm", std::move(version));
            for (int i = 0; i < 2; i++) {
                _steps.emplace_back([this, i] {
                    _provider->getOrLoadGround(GROUNDS[i], [this, i](const Mesh &mesh, const Texture &texture, const resource::GroundMapDescription &desc) {
                        _groundRejected[i] = mesh == nullptr && texture == nullptr && desc.map == nullptr;
                        _next();
                    });
                });
            }
            _steps.emplace_back([this] {
                _provider->getOrLoadGround("resource_provider_tests/resource_provider_ground_loading_test", [this](const Mesh &mesh, const Texture &, const resource::GroundMapDescription &) {
                    _validGround = mesh;
                    _next();
                });
            });
            for (int i = 0; i < 2; i++) {
                _steps.emplace_back([this, i] {
                    _provider->getOrLoadVoxelMesh(MESHES[i], [this, i](const Mesh &mesh, const Offsets &offsets, const util::Description &) {
                        _meshRejected[i] = mesh == nullptr && offsets.empty();
                        _meshesCount[i] = _stats().meshesCount;
                        _next();
                    });
                });
            }
            _steps.emplace_back([this] {
                _provider->getOrLoadVoxelMesh("resource_provider_tests/resource_provider_voxel_mesh_loading_test", [this](const Mesh &mesh, const Offsets &, const util::Description &) {
                    _validMesh = mesh;
                    _next();
                });
            });
            _start(api);
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_groundRejected[0]);
            EXPECT_TRUE(_groundRejected[1]);
            EXPECT_NOT_EQ(_validGround, nullptr);
            EXPECT_TRUE(_meshRejected[0]);
            EXPECT_TRUE(_meshRejected[1]);
            EXPECT_EQ(_meshesCount[0], 0);
            EXPECT_EQ(_meshesCount[1], 0);
            EXPECT_NOT_EQ(_validMesh, nullptr);
            return true;
        }

    private:
        static constexpr const char *GROUNDS[2] = { "resource_provider_tests/invalid_ground_header", "resource_provider_tests/invalid_ground_texture" };
        static constexpr const char *MESHES[2] = { "resource_provider_tests/invalid_mesh_header", "resource_provider_tests/invalid_mesh_version" };

        Mesh _validGround;
        Mesh _validMesh;
        std::size_t _meshesCount[2] = { 1, 1 };
        bool _groundRejected[2] = {};
        bool _meshRejected[2] = {};
    };
}

namespace test {
    class resource_provider_voxel_mesh_offset_and_bounds_test : public resource_provider_invalid_files_base {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_voxel_mesh_offset_and_bounds_test>();
        }
        void init(const API &api) override {
            _files.emplace_back("resource_provider_tests/bounds_mesh.vxm", _mesh("", true));
            _files.emplace_back("resource_provider_tests/offset_mesh.vxm", _mesh("offset : vector3f = 1.0 2.0 -1.0", true));
            _files.emplace_back("resource_provider_tests/empty_mesh.vxm", _mesh("", false));
            for (int i = 0; i < 2; i++) {
                _steps.emplace_back([this, i] {
                    _provider->getOrLoadVoxelMesh(MESHES[i], [this, i](const Mesh &mesh, const Offsets &offsets, const util::Description &desc) {
                        _vertexCount[i] = mesh ? mesh->getVertexCount() : 0;
                        _offsets[i] = offsets;
                        _bbmin[i] = desc.getVector3f("bbmin", {});
                        _bbmax[i] = desc.getVector3f("bbmax", {});
                        _offset[i] = desc.getVector3f("offset", {});
                        _next();
                    });
                });
            }
            _steps.emplace_back([this] {
                _provider->getOrLoadVoxelMesh(MESHES[2], [this](const Mesh &mesh, const Offsets &offsets, const util::Description &) {
                    _emptyRejected = mesh == nullptr && offsets.empty();
                    _meshesCount = _stats().meshesCount;
                    _next();
                });
            });
            _start(api);
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_bbmin[0] == math::vector3f(-2.5f, -0.5f, -1.5f));
            EXPECT_TRUE(_bbmax[0] == math::vector3f(2.5f, 3.5f, 1.5f));
            EXPECT_TRUE(_offset[0] == math::vector3f(0.0f, 0.0f, 0.0f));
            EXPECT_TRUE(_offsets[0] == Offsets({0, 2, 2}));
            EXPECT_EQ(_vertexCount[0], 4);
            EXPECT_TRUE(_bbmin[1] == math::vector3f(-3.5f, -2.5f, -0.5f));
            EXPECT_TRUE(_bbmax[1] == math::vector3f(1.5f, 1.5f, 2.5f));
            EXPECT_TRUE(_offset[1] == math::vector3f(1.0f, 2.0f, -1.0f));
            EXPECT_TRUE(_offsets[1] == Offsets({0, 2, 2}));
            EXPECT_EQ(_vertexCount[1], 4);
            EXPECT_TRUE(_emptyRejected);
            EXPECT_EQ(_meshesCount, 2);
            return true;
        }

    private:
        static constexpr const char *MESHES[3] = { "resource_provider_tests/bounds_mesh", "resource_provider_tests/offset_mesh", "resource_provider_tests/empty_mesh" };

        static void _put16(Bytes &data, std::initializer_list<std::int16_t> values) {
            for (std::int16_t value : values) {
                data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&value), reinterpret_cast<const std::uint8_t *>(&value) + 2);
            }
        }
        static void _voxel(Bytes &data, std::int16_t x, std::uint8_t scaleY) {
            _put16(data, {x, 0, 0});
            data.insert(data.end(), {1, 0, 1, scaleY, 1, 0});
        }
        static Bytes _mesh(const std::string &config, bool withFrames) {
            Bytes data;
            _put(data, "VOX ");
            _put(data, 0x7f);
            _put(data, 0);
            _put16(data, {-2, 0, -1, 3, 4, 2});
            _put(data, std::uint32_t(config.size()));
            _put(data, config);
            _put(data, withFrames ? 3 : 0);
            if (withFrames) {
                _put(data, 2);
                _voxel(data, -2, 1);
                _voxel(data, 2, 1);
                _put(data, 0);
                _put(data, 3);
                _voxel(data, 0, 1);
                _voxel(data, 1, 0);
                _voxel(data, 3, 1);
            }
            return data;
        }

        math::vector3f _bbmin[2];
        math::vector3f _bbmax[2];
        math::vector3f _offset[2];
        Offsets _offsets[2];
        std::uint32_t _vertexCount[2] = {};
        std::size_t _meshesCount = 0;
        bool _emptyRejected = false;
    };
}

namespace test {
    class resource_provider_ground_vegetation_entries_test : public resource_provider_invalid_files_base {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_ground_vegetation_entries_test>();
        }
        void init(const API &api) override {
            _steps.emplace_back([this] {
                _provider->getOrLoadGround("resource_provider_tests/resource_provider_ground_vegetation_entries_test", [this](const Mesh &, const Texture &, const resource::GroundMapDescription &desc) {
                    for (const resource::GroundMapDescription::Vegetation &item : desc.vegetation) {
                        _mapIndexes.emplace_back(item.mapIndex);
                        _textures.emplace_back(item.texture);
                        for (const auto &frame : item.voxmesh) {
                            const Voxel *voxels = reinterpret_cast<const Voxel *>(frame.second.get());
                            _voxels.emplace_back(voxels, voxels + frame.first);
                        }
                    }
                    _mapEqual = desc.map && std::memcmp(desc.map.get(), _mapPixels().data(), 100) == 0;
                    _next();
                });
            });
            _start(api);
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_mapIndexes == std::vector<std::uint8_t>({0, 1, 0}));
            EXPECT_EQ(_textures.size(), 3);
            EXPECT_NOT_EQ(_textures[0], nullptr);
            EXPECT_EQ(_textures[0]->getWidth(), 4);
            EXPECT_EQ(_textures[0]->getHeight(), 4);
            EXPECT_EQ(_textures[0]->getFormat(), foundation::RenderTextureFormat::R8UN);
            EXPECT_EQ(_textures[1], nullptr);
            EXPECT_NOT_EQ(_textures[2], nullptr);
            EXPECT_EQ(_textures[2]->getWidth(), 4);
            EXPECT_EQ(_textures[2]->getFormat(), foundation::RenderTextureFormat::R8UN);
            EXPECT_EQ(_voxels.size(), 2);
            EXPECT_TRUE(_voxels[0] == std::vector<Voxel>({SOURCE[0], SOURCE[2]}));
            EXPECT_TRUE(_voxels[1] == std::vector<Voxel>({SOURCE[4]}));
            EXPECT_TRUE(_mapEqual);
            return true;
        }

    private:
        struct Voxel {
            std::int16_t x, y, z;
            std::uint8_t color, mask, scaleX, scaleY, scaleZ, reserved;
            bool operator==(const Voxel &other) const { return x == other.x && y == other.y && z == other.z && color == other.color; }
        };

        static constexpr Voxel SOURCE[5] = { {1, 2, 3, 5, 0, 1, 1, 1}, {4, 5, 6, 6, 0, 1, 0, 1}, {7, -8, 9, 7, 0, 2, 1, 1}, {0, 0, 0, 8, 0, 1, 1, 0}, {-10, 11, 12, 9, 0, 1, 1, 3} };

        static std::vector<std::uint8_t> _mapPixels() {
            std::vector<std::uint8_t> result;
            for (std::uint8_t i = 0; i < 25; i++) {
                result.insert(result.end(), {std::uint8_t(10 * i), std::uint8_t(250 - 10 * i), i, 255});
            }
            return result;
        }

        std::vector<std::uint8_t> _mapIndexes;
        std::vector<Texture> _textures;
        std::vector<std::vector<Voxel>> _voxels;
        bool _mapEqual = false;
    };
}

namespace test {
    class resource_provider_ground_map_and_count_test : public resource_provider_invalid_files_base {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_ground_map_and_count_test>();
        }
        void init(const API &api) override {
            _steps.emplace_back([this] {
                _provider->getOrLoadGround("resource_provider_tests/resource_provider_ground_vegetation_nomap", [this](const Mesh &mesh, const Texture &, const resource::GroundMapDescription &desc) {
                    _noMapMesh = mesh;
                    _noMapEmpty = desc.map == nullptr;
                    _noMapVegetation = desc.vegetation.size();
                    _next();
                });
            });
            _steps.emplace_back([this] {
                _provider->getOrLoadGround("resource_provider_tests/resource_provider_ground_vegetation_count", [this](const Mesh &mesh, const Texture &texture, const resource::GroundMapDescription &) {
                    _countLoaded = true;
                    _countMesh = mesh;
                    _countTexture = texture;
                    _groundsCount = _stats().groundsCount;
                    _next();
                });
            });
            _start(api);
        }
        bool testResult(const API &api) override {
            EXPECT_NOT_EQ(_noMapMesh, nullptr);
            EXPECT_TRUE(_noMapEmpty);
            EXPECT_EQ(_noMapVegetation, 3);
            EXPECT_TRUE(_countLoaded);
            EXPECT_EQ(_countMesh, nullptr);
            EXPECT_EQ(_countTexture, nullptr);
            EXPECT_EQ(_groundsCount, 1);
            return true;
        }

    private:
        Mesh _noMapMesh;
        Mesh _countMesh;
        Texture _countTexture;
        std::size_t _noMapVegetation = 0;
        std::size_t _groundsCount = 0;
        bool _noMapEmpty = false;
        bool _countLoaded = false;
    };
}

namespace test {
    class resource_provider_destroyed_while_loading_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<resource_provider_destroyed_while_loading_test>();
        }
        void init(const API &api) override {
            using Texture = foundation::RenderTexturePtr;
            using Mesh = foundation::RenderDataPtr;
            api.platform->setSuppressOutput(true, false);
            resource::ResourceProviderPtr first = resource::ResourceProvider::instance(api.platform, api.rendering);
            first->getOrLoadTexture(TEXTURE, [this](const Texture &) { _releasedCalls++; });
            first->getOrLoadCubeTexture(CUBE, [this](const Texture &) { _releasedCalls++; });
            first->getOrLoadVoxelMesh(MESH, [this](const Mesh &, const std::vector<std::uint32_t> &, const util::Description &) { _releasedCalls++; });
            first->getOrLoadGround(GROUND, [this](const Mesh &, const Texture &, const resource::GroundMapDescription &) { _releasedCalls++; });
            first->getOrLoadEmitter(EMITTER, [this](const util::Description &, const Texture &, const Texture &) { _releasedCalls++; });
            first->getOrLoadDescription(DESCRIPTION, [this](const util::Description &) { _releasedCalls++; });
            first->update(0.0f);
            _queued = first->getStatistics().queuedCallsCount;
            first = nullptr;

            _second = resource::ResourceProvider::instance(api.platform, api.rendering);
            _second->getOrLoadVoxelMesh(MESH, [this](const Mesh &, const std::vector<std::uint32_t> &, const util::Description &) { _releasedCalls += _second == nullptr; });
            api.platform->loadFile((std::string(MESH) + ".vxm").data(), [this, api](ByteDataPtr &&, std::size_t) {
                _second = nullptr;
                const resource::ResourceProviderPtr &provider = api.resourceProvider;
                provider->removeTexture(TEXTURE);
                provider->removeCubeTexture(CUBE);
                provider->removeMesh(MESH);
                provider->removeGround(GROUND);
                provider->removeEmitter(EMITTER);
                provider->removeDescription(DESCRIPTION);
                provider->getOrLoadTexture(TEXTURE, [this](const Texture &texture) { _texture = texture; });
                provider->getOrLoadCubeTexture(CUBE, [this](const Texture &texture) { _cube = texture; });
                provider->getOrLoadVoxelMesh(MESH, [this](const Mesh &, const std::vector<std::uint32_t> &frameOffsets, const util::Description &) {
                    _frameOffsets = frameOffsets;
                });
                provider->getOrLoadGround(GROUND, [this](const Mesh &mesh, const Texture &, const resource::GroundMapDescription &) { _ground = mesh; });
                provider->getOrLoadEmitter(EMITTER, [this](const util::Description &, const Texture &map, const Texture &) { _emitterMap = map; });
                provider->getOrLoadDescription(DESCRIPTION, [this](const util::Description &desc) { _descValue = desc.getInteger("i", 0); });
            });
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_queued, 5);
            EXPECT_EQ(_second, nullptr);
            EXPECT_EQ(_releasedCalls, 0);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_texture->getWidth(), 32);
            EXPECT_NOT_EQ(_cube, nullptr);
            EXPECT_EQ(_cube->getWidth(), 4);
            EXPECT_EQ(_frameOffsets.size(), 2);
            EXPECT_NOT_EQ(_ground, nullptr);
            EXPECT_NOT_EQ(_emitterMap, nullptr);
            EXPECT_EQ(_emitterMap->getWidth(), 2);
            EXPECT_EQ(_descValue, 7);
            return true;
        }

    private:
        static constexpr const char *TEXTURE = "resource_provider_tests/resource_provider_texture_loading_test";
        static constexpr const char *CUBE = "resource_provider_tests/resource_provider_cube_texture_loading_test";
        static constexpr const char *MESH = "resource_provider_tests/resource_provider_voxel_mesh_loading_test";
        static constexpr const char *GROUND = "resource_provider_tests/resource_provider_ground_loading_test";
        static constexpr const char *EMITTER = "resource_provider_tests/resource_provider_emitter_loading_test";
        static constexpr const char *DESCRIPTION = "resource_provider_tests/resource_provider_description_loading_test";

        resource::ResourceProviderPtr _second;
        foundation::RenderTexturePtr _texture;
        foundation::RenderTexturePtr _cube;
        foundation::RenderTexturePtr _emitterMap;
        foundation::RenderDataPtr _ground;
        std::vector<std::uint32_t> _frameOffsets;
        std::int64_t _descValue = 0;
        std::size_t _queued = 0;
        std::size_t _releasedCalls = 0;
    };
}

namespace test {
    void registerResourceProviderTests(TestRunner& runner) {
        REGISTER_UNIT_TEST(resource_provider_non_uniquity_test);
        REGISTER_UNIT_TEST(resource_provider_prefabs_test);
        REGISTER_UNIT_TEST(resource_provider_prefabs_replace_test);
        REGISTER_STEP_TEST(resource_provider_texture_loading_test);
        REGISTER_STEP_TEST(resource_provider_texture_info_and_remove_test);
        REGISTER_STEP_TEST(resource_provider_cube_texture_loading_test);
        REGISTER_STEP_TEST(resource_provider_description_loading_test);
        REGISTER_STEP_TEST(resource_provider_description_reload_test);
        REGISTER_STEP_TEST(resource_provider_voxel_mesh_loading_test);
        REGISTER_STEP_TEST(resource_provider_voxel_mesh_scale_test);
        REGISTER_STEP_TEST(resource_provider_emitter_loading_test);
        REGISTER_STEP_TEST(resource_provider_ground_loading_test);
        REGISTER_STEP_TEST(resource_provider_statistics_test);
        REGISTER_STEP_TEST(resource_provider_mixed_requests_queue_test);
        REGISTER_STEP_TEST(resource_provider_missing_texture_test);
        REGISTER_STEP_TEST(resource_provider_all_types_statistics_test);
        REGISTER_STEP_TEST(resource_provider_texture_unsupported_formats_test);
        REGISTER_STEP_TEST(resource_provider_invalid_emitter_and_description_test);
        REGISTER_STEP_TEST(resource_provider_invalid_ground_and_mesh_test);
        REGISTER_STEP_TEST(resource_provider_voxel_mesh_offset_and_bounds_test);
        REGISTER_STEP_TEST(resource_provider_ground_vegetation_entries_test);
        REGISTER_STEP_TEST(resource_provider_ground_map_and_count_test);
        REGISTER_STEP_TEST(resource_provider_destroyed_while_loading_test);
        REGISTER_PIXEL_TEST("resource_provider_tests", resource_provider_cube_texture_faces_test);
        REGISTER_PIXEL_TEST("resource_provider_tests", resource_provider_texture_rgba8_texels_test);
        REGISTER_PIXEL_TEST("resource_provider_tests", resource_provider_texture_lum8_texels_test);
        REGISTER_PIXEL_TEST("resource_provider_tests", resource_provider_cube_texture_lum8_test);
        REGISTER_PIXEL_TEST("resource_provider_tests", resource_provider_emitter_map_texels_and_shared_texture_test);
    }
}
