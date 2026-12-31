
#include "scene.h"
#include "emitter_baker.h"
#include "palette.h"
#include "foundation/layouts.h"

#include <algorithm>
#include <cfloat>
#include <memory>
#include <vector>
#include <unordered_map>
#include <unordered_set>

#include <list>

namespace {
    const float MESH_EFFECT_SCALE = 10.0f; // screen pixels per world unit when effect scale is 1.0
}

namespace core {
    struct Environment {
        math::vector4f darkColor = math::vector4f(0.75f, 0.75f, 0.75f, 1.0f);
        math::vector4f sunDirection = math::vector4f(math::vector3f(0.6f, 1.0f, 0.3f).normalized(), 0.0f);
        math::vector4f sunColor = math::vector4f(1.0f, 1.0f, 1.0f, 1.0f);
        math::vector4f fogCenter = math::vector4f(0.0f, 0.0f, 0.0f, 1.0f);
        math::vector4f fogColor = math::vector4f(0.0f, 0.0f, 0.0f, 1.0f);
        math::vector4f fogRadius = math::vector4f(1000.0f, 2000.0f, 0.0f, 0.0f);
        math::vector4f aoParams = math::vector4f(1.0f, 0.0f, 0.0f, 0.0f);
    };
}

namespace core {
    class ArrowsImpl : public SceneInterface::Arrows {
    public:
        struct Arrow {
            math::color rgba;
            math::vector3f start;
            math::vector3f end;
        };
        std::vector<Arrow> arrows;
        
        struct {
            math::transform3f transform = math::transform3f::identity();
            math::color rgba;
            math::vector4f binormal;
            math::vector4f tangent;
            math::vector4f positions[2];
        }
        shaderConstants;
        bool enabled = true;
        
    public:
        void setPosition(const math::vector3f &pos) override {
            shaderConstants.transform.m41 = pos.x;
            shaderConstants.transform.m42 = pos.y;
            shaderConstants.transform.m43 = pos.z;
        }
        void setEnabled(bool value) override {
            enabled = value;
        }
        void setTransform(const math::transform3f &trfm) override {
            shaderConstants.transform = trfm;
        }
        void setArrow(std::uint32_t index, const math::vector3f &start, const math::vector3f &end, const math::color &rgba) override {
            if (index >= arrows.size()) {
                arrows.resize(index + 1);
            }
            arrows[index] = Arrow { rgba, start, end };
        }
        void clear() override {
            arrows.clear();
        }
        void fillShaderConstants(const Arrow &arrow) {
            shaderConstants.rgba = arrow.rgba;
            shaderConstants.positions[0].xyz = arrow.start;
            shaderConstants.positions[1].xyz = arrow.end;
            
            const math::vector3f lineDir = (arrow.end - arrow.start).normalized();
            const math::vector3f axis = lineDir.dot({0, 1, 0}) > 0.9f ? math::vector3f(0, 0, 1) : math::vector3f(0, 1, 0);

            shaderConstants.binormal.xyz = lineDir.cross(axis).normalized();
            shaderConstants.tangent.xyz = shaderConstants.binormal.xyz.cross(lineDir);
        }
        
    public:
        ArrowsImpl() {}
        ~ArrowsImpl() override {}
    };

    //---
    
    class LineSetImpl : public SceneInterface::LineSet {
    public:
        struct Bucket {
            math::transform3f transform;
            math::color rgba[24] = {{0, 0, 0, 0}};
            math::vector4f positions[48] = {{0, 0, 0, 0}};
        };
        math::transform3f transform = math::transform3f::identity();
        std::vector<Bucket> buckets;
        bool enabled = true;
        
    public:
        void setPosition(const math::vector3f &pos) override {
            transform.m41 = pos.x;
            transform.m42 = pos.y;
            transform.m43 = pos.z;
        }
        void setEnabled(bool value) override {
            enabled = value;
        }
        void setTransform(const math::transform3f &trfm) override {
            transform = trfm;
        }
        void setLine(std::uint32_t index, const math::vector3f &start, const math::vector3f &end, const math::color &rgba) override {
            const std::uint32_t bucketIndex = index / 24;
            const std::uint32_t lineIndex = index % 24;
            if (bucketIndex >= buckets.size()) {
                buckets.resize(bucketIndex + 1);
            }
            buckets[bucketIndex].positions[2 * lineIndex + 0] = math::vector4f(start, 1.0f);
            buckets[bucketIndex].positions[2 * lineIndex + 1] = math::vector4f(end, 1.0f);
            buckets[bucketIndex].rgba[lineIndex] = rgba;
        }
        void clear() override {
            buckets.clear();
        }
        void fillAsCircle(std::uint32_t segCount, float radius, const math::color &rgba) override {
            buckets.clear();
            for (std::uint32_t i = 0; i < segCount; i++) {
                const float koeff0 = 2.0f * MATH_PI * float(i) / float(segCount);
                const float koeff1 = 2.0f * MATH_PI * float(i + 1) / float(segCount);
                const math::vector3f p0 = math::vector3f(radius * std::cosf(koeff0), 0.0f, radius * std::sinf(koeff0));
                const math::vector3f p1 = math::vector3f(radius * std::cosf(koeff1), 0.0f, radius * std::sinf(koeff1));
                setLine(i, p0, p1, rgba);
            }
        }
        void fillAsClosedPolygon(const std::vector<math::vector3f> &points, const math::color &rgba) override {
            buckets.clear();
            std::uint32_t lineIndex = 0;
            for (auto index = points.begin(); index != points.end(); ++index) {
                auto next = index;
                if (++next == points.end()) {
                    next = points.begin();
                }
                
                setLine(lineIndex++, *index, *next, rgba);
            }
        }

        
    public:
        LineSetImpl() {}
        ~LineSetImpl() override {}
    };
    
    //---
    
    struct BoundingSphereImpl : public SceneInterface::BoundingSphere {
    public:
        struct BSphereData {
            math::transform3f transform = math::transform3f::identity();
            math::vector4f radius;
            math::color color;
        }
        bsphereData;
        bool enabled = true;

    public:
        void setEnabled(bool value) override {
            enabled = value;
        }
        void setTransform(const math::transform3f &trfm) override {
            bsphereData.transform = trfm;
        }
        void setPosition(const math::vector3f &pos) override {
            bsphereData.transform.m41 = pos.x;
            bsphereData.transform.m42 = pos.y;
            bsphereData.transform.m43 = pos.z;
        }
        void setRadius(float radius) override {
            bsphereData.radius.x = radius;
        }
        void setColor(const math::color &rgba) override {
            bsphereData.color = rgba;
        }
    public:
        BoundingSphereImpl(const math::vector3f &position, float radius, const math::color &rgba) {
            bsphereData.transform = math::transform3f::identity().translated(position);
            bsphereData.radius.x = radius;
            bsphereData.color = rgba;
        }
        ~BoundingSphereImpl() override {}
    };


    //---
    
    class BoundingBoxImpl : public SceneInterface::BoundingBox {
    public:
        struct BBoxData {
            math::transform3f transform = math::transform3f::identity();
            math::color color;
            math::vector4f min;
            math::vector4f max;
            math::vector4f mode = {0.0f, 0.0f, 0.0f, 0.0f};
        }
        bboxData;
        bool enabled = true;
        
    public:
        void setEnabled(bool value) override {
            enabled = value;
        }
        void setTransform(const math::transform3f &trfm) override {
            bboxData.transform = trfm;
        }
        void setPosition(const math::vector3f &pos) override {
            bboxData.transform.m41 = pos.x;
            bboxData.transform.m42 = pos.y;
            bboxData.transform.m43 = pos.z;
        }
        void setBBox(const math::bound3f &bbox) override {
            bboxData.min = math::vector4f(bbox.xmin, bbox.ymin, bbox.zmin, 1.0f);
            bboxData.max = math::vector4f(bbox.xmax, bbox.ymax, bbox.zmax, 1.0f);
        }
        void setColor(const math::color &rgba) override {
            bboxData.color = rgba;
        }
        void setDrawingMode(DrawingMode mode) override {
            bboxData.mode.x = float(mode);
        }

    public:
        BoundingBoxImpl(const math::vector3f &position, const math::bound3f &bbox, const math::color &rgba) {
            setPosition(position);
            setBBox(bbox);
            setColor(rgba);
        }
        ~BoundingBoxImpl() override {}
    };
        
    //---

    struct MeshConstants {
        math::transform3f transform = math::transform3f::identity();
        math::vector4f effect = {1.0f, 0.0f, 0.0f, 0.0f};
    };

    class VoxelMeshImpl : public SceneInterface::VoxelMesh {
    public:
        bool enabled = true;
        foundation::RenderDataPtr voxels;
        std::vector<std::uint32_t> frameOffsets;
        std::uint32_t frameIndex = 0;
        std::optional<std::uint8_t> effectId;
        math::vector3f effectArgs;
        util::Description description;
        math::bound3f bbox;
        MeshConstants constants;

    public:
        VoxelMeshImpl(const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) : voxels(voxels), frameOffsets(frameOffsets), description(desc) {
            const math::vector3f bbmin = desc.getVector3f("bbmin", {});
            const math::vector3f bbmax = desc.getVector3f("bbmax", {});
            bbox = {bbmin.x, bbmin.y, bbmin.z, bbmax.x, bbmax.y, bbmax.z};
        }
        ~VoxelMeshImpl() override {}

        std::uint32_t getFrameVoxelCount() const {
            const std::uint32_t end = frameIndex + 1 < frameOffsets.size() ? frameOffsets[frameIndex + 1] : voxels->getVertexCount();
            return end - frameOffsets[frameIndex];
        }

        void setPosition(const math::vector3f &pos) override {
            constants.transform.m41 = pos.x;
            constants.transform.m42 = pos.y;
            constants.transform.m43 = pos.z;
        }
        void setEnabled(bool value) override {
            enabled = value;
        }
        void setTransform(const math::transform3f &trfm) override {
            constants.transform = trfm;
        }
        void setFrame(std::uint32_t index) override {
            frameIndex = std::min(index, std::uint32_t(frameOffsets.size()) - 1);
        }
        void setEffect(const std::optional<std::uint8_t> &id, const math::vector3f &args) override {
            effectId = id;
            effectArgs = args;
            constants.effect.x = float(id.value_or(255)) / 255.0f;
        }
        std::uint32_t getFrameCount() const override {
            return std::uint32_t(frameOffsets.size());
        }
        const util::Description &getDescription() const override {
            return description;
        }
    };
    
    //---
    
    class GroundMeshImpl : public SceneInterface::GroundMesh {
    public:
        bool enabled = true;
        foundation::RenderDataPtr mesh;
        foundation::RenderTexturePtr texture;
        math::transform3f transform = math::transform3f::identity();
        
    public:
        void setEnabled(bool value) override {
            enabled = value;
        }
        void setTransform(const math::transform3f &trfm) override {
            transform = trfm;
        }
        void setPosition(const math::vector3f &position) override {
            transform = math::transform3f::identity().translated(position);
        }
        
    public:
        GroundMeshImpl(const foundation::RenderDataPtr &mesh, const foundation::RenderTexturePtr &tx) : mesh(mesh), texture(tx) {}
        ~GroundMeshImpl() override {}
    };
    
    //---
    
    class VegetationImpl : public SceneInterface::Vegetation {
    private:
        struct VTXVEG {
            math::vector4f posdyn;
            math::vector2f uv;
        };
        struct VTXMVOX {
            std::int16_t positionX, positionY, positionZ;
            std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
        };

    public:
        bool enabled = true;
        bool isVoxelMesh = false;
        foundation::RenderDataPtr mesh;
        foundation::RenderTexturePtr texture;
        MeshConstants constants;

    public:
        VegetationImpl(const foundation::RenderingInterfacePtr &rendering, const ByteDataPtr &map, const math::vector3i &margs, const util::Description &desc, const foundation::RenderTexturePtr &tx)
        : texture(tx)
        {
            const int geometryType = int(desc.getInteger("geometry", 0));
            std::vector<double> voffs = desc.getNumbers("voffset");

            if (voffs.empty()) {
                voffs.push_back(0.0);
            }
            if (geometryType == 0) { // grass
                fillGeometryGrass(rendering, map, margs, int(desc.getInteger("textureRowSize", 1)), voffs);
            }
            if (geometryType == 1) { // tree leafs
                const int rowSize = int(desc.getInteger("textureRowSize", 1));
                const float vspace = float(desc.getInteger("vspace", 0));
                fillGeometryFoliage(rendering, map, margs, rowSize, vspace, voffs);
            }
        }
        VegetationImpl(const foundation::RenderingInterfacePtr &rendering, const ByteDataPtr &map, const math::vector3i &margs, const util::Description &desc, const std::vector<std::pair<std::uint32_t, ByteDataPtr>> &vxm) {
            const int geometryType = int(desc.getInteger("geometry", 0));
            if (geometryType == 2) { // trunks, stones
                fillGeometryMeshes(rendering, map, margs, vxm);
            }
        }

        void fillGeometryGrass(const foundation::RenderingInterfacePtr &rendering, const ByteDataPtr &map, const math::vector3i &margs, int rowSize, const std::vector<double> &voffs) {
            std::vector<VTXVEG> vertices;
            std::vector<std::uint32_t> indexes;

            const int rcount = std::max(1, int(texture->getHeight()) / rowSize);
            const float th = 1.0f / float(rcount);
            const float hw = 0.5f * float(texture->getWidth());

            for (int y = 0; y < margs.y; y++) {
                for (int x = 0; x < margs.x; x++) {
                    if (map[4 * (y * margs.x + x) + 1] == margs.z) {
                        const std::uint32_t currv = std::uint32_t(vertices.size());
                        const std::uint32_t curri = std::uint32_t(indexes.size());
                        const float px = float(x);
                        const float pz = float(y);
                        const int maprnd = 4 * (y * margs.x + x) + 2;
                        const float tv = float(map[maprnd] % rcount) * th;
                        const float bottom = -0.5f + float(voffs[map[maprnd] % voffs.size()]);
                        const float top = bottom + float(rowSize);

                        vertices.resize(vertices.size() + 8);
                        indexes.resize(indexes.size() + 12);

                        for (int i = 0; i < 2; i++) {
                            const float dx = i ? 0.0f : hw;
                            const float dz = i ? hw : 0.0f;
                            const std::uint32_t vstart = currv + i * 4;
                            const std::uint32_t istart = curri + i * 6;

                            vertices[vstart + 0].posdyn = math::vector4f(px - dx, bottom, pz - dz, 0.0f);
                            vertices[vstart + 0].uv = math::vector2f(0.0f, tv + th);
                            vertices[vstart + 1].posdyn = math::vector4f(px + dx, bottom, pz + dz, 0.0f);
                            vertices[vstart + 1].uv = math::vector2f(1.0f, tv + th);
                            vertices[vstart + 2].posdyn = math::vector4f(px + dx, top, pz + dz, 0.0f);
                            vertices[vstart + 2].uv = math::vector2f(1.0f, tv);
                            vertices[vstart + 3].posdyn = math::vector4f(px - dx, top, pz - dz, 0.0f);
                            vertices[vstart + 3].uv = math::vector2f(0.0f, tv);

                            indexes[istart + 0] = vstart + 0;
                            indexes[istart + 1] = vstart + 3;
                            indexes[istart + 2] = vstart + 1;
                            indexes[istart + 3] = vstart + 1;
                            indexes[istart + 4] = vstart + 3;
                            indexes[istart + 5] = vstart + 2;
                        }
                    }
                }
            }
            if (indexes.size()) {
                mapToTextureRegion(vertices);
                mesh = rendering->createData(layouts::VTXVEG, vertices.data(), std::uint32_t(vertices.size()), indexes.data(), std::uint32_t(indexes.size()));
            }
        }
        void fillGeometryFoliage(const foundation::RenderingInterfacePtr &rendering, const ByteDataPtr &map, const math::vector3i &margs, int rowSize, float vinc, const std::vector<double> &voffs) {
            std::vector<VTXVEG> vertices;
            std::vector<std::uint32_t> indexes;

            const int vsegcnt = std::max(1, int(texture->getWidth()) / rowSize);
            const int rcount = std::max(1, int(texture->getHeight()) / rowSize);
            const float tw = 1.0f / float(vsegcnt);
            const float th = 1.0f / float(rcount);
            
            for (int y = 0; y < margs.y; y++) {
                for (int x = 0; x < margs.x; x++) {
                    if (map[4 * (y * margs.x + x) + 1] == margs.z) {
                        const std::uint32_t currv = std::uint32_t(vertices.size());
                        const std::uint32_t curri = std::uint32_t(indexes.size());
                        const int maprnd = 4 * (y * margs.x + x) + 2;
                        const int rindex = map[maprnd] % rcount;
                        const int voffsIndex = map[maprnd] % voffs.size();
                        const float px = float(x);
                        const float pz = float(y);
                        const float tv = rindex * th;

                        vertices.resize(vertices.size() + vsegcnt * 4);
                        indexes.resize(indexes.size() + vsegcnt * 6);
                        
                        for (int i = 0; i < vsegcnt; i++) {
                            const float tu = float(i) * tw;
                            const float voff = -0.5f + float(voffs[voffsIndex]) + float(i) * vinc;
                            const int vstart = currv + i * 4;
                            const int istart = curri + i * 6;
                            
                            vertices[vstart + 0].posdyn = math::vector4f(px - 0.5f * rowSize, voff, pz - 0.5f * rowSize, 0.0f);
                            vertices[vstart + 0].uv = math::vector2f(tu, tv);
                            vertices[vstart + 1].posdyn = math::vector4f(px + 0.5f * rowSize, voff, pz - 0.5f * rowSize, 0.0f);
                            vertices[vstart + 1].uv = math::vector2f(tu + tw, tv);
                            vertices[vstart + 2].posdyn = math::vector4f(px + 0.5f * rowSize, voff, pz + 0.5f * rowSize, 0.0f);
                            vertices[vstart + 2].uv = math::vector2f(tu + tw, tv + th);
                            vertices[vstart + 3].posdyn = math::vector4f(px - 0.5f * rowSize, voff, pz + 0.5f * rowSize, 0.0f);
                            vertices[vstart + 3].uv = math::vector2f(tu, tv + th);
                            
                            indexes[istart + 0] = vstart + 0;
                            indexes[istart + 1] = vstart + 1;
                            indexes[istart + 2] = vstart + 3;
                            indexes[istart + 3] = vstart + 3;
                            indexes[istart + 4] = vstart + 1;
                            indexes[istart + 5] = vstart + 2;
                        }
                    }
                }
            }
            if (indexes.size()) {
                mapToTextureRegion(vertices);
                mesh = rendering->createData(layouts::VTXVEG, vertices.data(), std::uint32_t(vertices.size()), indexes.data(), std::uint32_t(indexes.size()));
            }
        }
        void mapToTextureRegion(std::vector<VTXVEG> &vertices) {
            const math::vector2f uvStart = texture->getUVStart();
            const math::vector2f uvSize = texture->getUVSize();

            for (VTXVEG &vertex : vertices) {
                vertex.uv = uvStart + vertex.uv * uvSize;
            }
        }
        void fillGeometryMeshes(const foundation::RenderingInterfacePtr &rendering, const ByteDataPtr &map, const math::vector3i &margs, const std::vector<std::pair<std::uint32_t, ByteDataPtr>> &vxm) {
            std::vector<VTXMVOX> voxels;
            
            for (int y = 0; y < margs.y; y++) {
                for (int x = 0; x < margs.x; x++) {
                    if (map[4 * (y * margs.x + x) + 1] == margs.z) {
                        const std::uint32_t currv = std::uint32_t(voxels.size());
                        const int rindex = map[4 * (y * margs.x + x) + 2] % vxm.size();
                        const std::pair<std::uint32_t, ByteDataPtr> &srcMesh = vxm[rindex];
                        voxels.resize(voxels.size() + srcMesh.first);

                        for (std::uint32_t i = 0; i < srcMesh.first; i++) {
                            voxels[currv + i] = reinterpret_cast<const VTXMVOX *>(srcMesh.second.get())[i];
                            voxels[currv + i].positionX += x;
                            voxels[currv + i].positionZ += y;
                        }
                    }
                }
            }
            if (voxels.size()) {
                mesh = rendering->createData(layouts::VTXMVOX, voxels.data(), std::uint32_t(voxels.size()));
            }
            isVoxelMesh = true;
        }
        ~VegetationImpl() override {}

    public:
        void setEnabled(bool value) override {
            enabled = value;
        }
        void setTransform(const math::transform3f &trfm) override {
            constants.transform = trfm;
        }
        void setPosition(const math::vector3f &position) override {
            constants.transform = math::transform3f::identity().translated(position);
        }
    };

    //---

    class ParticleEmitterImpl : public SceneInterface::Particles {
        static constexpr float TYPE_MASK_NEWBORN = 1.0f;
        static constexpr float TYPE_MASK_OLD = 2.0f;
        static constexpr float TYPE_MASK_ALL = 3.0f;

    public:
        bool enabled = true;
        bool additiveBlend;
        std::uint32_t particleCount;
        foundation::RenderTexturePtr texture;
        foundation::RenderTexturePtr map;
                
        ParticleEmitterImpl(const foundation::RenderTexturePtr &texture, const foundation::RenderTexturePtr &map, const util::Description &desc)
        : particleCount(map->getHeight() / VERTICAL_PIXELS_PER_PARTICLE)
        , texture(texture)
        , map(map)
        {
            enum class ParticlesOrientation {
                CAMERA = 1, AXIS, WORLD
            };
            const float bakingTimeTable[] = {
                0.0f, 0.010f, 0.020f, 0.050f, 0.100f
            };
            const ParticlesOrientation orientation = static_cast<ParticlesOrientation>(desc.getInteger("particleOrientation", 0));
            const math::vector2f maxSize = desc.getVector2f("maxSize", {});
            
            additiveBlend = desc.getBool("additiveBlend", false);
            _isLooped = desc.getBool("looped", false);
            _bakingTimeSec = bakingTimeTable[desc.getInteger("bakingFrameType", 0)];
            _secondsPerTextureWidth = (_bakingTimeSec * float(map->getWidth()));
            
            if (orientation == ParticlesOrientation::AXIS) {
                _updateOrientation = [](ParticleEmitterImpl &self, const math::vector3f &camDir, const math::vector3f &camRight) {
                    self._constants.right = camRight;
                    self._constants.normal = -1.0 * camDir;
                    self._constants.swtch = 1.0;
                };
            }
            else if (orientation == ParticlesOrientation::WORLD) {
                _updateOrientation = [](ParticleEmitterImpl &self, const math::vector3f &camDir, const math::vector3f &camRight) {
                    self._constants.right = math::vector3f(self._constants.transform.m11, self._constants.transform.m12, self._constants.transform.m13);
                    self._constants.normal = math::vector3f(self._constants.transform.m21, self._constants.transform.m22, self._constants.transform.m23);
                };
            }
            else {
                _updateOrientation = [](ParticleEmitterImpl &self, const math::vector3f &camDir, const math::vector3f &camRight) {
                    self._constants.right = camRight;
                    self._constants.normal = -1.0 * camDir;
                };
            }
            
            _constants.swtch = 0.0; // 0.0 - global normal, 1.0 - current speed dir
            _constants.t0_t1_mask_cap = math::vector4f {0, 0, TYPE_MASK_NEWBORN, 1.0f};
            _constants.hpix = 1.0f / float(map->getWidth());
            _constants.vpix = 1.0f / float(map->getHeight());
            _constants.minXYZ = desc.getVector3f("minXYZ", {});
            _constants.maxXYZ = desc.getVector3f("maxXYZ", {});
            _constants.maxW = maxSize.x;
            _constants.maxH = maxSize.y;
            _constants.uvStartSize = math::vector4f(texture->getUVStart(), texture->getUVSize());
            _constants.textureFrames = float(std::max(desc.getInteger("textureFrames", 1), std::int64_t(1)));
        }
        ~ParticleEmitterImpl() override {}
        
        void *getUpdatedConstants(const math::vector3f &camDir, const math::vector3f &camRight, const Environment &env) {
            _updateOrientation(*this, camDir, camRight);
            _constants.fogCenter = env.fogCenter;
            _constants.fogColor = env.fogColor;
            _constants.fogRadius = env.fogRadius;
            return &_constants;
        }
        void setEnabled(bool value) override {
            enabled = value;
        }
        void setTransform(const math::transform3f &trfm) override {
            _constants.transform = trfm;
        }
        void setPosition(const math::vector3f &pos) override {
            _constants.transform.m41 = pos.x;
            _constants.transform.m42 = pos.y;
            _constants.transform.m43 = pos.z;
        }
        void setTimings(float totalTimeSec, float fadingTimeSec, const std::vector<math::vector3f> &positionHistory) override {
            const math::vector3f current = {_constants.transform.m41, _constants.transform.m42, _constants.transform.m43};
            const math::vector3f &last = positionHistory.empty() ? current : positionHistory.back();

            _constants.offsetsHistory[0] =math::vector4f(0.0f, 0.0f, 0.0f, 0.0f);
            for (std::size_t i = 1; i < MAX_PARTICLES_POSITION_HISTORY; i++) {
                _constants.offsetsHistory[i] =math::vector4f((i <= positionHistory.size() ? positionHistory[i - 1] : last) - current, 0.0f);
            }

            float koeff = std::max(totalTimeSec, 0.0f) / _secondsPerTextureWidth;
            if (koeff >= 1.0f) {
                koeff = koeff - float(int(koeff));
                _constants.t0_t1_mask_cap.z = _isLooped ? TYPE_MASK_ALL : 0.0f;
            }
            else {
                _constants.t0_t1_mask_cap.z = TYPE_MASK_NEWBORN;
            }
            
            float aligned = std::floor(koeff / _constants.hpix) * _constants.hpix;
            
            _constants.t0_t1_mask_cap.x = koeff;
            _constants.t0_t1_mask_cap.y = aligned + _constants.hpix > 1.0f - std::numeric_limits<float>::epsilon() ? 0.0f : aligned + _constants.hpix;
            _constants.t0_t1_mask_cap.w = fadingTimeSec / _bakingTimeSec;
        }
        float getBakingFrameTimeSec() const override {
            return _bakingTimeSec;
        }

    private:
        bool _isLooped;
        float _secondsPerTextureWidth;
        float _bakingTimeSec;

        struct Constants {
            math::transform3f transform = math::transform3f::identity();
            math::vector4f t0_t1_mask_cap;
            float textureFrames; math::vector2f reserved; float swtch;
            math::vector3f normal; float maxW;
            math::vector3f right; float maxH;
            math::vector3f minXYZ; float hpix;
            math::vector3f maxXYZ; float vpix;
            math::vector4f fogCenter;
            math::vector4f fogColor;
            math::vector4f fogRadius;
            math::vector4f uvStartSize;
            math::vector4f offsetsHistory[MAX_PARTICLES_POSITION_HISTORY];
        }
        _constants;
        
        void (*_updateOrientation)(ParticleEmitterImpl &self, const math::vector3f &camRight, const math::vector3f &camUp);
    };

    //---

    class CustomMeshImpl : public SceneInterface::CustomMesh {
    public:
        const foundation::RenderingInterfacePtr rendering;
        const foundation::RenderShaderPtr shader;
        const bool renderToGBuffer;
        const foundation::BlendType blendType;
        const foundation::DepthBehavior depthBehavior;
        bool enabled = true;
        foundation::RenderTopology topology = foundation::RenderTopology::TRIANGLES;
        foundation::RenderDataPtr mesh;
        foundation::RenderTexturePtr texture;
        std::vector<std::uint8_t> constants;

    public:
        CustomMeshImpl(const foundation::RenderingInterfacePtr &rendering, const foundation::RenderShaderPtr &shader, bool renderToGBuffer, foundation::BlendType blendType, foundation::DepthBehavior depthBehavior)
        : rendering(rendering)
        , shader(shader)
        , renderToGBuffer(renderToGBuffer)
        , blendType(blendType)
        , depthBehavior(depthBehavior)
        {}
        ~CustomMeshImpl() override {}

        void setEnabled(bool value) override {
            enabled = value;
        }
        void setTexture(const foundation::RenderTexturePtr &tx) override {
            texture = tx;
        }
        void setGeometry(foundation::RenderTopology tp, const void *data, std::uint32_t vcnt, const std::uint32_t *indexes, std::uint32_t icnt) override {
            if (shader) {
                topology = tp;
                mesh = vcnt ? rendering->createData(shader->getInputLayout(), data, vcnt, indexes, icnt) : nullptr;
            }
        }
        void setShaderConstants(const void *value) override {
            if (shader) {
                const std::uint8_t *bytes = static_cast<const std::uint8_t *>(value);
                constants.assign(bytes, bytes + shader->getConstBufferLength());
            }
        }
    };

    //---

    class MeshEffectImpl : public SceneInterface::MeshEffect {
    public:
        struct Constants {
            math::vector4f rect;
            math::vector4f args;
            math::vector4f idAndCenter;
        };

        const std::uint8_t effectId;
        const foundation::RenderShaderPtr shader;
        const math::vector3f bbExtend;

    public:
        MeshEffectImpl(std::uint8_t effectId, const foundation::RenderShaderPtr &shader, const math::vector3f &bbExtend) : effectId(effectId), shader(shader), bbExtend(bbExtend) {}
        ~MeshEffectImpl() override {}
    };

    //---

    class SceneInterfaceImpl : public SceneInterface {
    public:
        SceneInterfaceImpl(
            const foundation::PlatformInterfacePtr &platform,
            const foundation::RenderingInterfacePtr &rendering
        );
        ~SceneInterfaceImpl() override;
        
        void setCameraLookAt(const math::vector3f &position, const math::vector3f &sceneCenter, const math::vector2f &perspectiveShift = {0, 0}, const math::vector3f &cameraShift = {0, 0, 0}) override;
        void setEnvironment(const math::color &dark, const math::vector3f &sunDirection, const math::color &sunColor, const math::vector3f &fogCenter, const math::color &fogColor, const math::vector2f &fogRadius) override;
        
        auto addArrows() -> ArrowsPtr override;
        auto addLineSet() -> LineSetPtr override;
        auto addBoundingSphere(const math::vector3f &position, float radius, const math::color &rgba) -> BoundingSpherePtr override;
        auto addBoundingBox(const math::vector3f &position, const math::bound3f &bbox, const math::color &rgba) -> BoundingBoxPtr override;
        auto addVoxelMesh(const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &description) -> VoxelMeshPtr override;
        auto addGroundMesh(const foundation::RenderDataPtr &mesh, const foundation::RenderTexturePtr &texture) -> GroundMeshPtr override;
        auto addVegetation(const ByteDataPtr &map, const math::vector3i &margs, const util::Description &desc, const foundation::RenderTexturePtr &tx) -> VegetationPtr override;
        auto addVegetation(const ByteDataPtr &map, const math::vector3i &margs, const util::Description &desc, const std::vector<std::pair<std::uint32_t, ByteDataPtr>> &vxm) -> VegetationPtr override;
        auto addParticles(const foundation::RenderTexturePtr &tx, const foundation::RenderTexturePtr &map, const util::Description &description) -> ParticlesPtr override;
        auto addCustomMesh(const foundation::InputLayout &layout, const char *shaderSource, bool renderToGBuffer, foundation::BlendType blendType, foundation::DepthBehavior depthBehavior) -> CustomMeshPtr override;
        auto addMeshEffect(std::uint8_t effectId, const char *shaderFunc, const math::vector3f &bbExtend) -> MeshEffectPtr override;

        auto getCameraPosition() const -> math::vector3f override;
        auto getCameraDirection() const -> math::vector3f override;
        auto getCameraRight() const -> math::vector3f override;
        auto getScreenCoordinates(const math::vector3f &worldPosition) const -> math::vector2f override;
        auto getWorldDirection(const math::vector2f &screenPosition, math::vector3f *outCamPosition) const -> math::vector3f override;
        
        void updateAndDraw(float dtSec) override;
        
        void setLinesDrawingEnabled(bool enabled) override;
        void setAOEnabled(bool enabled) override;
        void setWireframeEnabled(bool enabled) override;
        auto getStatistics() const -> const StatInfo & override;

    private:
        struct Camera {
            math::transform3f plmVPMatrix; // plm matrix transforms to clip space with platform-specific z-range
            math::transform3f stdVPMatrix; // std matrix transforms to clip space with z-range [0..1]
            math::transform3f invVPMatrix; // inv matrix assumes that clip space has z-range [0..1]
            math::vector3f position;
            math::vector3f target;
            math::vector3f forward;
            math::vector3f right;
            math::vector3f up;
            float yScale;
        }
        _camera;

        Environment _environment;

        const foundation::PlatformInterfacePtr _platform;
        const foundation::RenderingInterfacePtr _rendering;

        foundation::EventHandlerToken _resizeToken = foundation::INVALID_EVENT_TOKEN;

        foundation::RenderTexturePtr _palette;
        
        foundation::RenderShaderPtr _arrowShader;
        foundation::RenderShaderPtr _lineShader;
        foundation::RenderShaderPtr _octahedronShader;
        foundation::RenderShaderPtr _boundingSphereShader;
        foundation::RenderShaderPtr _boundingBoxShader;
        foundation::RenderShaderPtr _voxelMeshShader;
        foundation::RenderShaderPtr _groundMeshShader;
        foundation::RenderShaderPtr _vegetationShader;
        foundation::RenderShaderPtr _particlesShader;

        foundation::RenderTargetPtr _gbuffer;
        foundation::RenderTargetPtr _img;

        foundation::RenderShaderPtr _gbufferToImgShader;
        foundation::RenderShaderPtr _imgToScreenShader;
        
        std::vector<std::shared_ptr<ArrowsImpl>> _arrows;
        std::vector<std::shared_ptr<LineSetImpl>> _lineSets;
        std::vector<std::shared_ptr<BoundingSphereImpl>> _boundingSpheres;
        std::vector<std::shared_ptr<BoundingBoxImpl>> _boundingBoxes;
        std::vector<std::shared_ptr<VoxelMeshImpl>> _voxelMeshes;
        std::vector<std::shared_ptr<GroundMeshImpl>> _groundMeshes;
        std::vector<std::shared_ptr<VegetationImpl>> _vegetations;
        std::vector<std::shared_ptr<ParticleEmitterImpl>> _particleEmitters;
        std::vector<std::shared_ptr<CustomMeshImpl>> _customMeshes;
        std::vector<std::shared_ptr<MeshEffectImpl>> _meshEffects;

        StatInfo _statistics;

        std::unordered_map<std::string, foundation::RenderShaderPtr> _customShaders;

        bool _initialized = false;
        bool _lineDrawingEnabled = true;
        bool _wireframeEnabled = false;

    private:
        auto _getScreenRect(const math::bound3f &bbox, const math::transform3f &transform, float &outScale, math::vector2f &outUVCenter) const -> math::vector4f;
    };
    
    std::shared_ptr<SceneInterface> SceneInterface::instance(const foundation::PlatformInterfacePtr &platform, const foundation::RenderingInterfacePtr &rendering) {
        return std::make_shared<SceneInterfaceImpl>(platform, rendering);
    }
}

// TODO: shader evolution
// + const {...} const {...} <- few 'const' blocks
// + myOpenArray[] : float4 <- open arrays in constant block
//
namespace {
    const char *g_arrowShaderSrc = R"(
        fixed {
            offset[34] : float3 =
                [0.00, 0.00, 0][0.00, 0.00, 0]
                [0.00, 0.00, 0][0.00, 1.00, 0.5][0.00, 1.00, 0.5][0.71, 0.71, 0.5]
                [0.00, 0.00, 0][0.71, 0.71, 0.5][0.71, 0.71, 0.5][1.00, 0.00, 0.5]
                [0.00, 0.00, 0][1.00, 0.00, 0.5][1.00, 0.00, 0.5][0.71, -0.71, 0.5]
                [0.00, 0.00, 0][0.71, -0.71, 0.5][0.71, -0.71, 0.5][0.00, -1.00, 0.5]
                [0.00, 0.00, 0][0.00, -1.00, 0.5][0.00, -1.00, 0.5][-0.71, -0.71, 0.5]
                [0.00, 0.00, 0][-0.71, -0.71, 0.5][-0.71, -0.71, 0.5][-1.00, 0.00, 0.5]
                [0.00, 0.00, 0][-1.00, 0.00, 0.5][-1.00, 0.00, 0.5][-0.71, 0.71, 0.5]
                [0.00, 0.00, 0][-0.71, 0.71, 0.5][-0.71, 0.71, 0.5][0.00, 1.00, 0.5]
        }
        const {
            transform : matrix4
            color : float4
            binormal : float4
            tangent : float4
            positions[2] : float4
        }
        inout {
            color : float4
        }
        vssrc {
            float3 inrm = _cross(const_binormal.xyz, const_tangent.xyz) * fixed_offset[vertex_ID].z;
            float  headScale = 0.25 * _len(const_positions[1].xyz - const_positions[0].xyz);
            float3 headDir = 0.15 * (fixed_offset[vertex_ID].x * const_binormal.xyz + fixed_offset[vertex_ID].y * const_tangent.xyz) + inrm;
            float3 position = const_positions[_min(vertex_ID, 1)].xyz + headScale * headDir;
            
            output_position = _transform(_transform(float4(position, 1.0), const_transform), frame_plmVPMatrix);
            output_color = const_color;
        }
        fssrc {
            output_color[0] = input_color;
        }
    )";
    const char *g_lineShaderSrc = R"(
        const {
            transform : matrix4
            color[24] : float4
            positions[48] : float4
        }
        inout {
            color : float4
        }
        vssrc {
            float4 position = float4(const_positions[vertex_ID].xyz, 1.0);
            output_position = _transform(_transform(position, const_transform), frame_plmVPMatrix);
            output_color = const_color[vertex_ID / 2];
        }
        fssrc {
            output_color[0] = input_color;
        }
    )";
    const char *g_boundingSphereShaderSrc = R"(
        fixed {
            axis_sin[3] : float2 = [1, 0][1, 0][0, 1]
            axis_cos[3] : float2 = [0, 1][1, 0][0, 1]
        }
        const {
            transform : matrix4
            radius : float4
            color : float4
        }
        inout {
            color : float4
        }
        vssrc {
            float  koeff = 2.0 * 3.14159265359 * float(repeat_ID) / 31.0;
            float3 relPos = float3(0, 0, 0);
            relPos.x = const_radius.x * _sin(koeff) * fixed_axis_sin[vertex_ID].x;
            relPos.y = const_radius.x * (_sin(koeff) * fixed_axis_sin[vertex_ID].y + _cos(koeff) * fixed_axis_cos[vertex_ID].x);
            relPos.z = const_radius.x * _cos(koeff) * fixed_axis_cos[vertex_ID].y;
            output_position = _transform(_transform(float4(relPos, 1.0f), const_transform), frame_plmVPMatrix);
        }
        fssrc {
            output_color[0] = const_color;
        }
    )";
    const char *g_boundingBoxShaderSrc = R"(
        fixed {
            lines[24] : float3 =
                [0, 0, 0][1, 0, 0][0, 1, 1][1, 1, 1]
                [0, 0, 0][0, 0, 1][1, 1, 0][1, 1, 1]
                [0, 0, 1][1, 0, 1][0, 0, 0][0, 1, 0]
                [1, 0, 0][1, 0, 1][1, 0, 0][1, 1, 0]
                [0, 1, 0][1, 1, 0][0, 0, 1][0, 1, 1]
                [0, 1, 0][0, 1, 1][1, 0, 1][1, 1, 1]
        }
        const {
            transform : matrix4
            color : float4
            bbmin : float4
            bbmax : float4
            mode : float4
        }
        inout {
            edge : float2
        }
        vssrc {
            int start = repeat_ID - repeat_ID % 2;
            float4 a = _transform(_lerp(const_bbmin, const_bbmax, float4(fixed_lines[start], 0.0)), const_transform);
            float4 b = _transform(_lerp(const_bbmin, const_bbmax, float4(fixed_lines[start + 1], 0.0)), const_transform);
            float  k = float(repeat_ID - start);
            float  len = _len(b.xyz - a.xyz);
            output_edge = float2(k * len, len);
            output_position = _transform(_lerp(a, b, k), frame_plmVPMatrix);
        }
        fssrc {
            if (const_mode.x > 0.5 && const_mode.x < 1.5 && _min(input_edge.x, input_edge.y - input_edge.x) > 0.25 * input_edge.y) {
                _discard();
            }
            if (const_mode.x > 1.5 && _frac(input_edge.x * 5.0) > 0.5) {
                _discard();
            }
            output_color[0] = const_color;
        }
    )";
    const char *g_voxelMeshShaderSrc = R"(
        fixed {
            cube[12] : float3 =
                [-0.5, 0.5, 0.5][-0.5, -0.5, 0.5][0.5, 0.5, 0.5][0.5, -0.5, 0.5]
                [0.5, -0.5, 0.5][0.5, 0.5, 0.5][0.5, -0.5, -0.5][0.5, 0.5, -0.5]
                [0.5, 0.5, -0.5][0.5, 0.5, 0.5][-0.5, 0.5, -0.5][-0.5, 0.5, 0.5]
            normal[6] : float3 =
                [0.0, 0.0, -1.0][-1.0, 0.0, 0.0][0.0, -1.0, 0.0][0.0, 0.0, 1.0][1.0, 0.0, 0.0][0.0, 1.0, 0.0]
        }
        const {
            modelTransform : matrix4
            effect : float4
        }
        inout {
            normalc : float4
        }
        vssrc {
            float3 cubeScale = float3(vertex_scale.xyz);
            float3 cubeCenter = float3(vertex_position_color_mask.xyz) + (cubeScale - 1.0) * 0.5;
            float3 worldCubePos = _transform(float4(cubeCenter, 1.0), const_modelTransform).xyz;
            float3 toCamSign = _sign(_transform(const_modelTransform, float4(frame_cameraPosition.xyz - worldCubePos, 0.0)).xyz);
            
            uint faceIndex = uint(repeat_ID / 4) + uint((toCamSign.zxy[repeat_ID / 4] * 1.5 + 1.5));
            uint colorIndex = uint(vertex_position_color_mask.w & 0xff);
            uint mask = uint((vertex_position_color_mask.w >> (uint(8) + faceIndex)) & 1);
            
            float4 relVertexPos = float4(toCamSign * cubeScale, 1.0) *float4(_lerp(float3(0.5, 0.5, 0.5), fixed_cube[repeat_ID].xyz, float(mask)), 1.0);
            float4 absVertexPos = float4(cubeCenter, 0.0) + relVertexPos;
            
            output_normalc = float4(_transform(float4(fixed_normal[faceIndex], 0.0), const_modelTransform).xyz * 0.5 + 0.5, float(colorIndex) / 255.0); //
            output_position = _transform(absVertexPos, _transform(const_modelTransform, frame_plmVPMatrix));
        }
        fssrc {
            output_color[0] = input_normalc;
            output_color[1] = float4(const_effect.x, 0.0, 0.0, 0.0);
        }
    )";
    const char *g_groundMeshShaderSrc = R"(
        const {
            modelTransform : matrix4
        }
        inout {
            uv : float2
            nrm : float3
        }
        vssrc {
            output_position = _transform(float4(vertex_position.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
            output_uv = vertex_uv;
            output_nrm = vertex_normal.xyz;
        }
        fssrc {
            float paletteIndex = _tex2d(0, input_uv).r; //
            output_color[0] = float4(input_nrm * 0.5 + 0.5, paletteIndex);
            output_color[1] = float4(1.0, 0.0, 0.0, 0.0);
        }
    )";
    const char *g_vegetationShaderSrc = R"(
        const {
            modelTransform : matrix4
        }
        inout {
            uv : float2
        }
        vssrc {
            output_position = _transform(float4(vertex_position_dynamicity.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
            output_uv = vertex_uv;
        }
        fssrc {
            float paletteIndex = _tex2d(0, input_uv).r;
            if (paletteIndex < 0.0039) {
                _discard();
            }
            output_color[0] = float4(0.5, 1.0, 0.5, paletteIndex);
            output_color[1] = float4(1.0, 0.0, 0.0, 0.0);
        }
    )";
    const char *g_particlesShaderSrc = R"(
        fixed {
            quad[4] : float2 = [-0.5, 0.5][0.5, 0.5][-0.5, -0.5][0.5, -0.5]
            uv[4] : float2 = [0, 0][1, 0][0, 1][1, 1]
        }
        const {
            modelTransform : matrix4
            t0_t1_mask_cap : float4
            reserved_swtch : float4
            normal_mw : float4
            right_mh : float4
            minXYZ_hpix : float4
            maxXYZ_vpix : float4
            fogCenter : float4
            fogColor : float4
            fogRadius : float4
            uvStartSize : float4
            offsetsHistory[255] : float4
        }
        inout {
            uv : float2
            tint : float4
            wpos : float3
        }
        vssrc {
            float4 ptcv = (5.0 * float(vertex_ID) + float4(0.25, 1.25, 2.25, 3.25)) * const_maxXYZ_vpix.w;
            float  ptcc = (5.0 * float(vertex_ID) + 4.25) * const_maxXYZ_vpix.w;

            float  t0 = (_floor(const_t0_t1_mask_cap.x / const_minXYZ_hpix.w) + 0.5) * const_minXYZ_hpix.w;
            float  t1 = const_t0_t1_mask_cap.y + 0.5 * const_minXYZ_hpix.w;
            float  tf = (const_t0_t1_mask_cap.x - t0) / const_minXYZ_hpix.w + 0.5;

            float4 m0t0 = _tex2d(0, float2(t0, ptcv.x));
            float4 m0t1 = _tex2d(0, float2(t1, ptcv.x));
            float4 m1t0 = _tex2d(0, float2(t0, ptcv.y));
            float4 m1t1 = _tex2d(0, float2(t1, ptcv.y));

            float3 posKoeffT0 = float3(m0t0.x + m0t0.y / 255.0f, m0t0.z + m0t0.w / 255.0f, m1t0.x + m1t0.y / 255.0f);
            float3 posKoeffT1 = float3(m0t1.x + m0t1.y / 255.0f, m0t1.z + m0t1.w / 255.0f, m1t1.x + m1t1.y / 255.0f);
            float2 angleSinCos = _norm(_lerp(m1t0.zw, m1t1.zw, tf) * 2.0 - 1.0);

            float4 m3t0 = _tex2d(0, float2(t0, ptcv.w));
            float4 m3t1 = _tex2d(0, float2(t1, ptcv.w));
            float3 bornOffset = const_offsetsHistory[int(m3t0.z * 255.0)].xyz;
            float3 posRange = const_maxXYZ_vpix.xyz - const_minXYZ_hpix.xyz;
            float3 posKoeff = _lerp(posKoeffT0, posKoeffT1, tf);
            float3 ptcpos = bornOffset + _transform(float4(const_minXYZ_hpix.xyz + posRange * posKoeff, 1.0), const_modelTransform).xyz;
            float3 ptcdir = _transform(float4(posRange * (posKoeffT1 - posKoeffT0), 0.0), const_modelTransform).xyz;

            float4 m2t0 = _tex2d(0, float2(t0, ptcv.z));
            float4 m2t1 = _tex2d(0, float2(t1, ptcv.z));
            float4 map2 = _lerp(m2t0, m2t1, tf);
            float2 psize = float2(map2.x + map2.y / 255.0f, map2.z + map2.w / 255.0f);
            float3 map3 = _lerp(m3t0.xyz, m3t1.xyz, tf);                         // alpha, texture index, history, mask
            float  fading = float(255.0f * map3.z > const_t0_t1_mask_cap.w);
            float  isAlive = _step(0.5, float(uint(m3t0.w * 255.0f) & uint(const_t0_t1_mask_cap.z))) * float(m3t1.w < 0.5) * fading;

            float2 wh = psize.xy * float2(const_normal_mw.w, const_right_mh.w) * isAlive;

            bool camSwitch = const_reserved_swtch.w > 0.0;
            float3 normal = _select(const_normal_mw.xyz, _norm(frame_cameraPosition.xyz - ptcpos), camSwitch);
            float3 baseUp = _select(_cross(const_normal_mw.xyz, const_right_mh.xyz), _norm(ptcdir), camSwitch);
            float3 baseRight = _norm(_cross(baseUp, normal));
            float3 right = baseRight * angleSinCos.y + baseUp * angleSinCos.x;
            float3 up = baseUp * angleSinCos.y - baseRight * angleSinCos.x;

            float3 relVertexPos = right * fixed_quad[repeat_ID].x * wh.x + up * fixed_quad[repeat_ID].y * wh.y;
            output_position = _transform(float4(ptcpos + relVertexPos, 1.0), frame_plmVPMatrix);
            float3 rgb = _lerp(_tex2d(0, float2(t0, ptcc)).xyz, _tex2d(0, float2(t1, ptcc)).xyz, tf);
            float  frame = _min(_floor(m3t0.y * 255.0 + 0.5), const_reserved_swtch.x - 1.0);
            output_uv = const_uvStartSize.xy + float2((frame + fixed_uv[repeat_ID].x) / const_reserved_swtch.x, fixed_uv[repeat_ID].y) * const_uvStartSize.zw;
            output_tint = float4(rgb, map3.x);
            output_wpos = ptcpos + relVertexPos;
        }
        fssrc {
            float4 color = _tex2d(1, input_uv) * input_tint;
            float  t = _sat((_len(input_wpos - const_fogCenter.xyz) - const_fogRadius.x) / (const_fogRadius.y - const_fogRadius.x));
            output_color[0] = float4(_lerp(color.rgb, const_fogColor.rgb, t * t * (3.0 - 2.0 * t)), color.a);
        }
    )";
    const char *g_gbufferToImgShaderSrc = R"(
        fixed {
            rndv[288] : float3 =
                [-0.02,0.10,0.02][0.06,-0.00,-0.09][0.11,-0.07,0.03][-0.11,-0.11,-0.07][0.10,0.05,0.19][0.00,-0.21,0.20][-0.25,0.17,0.21][-0.44,-0.15,0.00][-0.39,-0.29,0.31][0.04,-0.06,-0.70][-0.05,0.56,0.63][0.52,0.86,-0.05]
                [-0.08,0.04,0.05][-0.04,-0.07,-0.07][0.04,0.03,-0.12][0.11,-0.11,0.06][-0.02,0.21,-0.05][0.24,0.14,-0.05][-0.01,0.20,0.31][0.27,-0.12,0.36][0.47,0.15,0.30][-0.15,-0.67,-0.14][-0.32,0.72,0.30][-0.95,0.25,-0.20]
                [0.04,-0.04,0.08][0.05,0.09,-0.01][0.06,0.00,-0.12][-0.15,0.08,-0.02][0.11,-0.18,-0.06][-0.10,-0.14,-0.23][-0.14,-0.28,0.20][-0.45,-0.02,0.10][-0.49,-0.27,-0.13][0.02,0.69,0.11][0.23,-0.75,0.32][0.88,-0.10,0.47]
                [-0.02,0.09,0.03][0.10,-0.02,0.04][-0.01,-0.11,0.07][0.05,-0.04,-0.15][-0.17,-0.01,0.13][-0.19,-0.20,-0.07][-0.25,0.24,-0.12][-0.06,0.07,-0.46][-0.36,-0.11,-0.44][0.70,-0.03,-0.07][-0.63,0.48,0.29][0.11,0.53,0.84]
                [0.01,0.03,0.09][-0.01,-0.11,0.01][-0.11,-0.03,-0.06][0.13,-0.02,-0.11][-0.17,0.13,0.04][-0.10,0.15,-0.22][0.12,0.32,0.13][0.38,0.19,-0.18][0.18,0.42,-0.35][0.29,-0.64,-0.00][-0.23,0.64,0.50][-0.40,-0.19,0.90]
                [0.06,-0.01,-0.08][0.05,-0.06,0.07][0.02,0.07,0.11][-0.15,-0.08,0.02][0.09,0.20,-0.04][-0.16,0.23,0.07][-0.06,0.09,-0.35][-0.41,-0.11,-0.20][-0.50,0.22,-0.18][0.03,-0.62,0.32][0.33,0.46,-0.62][0.98,-0.05,-0.20]
                [0.06,0.06,0.06][0.07,-0.05,-0.07][-0.02,-0.13,0.01][-0.09,0.05,-0.13][-0.02,-0.08,0.20][-0.25,-0.12,0.07][-0.10,0.28,0.22][-0.30,0.32,-0.15][-0.55,0.18,0.05][0.33,-0.00,-0.62][0.07,0.25,0.80][0.88,-0.05,0.47]
                [-0.01,-0.10,0.02][0.09,0.00,-0.05][-0.03,0.06,-0.11][0.05,0.12,0.10][-0.18,-0.08,-0.10][-0.22,0.18,-0.04][-0.22,-0.16,0.25][-0.04,0.18,0.42][-0.36,0.29,0.34][0.69,0.13,-0.01][-0.58,-0.61,0.06][0.16,-0.89,-0.43]
                [0.09,-0.05,0.02][0.03,0.08,-0.06][-0.07,-0.01,-0.11][-0.07,0.11,0.11][-0.02,-0.20,-0.09][-0.26,-0.11,0.00][0.08,-0.25,0.26][-0.14,0.07,0.44][-0.38,-0.16,0.40][0.19,0.67,-0.08][0.30,-0.79,0.08][0.81,-0.29,-0.50]
                [0.10,-0.01,-0.00][-0.02,0.02,-0.10][-0.09,-0.09,-0.04][-0.08,0.14,0.05][0.04,-0.21,0.06][-0.19,-0.12,0.18][0.24,0.00,0.28][-0.03,0.32,0.33][-0.16,0.08,0.55][-0.13,0.47,-0.50][0.60,-0.48,0.34][0.70,-0.42,-0.58]
                [-0.09,0.04,-0.01][0.03,0.03,0.10][0.02,-0.11,0.07][0.15,0.05,-0.06][-0.15,-0.16,-0.02][0.09,-0.24,-0.12][-0.19,0.05,-0.31][0.22,0.15,-0.38][0.19,-0.17,-0.52][0.36,0.44,0.41][-0.76,-0.14,-0.33][-0.83,0.20,0.53]
                [-0.03,0.03,0.09][0.10,-0.04,0.02][0.00,-0.12,-0.04][0.05,0.09,-0.13][-0.17,-0.12,0.07][-0.17,-0.10,-0.21][-0.28,0.23,0.08][-0.08,0.38,-0.26][-0.35,0.22,-0.40][0.69,0.10,-0.01][-0.68,0.04,0.50][0.06,-0.26,0.96]
                [-0.05,-0.09,-0.01][-0.04,0.04,0.09][0.10,0.03,0.08][-0.03,0.14,-0.09][0.15,-0.16,0.02][0.26,0.05,-0.10][-0.04,-0.23,-0.29][-0.09,0.17,-0.42][0.24,0.10,-0.51][-0.45,0.45,0.30][0.11,-0.81,-0.21][-0.32,-0.73,0.61]
                [-0.02,-0.09,-0.05][0.10,-0.02,0.04][0.08,0.10,-0.04][-0.07,0.04,0.15][-0.01,0.04,-0.21][-0.10,0.26,-0.07][-0.31,-0.13,-0.13][-0.39,0.02,0.25][-0.50,0.28,0.05][0.38,-0.18,0.56][-0.33,-0.30,-0.72][0.51,-0.66,-0.55]
                [-0.01,0.08,-0.05][0.10,0.01,0.04][-0.01,-0.01,0.13][0.03,-0.15,-0.07][-0.16,0.11,0.10][-0.20,-0.15,0.13][-0.26,0.08,-0.25][-0.11,-0.31,-0.33][-0.41,-0.37,-0.16][0.68,-0.15,-0.06][-0.59,0.58,-0.16][0.22,0.97,0.08]
                [0.03,-0.10,0.01][0.01,0.04,0.10][0.08,0.11,-0.01][-0.16,0.05,-0.00][0.18,-0.02,-0.13][0.01,0.16,-0.24][-0.06,-0.28,-0.23][-0.42,-0.07,-0.18][-0.30,0.05,-0.49][-0.27,0.16,0.63][0.43,-0.59,-0.42][0.73,-0.52,0.45]
                [0.05,-0.09,-0.01][-0.09,-0.01,-0.06][-0.11,0.02,0.07][0.04,0.14,-0.07][-0.00,-0.10,0.19][0.00,0.17,0.23][0.35,-0.09,0.09][0.35,0.29,-0.10][0.37,0.38,0.24][-0.31,0.12,-0.62][0.44,-0.57,0.44][-0.21,-0.97,-0.08]
                [0.06,-0.08,-0.02][0.07,0.08,-0.02][-0.06,0.07,-0.09][-0.03,0.07,0.15][-0.09,-0.11,-0.16][-0.28,0.02,-0.02][-0.05,-0.35,0.11][-0.13,-0.09,0.44][-0.45,-0.16,0.32][0.46,0.49,0.21][-0.06,-0.78,-0.31][0.66,-0.33,-0.67]
                [-0.09,0.02,0.03][0.01,0.06,-0.09][0.10,0.08,0.02][0.05,-0.13,-0.09][0.01,0.09,0.20][0.22,-0.08,0.17][-0.21,-0.20,0.23][-0.01,-0.46,-0.04][0.18,-0.48,0.25][-0.01,0.08,-0.70][-0.46,0.09,0.70][-0.64,0.77,0.09]
                [0.08,0.05,-0.03][0.03,-0.10,-0.02][-0.01,-0.06,0.11][-0.14,-0.03,-0.08][0.08,0.11,0.17][-0.19,0.08,0.20][0.02,0.36,-0.09][-0.34,0.20,-0.25][-0.45,0.35,0.04][-0.01,-0.58,-0.40][0.44,0.69,0.19][1.00,-0.03,0.03]
                [0.02,-0.04,-0.09][-0.04,-0.08,0.06][0.07,-0.01,0.11][-0.13,0.10,0.04][0.22,0.00,-0.04][0.14,0.22,0.11][0.05,0.15,-0.33][-0.26,0.36,-0.14][0.01,0.57,-0.08][-0.55,-0.33,0.27][0.55,-0.01,-0.64][0.34,-0.87,-0.36]
                [0.07,0.05,0.04][-0.08,0.02,0.07][-0.10,0.04,-0.07][-0.02,-0.16,0.02][0.05,0.15,-0.15][-0.04,-0.08,-0.27][0.36,-0.02,-0.07][0.21,-0.41,-0.01][0.23,-0.39,-0.36][-0.38,-0.19,0.56][0.64,0.48,-0.25][0.14,0.91,0.40]
                [-0.02,0.02,0.10][0.09,0.06,-0.02][0.09,-0.08,-0.05][-0.08,0.08,-0.12][0.02,-0.19,0.10][-0.08,-0.23,-0.15][-0.30,-0.06,0.20][-0.41,0.13,-0.16][-0.49,-0.20,-0.23][0.30,0.59,-0.23][-0.26,-0.40,0.69][0.53,0.06,0.84]
                [0.03,-0.09,-0.01][-0.09,-0.02,0.05][0.00,0.07,0.11][-0.07,0.09,-0.12][0.18,-0.02,0.12][0.16,0.24,0.03][0.27,-0.12,-0.22][0.03,0.15,-0.44][0.30,0.35,-0.35][-0.70,-0.06,-0.04][0.72,-0.44,0.04][0.03,-0.86,0.51]
            rndo[16] : int4 =
                [8,3,9,0][6,14,3,0][10,0,12,0][11,7,5,0][12,1,13,0][7,6,2,0][13,8,15,0][9,10,14,0][1,5,1,0][3,11,0,0][0,2,11,0][14,9,8,0][5,4,4,0][2,15,10,0][4,13,6,0][15,12,7,0]
            quad[4] : float2 = [-1, 1][1, 1][-1, -1][1, -1]
            uv[4] : float2 = [0, 0][1, 0][0, 1][1, 1]
        }
        const {
            darkColor : float4
            sunDirection : float4
            sunColor : float4
            fogCenter : float4
            fogColor : float4
            fogRadius : float4
            aoParams : float4
        }
        inout {
            uv : float2
        }
        fndef getWPos(float2 uv, float depth) -> float3 {
            float4 clipSpasePos = float4(uv * float2(2.0, -2.0) - float2(1.0, -1.0), depth, 1);
            float4 wpos = _transform(clipSpasePos, frame_invVPMatrix);
            return wpos.xyz / wpos.w;
        }
        fndef getDPos(float3 wpos) -> float3 {
            float4 clipSpasePos = _transform(float4(wpos, 1.0), frame_stdVPMatrix);
            return float3(0.5, -0.5, 1.0) * clipSpasePos.xyz / clipSpasePos.w + float3(0.5, 0.5, 0.0);
        }
        vssrc {
            output_position = float4(fixed_quad[repeat_ID], 0.1, 1.0);
            output_uv = fixed_uv[repeat_ID];
        }
        fssrc {
            float4 gbuffer = _tex2d(1, input_uv);
            float  gdepth = _tex2d(2, input_uv).r;
            float3 normal = _norm(float3(2.0, 2.0, 2.0) * gbuffer.rgb - float3(1.0, 1.0, 1.0));
            float3 color = _tex2d(0, float2(gbuffer.w, 0)).rgb;
            float3 wpos = getWPos(input_uv, gdepth);
            float3 wnpos = wpos + 0.05 * normal;
            float  lit = 1.0;

            if (const_aoParams.x > 0.5) {
                int3   cell = int3(_floor(wpos * 32.0)) & 15;
                int    offset = 12 * ((fixed_rndo[cell.x].x + fixed_rndo[cell.y].y + fixed_rndo[cell.z].z) % 24);
                float  rscale = 0.015 / (gdepth * gdepth + 0.0000001);
                lit = 0.0;

                for (int i = 0; i < 12; i++) {
                    float3 rv = 3.5 * fixed_rndv[offset + i];
                    rv = _sign(_dot(normal, rv)) * rv;
                    float3 dpos = getDPos(wnpos + rv);
                    float  rdepth = _tex2d(2, dpos.xy).r;
                    lit += _step(rdepth, dpos.z) + _clamp(rscale * (rdepth - dpos.z));
                }

                lit = lit / 12.0;
            }

            float  lambert = 0.5 + 0.5 * _dot(normal, const_sunDirection.xyz);
            float3 dark = const_darkColor.rgb;
            float3 light = dark * (0.5 + 0.5 * lit) + (float3(1.0, 1.0, 1.0) - dark) * lambert * const_sunColor.rgb * lit;
            float  t = _sat((_len(wpos - const_fogCenter.xyz) - const_fogRadius.x) / (const_fogRadius.y - const_fogRadius.x));
            float  fog = _select(t * t * (3.0 - 2.0 * t), 1.0, gdepth < 0.0000001);
            output_color[0] = float4(_lerp(light * color, const_fogColor.rgb, fog), 1);

        }
    )";
    const char *g_imgToScreenShaderSrc = R"(
        fixed {
            quad[4] : float2 = [-1, 1][1, 1][-1, -1][1, -1]
            uv[4] : float2 = [0, 0][1, 0][0, 1][1, 1]
        }
        inout {
            uv : float2
        }
        vssrc {
            output_position = float4(fixed_quad[repeat_ID], 0.1, 1.0);
            output_uv = fixed_uv[repeat_ID];
        }
        fssrc {
            output_color[0] = _tex2d(0, input_uv);
        }
    )";
    const char *g_meshEffectShaderHeadSrc = R"(
        fixed {
            corner[4] : float2 = [0, 1][1, 1][0, 0][1, 0]
        }
        const {
            rect : float4
            args : float4
            idAndCenter : float4
        }
        inout {
            uv : float2
        }
        fndef cover(float2 uv) -> float1 {
            return _step(_abs(_tex2d(1, uv).x - const_idAndCenter.x), 0.5 / 255.0);
        }
        fndef wpos(float2 uv) -> float3 {
            float4 clipSpacePos = float4(uv * float2(2.0, -2.0) - float2(1.0, -1.0), _tex2d(3, uv).r, 1.0);
            float4 result = _transform(clipSpacePos, frame_invVPMatrix);
            return result.xyz / result.w;
        }
        fndef normal(float2 uv) -> float3 {
            return _norm(float3(2.0, 2.0, 2.0) * _tex2d(2, uv).rgb - float3(1.0, 1.0, 1.0));
        }
    )";
    const char *g_meshEffectShaderTailSrc = R"(
        vssrc {
            float2 position = _lerp(const_rect.xy, const_rect.zw, fixed_corner[repeat_ID]);
            output_position = float4(position, 0.1, 1.0);
            output_uv = position * float2(0.5, -0.5) + float2(0.5, 0.5);
        }
        fssrc {
            output_color[0] = effect(_tex2d(0, input_uv), input_uv, const_idAndCenter.yz, const_args);
        }
    )";
}

namespace core {
    SceneInterfaceImpl::SceneInterfaceImpl(
        const foundation::PlatformInterfacePtr &platform,
        const foundation::RenderingInterfacePtr &rendering
    )
    : _platform(platform)
    , _rendering(rendering)
    {
        setCameraLookAt({45, 45, 45}, {0, 0, 0});
    }
    
    SceneInterfaceImpl::~SceneInterfaceImpl() {
        _platform->removeEventHandler(_resizeToken);
    }
    
    void SceneInterfaceImpl::setCameraLookAt(const math::vector3f &position, const math::vector3f &sceneCenter, const math::vector2f &perspectiveShift, const math::vector3f &cameraShift) {
        _camera.position = position;
        _camera.target = sceneCenter;
        
        math::vector3f right = math::vector3f(0, 1, 0).cross(position - sceneCenter).normalized();
        math::vector3f nrmlook = (sceneCenter - position).normalized();

        _camera.right = right.normalized();
        _camera.forward = nrmlook;
        _camera.up = _camera.right.cross(nrmlook).normalized();
        
        float aspect = _platform->getScreenWidth() / _platform->getScreenHeight();

        const float fovY = 50.0f / 180.0f * MATH_PI;
        const float yS = 1.0f / std::tan(0.5f * fovY);
        const float depth = (sceneCenter - position).length() - cameraShift.z;

        const math::transform3f viewMatrix = math::transform3f::lookAtRH(position, sceneCenter, _camera.up) * math::transform3f::identity().translated(cameraShift);
        const math::transform3f lensShift = math::transform3f::identity().translated({perspectiveShift.x * yS / (aspect * depth), perspectiveShift.y * yS / depth, 0});

        _camera.position = position - _camera.right * cameraShift.x - _camera.up * cameraShift.y + _camera.forward * cameraShift.z;
        _camera.plmVPMatrix = viewMatrix * math::transform3f::platformPerspectiveFovRH(fovY, aspect, 0.1f, 10000.0f) * lensShift;
        _camera.stdVPMatrix = viewMatrix * math::transform3f::perspectiveFovRH(fovY, aspect, 0.1f, 10000.0f) * lensShift;
        _camera.invVPMatrix = _camera.stdVPMatrix.inverted();
        _camera.yScale = yS;
    }
    
    void SceneInterfaceImpl::setEnvironment(const math::color &dark, const math::vector3f &sunDirection, const math::color &sunColor, const math::vector3f &fogCenter, const math::color &fogColor, const math::vector2f &fogRadius) {
        _environment.darkColor = math::vector4f(dark.r, dark.g, dark.b, dark.a);
        _environment.sunDirection = math::vector4f(sunDirection.normalized(), 0.0f);
        _environment.sunColor = math::vector4f(sunColor.r, sunColor.g, sunColor.b, sunColor.a);
        _environment.fogCenter = math::vector4f(fogCenter, 1.0f);
        _environment.fogColor = math::vector4f(fogColor.r, fogColor.g, fogColor.b, fogColor.a);
        _environment.fogRadius = math::vector4f(fogRadius, 0.0f, 0.0f);
    }
    
    SceneInterface::ArrowsPtr SceneInterfaceImpl::addArrows() {
        return _arrows.emplace_back(std::make_shared<ArrowsImpl>());
    }
    
    SceneInterface::LineSetPtr SceneInterfaceImpl::addLineSet() {
        return _lineSets.emplace_back(std::make_shared<LineSetImpl>());
    }
    
    SceneInterface::BoundingSpherePtr SceneInterfaceImpl::addBoundingSphere(const math::vector3f &position, float radius, const math::color &rgba) {
        return _boundingSpheres.emplace_back(std::make_shared<BoundingSphereImpl>(position, radius, rgba));
    }
    
    SceneInterface::MeshEffectPtr SceneInterfaceImpl::addMeshEffect(std::uint8_t effectId, const char *shaderFunc, const math::vector3f &bbExtend) {
        const std::string source = std::string(g_meshEffectShaderHeadSrc) + shaderFunc + g_meshEffectShaderTailSrc;
        const foundation::RenderShaderPtr shader = _rendering->createShader(source.c_str(), foundation::InputLayout{
            .repeat = 4
        });
        return _meshEffects.emplace_back(std::make_shared<MeshEffectImpl>(effectId, shader, bbExtend));
    }

    SceneInterface::BoundingBoxPtr SceneInterfaceImpl::addBoundingBox(const math::vector3f &position, const math::bound3f &bbox, const math::color &rgba) {
        return _boundingBoxes.emplace_back(std::make_shared<BoundingBoxImpl>(position, bbox, rgba));
    }
    
    SceneInterface::VoxelMeshPtr SceneInterfaceImpl::addVoxelMesh(const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &description) {
        std::shared_ptr<VoxelMeshImpl> result = std::make_shared<VoxelMeshImpl>(voxels, frameOffsets, description);
        return _voxelMeshes.emplace_back(result);
    }
    
    SceneInterface::GroundMeshPtr SceneInterfaceImpl::addGroundMesh(const foundation::RenderDataPtr &mesh, const foundation::RenderTexturePtr &texture) {
        std::shared_ptr<GroundMeshImpl> result = std::make_shared<GroundMeshImpl>(mesh, texture);
        return _groundMeshes.emplace_back(result);
    }
    
    SceneInterface::VegetationPtr SceneInterfaceImpl::addVegetation(const ByteDataPtr &map, const math::vector3i &margs, const util::Description &desc, const foundation::RenderTexturePtr &tx) {
        std::shared_ptr<VegetationImpl> result = std::make_shared<VegetationImpl>(_rendering, map, margs, desc, tx);
        return _vegetations.emplace_back(result);
    }
    SceneInterface::VegetationPtr SceneInterfaceImpl::addVegetation(const ByteDataPtr &map, const math::vector3i &margs, const util::Description &desc, const std::vector<std::pair<std::uint32_t, ByteDataPtr>> &vxm) {
        std::shared_ptr<VegetationImpl> result = std::make_shared<VegetationImpl>(_rendering, map, margs, desc, vxm);
        return _vegetations.emplace_back(result);
    }
    
    SceneInterface::ParticlesPtr SceneInterfaceImpl::addParticles(const foundation::RenderTexturePtr &tx, const foundation::RenderTexturePtr &map, const util::Description &description) {
        std::shared_ptr<ParticleEmitterImpl> result = std::make_shared<ParticleEmitterImpl>(tx, map, description);
        return _particleEmitters.emplace_back(result);
    }
    
    SceneInterface::CustomMeshPtr SceneInterfaceImpl::addCustomMesh(const foundation::InputLayout &layout, const char *shaderSource, bool renderToGBuffer, foundation::BlendType blendType, foundation::DepthBehavior depthBehavior) {
        std::shared_ptr<CustomMeshImpl> result = std::make_shared<CustomMeshImpl>(_rendering, _rendering->createShader(shaderSource, layout), renderToGBuffer, blendType, depthBehavior);
        return _customMeshes.emplace_back(result);
    }

    math::vector3f SceneInterfaceImpl::getCameraPosition() const {
        return _camera.position;
    }
    math::vector3f SceneInterfaceImpl::getCameraDirection() const {
        return _camera.forward;
    }
    math::vector3f SceneInterfaceImpl::getCameraRight() const {
        return _camera.right;
    }
    
    math::vector2f SceneInterfaceImpl::getScreenCoordinates(const math::vector3f &worldPosition) const {
        math::vector4f tpos = math::vector4f(worldPosition, 1.0f);
        
        tpos = tpos.transformed(_camera.stdVPMatrix);
        tpos.x /= tpos.w;
        tpos.y /= tpos.w;
        tpos.z /= tpos.w;
        
        math::vector2f result = math::vector2f(std::numeric_limits<float>::min(), std::numeric_limits<float>::min());
        
        if (tpos.z > 0.0f) {
            result.x = (tpos.x + 1.0f) * 0.5f * _platform->getScreenWidth();
            result.y = (1.0f - tpos.y) * 0.5f * _platform->getScreenHeight();
        }
        
        return result;
    }
    
    math::vector3f SceneInterfaceImpl::getWorldDirection(const math::vector2f &screenPosition, math::vector3f *outCamPosition) const {
        if (outCamPosition) {
            *outCamPosition = _camera.position;
        }
        
        float relScreenPosX = 2.0f * screenPosition.x / _platform->getScreenWidth() - 1.0f;
        float relScreenPosY = 1.0f - 2.0f * screenPosition.y / _platform->getScreenHeight();
        
        const math::vector4f worldPos = math::vector4f(relScreenPosX, relScreenPosY, 0.0f, 1.0f).transformed(_camera.invVPMatrix);
        return (math::vector3f(worldPos.x / worldPos.w, worldPos.y / worldPos.w, worldPos.z / worldPos.w) - _camera.position).normalized();
    }
    
    // TODO: render
    // + Particles (dithering mask opaque)
    // + Skybox + texture types
    //
    //
    void SceneInterfaceImpl::updateAndDraw(float dtSec) {
        util::cleanupUnused(_arrows);
        util::cleanupUnused(_lineSets);
        util::cleanupUnused(_boundingSpheres);
        util::cleanupUnused(_boundingBoxes);
        util::cleanupUnused(_voxelMeshes);
        util::cleanupUnused(_groundMeshes);
        util::cleanupUnused(_vegetations);
        util::cleanupUnused(_particleEmitters);
        util::cleanupUnused(_customMeshes);
        util::cleanupUnused(_meshEffects);

        _statistics = StatInfo {
            _arrows.size(),
            _lineSets.size(),
            _boundingSpheres.size(),
            _boundingBoxes.size(),
            _voxelMeshes.size(),
            _groundMeshes.size(),
            _vegetations.size(),
            _particleEmitters.size(),
            std::size_t(std::count_if(_voxelMeshes.begin(), _voxelMeshes.end(), [](const auto &m) { return m->enabled; }))
        };

        if (_initialized == false) {
            _initialized = true;

            _palette = _rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 256, 1, { resource::PALETTE });
            _arrowShader = _rendering->createShader(g_arrowShaderSrc, foundation::InputLayout{});
            _lineShader = _rendering->createShader(g_lineShaderSrc, foundation::InputLayout{});
            _boundingSphereShader = _rendering->createShader(g_boundingSphereShaderSrc, foundation::InputLayout{
                .repeat = 62
            });
            _boundingBoxShader = _rendering->createShader(g_boundingBoxShaderSrc, foundation::InputLayout{
                .repeat = 24
            });
            _voxelMeshShader = _rendering->createShader(g_voxelMeshShaderSrc, layouts::VTXMVOX);
            _groundMeshShader = _rendering->createShader(g_groundMeshShaderSrc, layouts::VTXNRMUV);
            _vegetationShader = _rendering->createShader(g_vegetationShaderSrc, layouts::VTXVEG);
            _particlesShader = _rendering->createShader(g_particlesShaderSrc, foundation::InputLayout{
                .repeat = 4
            });
            _gbufferToImgShader = _rendering->createShader(g_gbufferToImgShaderSrc, foundation::InputLayout{
                .repeat = 4
            });
            _imgToScreenShader = _rendering->createShader(g_imgToScreenShaderSrc, foundation::InputLayout{
                .repeat = 4
            });

            auto createTargets = [this]() {
                const std::uint32_t w = std::uint32_t(_rendering->getBackBufferSize().x);
                const std::uint32_t h = std::uint32_t(_rendering->getBackBufferSize().y);
                _gbuffer = _rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 2, w, h, true);
                _img = _rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, w, h, false);
            };
            createTargets();
            _resizeToken = _platform->addResizeHandler(std::move(createTargets));
        }

        _rendering->updateFrameConstants(_camera.plmVPMatrix, _camera.stdVPMatrix, _camera.invVPMatrix, _camera.position, _camera.forward);
        
        if (_gbuffer) {
            const auto drawCustomMeshes = [this](foundation::RenderingInterface &rendering, bool renderToGBuffer) {
                for (const auto &customMesh : _customMeshes) {
                    if (customMesh->enabled && customMesh->mesh && customMesh->renderToGBuffer == renderToGBuffer) {
                        if (renderToGBuffer) {
                            rendering.applyShader(customMesh->shader, customMesh->topology, foundation::BlendType::DISABLED, foundation::DepthBehavior::TEST_AND_WRITE);
                        }
                        else {
                            rendering.applyShader(customMesh->shader, customMesh->topology, customMesh->blendType, customMesh->depthBehavior);
                        }
                        if (customMesh->constants.size()) {
                            rendering.applyShaderConstants(customMesh->constants.data());
                        }
                        if (customMesh->texture) {
                            rendering.applyTextures({
                                {customMesh->texture, foundation::SamplerType::NEAREST}
                            });
                        }
                        rendering.draw(customMesh->mesh);
                    }
                }
            };
            _rendering->forTarget(_gbuffer, nullptr, math::color{0.0, 0.0, 0.0, 1.0}, [&](foundation::RenderingInterface &rendering) {
                rendering.setWireframeEnabled(_wireframeEnabled);
                rendering.applyShader(_groundMeshShader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::TEST_AND_WRITE);
                for (const auto &groundMesh : _groundMeshes) {
                    if (groundMesh->enabled) {
                        rendering.applyShaderConstants(&groundMesh->transform);
                        rendering.applyTextures({
                            {groundMesh->texture, foundation::SamplerType::NEAREST}
                        });
                        rendering.draw(groundMesh->mesh);
                    }
                }
                rendering.applyShader(_vegetationShader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::TEST_AND_WRITE);
                for (const auto &vegetation : _vegetations) {
                    if (vegetation->enabled && vegetation->isVoxelMesh == false) {
                        rendering.applyShaderConstants(&vegetation->constants.transform);
                        rendering.applyTextures({
                            {vegetation->texture, foundation::SamplerType::NEAREST}
                        });
                        rendering.draw(vegetation->mesh);
                    }
                }
            
                rendering.applyShader(_voxelMeshShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::TEST_AND_WRITE);
                for (const auto &voxelMesh : _voxelMeshes) {
                    if (voxelMesh->enabled && voxelMesh->voxels) {
                        rendering.applyShaderConstants(&voxelMesh->constants);
                        rendering.draw(voxelMesh->voxels, 1, voxelMesh->frameOffsets[voxelMesh->frameIndex], voxelMesh->getFrameVoxelCount());
                    }
                }
                for (const auto &vegetation : _vegetations) {
                    if (vegetation->enabled && vegetation->isVoxelMesh == true) {
                        rendering.applyShaderConstants(&vegetation->constants);
                        rendering.draw(vegetation->mesh);
                    }
                }
                drawCustomMeshes(rendering, true);
                rendering.setWireframeEnabled(false);
            });
            _rendering->forTarget(_img, nullptr, math::color{0.0, 0.0, 0.0, 0.0}, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_gbufferToImgShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&_environment);
                rendering.applyTextures({
                    {_palette, foundation::SamplerType::NEAREST},
                    {_gbuffer->getTexture(0), foundation::SamplerType::NEAREST},
                    {_gbuffer->getDepth(), foundation::SamplerType::NEAREST},
                });
                rendering.draw();
            });
            _rendering->forTarget(nullptr, nullptr, math::color{0.0, 0.0, 0.0, 0.0}, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_imgToScreenShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({
                    {_img->getTexture(0), foundation::SamplerType::NEAREST},
                });
                rendering.draw();
            });
            _rendering->forTarget(nullptr, _gbuffer->getDepth(), std::nullopt, [&](foundation::RenderingInterface &rendering) {
                drawCustomMeshes(rendering, false);
            });
            _rendering->forTarget(nullptr, nullptr, std::nullopt, [&](foundation::RenderingInterface &rendering) {
                for (const auto &effect : _meshEffects) {
                    rendering.applyShader(effect->shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED);
                    rendering.applyTextures({
                        {_img->getTexture(0), foundation::SamplerType::NEAREST},
                        {_gbuffer->getTexture(1), foundation::SamplerType::NEAREST},
                        {_gbuffer->getTexture(0), foundation::SamplerType::NEAREST},
                        {_gbuffer->getDepth(), foundation::SamplerType::NEAREST},
                    });
                    for (const auto &voxelMesh : _voxelMeshes) {
                        if (voxelMesh->enabled && voxelMesh->effectId == effect->effectId) {
                            float scale;
                            math::vector2f uvCenter;
                            const math::bound3f &bb = voxelMesh->bbox;
                            const math::vector3f &ext = effect->bbExtend;
                            const math::bound3f bbox = {bb.xmin - ext.x, bb.ymin - ext.y, bb.zmin - ext.z, bb.xmax + ext.x, bb.ymax + ext.y, bb.zmax + ext.z};
                            const MeshEffectImpl::Constants constants = {
                                .rect = _getScreenRect(bbox, voxelMesh->constants.transform, scale, uvCenter),
                                .args = math::vector4f(voxelMesh->effectArgs, scale),
                                .idAndCenter = math::vector4f(float(effect->effectId) / 255.0f, uvCenter.x, uvCenter.y, 0.0f)
                            };
                            if (constants.rect.x < constants.rect.z && constants.rect.y < constants.rect.w) {
                                rendering.applyShaderConstants(&constants);
                                rendering.draw();
                            }
                        }
                    }
                }
            });
            _rendering->forTarget(nullptr, _gbuffer->getDepth(), std::nullopt, [&](foundation::RenderingInterface &rendering) {
                std::optional<bool> additiveBlend;
                for (const auto &emitter : _particleEmitters) {
                    if (emitter->enabled) {
                        if (additiveBlend != emitter->additiveBlend) {
                            additiveBlend = emitter->additiveBlend;
                            const foundation::BlendType blendType = emitter->additiveBlend ? foundation::BlendType::ADDITIVE : foundation::BlendType::MIXING;
                            rendering.applyShader(_particlesShader, foundation::RenderTopology::TRIANGLESTRIP, blendType, foundation::DepthBehavior::TEST_ONLY);
                        }
                        rendering.applyShaderConstants(emitter->getUpdatedConstants(_camera.forward, _camera.right, _environment));
                        rendering.applyTextures({
                            {emitter->map, foundation::SamplerType::NEAREST},
                            {emitter->texture, foundation::SamplerType::NEAREST}
                        });
                        rendering.draw(emitter->particleCount);
                    }
                }
                if (_lineDrawingEnabled) {
                    rendering.applyShader(_arrowShader, foundation::RenderTopology::LINES, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED);
                    for (const auto &set : _arrows) {
                        if (set->enabled) {
                            for (const auto &arrow : set->arrows) {
                                set->fillShaderConstants(arrow);
                                rendering.applyShaderConstants(&set->shaderConstants);
                                rendering.draw(34);
                            }
                        }
                    }
                    rendering.applyShader(_lineShader, foundation::RenderTopology::LINES, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED);
                    for (const auto &set : _lineSets) {
                        if (set->enabled) {
                            for (auto &bucket : set->buckets) {
                                bucket.transform = set->transform;
                                rendering.applyShaderConstants(&bucket);
                                rendering.draw(48);
                            }
                        }
                    }
                    rendering.applyShader(_boundingBoxShader, foundation::RenderTopology::LINES, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED);
                    for (const auto &bbox : _boundingBoxes) {
                        if (bbox->enabled) {
                            rendering.applyShaderConstants(&bbox->bboxData);
                            rendering.draw();
                        }
                    }
                    rendering.applyShader(_boundingSphereShader, foundation::RenderTopology::LINES, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED);
                    for (const auto &bsphere : _boundingSpheres) {
                        if (bsphere->enabled) {
                            rendering.applyShaderConstants(&bsphere->bsphereData);
                            rendering.draw(3);
                        }
                    }
                }
            });
        }
    }

    void SceneInterfaceImpl::setLinesDrawingEnabled(bool enabled) {
        _lineDrawingEnabled = enabled;
    }

    void SceneInterfaceImpl::setAOEnabled(bool enabled) {
        _environment.aoParams.x = enabled ? 1.0f : 0.0f;
    }

    void SceneInterfaceImpl::setWireframeEnabled(bool enabled) {
        _wireframeEnabled = enabled;
    }

    auto SceneInterfaceImpl::getStatistics() const -> const StatInfo & {
        return _statistics;
    }

    math::vector4f SceneInterfaceImpl::_getScreenRect(const math::bound3f &bbox, const math::transform3f &transform, float &outScale, math::vector2f &outUVCenter) const {
        math::vector4f result = {1.0f, 1.0f, -1.0f, -1.0f};
        const math::vector4f center = math::vector4f(0.0f, 0.0f, 0.0f, 1.0f).transformed(transform).transformed(_camera.stdVPMatrix);
        outScale = 1.0f;
        outUVCenter = {0.5f, 0.5f};

        for (int i = 0; i < 8; i++) {
            const math::vector4f corner = math::vector4f(i & 1 ? bbox.xmax : bbox.xmin, i & 2 ? bbox.ymax : bbox.ymin, i & 4 ? bbox.zmax : bbox.zmin, 1.0f);
            const math::vector4f clip = corner.transformed(transform).transformed(_camera.stdVPMatrix);
            if (clip.w <= std::numeric_limits<float>::epsilon()) {
                return {-1.0f, -1.0f, 1.0f, 1.0f};
            }
            result.x = std::min(result.x, clip.x / clip.w);
            result.y = std::min(result.y, clip.y / clip.w);
            result.z = std::max(result.z, clip.x / clip.w);
            result.w = std::max(result.w, clip.y / clip.w);
        }

        outScale = 0.5f * _rendering->getBackBufferSize().y * _camera.yScale / center.w / MESH_EFFECT_SCALE;
        outUVCenter = {0.5f + 0.5f * center.x / center.w, 0.5f - 0.5f * center.y / center.w};
        return {std::max(result.x, -1.0f), std::max(result.y, -1.0f), std::min(result.z, 1.0f), std::min(result.w, 1.0f)};
    }
}

// + Cubemap shadows
//

