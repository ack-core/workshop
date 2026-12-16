
#include "resource_provider.h"
#include "resource_list.h"
#include "foundation/layouts.h"

#include "thirdparty/upng/upng.h"

#include <list>
#include <memory>

namespace {
    const std::unique_ptr<util::Description> NOT_FOUND_PREFAB;

    struct TextureAsyncContext {
        ByteDataPtr data;
        std::uint32_t w, h, bytesPerPixel;
        foundation::RenderTextureFormat format;
    };
    struct MeshAsyncContext {
        struct Voxel {
            std::int16_t positionX, positionY, positionZ;
            std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
        };
        struct VTXMVOX {
            std::int16_t positionX, positionY, positionZ;
            std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
        };
        util::Description description;
        std::vector<VTXMVOX> voxels;
        std::vector<std::uint32_t> frameOffsets;
    };
    struct GroundAsyncContext {
        struct Vertex {
            float x, y, z;
            float nx, ny, nz;
            float u, v;
        };
        struct VGEntry {
            enum class SourceType {
                TEXTURE = 0,
                VOXMESH,
            };
            util::Description description;
            SourceType sourceType = SourceType::TEXTURE;
            std::vector<std::pair<math::vector2i, ByteDataPtr>> sourceData;
            std::uint8_t mapIndex = 0;
            std::int64_t color = 0;

            VGEntry(const util::Description &desc) : description(desc), color(desc.getInteger("color", 0)) {}
            VGEntry(VGEntry &&) = default;
            VGEntry &operator=(VGEntry &&) = default;
        };

        math::vector2i textureSize;
        ByteDataPtr textureData;
        ByteDataPtr mapData;
        std::vector<Vertex> vertexes;
        std::vector<std::uint32_t> indexes;
        std::vector<VGEntry> vg;
    };

    static_assert(sizeof(MeshAsyncContext::VTXMVOX) == 12, "");
    
    // TODO: unify return values among read*

    const char *readTexture(TextureAsyncContext &ctx, const std::uint8_t *data, std::size_t len) {
        const char *error = "is not a valid png file";
        upng_t *upng = upng_new_from_bytes(data, (unsigned long)(len));
        if (upng != nullptr && *reinterpret_cast<const unsigned *>(data) == UPNG_HEAD && upng_decode(upng) == UPNG_EOK) {
            error = "must have a valid format (rgba8, lum8)";
            ctx.format = foundation::RenderTextureFormat::UNKNOWN;

            if (upng_get_format(upng) == UPNG_RGBA8) {
                ctx.format = foundation::RenderTextureFormat::RGBA8UN;
                ctx.bytesPerPixel = 4;
            }
            else if (upng_get_format(upng) == UPNG_LUMINANCE8) {
                ctx.format = foundation::RenderTextureFormat::R8UN;
                ctx.bytesPerPixel = 1;
            }

            if (ctx.format != foundation::RenderTextureFormat::UNKNOWN) {
                ctx.w = upng_get_width(upng);
                ctx.h = upng_get_height(upng);
                ctx.data = std::make_unique<std::uint8_t[]>(ctx.w * ctx.h * ctx.bytesPerPixel);
                std::memcpy(ctx.data.get(), upng_get_buffer(upng), ctx.w * ctx.h * ctx.bytesPerPixel);
                error = nullptr;
            }
        }
        if (upng != nullptr) {
            upng_free(upng);
        }
        return error;
    }

    bool readEmitter(const std::uint8_t *data, util::Description &desc, size_t &read) {
        const std::uint8_t *origin = data;
        if (memcmp(data, "EMTR", 4) == 0) {
            const std::size_t descLen = *(std::uint32_t *)(data + 4) - 4;
            const std::uint8_t *src = data + 8;
            desc = util::Description::parse(src, descLen);
            read = 8 + descLen;
            return true;
        }
        return false;
    }

    void readMesh(MeshAsyncContext &ctx, const std::uint8_t *data) {
        ctx.voxels.clear();
        ctx.frameOffsets.clear();

        if (memcmp(data, "VOX ", 4) == 0) {
            if (*(std::int32_t *)(data + 4) == 0x7f) { // vox made by gen_meshes.py
                const std::int16_t *bounds = (std::int16_t *)(data + 12);
                data += 24;
                const std::uint32_t cfglen = *(std::uint32_t *)(data + 0);
                ctx.description = util::Description::parse((const std::uint8_t *)(data + 4), cfglen);
                data += 4 + cfglen;
                const math::vector3f originOffset = ctx.description.getVector3f("offset", {});
                const math::vector3f shift = math::vector3f(0.5f, 0.5f, 0.5f) + originOffset;
                ctx.description.setVector3f("bbmin", math::vector3f(bounds[0], bounds[1], bounds[2]) - shift);
                ctx.description.setVector3f("bbmax", math::vector3f(bounds[3], bounds[4], bounds[5]) - shift);

                std::uint32_t frameCount = *(std::uint32_t *)data;
                ctx.frameOffsets.resize(frameCount);
                data += sizeof(std::uint32_t);

                for (std::uint32_t f = 0; f < frameCount; f++) {
                    const std::uint32_t voxelCount = *(std::uint32_t *)data;
                    data += sizeof(std::uint32_t);
                    ctx.frameOffsets[f] = std::uint32_t(ctx.voxels.size());

                    for (std::uint32_t i = 0; i < voxelCount; i++) {
                        const MeshAsyncContext::Voxel &src = *(MeshAsyncContext::Voxel *)data;
                        data += sizeof(MeshAsyncContext::Voxel);

                        if (src.scaleX && src.scaleY && src.scaleZ) {
                            MeshAsyncContext::VTXMVOX &voxel = ctx.voxels.emplace_back();
                            voxel.positionX = src.positionX - std::int16_t(originOffset.x);
                            voxel.positionY = src.positionY - std::int16_t(originOffset.y);
                            voxel.positionZ = src.positionZ - std::int16_t(originOffset.z);
                            voxel.colorIndex = src.colorIndex;
                            voxel.mask = src.mask;
                            voxel.scaleX = src.scaleX;
                            voxel.scaleY = src.scaleY;
                            voxel.scaleZ = src.scaleZ;
                        }
                    }
                }
            }
        }
    }

    void readGround(GroundAsyncContext &ctx, const std::uint8_t *data, std::size_t len) {
        const std::uint8_t *binstart = data;
        
        if (memcmp(data, "GROUND", 6) == 0) {
            data += 16;
            const int sizeX = *(int *)(data + 0);
            const int sizeY = *(int *)(data + 4);
            const int sizeZ = *(int *)(data + 8);
            data += 12;
            
            ctx.vg.reserve(4);
            
            const int descLen = *(int *)(data + 0);
            util::Description vg = util::Description::parse((const std::uint8_t *)(data + 4), descLen);
            for (auto &item : vg.getDescriptions("vegetation")) {
                GroundAsyncContext::VGEntry &entry = ctx.vg.emplace_back(*item);
                entry.mapIndex = std::uint8_t(ctx.vg.size() - 1);
                for (const GroundAsyncContext::VGEntry &prev : ctx.vg) {
                    if (prev.color == entry.color) {
                        entry.mapIndex = prev.mapIndex;
                        break;
                    }
                }
            }
            data += 4 + descLen;
            
            const int vxcnt = *(int *)(data + 0);
            const int ixcnt = *(int *)(data + 4);
            data += 8;
            
            ctx.vertexes.reserve(vxcnt);
            ctx.indexes.reserve(ixcnt);
            
            for (int i = 0; i < vxcnt; i++) {
                ctx.vertexes.emplace_back(reinterpret_cast<const GroundAsyncContext::Vertex *>(data)[i]);
            }
            data += sizeof(GroundAsyncContext::Vertex) * vxcnt;
            for (int i = 0; i < ixcnt; i++) {
                ctx.indexes.emplace_back(reinterpret_cast<const std::uint32_t *>(data)[i]);
            }
            data += sizeof(std::uint32_t) * ixcnt;
            const std::uint32_t vgEntriesCount = *(std::uint32_t *)(data + 0);
            const std::uint32_t textureOffset = *(std::uint32_t *)(data + 4);
            const std::uint32_t textureLen = *(std::uint32_t *)(data + 8);
            const std::uint32_t mapOffset = *(std::uint32_t *)(data + 12);
            const std::uint32_t mapLen = *(std::uint32_t *)(data + 16);
            data += 5 * sizeof(std::uint32_t);
            
            upng_t *upng = upng_new_from_bytes(binstart + textureOffset, (unsigned long)textureLen);
            if (upng != nullptr) {
                if (*reinterpret_cast<const std::uint32_t *>(binstart + textureOffset) == UPNG_HEAD && upng_decode(upng) == UPNG_EOK && upng_get_format(upng) == UPNG_LUMINANCE8) {
                    ctx.textureSize = math::vector2i(upng_get_width(upng), upng_get_height(upng));
                    ctx.textureData = std::make_unique<std::uint8_t[]>(ctx.textureSize.x * ctx.textureSize.y);
                    std::memcpy(ctx.textureData.get(), upng_get_buffer(upng), ctx.textureSize.x * ctx.textureSize.y);
                }
                
                upng_free(upng);
            }
            if (ctx.textureData && ctx.vg.size() == vgEntriesCount) {
                upng_t *upng = upng_new_from_bytes(binstart + mapOffset, (unsigned long)mapLen);
                if (upng != nullptr) {
                    const math::vector2i mapSize = math::vector2i(ctx.textureSize.x + 1, ctx.textureSize.y + 1);
                    if (*reinterpret_cast<const std::uint32_t *>(binstart + mapOffset) == UPNG_HEAD && upng_decode(upng) == UPNG_EOK && upng_get_format(upng) == UPNG_RGBA8) {
                        ctx.mapData = std::make_unique<std::uint8_t[]>(mapSize.x * mapSize.y * 4);
                        std::memcpy(ctx.mapData.get(), upng_get_buffer(upng), mapSize.x * mapSize.y * 4);
                    }
                    
                    upng_free(upng);
                }
                for (std::uint32_t i = 0; i < vgEntriesCount; i++) {
                    ctx.vg[i].sourceType = GroundAsyncContext::VGEntry::SourceType(ctx.vg[i].description.getInteger("geometry", 0) == 2);
                    const std::uint32_t vgSourceOffset = *(std::uint32_t *)(data + 0);
                    const std::uint32_t vgSourceLen = *(std::uint32_t *)(data + 4);
                    data += 8;
                    
                    if (vgSourceLen) {
                        if (ctx.vg[i].sourceType == GroundAsyncContext::VGEntry::SourceType::TEXTURE) {
                            upng_t *upng = upng_new_from_bytes(binstart + vgSourceOffset, (unsigned long)vgSourceLen);
                            if (upng != nullptr) {
                                if (*reinterpret_cast<const std::uint32_t *>(binstart + vgSourceOffset) == UPNG_HEAD && upng_decode(upng) == UPNG_EOK && upng_get_format(upng) == UPNG_LUMINANCE8) {
                                    int w = upng_get_width(upng);
                                    int h = upng_get_height(upng);
                                    const std::unique_ptr<std::uint8_t[]> &ptr = ctx.vg[i].sourceData.emplace_back(std::make_pair(math::vector2i(w, h), std::make_unique<std::uint8_t[]>(w * h))).second;
                                    std::memcpy(ptr.get(), upng_get_buffer(upng), w * h);
                                }
                                
                                upng_free(upng);
                            }
                        }
                        if (ctx.vg[i].sourceType == GroundAsyncContext::VGEntry::SourceType::VOXMESH) {
                            const std::uint8_t *voxptr = binstart + vgSourceOffset;
                            const std::uint32_t frameCount = *(std::uint32_t *)voxptr;
                            voxptr += 4;
                            
                            for (std::uint32_t frame = 0; frame < frameCount; frame++) {
                                const std::uint32_t voxelCount = *(std::uint32_t *)voxptr;
                                std::pair<math::vector2i, ByteDataPtr> &entry = ctx.vg[i].sourceData.emplace_back(std::make_pair(math::vector2i(0, 0), std::make_unique<std::uint8_t[]>(sizeof(MeshAsyncContext::VTXMVOX) * voxelCount)));
                                const MeshAsyncContext::Voxel *src = (const MeshAsyncContext::Voxel *)(voxptr + 4);
                                MeshAsyncContext::VTXMVOX *voxels = reinterpret_cast<MeshAsyncContext::VTXMVOX *>(entry.second.get());

                                for (std::uint32_t c = 0; c < voxelCount; c++) {
                                    if (src[c].scaleX && src[c].scaleY && src[c].scaleZ) {
                                        MeshAsyncContext::VTXMVOX &voxel = voxels[entry.first.x++];
                                        voxel.positionX = src[c].positionX;
                                        voxel.positionY = src[c].positionY;
                                        voxel.positionZ = src[c].positionZ;
                                        voxel.colorIndex = src[c].colorIndex;
                                        voxel.mask = src[c].mask;
                                        voxel.scaleX = src[c].scaleX;
                                        voxel.scaleY = src[c].scaleY;
                                        voxel.scaleZ = src[c].scaleZ;
                                    }
                                }

                                voxptr += sizeof(MeshAsyncContext::Voxel) * voxelCount + 4;
                            }
                        }
                    }
                }
                return;
            }

            ctx.indexes.clear();
            ctx.vertexes.clear();
            ctx.textureData = nullptr;
            ctx.mapData = nullptr;
        }
    }

    bool readPrefabs(std::unordered_map<std::string, std::unique_ptr<util::Description>> &prefabs, const std::uint8_t *data, std::size_t length) {
        if (data && length >= 12 && memcmp(data, "PREFABS!", 4) == 0) {
            std::uint32_t prefabsCount = *(std::uint32_t *)(data + 8);
            data += 12;
            prefabs.clear();
            
            for (std::uint32_t i = 0; i < prefabsCount; i++) {
                std::string prefabPath = reinterpret_cast<const char *>(data + 4);
                data += *(std::uint32_t *)(data + 0);
                const std::size_t descLen = *(std::uint32_t *)(data + 0) - 4;
                prefabs.emplace(std::move(prefabPath), std::make_unique<util::Description>(util::Description::parse(data + 4, descLen)));
                data += *(std::uint32_t *)(data + 0);
            }
            
            return true;
        }

        return false;
    }
}

namespace resource {
    class ResourceProviderImpl : public std::enable_shared_from_this<ResourceProviderImpl>, public ResourceProvider {
    public:
        ResourceProviderImpl(
            const foundation::PlatformInterfacePtr &platform,
            const foundation::RenderingInterfacePtr &rendering
        );
        ~ResourceProviderImpl() override;
        
        auto getTextureInfo(const char *texPath) -> const TextureInfo * override;
        auto getMeshInfo(const char *voxPath) -> const MeshInfo * override;
        auto getGroundInfo(const char *groundPath) -> const GroundInfo * override;
        
        void getOrLoadTexture(const char *texPath, util::callback<void(const foundation::RenderTexturePtr &)> &&completion) override;
        void getOrLoadCubeTexture(const char *texPath, util::callback<void(const foundation::RenderTexturePtr &)> &&completion) override;
        void getOrLoadVoxelMesh(const char *meshPath, util::callback<void(const foundation::RenderDataPtr &, const std::vector<std::uint32_t> &, const util::Description &)> &&completion) override;
        void getOrLoadGround(const char *groundPath, util::callback<void(const foundation::RenderDataPtr &, const foundation::RenderTexturePtr &, const GroundMapDescription &)> &&completion) override;
        void getOrLoadEmitter(const char *descPath, util::callback<void(const util::Description &, const foundation::RenderTexturePtr &, const foundation::RenderTexturePtr &)> &&completion) override;
        void getOrLoadDescription(const char *descPath, util::callback<void(const util::Description &)> &&completion) override;
        
        bool setPrefabsData(const std::uint8_t *data, std::size_t length) override;
        auto getPrefab(const char *prefabPath) -> const std::unique_ptr<util::Description> & override;
        
        void removeTexture(const char *texturePath) override;
        void removeCubeTexture(const char *texturePath) override;
        void removeMesh(const char *meshPath) override;
        void removeGround(const char *groundPath) override;
        void removeEmitter(const char *configPath) override;
        void removeDescription(const char *descPath) override;
        
        void update(float dtSec) override;
        auto getStatistics() const -> const StatInfo & override;
        
    private:
        const std::shared_ptr<foundation::PlatformInterface> _platform;
        const std::shared_ptr<foundation::RenderingInterface> _rendering;
        
        struct TextureData : public TextureInfo { // TODO: remove parent
            foundation::RenderTexturePtr ptr;
            bool outdated = false;
        };
        struct VoxelMesh {
            foundation::RenderDataPtr voxels;
            std::vector<std::uint32_t> frameOffsets;
            util::Description description;
            bool outdated = false;
        };
        struct GroundMesh {
            foundation::RenderDataPtr data;
            foundation::RenderTexturePtr texture;
            GroundMapDescription mapDesc;
            bool outdated = false;
        };
        struct Emitter {
            util::Description params;
            foundation::RenderTexturePtr map;
            foundation::RenderTexturePtr texture;
            bool outdated = false;
        };
        struct Description {
            util::Description desc;
            bool outdated = false;
        };
        
        std::unordered_map<std::string, TextureData> _textures;
        std::unordered_map<std::string, TextureData> _cubeTextures;
        std::unordered_map<std::string, VoxelMesh> _meshes;
        std::unordered_map<std::string, GroundMesh> _grounds;
        std::unordered_map<std::string, Emitter> _emitters;
        std::unordered_map<std::string, Description> _descriptions;

        std::unordered_map<std::string, std::unique_ptr<util::Description>> _prefabs;
        StatInfo _statistics;

        struct QueueEntryTexture {
            std::string texPath;
            util::callback<void(const foundation::RenderTexturePtr &)> callbackPtr;
        };
        struct QueueEntryMesh {
            std::string meshPath;
            util::callback<void(const foundation::RenderDataPtr &, const std::vector<std::uint32_t> &, const util::Description &)> callback;
        };
        struct QueueEntryGround {
            std::string groundPath;
            util::callback<void(const foundation::RenderDataPtr &, const foundation::RenderTexturePtr &, const GroundMapDescription &)> callback;
        };
        struct QueueEntryEmitter {
            std::string descPath;
            util::callback<void(const util::Description &, const foundation::RenderTexturePtr &, const foundation::RenderTexturePtr &)> callback;
        };
        struct QueueEntryDescription {
            std::string descPath;
            util::callback<void(const util::Description &)> callback;
        };

        std::list<QueueEntryTexture> _callsQueueTexture;
        std::list<QueueEntryTexture> _callsQueueCubeTexture;
        std::list<QueueEntryMesh> _callsQueueMesh;
        std::list<QueueEntryGround> _callsQueueGround;
        std::list<QueueEntryEmitter> _callsQueueEmitter;
        std::list<QueueEntryDescription> _callsQueueDescription;

        bool _asyncInProgress;
    };
    
    ResourceProviderImpl::ResourceProviderImpl(
        const foundation::PlatformInterfacePtr &platform,
        const foundation::RenderingInterfacePtr &rendering
    )
    : _platform(platform)
    , _rendering(rendering)
    , _asyncInProgress(false)
    {}
    
    ResourceProviderImpl::~ResourceProviderImpl() {
    
    }
    
    const TextureInfo *ResourceProviderImpl::getTextureInfo(const char *texPath) {
        auto index = TEXTURES_LIST.find(texPath);
        return index != TEXTURES_LIST.end() ? &index->second : nullptr;
    }
    
    const MeshInfo *ResourceProviderImpl::getMeshInfo(const char *voxPath) {
        auto index = MESHES_LIST.find(voxPath);
        return index != MESHES_LIST.end() ? &index->second : nullptr;
    }
    
    const GroundInfo *ResourceProviderImpl::getGroundInfo(const char *groundPath) {
        auto index = GROUNDS_LIST.find(groundPath);
        return index != GROUNDS_LIST.end() ? &index->second : nullptr;
    }
    
    void ResourceProviderImpl::getOrLoadTexture(const char *texPath, util::callback<void(const foundation::RenderTexturePtr &)> &&completion) {
        if (_asyncInProgress) {
            _callsQueueTexture.emplace_back(QueueEntryTexture {
                .texPath = texPath,
                .callbackPtr = std::move(completion)
            });
            
            return;
        }
        
        std::string path = std::string(texPath);
        
        auto index = _textures.find(path);
        if (index != _textures.end() && index->second.outdated == false) {
            completion(index->second.ptr);
        }
        else {
            _asyncInProgress = true;
            _platform->loadFile((path + ".png").data(), [weak = weak_from_this(), path, completion = std::move(completion)](ByteDataPtr &&mem, std::size_t len) mutable {
                if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                    if (len) {
                        self->_platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<TextureAsyncContext>>([weak, path, mem = std::move(mem), len](TextureAsyncContext &ctx) {
                            //--- worker thread ---
                            if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                                if (const char *error = readTexture(ctx, mem.get(), len)) {
                                    self->_platform->logError("[TextureProviderImpl::getOrLoadTexture] '%s' %s", path.data(), error);
                                }
                            }
                            //--- worker thread ---
                        },
                        [weak, path, completion = std::move(completion)](TextureAsyncContext &ctx) {
                            if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                                self->_asyncInProgress = false;
                                
                                if (ctx.data) {
                                    self->_textures.erase(path);
                                    TextureData &texture = self->_textures.emplace(path, TextureData{ctx.w, ctx.h, ctx.format}).first->second;
                                    texture.ptr = self->_rendering->createTexture(ctx.format, ctx.w, ctx.h, {ctx.data.get()});
                                    completion(texture.ptr);
                                }
                                else {
                                    self->_platform->logError("[TextureProviderImpl::getOrLoadTexture] Async operation has failed for file '%s'", path.data());
                                    completion(nullptr);
                                }
                            }
                        }));
                    }
                    else {
                        self->_asyncInProgress = false;
                        self->_platform->logError("[TextureProviderImpl::getOrLoadTexture] Unable to find file '%s'", path.data());
                        completion(nullptr);
                    }
                }
            });
        }
    }

    void ResourceProviderImpl::getOrLoadCubeTexture(const char *texPath, util::callback<void(const foundation::RenderTexturePtr &)> &&completion) {
        if (_asyncInProgress) {
            _callsQueueCubeTexture.emplace_back(QueueEntryTexture {
                .texPath = texPath,
                .callbackPtr = std::move(completion)
            });

            return;
        }

        std::string path = std::string(texPath);

        auto index = _cubeTextures.find(path);
        if (index != _cubeTextures.end() && index->second.outdated == false) {
            completion(index->second.ptr);
        }
        else {
            _asyncInProgress = true;
            _platform->loadFile((path + ".png").data(), [weak = weak_from_this(), path, completion = std::move(completion)](ByteDataPtr &&mem, std::size_t len) mutable {
                if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                    if (len) {
                        self->_platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<TextureAsyncContext>>([weak, path, mem = std::move(mem), len](TextureAsyncContext &ctx) {
                            //--- worker thread ---
                            if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                                if (const char *error = readTexture(ctx, mem.get(), len)) {
                                    self->_platform->logError("[TextureProviderImpl::getOrLoadCubeTexture] '%s' %s", path.data(), error);
                                }
                                else if (ctx.w != 6 * ctx.h) {
                                    self->_platform->logError("[TextureProviderImpl::getOrLoadCubeTexture] '%s' width must be 6 times its height", path.data());
                                    ctx.data = nullptr;
                                }
                                else {
                                    const std::uint32_t faceRowSize = ctx.h * ctx.bytesPerPixel;
                                    ByteDataPtr faces = std::make_unique<std::uint8_t[]>(ctx.w * ctx.h * ctx.bytesPerPixel);

                                    for (std::uint32_t f = 0; f < 6; f++) {
                                        for (std::uint32_t y = 0; y < ctx.h; y++) {
                                            std::memcpy(faces.get() + (f * ctx.h + y) * faceRowSize, ctx.data.get() + (y * 6 + f) * faceRowSize, faceRowSize);
                                        }
                                    }

                                    ctx.data = std::move(faces);
                                    ctx.w = ctx.h;
                                }
                            }
                            //--- worker thread ---
                        },
                        [weak, path, completion = std::move(completion)](TextureAsyncContext &ctx) {
                            if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                                self->_asyncInProgress = false;

                                if (ctx.data) {
                                    const std::uint32_t faceSize = ctx.w * ctx.h * ctx.bytesPerPixel;
                                    const void *faces[6];
                                    for (std::uint32_t f = 0; f < 6; f++) {
                                        faces[f] = ctx.data.get() + f * faceSize;
                                    }

                                    self->_cubeTextures.erase(path);
                                    TextureData &texture = self->_cubeTextures.emplace(path, TextureData{ctx.w, ctx.h, ctx.format}).first->second;
                                    texture.ptr = self->_rendering->createCubeTexture(ctx.format, ctx.w, ctx.h, faces);
                                    completion(texture.ptr);
                                }
                                else {
                                    self->_platform->logError("[TextureProviderImpl::getOrLoadCubeTexture] Async operation has failed for file '%s'", path.data());
                                    completion(nullptr);
                                }
                            }
                        }));
                    }
                    else {
                        self->_asyncInProgress = false;
                        self->_platform->logError("[TextureProviderImpl::getOrLoadCubeTexture] Unable to find file '%s'", path.data());
                        completion(nullptr);
                    }
                }
            });
        }
    }

    void ResourceProviderImpl::getOrLoadVoxelMesh(const char *meshPath, util::callback<void(const foundation::RenderDataPtr &, const std::vector<std::uint32_t> &, const util::Description &)> &&completion) {
        if (_asyncInProgress) {
            _callsQueueMesh.emplace_back(QueueEntryMesh {
                .meshPath = meshPath,
                .callback = std::move(completion)
            });
            
            return;
        }
        
        std::string path = std::string(meshPath);

        auto index = _meshes.find(path);
        if (index != _meshes.end() && index->second.outdated == false) {
            completion(index->second.voxels, index->second.frameOffsets, index->second.description);
        }
        else {
            _asyncInProgress = true;
            _platform->loadFile((path + ".vxm").data(), [weak = weak_from_this(), path, completion = std::move(completion)](std::unique_ptr<uint8_t[]> &&mem, std::size_t len) mutable {
                if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                    if (len) {
                        self->_platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<MeshAsyncContext>>([weak, path, mem = std::move(mem), len](MeshAsyncContext &ctx) {
                            //--- worker thread ---
                            if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                                readMesh(ctx, mem.get());
                            }
                            //--- worker thread ---
                        },
                        [weak, path, completion = std::move(completion)](MeshAsyncContext &ctx) {
                            if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                                self->_asyncInProgress = false;
                                
                                if (ctx.frameOffsets.size()) {
                                    foundation::RenderDataPtr voxels = self->_rendering->createData(layouts::VTXMVOX, ctx.voxels.data(), std::uint32_t(ctx.voxels.size()));
                                    self->_meshes.erase(path);
                                    const VoxelMesh &result = self->_meshes.emplace(path, VoxelMesh{std::move(voxels), std::move(ctx.frameOffsets), std::move(ctx.description)}).first->second;
                                    completion(result.voxels, result.frameOffsets, result.description);
                                }
                                else {
                                    self->_platform->logError("[ResourceProviderImpl::getOrLoadVoxelMesh] '%s' is not a valid vxm file", path.data());
                                    completion(nullptr, {}, {});
                                }
                            }
                        }));
                    }
                    else {
                        self->_asyncInProgress = false;
                        self->_platform->logError("[ResourceProviderImpl::getOrLoadVoxelMesh] Unable to find file '%s'", path.data());
                        completion(nullptr, {}, {});
                    }
                }
            });
        }
    }
    
    void ResourceProviderImpl::getOrLoadGround(const char *groundPath, util::callback<void(const foundation::RenderDataPtr &, const foundation::RenderTexturePtr &, const GroundMapDescription &)> &&completion) {
        if (_asyncInProgress) {
            _callsQueueGround.emplace_back(QueueEntryGround {
                .groundPath = groundPath,
                .callback = std::move(completion)
            });
            
            return;
        }
        
        std::string path = std::string(groundPath);
        
        auto index = _grounds.find(path);
        if (index != _grounds.end() && index->second.outdated == false) {
            completion(index->second.data, index->second.texture, index->second.mapDesc);
        }
        else {
            _asyncInProgress = true;
            _platform->loadFile((path + ".grd").data(), [weak = weak_from_this(), path, completion = std::move(completion)](std::unique_ptr<uint8_t[]> &&mem, std::size_t len) mutable {
                if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                    if (len) {
                        self->_platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<GroundAsyncContext>>([weak, path, mem = std::move(mem), len](GroundAsyncContext &ctx) {
                            //--- worker thread ---
                            if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                                readGround(ctx, mem.get(), len);
                            }
                            //--- worker thread ---
                        },
                        [weak, path, completion = std::move(completion)](GroundAsyncContext &ctx) {
                            if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                                self->_asyncInProgress = false;

                                if (ctx.textureData && ctx.indexes.size()) {
                                    const std::uint32_t vcnt = std::uint32_t(ctx.vertexes.size());
                                    const std::uint32_t icnt = std::uint32_t(ctx.indexes.size());
                                    
                                    self->_grounds.erase(path);
                                    GroundMesh &groundMesh = self->_grounds.emplace(path, GroundMesh{}).first->second;
                                    groundMesh.texture = self->_rendering->createTexture(foundation::RenderTextureFormat::R8UN, ctx.textureSize.x, ctx.textureSize.y, {ctx.textureData.get()});
                                    groundMesh.data = self->_rendering->createData(layouts::VTXNRMUV, ctx.vertexes.data(), vcnt, ctx.indexes.data(), icnt);
                                    groundMesh.mapDesc.vegetation.reserve(ctx.vg.size());
                                    groundMesh.mapDesc.map = std::move(ctx.mapData);
                                    for (GroundAsyncContext::VGEntry &item : ctx.vg) {
                                        if (item.sourceData.size()) {
                                            GroundMapDescription::Vegetation &newVG = groundMesh.mapDesc.vegetation.emplace_back(GroundMapDescription::Vegetation {});
                                            newVG.description = std::move(item.description);
                                            newVG.mapIndex = item.mapIndex;
                                            
                                            if (item.sourceType == GroundAsyncContext::VGEntry::SourceType::TEXTURE) {
                                                const math::vector2i txsize = item.sourceData[0].first;
                                                newVG.texture = self->_rendering->createTexture(foundation::RenderTextureFormat::R8UN, txsize.x, txsize.y, {item.sourceData[0].second.get()});
                                            }
                                            if (item.sourceType == GroundAsyncContext::VGEntry::SourceType::VOXMESH) {
                                                for (auto &frame : item.sourceData) {
                                                    newVG.voxmesh.emplace_back(std::make_pair(frame.first.x, std::move(frame.second)));
                                                }
                                            }
                                        }
                                    }
                                    completion(groundMesh.data, groundMesh.texture, groundMesh.mapDesc);
                                }
                                else {
                                    self->_platform->logError("[ResourceProviderImpl::getOrLoadGround] failed to load ground file '%s'", path.data());
                                    completion(nullptr, nullptr, {});
                                }
                            }
                        }));

                    }
                    else {
                        self->_asyncInProgress = false;
                        self->_platform->logError("[ResourceProviderImpl::getOrLoadGround] Unable to find file '%s'", path.data());
                        completion(nullptr, nullptr, {});
                    }
                }
            });
        }
    }

    void ResourceProviderImpl::getOrLoadEmitter(const char *descPath, util::callback<void(const util::Description &, const foundation::RenderTexturePtr &, const foundation::RenderTexturePtr &)> &&completion) {
        if (_asyncInProgress) {
            _callsQueueEmitter.emplace_back(QueueEntryEmitter {
                .descPath = descPath,
                .callback = std::move(completion)
            });
            
            return;
        }
        
        std::string path = std::string(descPath);

        auto index = _emitters.find(path);
        if (index != _emitters.end() && index->second.outdated == false) {
            completion(index->second.params, index->second.map, index->second.texture);
        }
        else {
            _asyncInProgress = true;
            _platform->loadFile((path + ".bin").data(), [weak = weak_from_this(), path, completion = std::move(completion)](std::unique_ptr<uint8_t[]> &&mem, std::size_t len) mutable {
                if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                    if (len) {
                        std::size_t imgoff = 0;
                        util::Description desc;
                        
                        // TODO: readEmitter -> async
                        if (readEmitter(mem.get(), desc, imgoff)) {
                            const std::string &texture = desc.getString("texture", "<Unknown>");
                            
                            self->_emitters.erase(path);
                            Emitter &emitter = self->_emitters.emplace(path, Emitter{}).first->second;
                            emitter.params = std::move(desc);
                            
                            const std::uint32_t mapWidth = *(std::int32_t *)(mem.get() + imgoff + 0);
                            const std::uint32_t mapHeight = *(std::int32_t *)(mem.get() + imgoff + 4);
                            const std::uint8_t *rgba = mem.get() + imgoff + 8;
                            
                            if (mapWidth && mapHeight) {
                                emitter.map = self->_rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, mapWidth, mapHeight, { rgba });
                            }
                            
                            self->_asyncInProgress = false;
                            self->getOrLoadTexture(texture.data(), [weak, &emitter, completion = std::move(completion)](const foundation::RenderTexturePtr &texture) mutable {
                                if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                                    emitter.texture = texture;
                                    completion(emitter.params, emitter.map, emitter.texture);
                                }
                            });
                        }
                        else {
                            self->_asyncInProgress = false;
                            self->_platform->logError("[ResourceProviderImpl::getOrLoadEmitter] '%s' is not a valid emitter binary file", path.data());
                            completion({}, nullptr, nullptr);
                        }
                    }
                    else {
                        self->_asyncInProgress = false;
                        self->_platform->logError("[ResourceProviderImpl::getOrLoadEmitter] Unable to find file '%s'", path.data());
                        completion({}, nullptr, nullptr);
                    }
                }
            });
        }

    }
    
    void ResourceProviderImpl::getOrLoadDescription(const char *descPath, util::callback<void(const util::Description &)> &&completion) {
        if (_asyncInProgress) {
            _callsQueueDescription.emplace_back(QueueEntryDescription {
                .descPath = descPath,
                .callback = std::move(completion)
            });
            
            return;
        }
        
        std::string path = std::string(descPath);

        auto index = _descriptions.find(path);
        if (index != _descriptions.end() && index->second.outdated == false) {
            completion(index->second.desc);
        }
        else {
            _asyncInProgress = true;
            _platform->loadFile((path + ".txt").data(), [weak = weak_from_this(), path, completion = std::move(completion)](std::unique_ptr<uint8_t[]> &&mem, std::size_t len) mutable {
                if (std::shared_ptr<ResourceProviderImpl> self = weak.lock()) {
                    self->_asyncInProgress = false;
                    if (len) {
                        util::Description desc = util::Description::parse(mem.get(), len);
                        
                        if (desc.empty() == false) {
                            self->_descriptions.erase(path);
                            const util::Description &result = self->_descriptions.emplace(path, Description{ std::move(desc), false }).first->second.desc;
                            completion(result);
                        }
                        else {
                            self->_platform->logError("[ResourceProviderImpl::getOrLoadDescription] '%s' is not a valid description", path.data());
                            completion({});
                        }
                    }
                    else {
                        self->_platform->logError("[ResourceProviderImpl::getOrLoadEmitter] Unable to find file '%s'", path.data());
                        completion({});
                    }
                }
            });
        }
    }
    
    bool ResourceProviderImpl::setPrefabsData(const std::uint8_t *data, std::size_t length) {
        if (readPrefabs(_prefabs, data, length) == false) {
            _platform->logError("[ResourceProviderImpl::setPrefabsData] Invalid prefabs data");
            return false;
        }
        return true;
    }

    const std::unique_ptr<util::Description> &ResourceProviderImpl::getPrefab(const char *prefabPath) {
        auto index = _prefabs.find(prefabPath);
        if (index != _prefabs.end()) {
            return index->second;
        }
        else {
            _platform->logError("[ResourceProviderImpl::getPrefab] Unable to find prefab '%s'", prefabPath);
        }

        return NOT_FOUND_PREFAB;
    }

    void ResourceProviderImpl::removeTexture(const char *texturePath) {
        auto index = _textures.find(texturePath);
        if (index != _textures.end()) {
            index->second.outdated = true;
        }
    }
    void ResourceProviderImpl::removeCubeTexture(const char *texturePath) {
        auto index = _cubeTextures.find(texturePath);
        if (index != _cubeTextures.end()) {
            index->second.outdated = true;
        }
    }
    void ResourceProviderImpl::removeMesh(const char *meshPath) {
        auto index = _meshes.find(meshPath);
        if (index != _meshes.end()) {
            index->second.outdated = true;
        }
    }
    void ResourceProviderImpl::removeGround(const char *groundPath) {
        auto index = _grounds.find(groundPath);
        if (index != _grounds.end()) {
            index->second.outdated = true;
        }
    }
    void ResourceProviderImpl::removeEmitter(const char *configPath) {
        auto index = _emitters.find(configPath);
        if (index != _emitters.end()) {
            index->second.outdated = true;
        }
    }
    void ResourceProviderImpl::removeDescription(const char *descPath) {
        auto index = _descriptions.find(descPath);
        if (index != _descriptions.end()) {
            index->second.outdated = true;
        }
    }
    
    void ResourceProviderImpl::update(float dtSec) {
        while (_asyncInProgress == false && _callsQueueTexture.size()) {
            QueueEntryTexture &entry = _callsQueueTexture.front();
            getOrLoadTexture(entry.texPath.data(), std::move(entry.callbackPtr));
            _callsQueueTexture.pop_front();
        }
        while (_asyncInProgress == false && _callsQueueCubeTexture.size()) {
            QueueEntryTexture &entry = _callsQueueCubeTexture.front();
            getOrLoadCubeTexture(entry.texPath.data(), std::move(entry.callbackPtr));
            _callsQueueCubeTexture.pop_front();
        }
        while (_asyncInProgress == false && _callsQueueMesh.size()) {
            QueueEntryMesh &entry = _callsQueueMesh.front();
            getOrLoadVoxelMesh(entry.meshPath.data(), std::move(entry.callback));
            _callsQueueMesh.pop_front();
        }
        while (_asyncInProgress == false && _callsQueueGround.size()) {
            QueueEntryGround &entry = _callsQueueGround.front();
            getOrLoadGround(entry.groundPath.data(), std::move(entry.callback));
            _callsQueueGround.pop_front();
        }
        while (_asyncInProgress == false && _callsQueueEmitter.size()) {
            QueueEntryEmitter &entry = _callsQueueEmitter.front();
            getOrLoadEmitter(entry.descPath.data(), std::move(entry.callback));
            _callsQueueEmitter.pop_front();
        }
        while (_asyncInProgress == false && _callsQueueDescription.size()) {
            QueueEntryDescription &entry = _callsQueueDescription.front();
            getOrLoadDescription(entry.descPath.data(), std::move(entry.callback));
            _callsQueueDescription.pop_front();
        }

        _statistics = StatInfo {
            _textures.size(),
            _cubeTextures.size(),
            _meshes.size(),
            _grounds.size(),
            _emitters.size(),
            _descriptions.size(),
            _prefabs.size(),
            _callsQueueTexture.size() + _callsQueueCubeTexture.size() + _callsQueueMesh.size() + _callsQueueGround.size() + _callsQueueEmitter.size() + _callsQueueDescription.size()
        };
    }

    auto ResourceProviderImpl::getStatistics() const -> const StatInfo & {
        return _statistics;
    }
}

namespace resource {
    std::shared_ptr<ResourceProvider> ResourceProvider::instance(
        const foundation::PlatformInterfacePtr &platform,
        const foundation::RenderingInterfacePtr &rendering
    )
    {
        return std::make_shared<ResourceProviderImpl>(platform, rendering);
    }
}
