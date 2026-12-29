
#include "runner.h"
#include "foundation/layouts.h"
#include "core/emitter_baker.h"

namespace test {
    class ScenePixelTest : public PixelTestInterface {
    public:
        void updateAndDraw(const API &api) override {}

    protected:
        static auto addQuad(
            const API &api,
            bool renderToGBuffer,
            const math::vector3f &min,
            const math::vector3f &max,
            const math::vector4f &color,
            foundation::BlendType blendType = foundation::BlendType::MIXING,
            foundation::DepthBehavior depthBehavior = foundation::DepthBehavior::TEST_AND_WRITE
        ) -> core::SceneInterface::CustomMeshPtr {
            const float vertexes[] = {
                min.x, min.y, min.z,
                max.x, min.y, max.z,
                min.x, max.y, min.z,
                max.x, max.y, max.z,
            };
            return addMesh(api, renderToGBuffer, foundation::RenderTopology::TRIANGLESTRIP, vertexes, 4, &color, blendType, depthBehavior);
        }
        static auto addMesh(
            const API &api,
            bool renderToGBuffer,
            foundation::RenderTopology topology,
            const float *vertexes,
            std::uint32_t vcnt,
            const math::vector4f *color,
            foundation::BlendType blendType = foundation::BlendType::MIXING,
            foundation::DepthBehavior depthBehavior = foundation::DepthBehavior::TEST_AND_WRITE
        ) -> core::SceneInterface::CustomMeshPtr {
            const char *shaderSrc = renderToGBuffer ? R"(
                const {
                    color : float4
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), frame_plmVPMatrix);
                }
                fssrc {
                    output_color[0] = float4(0.5, 0.5, 1.0, const_color.a);
                }
            )" : R"(
                const {
                    color : float4
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), frame_plmVPMatrix);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT3},
                }
            };
            core::SceneInterface::CustomMeshPtr result = api.scene->addCustomMesh(layout, shaderSrc, renderToGBuffer, blendType, depthBehavior);
            result->setGeometry(topology, vertexes, vcnt);
            if (color) {
                result->setShaderConstants(color);
            }
            return result;
        }
        static auto framePixel(const API &api, const std::uint8_t *frame, const math::vector3f &position) -> const std::uint8_t * {
            const math::vector2f p = api.scene->getScreenCoordinates(position);
            const std::size_t x = std::size_t(p.x * float(foundation::TESTING_RENDER_WIDTH) / api.platform->getScreenWidth());
            const std::size_t y = std::size_t(p.y * float(foundation::TESTING_RENDER_HEIGHT) / api.platform->getScreenHeight());
            return frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
        }
        static bool pixelIs(const std::uint8_t *p, int r, int g, int b) {
            return std::abs(p[0] - r) <= 8 && std::abs(p[1] - g) <= 8 && std::abs(p[2] - b) <= 8;
        }
        static bool pixelIs(const std::uint8_t *p, const std::uint8_t *other) {
            return pixelIs(p, other[0], other[1], other[2]);
        }
        static bool pixelNear(const API &api, const std::uint8_t *frame, const math::vector3f &position, const std::uint8_t *other, bool equal = true) {
            const std::uint8_t *center = framePixel(api, frame, position);
            for (int y = -1; y <= 1; y++) {
                for (int x = -1; x <= 1; x++) {
                    if (pixelIs(center + (y * int(foundation::TESTING_RENDER_WIDTH) + x) * 4, other) == equal) {
                        return true;
                    }
                }
            }
            return false;
        }

        std::vector<core::SceneInterface::CustomMeshPtr> _meshes;
    };
}

namespace test {
    bool scene_statistics_test(const API &api) {
        {
            core::SceneInterface::ArrowsPtr arrows = api.scene->addArrows();
            core::SceneInterface::LineSetPtr lineSet0 = api.scene->addLineSet();
            core::SceneInterface::LineSetPtr lineSet1 = api.scene->addLineSet();
            core::SceneInterface::BoundingSpherePtr sphere = api.scene->addBoundingSphere({0, 0, 0}, 1.0f, {1, 1, 1, 1});
            core::SceneInterface::BoundingBoxPtr box = api.scene->addBoundingBox({0, 0, 0}, {-1, -1, -1, 1, 1, 1}, {1, 1, 1, 1});

            api.scene->updateAndDraw(0.0f);

            const core::SceneInterface::StatInfo stats = api.scene->getStatistics();
            EXPECT_EQ(stats.arrowsCount, 1);
            EXPECT_EQ(stats.lineSetsCount, 2);
            EXPECT_EQ(stats.boundingSpheresCount, 1);
            EXPECT_EQ(stats.boundingBoxesCount, 1);
            EXPECT_EQ(stats.voxelMeshesCount, 0);
            EXPECT_EQ(stats.groundMeshesCount, 0);
            EXPECT_EQ(stats.vegetationsCount, 0);
            EXPECT_EQ(stats.particleEmittersCount, 0);
        }
        api.scene->updateAndDraw(0.0f);

        const core::SceneInterface::StatInfo after = api.scene->getStatistics();
        EXPECT_EQ(after.arrowsCount, 0);
        EXPECT_EQ(after.lineSetsCount, 0);
        EXPECT_EQ(after.boundingSpheresCount, 0);
        EXPECT_EQ(after.boundingBoxesCount, 0);
        return true;
    }

    bool scene_render_objects_statistics_test(const API &api) {
        struct Voxel {
            std::int16_t positionX, positionY, positionZ;
            std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
        };
        const Voxel voxel = {0, 0, 0, 10, 0x3f, 1, 1, 1, 0};
        const std::uint8_t cell[] = {0, 255, 0, 0};
        const std::uint8_t pixel[] = {10, 10, 10, 10};
        ByteDataPtr map = std::make_unique<std::uint8_t[]>(sizeof(cell));
        std::memcpy(map.get(), cell, sizeof(cell));
        const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, {pixel});

        api.scene->updateAndDraw(0.0f);
        const core::SceneInterface::StatInfo base = api.scene->getStatistics();
        {
            core::SceneInterface::VoxelMeshPtr voxelMesh = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1));
            core::SceneInterface::VoxelMeshPtr hiddenVoxelMesh = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1));
            core::SceneInterface::GroundMeshPtr groundMesh = api.scene->addGroundMesh(nullptr, nullptr);
            core::SceneInterface::VegetationPtr texturedVegetation = api.scene->addVegetation(map, {1, 1, 1}, {}, texture);
            core::SceneInterface::VegetationPtr voxelVegetation = api.scene->addVegetation(nullptr, {0, 0, 0}, {}, std::vector<std::pair<std::uint32_t, ByteDataPtr>>{});
            core::SceneInterface::ParticlesPtr particles = api.scene->addParticles(texture, texture, {});
            hiddenVoxelMesh->setEnabled(false);
            groundMesh->setEnabled(false);
            texturedVegetation->setEnabled(false);
            voxelVegetation->setEnabled(false);
            particles->setEnabled(false);

            EXPECT_EQ(api.scene->getStatistics().voxelMeshesCount, base.voxelMeshesCount);
            EXPECT_EQ(api.scene->getStatistics().vegetationsCount, base.vegetationsCount);
            api.scene->updateAndDraw(0.0f);

            const core::SceneInterface::StatInfo added = api.scene->getStatistics();
            EXPECT_EQ(added.voxelMeshesCount, base.voxelMeshesCount + 2);
            EXPECT_EQ(added.enabledVoxelMeshesCount, base.enabledVoxelMeshesCount + 1);
            EXPECT_EQ(added.groundMeshesCount, base.groundMeshesCount + 1);
            EXPECT_EQ(added.vegetationsCount, base.vegetationsCount + 2);
            EXPECT_EQ(added.particleEmittersCount, base.particleEmittersCount + 1);

            voxelMesh = nullptr;
            voxelVegetation = nullptr;
            EXPECT_EQ(api.scene->getStatistics().voxelMeshesCount, base.voxelMeshesCount + 2);
            EXPECT_EQ(api.scene->getStatistics().vegetationsCount, base.vegetationsCount + 2);
            api.scene->updateAndDraw(0.0f);

            const core::SceneInterface::StatInfo released = api.scene->getStatistics();
            EXPECT_EQ(released.voxelMeshesCount, base.voxelMeshesCount + 1);
            EXPECT_EQ(released.enabledVoxelMeshesCount, base.enabledVoxelMeshesCount);
            EXPECT_EQ(released.groundMeshesCount, base.groundMeshesCount + 1);
            EXPECT_EQ(released.vegetationsCount, base.vegetationsCount + 1);
            EXPECT_EQ(released.particleEmittersCount, base.particleEmittersCount + 1);
        }
        api.scene->updateAndDraw(0.0f);
        return true;
    }

    bool scene_particles_baking_frame_time_test(const API &api) {
        const std::uint8_t pixel[] = {10, 10, 10, 10};
        const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, {pixel});
        const float expected[] = {0.0f, 0.010f, 0.020f, 0.050f, 0.100f};

        for (std::int64_t i = 0; i < 5; i++) {
            util::Description desc;
            desc.setInteger("bakingFrameType", i);
            EXPECT_EQ_F(api.scene->addParticles(texture, texture, desc)->getBakingFrameTimeSec(), expected[i]);
        }
        api.scene->updateAndDraw(0.0f);
        return true;
    }

    bool scene_camera_look_at_test(const API &api) {
        const math::vector3f position = {10, 10, 10};
        const math::vector3f direction = (math::vector3f(0, 0, 0) - position).normalized();
        api.scene->setCameraLookAt(position, {0, 0, 0});

        const math::vector3f cameraPosition = api.scene->getCameraPosition();
        const math::vector3f cameraDirection = api.scene->getCameraDirection();
        api.scene->setCameraLookAt({45, 45, 45}, {0, 0, 0});

        EXPECT_EQ_F(cameraPosition.x, position.x);
        EXPECT_EQ_F(cameraPosition.y, position.y);
        EXPECT_EQ_F(cameraPosition.z, position.z);
        EXPECT_EQ_F(cameraDirection.x, direction.x);
        EXPECT_EQ_F(cameraDirection.y, direction.y);
        EXPECT_EQ_F(cameraDirection.z, direction.z);
        return true;
    }

    bool scene_screen_world_projection_test(const API &api) {
        const float width = api.platform->getScreenWidth();
        const float height = api.platform->getScreenHeight();
        api.scene->setCameraLookAt({10, 0, 0}, {0, 0, 0});

        const math::vector3f right = api.scene->getCameraRight();
        const math::vector2f center = api.scene->getScreenCoordinates({0, 0, 0});
        const math::vector2f behind = api.scene->getScreenCoordinates({20, 0, 0});
        const math::vector2f shifted = api.scene->getScreenCoordinates(math::vector3f(0, 1, 0) + right * 2.0f);

        math::vector3f camPosition;
        const math::vector3f centerDir = api.scene->getWorldDirection({width * 0.5f, height * 0.5f}, &camPosition);
        const math::vector3f shiftedDir = api.scene->getWorldDirection(shifted);
        const math::vector3f expectedDir = (math::vector3f(0, 1, 0) + right * 2.0f - camPosition).normalized();
        api.scene->setCameraLookAt({45, 45, 45}, {0, 0, 0});

        EXPECT_EQ_F(right.x, 0.0f);
        EXPECT_EQ_F(right.y, 0.0f);
        EXPECT_EQ_F(right.z, -1.0f);
        EXPECT_LT(std::fabs(center.x - width * 0.5f), 0.01f);
        EXPECT_LT(std::fabs(center.y - height * 0.5f), 0.01f);
        EXPECT_EQ(behind.x, std::numeric_limits<float>::min());
        EXPECT_EQ(behind.y, std::numeric_limits<float>::min());
        EXPECT_LT(width * 0.5f, shifted.x);
        EXPECT_LT(shifted.y, height * 0.5f);
        EXPECT_EQ_F(camPosition.x, 10.0f);
        EXPECT_EQ_F(camPosition.y, 0.0f);
        EXPECT_EQ_F(camPosition.z, 0.0f);
        EXPECT_LT(std::fabs(centerDir.x + 1.0f), 1.0e-4f);
        EXPECT_LT(std::fabs(centerDir.y), 1.0e-4f);
        EXPECT_LT(std::fabs(centerDir.z), 1.0e-4f);
        EXPECT_LT(std::fabs(shiftedDir.x - expectedDir.x), 1.0e-4f);
        EXPECT_LT(std::fabs(shiftedDir.y - expectedDir.y), 1.0e-4f);
        EXPECT_LT(std::fabs(shiftedDir.z - expectedDir.z), 1.0e-4f);
        return true;
    }

    bool scene_camera_shift_test(const API &api) {
        const float width = api.platform->getScreenWidth();
        const float height = api.platform->getScreenHeight();
        api.scene->setCameraLookAt({10, 0, 0}, {0, 0, 0}, {1, 2});

        const math::vector3f position = api.scene->getCameraPosition();
        const math::vector3f direction = api.scene->getCameraDirection();
        const math::vector2f center = api.scene->getScreenCoordinates({0, 0, 0});
        const math::vector2f vanishing = api.scene->getScreenCoordinates(position + direction * 1000.0f);
        api.scene->setCameraLookAt({10, 0, 0}, {0, 0, 0}, {0, 0}, {1, 2, 3});
        const math::vector3f shiftedPosition = api.scene->getCameraPosition();
        const math::vector2f shiftedCenter = api.scene->getScreenCoordinates({0, 0, 0});
        const math::vector2f offsetCenter = api.scene->getScreenCoordinates({0, -2, 1});
        api.scene->setCameraLookAt({45, 45, 45}, {0, 0, 0});

        EXPECT_EQ_F(position.x, 10.0f);
        EXPECT_EQ_F(position.y, 0.0f);
        EXPECT_EQ_F(position.z, 0.0f);
        EXPECT_EQ_F(direction.x, -1.0f);
        EXPECT_EQ_F(direction.y, 0.0f);
        EXPECT_EQ_F(direction.z, 0.0f);
        EXPECT_LT(width * 0.5f + 1.0f, center.x);
        EXPECT_LT(center.y, height * 0.5f - 1.0f);
        EXPECT_LT(std::fabs(vanishing.x - center.x), 0.01f);
        EXPECT_LT(std::fabs(vanishing.y - center.y), 0.01f);
        EXPECT_EQ_F(shiftedPosition.x, 7.0f);
        EXPECT_EQ_F(shiftedPosition.y, -2.0f);
        EXPECT_EQ_F(shiftedPosition.z, 1.0f);
        EXPECT_LT(width * 0.5f + 1.0f, shiftedCenter.x);
        EXPECT_LT(shiftedCenter.y, height * 0.5f - 1.0f);
        EXPECT_LT(std::fabs(offsetCenter.x - width * 0.5f), 0.01f);
        EXPECT_LT(std::fabs(offsetCenter.y - height * 0.5f), 0.01f);
        return true;
    }
}

namespace test {
    class scene_wireframe_object_types_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_wireframe_object_types_test>();
        }
        ~scene_wireframe_object_types_test() override {
            _scene->setWireframeEnabled(false);
        }
        void init(const API &api) override {
            struct Vertex {
                math::vector3f position, normal;
                math::vector2f uv;
            };
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const char *shaderSrc = R"(
                const {
                    modelTransform : matrix4
                    color : float4
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT3},
                }
            };
            const float quad[] = {
                -1.0f, -1.0f, 0.0f,   1.0f, -1.0f, 0.0f,   -1.0f, 1.0f, 0.0f,
                 1.0f, -1.0f, 0.0f,   1.0f,  1.0f, 0.0f,   -1.0f, 1.0f, 0.0f,
            };
            const Vertex ground[] = {
                {{-1.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
                {{-1.0f, 0.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
                {{ 1.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                {{ 1.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                {{-1.0f, 0.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
                {{ 1.0f, 0.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
            };
            const Voxel trunk[] = {
                {0, 0, 0, 40, 0x3f, 1, 1, 1, 0},
                {0, 1, 0, 40, 0x3f, 1, 1, 1, 0},
            };
            const std::uint8_t cells[] = {
                1, 1, 0, 0,   255, 255, 0, 0,
                255, 255, 0, 0,   1, 1, 0, 0,
            };
            const std::uint8_t indexes[] = {10, 40, 57, 120};
            const std::uint32_t white = 0xffffffff;
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 2, 2, {indexes});
            std::vector<std::pair<std::uint32_t, ByteDataPtr>> vxm;
            vxm.emplace_back(2, std::make_unique<std::uint8_t[]>(sizeof(trunk)));
            std::memcpy(vxm[0].second.get(), trunk, sizeof(trunk));
            ByteDataPtr map = std::make_unique<std::uint8_t[]>(sizeof(cells));
            std::memcpy(map.get(), cells, sizeof(cells));

            _scene = api.scene;
            _scene->setWireframeEnabled(true);
            _scene->setLinesDrawingEnabled(true);
            _scene->setCameraLookAt({0.0f, 8.0f, 12.0f}, {0.0f, 0.0f, 0.0f});
            _ground = _scene->addGroundMesh(api.rendering->createData(layouts::VTXNRMUV, ground, 6), texture);
            _ground->setPosition({-4.5f, 0.0f, -2.0f});
            _texturedVegetation = _scene->addVegetation(map, {2, 2, 1}, util::Description::parse("textureRowSize : integer = 2"), texture);
            _texturedVegetation->setPosition({-2.5f, 0.0f, -3.0f});
            _voxelVegetation = _scene->addVegetation(map, {2, 2, 1}, util::Description::parse("geometry : integer = 2"), vxm);
            _voxelVegetation->setPosition({0.5f, 0.0f, -3.0f});
            _gbufferQuad = addQuad(api, shaderSrc, layout, quad, true, {4.5f, 1.0f, -2.0f}, {0.5f, 0.5f, 1.0f, 10.0f / 255.0f});
            _screenQuad = addQuad(api, shaderSrc, layout, quad, false, {-4.5f, 1.0f, 2.0f}, {0.0f, 1.0f, 0.0f, 1.0f});

            util::Description desc;
            desc.setInteger("particlesToEmit", 10);
            desc.setBool("looped", true);
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setInteger("particleOrientation", 1);
            desc.setString("widthGraphData", "0 2 0");
            desc.setString("heightGraphData", "0 2 0");
            desc.setString("speedGraphData", "0 0 0");
            const core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();
            _particles = _scene->addParticles(api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, {&white}), baker->getMap(api.rendering), baker->getDescription());
            _particles->setPosition({-1.5f, 1.0f, 2.0f});
            _particles->setTimings(1.5f, 0.0f, {});

            _lines = _scene->addLineSet();
            _lines->fillAsClosedPolygon({{0.5f, 0.0f, 2.0f}, {2.5f, 0.0f, 2.0f}, {1.5f, 2.0f, 2.0f}}, {1.0f, 1.0f, 0.0f, 1.0f});
            _box = _scene->addBoundingBox({4.5f, 1.0f, 2.0f}, {-1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, 0.0f, 1.0f, 1.0f});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 256;
        }

    protected:
        core::SceneInterfacePtr _scene;

    private:
        static auto addQuad(const API &api, const char *shaderSrc, const foundation::InputLayout &layout, const float *quad, bool gbuffer, const math::vector3f &position, const math::color &color) -> core::SceneInterface::CustomMeshPtr {
            const struct {
                math::transform3f transform;
                math::color color;
            } constants = {math::transform3f::identity().translated(position), color};
            core::SceneInterface::CustomMeshPtr result = api.scene->addCustomMesh(layout, shaderSrc, gbuffer);
            result->setGeometry(foundation::RenderTopology::TRIANGLES, quad, 6);
            result->setShaderConstants(&constants);
            return result;
        }

        core::SceneInterface::GroundMeshPtr _ground;
        core::SceneInterface::VegetationPtr _texturedVegetation;
        core::SceneInterface::VegetationPtr _voxelVegetation;
        core::SceneInterface::CustomMeshPtr _gbufferQuad;
        core::SceneInterface::CustomMeshPtr _screenQuad;
        core::SceneInterface::ParticlesPtr _particles;
        core::SceneInterface::LineSetPtr _lines;
        core::SceneInterface::BoundingBoxPtr _box;
    };
}

namespace test {
    class scene_wireframe_disabled_object_types_test : public scene_wireframe_object_types_test {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_wireframe_disabled_object_types_test>();
        }
        void updateAndDraw(const API &api) override {
            _scene->setWireframeEnabled(false);
            api.scene->updateAndDraw(0.0f);
        }
    };
}

namespace test {
    class scene_voxel_mesh_merge_castle_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_voxel_mesh_merge_castle_test>();
        }
        ~scene_voxel_mesh_merge_castle_test() override {
            _scene->setWireframeEnabled(false);
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _scene = api.scene;
            _scene->setWireframeEnabled(true);
            _scene->setCameraLookAt({42.0f, 36.0f, 42.0f}, {0.0f, 0.0f, 0.0f});
            api.resourceProvider->getOrLoadVoxelMesh("scene_tests/scene_voxel_mesh_merge_castle_test", [this](const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
                _mesh = _scene->addVoxelMesh(voxels, frameOffsets, desc);
                _mesh->setPosition({-25.0f, -22.0f, -25.0f});
            });
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 4096;
        }

    private:
        core::SceneInterfacePtr _scene;
        core::SceneInterface::VoxelMeshPtr _mesh;
    };
}

namespace test {
    class scene_environment_fog_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_environment_fog_test>();
        }
        ~scene_environment_fog_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _scene = api.scene;
            _scene->setCameraLookAt({40.0f, 40.0f, 40.0f}, {0.0f, 0.0f, 0.0f});
            _scene->setEnvironment({0.3f, 0.3f, 0.3f, 1.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 0.9f, 0.8f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.4f, 0.6f, 0.8f, 1.0f}, {10.0f, 50.0f});
            _addMesh(api, "scene_tests/scene_environment_fog_test_voxplane", {-32.0f, -1.0f, -32.0f});
            _addMesh(api, "scene_tests/scene_voxel_mesh_test", {-20.0f, 0.0f, -20.0f});
            _addMesh(api, "scene_tests/scene_environment_fog_test_debris", {5.0f, 0.0f, 5.0f});
            _addMesh(api, "scene_tests/scene_environment_fog_test_knight", {0.0f, 0.0f, 0.0f});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 1024;
        }

    private:
        void _addMesh(const API &api, const char *path, const math::vector3f &position) {
            api.resourceProvider->getOrLoadVoxelMesh(path, [this, position](const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
                _meshes.emplace_back(_scene->addVoxelMesh(voxels, frameOffsets, desc))->setPosition(position);
            });
        }

        core::SceneInterfacePtr _scene;
        std::vector<core::SceneInterface::VoxelMeshPtr> _meshes;
    };
}

namespace test {
    class scene_ao_disabled_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_ao_disabled_test>();
        }
        ~scene_ao_disabled_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            _scene = api.scene;
            _scene->setEnvironment({0.3f, 0.3f, 0.3f, 1.0f}, {0.5f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {9000.0f, 10000.0f});
            api.platform->setSuppressOutput(true, false);
            api.scene->setCameraLookAt({40.0f, 40.0f, 40.0f}, {0.0f, 0.0f, 0.0f});
            api.resourceProvider->getOrLoadVoxelMesh("scene_tests/scene_voxel_mesh_test", [this, scene = api.scene](const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
                _mesh = scene->addVoxelMesh(voxels, frameOffsets, desc);
            });
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 1024;
        }

    protected:
        core::SceneInterfacePtr _scene;

    private:
        core::SceneInterface::VoxelMeshPtr _mesh;
    };
}

namespace test {
    class scene_ao_enabled_test : public scene_ao_disabled_test {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_ao_enabled_test>();
        }
        ~scene_ao_enabled_test() override {
            _scene->setAOEnabled(false);
        }
        void init(const API &api) override {
            _scene = api.scene;
            _scene->setAOEnabled(true);
            scene_ao_disabled_test::init(api);
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 4096;
        }
    };
}

namespace test {
    class scene_lines_drawing_disabled_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_lines_drawing_disabled_test>();
        }
        ~scene_lines_drawing_disabled_test() override {
            _scene->setLinesDrawingEnabled(true);
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxel = {0, 0, 0, 10, 0x3f, 2, 2, 2, 0};
            _scene = api.scene;
            _scene->setEnvironment({0.3f, 0.3f, 0.3f, 1.0f}, {0.5f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {9000.0f, 10000.0f});
            _scene->setLinesDrawingEnabled(false);
            _scene->setCameraLookAt({10.0f, 10.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _mesh = _scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1));
            _arrows = _scene->addArrows();
            _arrows->setArrow(0, {-3.0f, 0.0f, 3.0f}, {-3.0f, 3.0f, 3.0f}, {1.0f, 0.0f, 0.0f, 1.0f});
            _lines = _scene->addLineSet();
            _lines->fillAsCircle(32, 2.0f, {1.0f, 1.0f, 0.0f, 1.0f});
            _box = _scene->addBoundingBox({3.0f, 0.0f, -3.0f}, {-1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 1.0f, 0.0f, 1.0f});
            _sphere = _scene->addBoundingSphere({-3.0f, 0.0f, -3.0f}, 1.0f, {0.0f, 0.0f, 1.0f, 1.0f});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    protected:
        core::SceneInterfacePtr _scene;

    private:
        core::SceneInterface::VoxelMeshPtr _mesh;
        core::SceneInterface::ArrowsPtr _arrows;
        core::SceneInterface::LineSetPtr _lines;
        core::SceneInterface::BoundingBoxPtr _box;
        core::SceneInterface::BoundingSpherePtr _sphere;
    };
}

namespace test {
    class scene_lines_drawing_reenabled_test : public scene_lines_drawing_disabled_test {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_lines_drawing_reenabled_test>();
        }
        void init(const API &api) override {
            scene_lines_drawing_disabled_test::init(api);
            _scene->setLinesDrawingEnabled(true);
        }
    };
}

namespace test {
    class scene_environment_sun_lighting_test : public ScenePixelTest {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_environment_sun_lighting_test>();
        }
        ~scene_environment_sun_lighting_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            initScene(api, {0.3f, 0.3f, 0.3f, 1.0f}, {0.0f, 0.6f, -0.8f}, {1.0f, 1.0f, 1.0f, 1.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_TRUE(pixelIs(framePixel(api, frame, TOP), 110, 110, 110));       // lambert 0.8
            EXPECT_TRUE(pixelIs(framePixel(api, frame, RIGHT), 83, 83, 83));        // lambert 0.5: dark + (1 - dark) * 0.5
            EXPECT_TRUE(pixelIs(framePixel(api, frame, FRONT), 47, 47, 47));        // lambert 0.1
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {1.0f, -1.0f, 0.0f}), 0, 0, 255)); // background: fog color
            return true;
        }

    protected:
        const math::vector3f TOP = {0.0f, 0.5f, 0.0f};
        const math::vector3f RIGHT = {0.5f, 0.0f, 0.0f};
        const math::vector3f FRONT = {0.0f, 0.0f, 0.5f};

        void initScene(const API &api, const math::color &dark, const math::vector3f &sunDirection, const math::color &sunColor) {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxel = {0, 0, 0, 61, 0x3f, 1, 1, 1, 0};
            _scene = api.scene;
            _scene->setEnvironment(dark, sunDirection, sunColor, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 1.0f}, {1000.0f, 2000.0f});
            _scene->setCameraLookAt({3.0f, 3.0f, 3.0f}, {0.0f, 0.0f, 0.0f});
            _voxel = _scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1));
        }

    private:
        core::SceneInterfacePtr _scene;
        core::SceneInterface::VoxelMeshPtr _voxel;
    };
}

namespace test {
    class scene_environment_sun_color_test : public scene_environment_sun_lighting_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_environment_sun_color_test>();
        }
        void init(const API &api) override {
            initScene(api, {0.3f, 0.3f, 0.3f, 1.0f}, {0.0f, -0.6f, 0.8f}, {1.0f, 0.0f, 0.0f, 1.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_TRUE(pixelIs(framePixel(api, frame, FRONT), 119, 38, 38));       // lambert 0.9: only red grows
            EXPECT_TRUE(pixelIs(framePixel(api, frame, RIGHT), 83, 38, 38));        // lambert 0.5
            EXPECT_TRUE(pixelIs(framePixel(api, frame, TOP), 56, 38, 38));          // lambert 0.2
            return true;
        }
    };
}

namespace test {
    class scene_environment_white_dark_test : public scene_environment_sun_lighting_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_environment_white_dark_test>();
        }
        void init(const API &api) override {
            initScene(api, {1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_TRUE(pixelIs(framePixel(api, frame, TOP), 128, 128, 128));       // lambert 0: white dark alone gives full color
            EXPECT_TRUE(pixelIs(framePixel(api, frame, RIGHT), 128, 128, 128));     // lambert 1: red sun adds nothing
            EXPECT_TRUE(pixelIs(framePixel(api, frame, FRONT), 128, 128, 128));     // lambert 0
            return true;
        }
    };
}

namespace test {
    class scene_environment_fog_distance_test : public ScenePixelTest {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_environment_fog_distance_test>();
        }
        ~scene_environment_fog_distance_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            initScene(api, {0.0f, 0.0f, 10.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *lit = framePixel(api, frame, at(1.5f, MESH_ROW));
            const std::uint8_t white[] = {255, 255, 255};

            EXPECT_FALSE(pixelIs(lit, 0, 0, 0));                                                           // mesh below fogRadius.x isn't black
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(2.3f, MESH_ROW)), lit));                         // below fogRadius.x
            EXPECT_TRUE(pixelIsFogged(framePixel(api, frame, at(3.5f, MESH_ROW)), lit, 0.15625f));         // quarter of range
            EXPECT_TRUE(pixelIsFogged(framePixel(api, frame, at(4.5f, MESH_ROW)), lit, 0.5f));             // middle of range
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(7.0f, MESH_ROW)), 0, 0, 0));                     // above fogRadius.y
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(1.5f, PARTICLES_ROW)), white));                  // particle below fogRadius.x
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(2.3f, PARTICLES_ROW)), white));                  // particle below fogRadius.x
            EXPECT_TRUE(pixelIsFogged(framePixel(api, frame, at(3.5f, PARTICLES_ROW)), white, 0.15625f));  // particle at quarter of range
            EXPECT_TRUE(pixelIsFogged(framePixel(api, frame, at(4.5f, PARTICLES_ROW)), white, 0.5f));      // particle at middle of range
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(7.0f, PARTICLES_ROW)), 0, 0, 0));                // particle above fogRadius.y
            EXPECT_TRUE(pixelIs(framePixel(api, frame, FOG_CENTER), 0, 0, 0));                             // background near fog center
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {3.4f, 0.0f, 0.0f}), 0, 0, 0));                     // background far from fog center
            return true;
        }

    protected:
        const math::vector3f FOG_CENTER = {-3.4f, 0.0f, 0.0f};
        const float MESH_ROW = -1.5f;
        const float PARTICLES_ROW = 1.5f;

        // Point in row at distance from fog center
        auto at(float distance, float row) const -> math::vector3f {
            return {FOG_CENTER.x + std::sqrt(distance * distance - row * row), row, 0.0f};
        }
        static bool pixelIsFogged(const std::uint8_t *p, const std::uint8_t *lit, float fog) {
            return pixelIs(p, int(float(lit[0]) * (1.0f - fog)), int(float(lit[1]) * (1.0f - fog)), int(float(lit[2]) * (1.0f - fog)));
        }
        void initScene(const API &api, const math::vector3f &cameraPosition) {
            util::Description desc;
            desc.setInteger("particlesToEmit", 10);
            desc.setBool("looped", true);
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setInteger("particleOrientation", 1);
            desc.setString("widthGraphData", "0 0.5 0");
            desc.setString("heightGraphData", "0 0.5 0");
            desc.setString("speedGraphData", "0 0 0");

            const core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();

            const std::uint32_t white = 0xffffffff;
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { &white });

            _scene = api.scene;
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, FOG_CENTER, {0.0f, 0.0f, 0.0f, 1.0f}, {2.5f, 6.5f});
            _scene->setCameraLookAt(cameraPosition, {0.0f, 0.0f, 0.0f});
            _meshes.push_back(addQuad(api, true, {-3.9f, -2.0f, 0.0f}, {3.9f, -1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 10.0f / 255.0f}));

            for (float distance : {1.5f, 2.3f, 3.5f, 4.5f, 7.0f}) {
                _particles.push_back(_scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription()));
                _particles.back()->setPosition(at(distance, PARTICLES_ROW));
                _particles.back()->setTimings(1.5f, 0.0f, {});
            }
        }

    private:
        core::SceneInterfacePtr _scene;
        std::vector<core::SceneInterface::ParticlesPtr> _particles;
    };
}

namespace test {
    class scene_environment_fog_camera_test : public scene_environment_fog_distance_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_environment_fog_camera_test>();
        }
        void init(const API &api) override {
            initScene(api, {4.0f, 3.0f, 16.0f});
        }
    };
}

namespace test {
    class scene_ao_dark_attenuation_test : public ScenePixelTest {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_ao_dark_attenuation_test>();
        }
        ~scene_ao_dark_attenuation_test() override {
            _scene->setAOEnabled(false);
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxels[] = {
                {-8, -1, -6, 61, 0x3f, 11, 1, 10, 0},
                {0, 0, -6, 61, 0x3f, 2, 3, 10, 0},
            };
            _scene = api.scene;
            _scene->setAOEnabled(true);
            _scene->setEnvironment({0.6f, 0.6f, 0.6f, 1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 1.0f}, {1000.0f, 2000.0f});
            _scene->setCameraLookAt({-3.0f, 14.0f, 6.0f}, {-3.0f, 0.0f, 0.0f});
            _voxels = _scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, voxels, 2));
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const int dark = int(0.6f * 128.0f);
            const auto [cornerAvg, cornerMin] = area(api, frame, {-0.58f, -0.5f, 0.0f});
            const auto [middleAvg, middleMin] = area(api, frame, {-1.0f, -0.5f, 0.0f});

            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-6.5f, -0.5f, 0.0f}), dark, dark, dark));   // open floor keeps full dark term
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.5f, 2.5f, 0.0f}), dark, dark, dark));     // wall top keeps full dark term
            EXPECT_LT(cornerAvg, dark - 4);                                                         // inner corner is darkened
            EXPECT_LT(dark / 2 - 4, cornerMin);                                                     // AO removes at most half of dark
            EXPECT_LT(cornerAvg, middleAvg);                                                        // brighter away from corner
            EXPECT_LT(dark / 2 - 4, middleMin);
            return true;
        }

    private:
        static auto area(const API &api, const std::uint8_t *frame, const math::vector3f &position) -> std::pair<int, int> {
            const std::uint8_t *center = framePixel(api, frame, position);
            int sum = 0, minimum = 255;
            for (int y = -4; y <= 4; y++) {
                for (int x = -4; x <= 4; x++) {
                    const int r = center[(y * int(foundation::TESTING_RENDER_WIDTH) + x) * 4];
                    sum += r;
                    minimum = std::min(minimum, r);
                }
            }
            return {sum / 81, minimum};
        }

        core::SceneInterfacePtr _scene;
        core::SceneInterface::VoxelMeshPtr _voxels;
    };
}

namespace test {
    class scene_overlay_particles_gbuffer_depth_test : public ScenePixelTest {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_overlay_particles_gbuffer_depth_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxels[] = {
                {-3, 2, 0, 40, 0x3f, 1, 1, 1, 0},
                {-2, 2, 0, 40, 0x3f, 1, 1, 1, 0},
                {-1, 2, 0, 40, 0x3f, 1, 1, 1, 0},
            };
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _voxels = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, voxels, 3));
            _meshes.push_back(addQuad(api, true, {-3.5f, -2.5f, 0.0f}, {-0.5f, -1.5f, 0.0f}, {0.0f, 0.0f, 0.0f, 10.0f / 255.0f}));
            addEmitter(api, WHITE, "0 2 0", false, {-0.5f, 2.0f, -2.0f});
            addEmitter(api, WHITE, "0 2 0", false, {-0.5f, -2.0f, -2.0f});
            addEmitter(api, WHITE, "0 1 0", false, {-2.5f, 2.0f, 2.0f});
            addEmitter(api, WHITE, "0 1 0", false, {-2.5f, -1.8f, 2.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *voxelOnly = framePixel(api, frame, {-2.0f, 1.7f, 0.5f});
            const std::uint8_t *meshOnly = framePixel(api, frame, {-2.0f, -2.2f, 0.0f});

            EXPECT_FALSE(pixelIs(voxelOnly, 255, 255, 255));                                     // voxel alone: not white
            EXPECT_FALSE(pixelIs(meshOnly, 255, 255, 255));                                      // gbuffer mesh alone: not white
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-0.8f, 2.0f, 0.5f}), voxelOnly));        // particle behind voxel: occluded
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.2f, 2.0f, -2.0f}), 255, 255, 255));    // same particle beside voxel
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-0.8f, -2.0f, 0.0f}), meshOnly));        // particle behind gbuffer mesh: occluded
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.2f, -2.0f, -2.0f}), 255, 255, 255));   // same particle beside gbuffer mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.5f, 2.0f, 2.0f}), 255, 255, 255));    // particle in front of voxel
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.5f, -1.8f, 2.0f}), 255, 255, 255));   // particle in front of gbuffer mesh
            return true;
        }

    protected:
        static constexpr std::uint32_t WHITE = 0xffffffff;

        void addEmitter(const API &api, std::uint32_t rgba, const char *sizeGraph, bool additive, const math::vector3f &position) {
            util::Description desc;
            desc.setInteger("particlesToEmit", 10);
            desc.setBool("looped", true);
            desc.setBool("additiveBlend", additive);
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setInteger("particleOrientation", 1);
            desc.setString("widthGraphData", sizeGraph);
            desc.setString("heightGraphData", sizeGraph);
            desc.setString("speedGraphData", "0 0 0");

            const core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();

            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { &rgba });
            _particles.push_back(api.scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription()));
            _particles.back()->setPosition(position);
            _particles.back()->setTimings(1.5f, 0.0f, {});
        }

        core::SceneInterface::VoxelMeshPtr _voxels;
        std::vector<core::SceneInterface::ParticlesPtr> _particles;
    };
}

namespace test {
    class scene_overlay_particles_screen_mesh_test : public scene_overlay_particles_gbuffer_depth_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_overlay_particles_screen_mesh_test>();
        }
        void init(const API &api) override {
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _meshes.push_back(addQuad(api, false, {-3.5f, 1.5f, 1.0f}, {-0.5f, 2.5f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f}));
            addEmitter(api, WHITE, "0 2 0", false, {-0.5f, 2.0f, -2.0f});
            addEmitter(api, WHITE, "0 1 0", false, {-2.5f, 2.0f, 1.5f});
            addEmitter(api, 0xff000080, "0 2 0", false, {-1.0f, -2.0f, 0.0f});
            addEmitter(api, 0xffff0000, "0 2 0", true, {0.0f, -2.0f, 0.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.0f, 2.0f, 1.0f}), 0, 0, 255));        // screen mesh alone
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-0.8f, 2.0f, 1.0f}), 0, 0, 255));        // particle behind screen mesh: occluded
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.2f, 2.0f, -2.0f}), 255, 255, 255));    // same particle beside screen mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.5f, 2.0f, 1.5f}), 255, 255, 255));    // particle in front of screen mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.5f, -2.0f, 0.0f}), 128, 0, 0));       // mixing particle alone
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-0.5f, -2.0f, 0.0f}), 128, 0, 255));     // additive over mixing
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.5f, -2.0f, 0.0f}), 0, 0, 255));        // additive alone
            return true;
        }
    };
}

namespace test {
    class scene_overlay_debug_objects_test : public scene_overlay_particles_gbuffer_depth_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_overlay_debug_objects_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            Voxel voxels[6];
            for (std::int16_t i = 0; i < 6; i++) {
                voxels[i] = {std::int16_t(i % 3 - 3), std::int16_t(i / 3 + 1), 0, 40, 0x3f, 1, 1, 1, 0};
            }
            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _voxels = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, voxels, 6));
            _meshes.push_back(addQuad(api, true, {0.5f, 0.5f, 0.0f}, {3.5f, 2.5f, 0.0f}, {0.0f, 0.0f, 0.0f, 10.0f / 255.0f}));
            _meshes.push_back(addQuad(api, false, {-3.5f, -2.5f, 1.0f}, {-0.5f, -0.5f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f}));
            addEmitter(api, WHITE, "0 3 0", false, {2.0f, -1.5f, 0.0f});

            _arrows = api.scene->addArrows();
            _arrows->setArrow(0, {-4.0f, 2.0f, -3.0f}, {-1.5f, 2.0f, -3.0f}, {1.0f, 0.0f, 0.0f, 1.0f});
            _lines = api.scene->addLineSet();
            _lines->setLine(0, {1.5f, 2.0f, -3.0f}, {4.0f, 2.0f, -3.0f}, {0.0f, 1.0f, 0.0f, 1.0f});
            _box = api.scene->addBoundingBox({-2.9f, -2.2f, -3.0f}, {-1.0f, -0.5f, 0.0f, 1.0f, 0.5f, 0.0f}, {1.0f, 1.0f, 0.0f, 1.0f});
            _sphere = api.scene->addBoundingSphere({2.6f, -1.95f, -3.0f}, 1.0f, {1.0f, 0.0f, 1.0f, 1.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t RED[] = {255, 0, 0};
            const std::uint8_t GREEN[] = {0, 255, 0};
            const std::uint8_t YELLOW[] = {255, 255, 0};
            const std::uint8_t MAGENTA[] = {255, 0, 255};

            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.0f, -1.5f, 1.0f}), 0, 0, 255));       // screen mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.0f, -1.0f, 0.0f}), 255, 255, 255));    // particle
            EXPECT_TRUE(pixelNear(api, frame, {-3.0f, 2.0f, -3.0f}, RED));                       // arrow behind voxel
            EXPECT_TRUE(pixelNear(api, frame, {2.5f, 2.0f, -3.0f}, GREEN));                      // line behind gbuffer mesh
            EXPECT_TRUE(pixelNear(api, frame, {-2.9f, -1.7f, -3.0f}, YELLOW));                   // bounding box behind screen mesh
            EXPECT_TRUE(pixelNear(api, frame, {3.6f, -1.95f, -3.0f}, MAGENTA));                  // bounding sphere behind particle
            return true;
        }

    private:
        core::SceneInterface::ArrowsPtr _arrows;
        core::SceneInterface::LineSetPtr _lines;
        core::SceneInterface::BoundingBoxPtr _box;
        core::SceneInterface::BoundingSpherePtr _sphere;
    };
}

namespace test {
    class scene_bounding_shapes_geometry_test : public ScenePixelTest {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_bounding_shapes_geometry_test>();
        }
        void init(const API &api) override {
            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _sphere = api.scene->addBoundingSphere({2.0f, 0.0f, 0.0f}, 1.5f, {1.0f, 0.0f, 1.0f, 1.0f});
            _box = api.scene->addBoundingBox({-3.0f, -1.0f, 0.0f}, {0.0f, 0.0f, -1.0f, 2.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 0.0f, 1.0f});
            _transformed = api.scene->addBoundingBox({}, {-0.5f, -0.5f, 0.0f, 0.5f, 0.5f, 0.0f}, {0.0f, 1.0f, 1.0f, 1.0f});
            _transformed->setTransform(_transform);
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t MAGENTA[] = {255, 0, 255};
            const std::uint8_t YELLOW[] = {255, 255, 0};
            const std::uint8_t CYAN[] = {0, 255, 255};
            const std::uint8_t *background = framePixel(api, frame, {0.0f, -2.5f, 0.0f});
            const auto transformed = [this](float x, float y) { return math::vector3f(x, y, 0.0f).transformed(_transform, true); };
            const float diagonal = 1.5f * std::sqrt(0.5f);

            EXPECT_TRUE(pixelNear(api, frame, {3.5f, 0.0f, 0.0f}, MAGENTA));                     // sphere xy circle: right
            EXPECT_TRUE(pixelNear(api, frame, {0.5f, 0.0f, 0.0f}, MAGENTA));                     // sphere xy circle: left
            EXPECT_TRUE(pixelNear(api, frame, {2.0f, 1.5f, 0.0f}, MAGENTA));                     // sphere xy circle: top
            EXPECT_TRUE(pixelNear(api, frame, {2.0f, -1.5f, 0.0f}, MAGENTA));                    // sphere xy circle: bottom
            EXPECT_TRUE(pixelNear(api, frame, {2.0f + diagonal, diagonal, 0.0f}, MAGENTA));      // sphere xy circle: 45 degrees
            EXPECT_TRUE(pixelNear(api, frame, {2.0f, 0.0f, 0.0f}, MAGENTA));                     // sphere xz/yz circles: center
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.6f, 0.6f, 0.0f}), background));        // sphere: inside circle
            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, -1.0f, 1.0f}, YELLOW));                    // box front: bottom
            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, 0.0f, 1.0f}, YELLOW));                     // box front: top
            EXPECT_TRUE(pixelNear(api, frame, {-3.0f, -0.5f, 1.0f}, YELLOW));                    // box front: left
            EXPECT_TRUE(pixelNear(api, frame, {-1.0f, -0.5f, 1.0f}, YELLOW));                    // box front: right
            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, -1.0f, -1.0f}, YELLOW));                   // box back: bottom
            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, 0.0f, -1.0f}, YELLOW));                    // box back: top
            EXPECT_TRUE(pixelNear(api, frame, {-3.0f, -0.5f, -1.0f}, YELLOW));                   // box back: left
            EXPECT_TRUE(pixelNear(api, frame, {-1.0f, -0.5f, -1.0f}, YELLOW));                   // box back: right
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-3.5f, -1.0f, 0.0f}), background));      // box: outside
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.0f, -0.5f, 0.0f}), background));      // box: center
            EXPECT_TRUE(pixelNear(api, frame, transformed(0.5f, 0.0f), CYAN));                   // transformed box: right edge
            EXPECT_TRUE(pixelNear(api, frame, transformed(-0.5f, 0.0f), CYAN));                  // transformed box: left edge
            EXPECT_TRUE(pixelNear(api, frame, transformed(0.0f, 0.5f), CYAN));                   // transformed box: top edge
            EXPECT_TRUE(pixelNear(api, frame, transformed(0.0f, -0.5f), CYAN));                  // transformed box: bottom edge
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.0f, 2.0f, 0.0f}), background));        // transformed box: center
            EXPECT_FALSE(pixelIs(background, MAGENTA));
            return true;
        }

    private:
        const math::transform3f _transform = math::transform3f({0.0f, 0.0f, 1.0f}, MATH_PI * 0.25f).scaled({2.0f, 1.0f, 1.0f}).translated({0.0f, 2.0f, 0.0f});

        core::SceneInterface::BoundingSpherePtr _sphere;
        core::SceneInterface::BoundingBoxPtr _box;
        core::SceneInterface::BoundingBoxPtr _transformed;
    };
}

namespace test {
    class scene_custom_mesh_draw_options_test : public ScenePixelTest {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_custom_mesh_draw_options_test>();
        }
        void init(const API &api) override {
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _meshes.push_back(addQuad(api, false, {-3.5f, 0.5f, 0.0f}, {-1.5f, 2.5f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f}));
            _meshes.push_back(addQuad(api, false, {-2.5f, 0.5f, 0.5f}, {-0.5f, 2.5f, 0.5f}, {0.0f, 0.0f, 1.0f, 1.0f}, foundation::BlendType::ADDITIVE));
            _meshes.push_back(addQuad(api, true, {0.5f, -2.5f, 0.0f}, {3.5f, 2.5f, 0.0f}, {0.0f, 0.0f, 0.0f, 10.0f / 255.0f}));
            _meshes.push_back(addQuad(api, false, {1.0f, 0.5f, -1.0f}, {3.0f, 2.0f, -1.0f}, {0.0f, 1.0f, 0.0f, 1.0f}, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED));
            _meshes.push_back(addQuad(api, false, {1.0f, -2.0f, -1.0f}, {3.0f, -0.5f, -1.0f}, {1.0f, 1.0f, 0.0f, 1.0f}));
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *gbufferOnly = framePixel(api, frame, {0.75f, 0.0f, 0.0f});

            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-3.0f, 1.5f, 0.0f}), 255, 0, 0));        // mixing alone
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.0f, 1.5f, 0.5f}), 255, 0, 255));      // additive over mixing
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.0f, 1.5f, 0.5f}), 0, 0, 255));        // additive alone
            EXPECT_FALSE(pixelIs(gbufferOnly, 0, 0, 0));                                         // gbuffer mesh alone: not background
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.0f, 1.25f, -1.0f}), 0, 255, 0));       // depth disabled: visible behind gbuffer mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.0f, -1.25f, -1.0f}), gbufferOnly));    // default depth: occluded by gbuffer mesh
            return true;
        }
    };
}

namespace test {
    class scene_camera_shift_rendering_test : public ScenePixelTest {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_camera_shift_rendering_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxel = {0, 0, 0, 40, 0x3f, 1, 1, 1, 0};
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f}, {2.0f, 1.0f});
            _meshes.push_back(addQuad(api, true, {-0.5f, -0.5f, 0.0f}, {0.5f, 0.5f, 0.0f}, {0.0f, 0.0f, 0.0f, 10.0f / 255.0f}));
            _meshes.push_back(addQuad(api, false, {-3.5f, -2.5f, 0.0f}, {-2.5f, -1.5f, 0.0f}, {0.0f, 0.0f, 1.0f, 1.0f}));
            _voxel = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1));
            _voxel->setPosition({1.5f, 1.5f, 0.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *background = frame;
            const std::uint8_t *center = frame + (foundation::TESTING_RENDER_HEIGHT / 2 * foundation::TESTING_RENDER_WIDTH + foundation::TESTING_RENDER_WIDTH / 2) * 4;

            EXPECT_FALSE(pixelIs(framePixel(api, frame, {0.0f, 0.0f, 0.0f}), background));      // gbuffer mesh at shifted location
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-3.0f, -2.0f, 0.0f}), 0, 0, 255));       // screen mesh at shifted location
            EXPECT_FALSE(pixelIs(framePixel(api, frame, {1.5f, 1.5f, 0.5f}), background));      // voxel mesh at shifted location
            EXPECT_TRUE(pixelIs(center, background));                                            // unshifted gbuffer mesh location
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-5.0f, -3.0f, 0.0f}), background));     // unshifted screen mesh location
            return true;
        }

    private:
        core::SceneInterface::VoxelMeshPtr _voxel;
    };
}

namespace test {
    class scene_mesh_effect_bb_extend_test : public ScenePixelTest {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_mesh_effect_bb_extend_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxel = {0, 0, 0, 40, 0x3f, 1, 1, 1, 0};
            const char *areaFill = R"(
                fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                    float2 offset = _abs(uv - uvCenter) * frame_rtBounds.xy / (args.w * 10.0);
                    float4 result = _lerp(float4(0.0, 0.0, 1.0, 1.0), float4(0.0, 1.0, 0.0, 1.0), _step(_max(offset.x, offset.y), args.x));
                    return _lerp(result, float4(1.0, 0.0, 0.0, 1.0), cover(uv));
                }
            )";
            util::Description desc;
            desc.setVector3f("bbmin", {-1.0f, -1.0f, 0.0f});
            desc.setVector3f("bbmax", {1.0f, 1.0f, 0.0f});
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _plainEffect = api.scene->addMeshEffect(1, areaFill);
            _extendedEffect = api.scene->addMeshEffect(2, areaFill, {1.0f, 1.0f, 0.0f});
            _plain = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1), {0}, desc);
            _plain->setPosition({-2.0f, 0.0f, 0.0f});
            _plain->setEffect(1, {1.0f, 0.0f, 0.0f});
            _extended = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1), {0}, desc);
            _extended->setPosition({2.0f, 0.0f, 0.0f});
            _extended->setEffect(2, {1.0f, 0.0f, 0.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.0f, 0.0f, 0.5f}), 255, 0, 0));        // plain: mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.0f, 0.75f, 0.0f}), 0, 255, 0));       // plain: bbox without mesh
            EXPECT_FALSE(pixelIs(framePixel(api, frame, {-2.0f, 1.5f, 0.0f}), 0, 0, 255));       // plain: no extended area
            EXPECT_FALSE(pixelIs(framePixel(api, frame, {-2.0f, 1.5f, 0.0f}), 0, 255, 0));
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.0f, 0.0f, 0.5f}), 255, 0, 0));         // extended: mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.0f, 0.75f, 0.0f}), 0, 255, 0));        // extended: bbox without mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.0f, 1.5f, 0.0f}), 0, 0, 255));         // extended: extended area
            EXPECT_FALSE(pixelIs(framePixel(api, frame, {2.0f, 2.5f, 0.0f}), 0, 0, 255));        // extended: nothing outside extended bbox
            return true;
        }

    private:
        core::SceneInterface::MeshEffectPtr _plainEffect;
        core::SceneInterface::MeshEffectPtr _extendedEffect;
        core::SceneInterface::VoxelMeshPtr _plain;
        core::SceneInterface::VoxelMeshPtr _extended;
    };
}

namespace test {
    class scene_mesh_effect_routing_test : public ScenePixelTest {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_mesh_effect_routing_test>();
        }
        void init(const API &api) override {
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _effects.push_back(api.scene->addMeshEffect(1, R"(
                fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                    return _lerp(color, float4(1.0, 0.0, 0.0, 1.0), cover(uv));
                }
            )"));
            _effects.push_back(api.scene->addMeshEffect(2, R"(
                fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                    return _lerp(color, float4(0.0, 0.0, 1.0, 1.0), cover(uv));
                }
            )"));
            addVoxel(api, {-3.0f, 1.0f, 0.0f})->setEffect(1);
            addVoxel(api, {-1.5f, 1.0f, 0.0f})->setEffect(2);
            const core::SceneInterface::VoxelMeshPtr &reset = addVoxel(api, {0.0f, 1.0f, 0.0f});
            reset->setEffect(1);
            reset->setEffect(std::nullopt);
            addVoxel(api, {1.5f, 1.0f, 0.0f})->setEffect(7);
            const core::SceneInterface::VoxelMeshPtr &hidden = addVoxel(api, {3.0f, 1.0f, 0.0f});
            hidden->setEffect(2);
            hidden->setEnabled(false);
            addVoxel(api, {0.0f, -1.5f, 0.0f});
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *plain = framePixel(api, frame, {0.0f, -1.5f, 0.5f});
            const std::uint8_t *background = framePixel(api, frame, {3.0f, -1.5f, 0.0f});
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-3.0f, 1.0f, 0.5f}), 255, 0, 0));        // id 1
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.5f, 1.0f, 0.5f}), 0, 0, 255));        // id 2
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.0f, 1.0f, 0.5f}), plain));             // id reset
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {1.5f, 1.0f, 0.5f}), plain));             // unregistered id
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {3.0f, 1.0f, 0.5f}), background));        // disabled
            EXPECT_FALSE(pixelIs(plain, background));
            return true;
        }

    protected:
        auto addVoxel(const API &api, const math::vector3f &position, const math::vector3f &bbmax = {0.5f, 0.5f, 0.5f}) -> const core::SceneInterface::VoxelMeshPtr & {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxel = {0, 0, 0, 40, 0x3f, 1, 1, 1, 0};
            util::Description desc;
            desc.setVector3f("bbmin", -1.0f * bbmax);
            desc.setVector3f("bbmax", bbmax);
            const core::SceneInterface::VoxelMeshPtr &result = _voxelMeshes.emplace_back(api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1), {0}, desc));
            result->setPosition(position);
            return result;
        }

        std::vector<core::SceneInterface::MeshEffectPtr> _effects;
        std::vector<core::SceneInterface::VoxelMeshPtr> _voxelMeshes;
    };
}

namespace test {
    class scene_mesh_effect_helpers_test : public scene_mesh_effect_routing_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_mesh_effect_helpers_test>();
        }
        void init(const API &api) override {
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _effects.push_back(api.scene->addMeshEffect(3, R"(
                fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                    return _lerp(color, float4(args.xyz, 1.0), cover(uv));
                }
            )"));
            _effects.push_back(api.scene->addMeshEffect(4, R"(
                fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                    return _lerp(color, float4(normal(uv) * 0.5 + 0.5, 1.0), cover(uv));
                }
            )"));
            _effects.push_back(api.scene->addMeshEffect(5, R"(
                fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                    float1 front = _step(_abs(wpos(uv).z - 0.5), 0.1);
                    return _lerp(color, _lerp(float4(1.0, 0.0, 0.0, 1.0), float4(0.0, 1.0, 0.0, 1.0), front), cover(uv));
                }
            )"));
            addVoxel(api, {-2.0f, 0.0f, 0.0f})->setEffect(3, {0.25f, 0.5f, 0.75f});
            addVoxel(api, {0.0f, 0.0f, 0.0f})->setEffect(4);
            addVoxel(api, {2.0f, 0.0f, 0.0f})->setEffect(5);
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.0f, 0.0f, 0.5f}), 64, 128, 191));     // args
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.0f, 0.0f, 0.5f}), 128, 128, 255));     // normal
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.0f, 0.0f, 0.5f}), 0, 255, 0));         // wpos
            return true;
        }
    };
}

namespace test {
    class scene_mesh_effect_camera_depth_test : public scene_mesh_effect_routing_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_mesh_effect_camera_depth_test>();
        }
        void init(const API &api) override {
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _effects.push_back(api.scene->addMeshEffect(1, R"(
                fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                    return _lerp(float4(args.w * 0.1, uvCenter, 1.0), float4(1.0, 0.0, 0.0, 1.0), cover(uv));
                }
            )"));
            _effects.push_back(api.scene->addMeshEffect(3, R"(
                fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                    return _lerp(color, float4(0.0, 1.0, 0.0, 1.0), _step(0.9, uv.y) * (1.0 - cover(uv)));
                }
            )"));
            addVoxel(api, NEAR_POSITION, {1.0f, 1.0f, 0.0f})->setEffect(1);
            addVoxel(api, FAR_POSITION, {1.0f, 1.0f, 0.0f})->setEffect(1);
            addVoxel(api, {0.0f, 0.0f, 0.0f}, {20.0f, 20.0f, 20.0f})->setEffect(3);
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *nearArea = framePixel(api, frame, NEAR_POSITION + math::vector3f(0.0f, 0.75f, 0.0f));
            const std::uint8_t *farArea = framePixel(api, frame, FAR_POSITION + math::vector3f(0.0f, 0.75f, 0.0f));
            const std::uint8_t *background = frame;
            const std::uint8_t *bottomLeft = frame + (foundation::TESTING_RENDER_HEIGHT - 1) * foundation::TESTING_RENDER_WIDTH * 4;
            const std::uint8_t *bottomRight = bottomLeft + (foundation::TESTING_RENDER_WIDTH - 1) * 4;
            const auto uvCenterIs = [&](const std::uint8_t *p, const math::vector3f &position) {
                const math::vector2f uv = api.scene->getScreenCoordinates(position) / math::vector2f(api.platform->getScreenWidth(), api.platform->getScreenHeight());
                return std::abs(p[1] - uv.x * 255.0f) <= 2.0f && std::abs(p[2] - uv.y * 255.0f) <= 2.0f;
            };
            EXPECT_LT(8, farArea[0]);                                                            // far: args.w is positive
            EXPECT_LT(std::abs(int(nearArea[0]) - 2 * int(farArea[0])), 5);                      // far: args.w is half of near
            EXPECT_TRUE(uvCenterIs(nearArea, NEAR_POSITION));                                    // near: uvCenter
            EXPECT_TRUE(uvCenterIs(farArea, FAR_POSITION));                                      // far: uvCenter
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.0f, 1.5f, 0.0f}), background));        // outside bboxes
            EXPECT_TRUE(pixelIs(bottomLeft, 0, 255, 0));                                         // camera inside bbox: full screen
            EXPECT_TRUE(pixelIs(bottomRight, 0, 255, 0));
            EXPECT_FALSE(pixelIs(background, 0, 255, 0));
            return true;
        }

    private:
        inline static const math::vector3f NEAR_POSITION = {-2.0f, 0.0f, 0.0f};
        inline static const math::vector3f FAR_POSITION = {2.0f, 0.0f, -10.0f};
    };
}

namespace test {
    void registerSceneTests(TestRunner &runner) {
        REGISTER_UNIT_TEST(scene_statistics_test);
        REGISTER_UNIT_TEST(scene_render_objects_statistics_test);
        REGISTER_UNIT_TEST(scene_particles_baking_frame_time_test);
        REGISTER_UNIT_TEST(scene_camera_look_at_test);
        REGISTER_UNIT_TEST(scene_screen_world_projection_test);
        REGISTER_UNIT_TEST(scene_camera_shift_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_sun_lighting_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_sun_color_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_white_dark_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_fog_distance_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_fog_camera_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_ao_dark_attenuation_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_overlay_particles_gbuffer_depth_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_overlay_particles_screen_mesh_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_overlay_debug_objects_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_bounding_shapes_geometry_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_custom_mesh_draw_options_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_camera_shift_rendering_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_mesh_effect_bb_extend_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_mesh_effect_routing_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_mesh_effect_helpers_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_mesh_effect_camera_depth_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_wireframe_object_types_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_voxel_mesh_merge_castle_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_wireframe_disabled_object_types_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_environment_fog_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_ao_enabled_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_ao_disabled_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_lines_drawing_disabled_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_lines_drawing_reenabled_test);
    }
}
