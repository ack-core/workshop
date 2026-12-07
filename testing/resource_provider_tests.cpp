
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
            EXPECT_EQ(_info->sizeX, 2);
            EXPECT_EQ(_info->sizeY, 3);
            EXPECT_EQ(_info->sizeZ, 4);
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
            EXPECT_EQ(_info->sizeX, 2);
            EXPECT_EQ(_info->sizeY, 1);
            EXPECT_EQ(_info->sizeZ, 3);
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
    }
}
