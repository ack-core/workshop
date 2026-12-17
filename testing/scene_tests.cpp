
#include "runner.h"
#include "foundation/layouts.h"
#include "core/emitter_baker.h"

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
            EXPECT_EQ(released.groundMeshesCount, base.groundMeshesCount + 1);
            EXPECT_EQ(released.vegetationsCount, base.vegetationsCount + 1);
            EXPECT_EQ(released.particleEmittersCount, base.particleEmittersCount + 1);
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

    bool scene_voxel_mesh_frames_test(const API &api) {
        struct Voxel {
            std::int16_t positionX, positionY, positionZ;
            std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
        };
        const Voxel voxels[] = {
            {0, 0, 0, 10, 0x3f, 1, 1, 1, 0},
            {0, 0, 0, 10, 0x3f, 1, 1, 1, 0},
            {0, 0, 0, 10, 0x3f, 1, 1, 1, 0},
        };
        const util::Description desc = util::Description::parse("offset : vector3f = 1 2 3\nname : string = \"box\"");
        core::SceneInterface::VoxelMeshPtr mesh = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, voxels, 3), {0, 1, 2}, desc);

        EXPECT_EQ(mesh->getFrameCount(), 3u);
        EXPECT_EQ(*mesh->getDescription().getString("name"), "box");
        return true;
    }
}

namespace test {
    class scene_line_square_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_line_square_test>();
        }
        void init(const API &api) override {
            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 5.0f}, {0.0f, 0.0f, 0.0f});
            _square = api.scene->addLineSet();
            _square->fillAsClosedPolygon({{-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f}}, {1.0f, 0.0f, 0.0f, 1.0f});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 0;
        }

    private:
        core::SceneInterface::LineSetPtr _square;
    };
}

namespace test {
    class scene_custom_mesh_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_custom_mesh_test>();
        }
        void init(const API &api) override {
            const char *gbufferShaderSrc = R"(
                const {
                    modelTransform : matrix4
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
                }
                fssrc {
                    output_color[0] = float4(0.5, 0.5, 1.0, 10.0 / 255.0);
                }
            )";
            const char *screenShaderSrc = R"(
                const {
                    modelTransform : matrix4
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
                }
                fssrc {
                    output_color[0] = float4(0.0, 1.0, 0.0, 1.0);
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT3},
                }
            };
            const float vertexes[] = {
                -0.5f, -0.5f, 0.0f,
                 0.5f, -0.5f, 0.0f,
                -0.5f,  0.5f, 0.0f,
                 0.5f,  0.5f, 0.0f,
            };

            api.scene->setCameraLookAt({0.0f, 0.0f, 5.0f}, {0.0f, 0.0f, 0.0f});
            _gbufferMesh = api.scene->addCustomMesh(layout, gbufferShaderSrc, true);
            _gbufferMesh->setGeometry(foundation::RenderTopology::TRIANGLESTRIP, vertexes, 4);
            _gbufferMesh->setShaderConstants(math::transform3f::identity().translated({-1.0f, 0.0f, 0.0f}).flat);
            _screenMesh = api.scene->addCustomMesh(layout, screenShaderSrc, false);
            _screenMesh->setGeometry(foundation::RenderTopology::TRIANGLESTRIP, vertexes, 4);
            _screenMesh->setShaderConstants(math::transform3f::identity().translated({1.0f, 0.0f, 0.0f}).flat);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 0;
        }

    private:
        core::SceneInterface::CustomMeshPtr _gbufferMesh;
        core::SceneInterface::CustomMeshPtr _screenMesh;
    };
}

namespace test {
    class scene_textured_custom_mesh_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_textured_custom_mesh_test>();
        }
        void init(const API &api) override {
            const char *gbufferShaderSrc = R"(
                const {
                    modelTransform : matrix4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
                    output_uv = vertex_uv;
                }
                fssrc {
                    output_color[0] = float4(0.5, 0.5, 1.0, _tex2d(0, input_uv).r);
                }
            )";
            const char *screenShaderSrc = R"(
                const {
                    modelTransform : matrix4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
                    output_uv = vertex_uv;
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT3},
                    {"uv", foundation::InputAttributeFormat::FLOAT2},
                }
            };
            const float vertexes[] = {
                -0.5f, -0.5f, 0.0f, 0.0f, 1.0f,
                 0.5f, -0.5f, 0.0f, 1.0f, 1.0f,
                -0.5f,  0.5f, 0.0f, 0.0f, 0.0f,
                 0.5f,  0.5f, 0.0f, 1.0f, 0.0f,
            };
            const std::uint8_t indexes[] = { 10, 40, 57, 120 };
            const std::uint32_t initialPixels[] = { 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff };
            const std::uint32_t replacedPixels[] = { 0xff0000ff, 0xff00ff00, 0xffff0000, 0xff00ffff };

            api.scene->setCameraLookAt({0.0f, 0.0f, 5.0f}, {0.0f, 0.0f, 0.0f});
            _gbufferMesh = api.scene->addCustomMesh(layout, gbufferShaderSrc, true);
            _gbufferMesh->setGeometry(foundation::RenderTopology::TRIANGLESTRIP, vertexes, 4);
            _gbufferMesh->setShaderConstants(math::transform3f::identity().translated({-1.0f, 0.0f, 0.0f}).flat);
            _gbufferMesh->setTexture(api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 2, 2, {indexes}));
            _screenMesh = api.scene->addCustomMesh(layout, screenShaderSrc, false);
            _screenMesh->setGeometry(foundation::RenderTopology::TRIANGLESTRIP, vertexes, 4);
            _screenMesh->setShaderConstants(math::transform3f::identity().translated({1.0f, 0.0f, 0.0f}).flat);
            _screenMesh->setTexture(api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 2, {initialPixels}));
            _screenMesh->setTexture(api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 2, {replacedPixels}));
            _hiddenMesh = api.scene->addCustomMesh(layout, screenShaderSrc, false);
            _hiddenMesh->setGeometry(foundation::RenderTopology::TRIANGLESTRIP, vertexes, 4);
            _hiddenMesh->setShaderConstants(math::transform3f::identity().translated({0.0f, 1.0f, 0.0f}).flat);
            _hiddenMesh->setTexture(api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 2, {initialPixels}));
            _hiddenMesh->setEnabled(false);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 0;
        }

    private:
        core::SceneInterface::CustomMeshPtr _gbufferMesh;
        core::SceneInterface::CustomMeshPtr _screenMesh;
        core::SceneInterface::CustomMeshPtr _hiddenMesh;
    };
}

namespace test {
    class scene_custom_mesh_indexed_geometry_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_custom_mesh_indexed_geometry_test>();
        }
        void init(const API &api) override {
            const char *gbufferShaderSrc = R"(
                const {
                    modelTransform : matrix4
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
                }
                fssrc {
                    output_color[0] = float4(0.5, 0.5, 1.0, 10.0 / 255.0);
                }
            )";
            const char *screenShaderSrc = R"(
                const {
                    modelTransform : matrix4
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
                }
                fssrc {
                    output_color[0] = float4(0.0, 1.0, 0.0, 1.0);
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT3},
                }
            };
            const float vertexes[] = {
                -0.5f, -0.5f, 0.0f,
                 0.5f, -0.5f, 0.0f,
                -0.5f,  0.5f, 0.0f,
                 0.5f,  0.5f, 0.0f,
                 0.0f,  0.0f, 0.0f,
            };
            const std::uint32_t initialIndexes[] = { 0, 1, 4, 1, 3, 4, 2, 0, 4 };
            const std::uint32_t replacedIndexes[] = { 3, 2, 4 };

            api.scene->setCameraLookAt({0.0f, 0.0f, 5.0f}, {0.0f, 0.0f, 0.0f});
            _gbufferMesh = api.scene->addCustomMesh(layout, gbufferShaderSrc, true);
            _gbufferMesh->setGeometry(foundation::RenderTopology::TRIANGLES, vertexes, 5, initialIndexes, 9);
            _gbufferMesh->setGeometry(foundation::RenderTopology::TRIANGLES, vertexes, 5, replacedIndexes, 3);
            _gbufferMesh->setShaderConstants(math::transform3f::identity().translated({-1.0f, 0.0f, 0.0f}).flat);
            _screenMesh = api.scene->addCustomMesh(layout, screenShaderSrc, false);
            _screenMesh->setGeometry(foundation::RenderTopology::TRIANGLES, vertexes, 5, initialIndexes, 9);
            _screenMesh->setGeometry(foundation::RenderTopology::TRIANGLES, vertexes, 5, replacedIndexes, 3);
            _screenMesh->setShaderConstants(math::transform3f::identity().translated({1.0f, 0.0f, 0.0f}).flat);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 0;
        }

    private:
        core::SceneInterface::CustomMeshPtr _gbufferMesh;
        core::SceneInterface::CustomMeshPtr _screenMesh;
    };
}

namespace test {
    class scene_voxel_mesh_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_voxel_mesh_test>();
        }
        void init(const API &api) override {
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

    private:
        core::SceneInterface::VoxelMeshPtr _mesh;
    };
}

namespace test {
    class scene_voxel_mesh_scale_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_voxel_mesh_scale_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxels[] = {
                {0, 0, 0, 10, 0x3f, 1, 1, 1, 0},
                {2, 0, 0, 10, 0x3f, 3, 1, 1, 0},
                {0, 0, 2, 10, 0x3f, 1, 3, 1, 0},
                {-4, 0, -4, 10, 0x3f, 2, 2, 2, 0},
            };
            api.scene->setCameraLookAt({10.0f, 10.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _mesh = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, voxels, 4));
            _mesh->setTransform(math::transform3f({0.0f, 1.0f, 0.0f}, 0.6f).scaled({1.2f, 0.8f, 1.0f}).translated({0.0f, 1.0f, -1.0f}));
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::VoxelMeshPtr _mesh;
    };
}

namespace test {
    class scene_voxel_mesh_set_frame_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_voxel_mesh_set_frame_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxels[] = {
                {0, 0, 0, 10, 0x3f, 1, 1, 1, 0},
                {0, 0, 0, 40, 0x3f, 1, 1, 1, 0},
                {0, 1, 0, 40, 0x3f, 1, 1, 1, 0},
            };
            api.scene->setCameraLookAt({10.0f, 10.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            for (int i = 0; i < 3; i++) {
                _meshes[i] = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, voxels, 3), {0, 1});
                _meshes[i]->setPosition({float(i * 3 - 3), 0.0f, float(3 - i * 3)});
            }
            _meshes[1]->setFrame(1);
            _meshes[2]->setFrame(5);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::VoxelMeshPtr _meshes[3];
    };
}

namespace test {
    class scene_voxel_mesh_wireframe_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_voxel_mesh_wireframe_test>();
        }
        ~scene_voxel_mesh_wireframe_test() override {
            _scene->setWireframeEnabled(false);
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxels[] = {
                {0, 0, 0, 10, 0x3f, 1, 1, 1, 0},
                {-4, 0, -4, 40, 0x3f, 2, 2, 2, 0},
            };
            _scene = api.scene;
            _scene->setWireframeEnabled(true);
            _scene->setCameraLookAt({10.0f, 10.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _mesh = _scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, voxels, 2));
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterfacePtr _scene;
        core::SceneInterface::VoxelMeshPtr _mesh;
    };
}

namespace test {
    class scene_voxel_mesh_face_mask_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_voxel_mesh_face_mask_test>();
        }
        ~scene_voxel_mesh_face_mask_test() override {
            _scene->setWireframeEnabled(false);
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _scene = api.scene;
            _scene->setWireframeEnabled(true);
            _scene->setCameraLookAt({0.0f, 40.0f, 30.0f}, {0.0f, 0.0f, 0.0f});
            api.resourceProvider->getOrLoadVoxelMesh("scene_tests/scene_voxel_mesh_face_mask_test", [this](const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
                _mesh = _scene->addVoxelMesh(voxels, frameOffsets, desc);
                _mesh->setPosition({-16.0f, 0.0f, -16.0f});
            });
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterfacePtr _scene;
        core::SceneInterface::VoxelMeshPtr _mesh;
    };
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
            return outOfThresholdPixelCount <= 128;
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
    class scene_bounding_shapes_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_bounding_shapes_test>();
        }
        void init(const API &api) override {
            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 6.0f}, {0.0f, 0.0f, 0.0f});

            _sphere = api.scene->addBoundingSphere({0.0f, 0.0f, 0.0f}, 0.2f, {1.0f, 1.0f, 1.0f, 1.0f});
            _sphere->setRadius(1.0f);
            _sphere->setColor({1.0f, 0.0f, 0.0f, 1.0f});
            _sphere->setPosition({-1.5f, 0.0f, 0.0f});

            _box = api.scene->addBoundingBox({0.0f, 0.0f, 0.0f}, {-0.1f, -0.1f, -0.1f, 0.1f, 0.1f, 0.1f}, {1.0f, 1.0f, 1.0f, 1.0f});
            _box->setBBox({-0.5f, -1.0f, -0.5f, 0.5f, 1.0f, 0.5f});
            _box->setColor({0.0f, 1.0f, 0.0f, 1.0f});
            _box->setPosition({1.5f, 0.0f, 0.0f});

            _hiddenSphere = api.scene->addBoundingSphere({0.0f, 0.0f, 0.0f}, 0.5f, {0.0f, 0.0f, 1.0f, 1.0f});
            _hiddenSphere->setEnabled(false);
            _hiddenBox = api.scene->addBoundingBox({0.0f, 0.0f, 0.0f}, {-0.3f, -0.3f, -0.3f, 0.3f, 0.3f, 0.3f}, {0.0f, 0.0f, 1.0f, 1.0f});
            _hiddenBox->setEnabled(false);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::BoundingSpherePtr _sphere;
        core::SceneInterface::BoundingBoxPtr _box;
        core::SceneInterface::BoundingSpherePtr _hiddenSphere;
        core::SceneInterface::BoundingBoxPtr _hiddenBox;
    };
}

namespace test {
    class scene_environment_fog_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_environment_fog_test>();
        }
        ~scene_environment_fog_test() override {
            _scene->setEnvironment({0.3f, 0.3f, 0.3f, 1.0f}, {0.5f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {9000.0f, 10000.0f});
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
    class scene_mesh_effect_flame_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_mesh_effect_flame_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            api.scene->setCameraLookAt({12.0f, 12.0f, 12.0f}, {0.0f, 3.0f, 0.0f});
            api.resourceProvider->getOrLoadVoxelMesh("scene_tests/scene_mesh_effect_flame_test_knight", [this, scene = api.scene](const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
                _mesh = scene->addVoxelMesh(voxels, frameOffsets, desc);
                _mesh->setEffect(2, {0.5f, 24.0f, 0.0f});
            });
            _effect = api.scene->addMeshEffect(2, R"(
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
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 1024;
        }

    private:
        core::SceneInterface::VoxelMeshPtr _mesh;
        core::SceneInterface::MeshEffectPtr _effect;
    };
}

namespace test {
    class scene_arrows_and_line_set_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_arrows_and_line_set_test>();
        }
        void init(const API &api) override {
            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 6.0f}, {0.0f, 0.0f, 0.0f});

            _arrows = api.scene->addArrows();
            _arrows->setArrow(0, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f});
            _arrows->setArrow(1, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 1.0f});
            _arrows->setPosition({-1.97f, 0.53f, 0.0f});

            _lines = api.scene->addLineSet();
            _lines->setLine(0, {-0.5f, -0.3f, 0.0f}, {0.5f, 0.3f, 0.0f}, {1.0f, 1.0f, 0.0f, 1.0f});
            _lines->setLine(1, {-0.3f, 0.5f, 0.0f}, {0.27f, -0.5f, 0.0f}, {0.0f, 1.0f, 1.0f, 1.0f});
            _lines->setPosition({0.03f, -0.97f, 0.0f});

            _circle = api.scene->addLineSet();
            _circle->fillAsCircle(32, 0.5f, {1.0f, 0.0f, 1.0f, 1.0f});
            _circle->setTransform(math::transform3f::identity().scaled({2.0f, 1.0f, 1.0f}).translated({1.5f, 1.0f, 0.0f}));

            _hiddenArrows = api.scene->addArrows();
            _hiddenArrows->setArrow(0, {0.0f, -2.0f, 0.0f}, {0.0f, 2.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f});
            _hiddenArrows->setEnabled(false);

            _clearedArrows = api.scene->addArrows();
            _clearedArrows->setArrow(0, {-2.0f, -2.0f, 0.0f}, {2.0f, 2.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f});
            _clearedArrows->clear();

            _hiddenLines = api.scene->addLineSet();
            _hiddenLines->fillAsCircle(16, 1.5f, {1.0f, 1.0f, 1.0f, 1.0f});
            _hiddenLines->setEnabled(false);

            _clearedLines = api.scene->addLineSet();
            _clearedLines->setLine(0, {-2.0f, 2.0f, 0.0f}, {2.0f, -2.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f});
            _clearedLines->clear();
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 16;
        }

    private:
        core::SceneInterface::ArrowsPtr _arrows;
        core::SceneInterface::LineSetPtr _lines;
        core::SceneInterface::LineSetPtr _circle;
        core::SceneInterface::ArrowsPtr _hiddenArrows;
        core::SceneInterface::ArrowsPtr _clearedArrows;
        core::SceneInterface::LineSetPtr _hiddenLines;
        core::SceneInterface::LineSetPtr _clearedLines;
    };
}

namespace test {
    class scene_line_set_indexing_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_line_set_indexing_test>();
        }
        void init(const API &api) override {
            const math::color white = {1.0f, 1.0f, 1.0f, 1.0f};
            const math::color red = {1.0f, 0.0f, 0.0f, 1.0f};
            const math::color green = {0.0f, 1.0f, 0.0f, 1.0f};
            const math::color yellow = {1.0f, 1.0f, 0.0f, 1.0f};

            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 6.0f}, {0.0f, 0.0f, 0.0f});

            _overwritten = api.scene->addLineSet();
            _overwritten->setLine(0, {-0.5f, 0.5f, 0.0f}, {0.5f, -0.5f, 0.0f}, red);
            _overwritten->setLine(0, {-0.5f, -0.5f, 0.0f}, {0.5f, 0.5f, 0.0f}, green);
            _overwritten->setPosition({-1.87f, 1.63f, 0.0f});

            _sparse = api.scene->addLineSet();
            _sparse->setLine(30, {-0.6f, 0.4f, 0.0f}, {0.6f, 0.4f, 0.0f}, yellow);
            _sparse->setPosition({0.03f, 1.63f, 0.0f});

            _circleAfterLines = api.scene->addLineSet();
            _circleAfterLines->setLine(0, {-0.7f, -0.7f, 0.0f}, {0.7f, 0.7f, 0.0f}, white);
            _circleAfterLines->setLine(1, {-0.7f, 0.7f, 0.0f}, {0.7f, -0.7f, 0.0f}, white);
            _circleAfterLines->setLine(30, {-0.7f, 0.0f, 0.0f}, {0.7f, 0.0f, 0.0f}, white);
            _circleAfterLines->fillAsCircle(24, 0.5f, green);
            _circleAfterLines->setTransform(math::transform3f({1.0f, 0.0f, 0.0f}, 0.5f * MATH_PI).translated({-1.87f, 0.03f, 0.0f}));

            _polygonAfterCircle = api.scene->addLineSet();
            _polygonAfterCircle->fillAsCircle(32, 0.6f, white);
            _polygonAfterCircle->fillAsClosedPolygon({{-0.5f, -0.4f, 0.0f}, {0.5f, -0.4f, 0.0f}, {0.0f, 0.5f, 0.0f}}, yellow);
            _polygonAfterCircle->setPosition({0.03f, 0.03f, 0.0f});

            _clearedThenSet = api.scene->addLineSet();
            _clearedThenSet->setLine(0, {-0.5f, 0.5f, 0.0f}, {0.5f, -0.5f, 0.0f}, white);
            _clearedThenSet->setLine(25, {-0.5f, -0.5f, 0.0f}, {0.5f, 0.5f, 0.0f}, white);
            _clearedThenSet->clear();
            _clearedThenSet->setLine(0, {-0.5f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, red);
            _clearedThenSet->setPosition({1.93f, 0.03f, 0.0f});

            _replacedArrows = api.scene->addArrows();
            _replacedArrows->setArrow(0, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, red);
            _replacedArrows->setArrow(1, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, green);
            _replacedArrows->setArrow(0, {0.0f, 0.0f, 0.0f}, {0.7f, 0.7f, 0.0f}, yellow);
            _replacedArrows->setPosition({-2.27f, -2.07f, 0.0f});

            _clearedArrows = api.scene->addArrows();
            _clearedArrows->setArrow(0, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, red);
            _clearedArrows->setArrow(1, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, green);
            _clearedArrows->clear();
            _clearedArrows->setArrow(0, {0.0f, 0.0f, 0.0f}, {-0.7f, 0.7f, 0.0f}, yellow);
            _clearedArrows->setPosition({0.43f, -2.07f, 0.0f});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 16;
        }

    private:
        core::SceneInterface::LineSetPtr _overwritten;
        core::SceneInterface::LineSetPtr _sparse;
        core::SceneInterface::LineSetPtr _circleAfterLines;
        core::SceneInterface::LineSetPtr _polygonAfterCircle;
        core::SceneInterface::LineSetPtr _clearedThenSet;
        core::SceneInterface::ArrowsPtr _replacedArrows;
        core::SceneInterface::ArrowsPtr _clearedArrows;
    };
}

namespace test {
    class scene_line_set_buckets_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_line_set_buckets_test>();
        }
        void init(const API &api) override {
            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 6.0f}, {0.0f, 0.0f, 0.0f});

            const float pixel = 12.0f * std::tan(25.0f / 180.0f * MATH_PI) / float(foundation::TESTING_RENDER_HEIGHT);

            _lines = api.scene->addLineSet();
            for (std::uint32_t i = 0; i < 30; i++) {
                const float y = (10.0f * float(i) - 144.5f) * pixel;
                const math::color rgba = math::color(i == 23 ? 0xFF0000FFu : i == 24 ? 0xFF00FF00u : 0xFFFFFFFFu);
                _lines->setLine(i, {-199.5f * pixel, y, 0.0f}, {200.5f * pixel, y, 0.0f}, rgba);
            }
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 48;
        }

    private:
        core::SceneInterface::LineSetPtr _lines;
    };
}

namespace test {
    class scene_ground_mesh_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_ground_mesh_test>();
        }
        void init(const API &api) override {
            struct Vertex {
                math::vector3f position, normal;
                math::vector2f uv;
            };
            const Vertex vertexes[] = {
                {{-1.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
                {{-1.0f, 0.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
                {{ 1.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                {{ 1.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                {{-1.0f, 0.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
                {{ 1.0f, 0.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
            };
            const std::uint8_t indexes[] = {
                10, 10, 40, 40,
                10, 10, 40, 40,
                57, 57, 120, 120,
                57, 57, 120, 120,
            };
            const foundation::RenderDataPtr mesh = api.rendering->createData(layouts::VTXNRMUV, vertexes, 6);
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 4, 4, {indexes});

            api.scene->setCameraLookAt({0.0f, 8.0f, 4.0f}, {0.0f, 0.0f, 0.0f});
            _positioned = api.scene->addGroundMesh(mesh, texture);
            _positioned->setPosition({-2.0f, 0.0f, 0.0f});
            _transformed = api.scene->addGroundMesh(mesh, texture);
            _transformed->setTransform(math::transform3f({0.0f, 1.0f, 0.0f}, 0.6f).translated({2.0f, 0.0f, 0.0f}));
            _hidden = api.scene->addGroundMesh(mesh, texture);
            _hidden->setPosition({0.0f, 0.0f, 2.0f});
            _hidden->setEnabled(false);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::GroundMeshPtr _positioned;
        core::SceneInterface::GroundMeshPtr _transformed;
        core::SceneInterface::GroundMeshPtr _hidden;
    };
}

namespace test {
    class scene_textured_vegetation_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_textured_vegetation_test>();
        }
        void init(const API &api) override {
            const std::uint8_t cells[] = {
                1, 1, 0, 0,   255, 255, 0, 0,   1, 1, 0, 0,
                255, 255, 0, 0,   1, 2, 0, 0,   255, 255, 0, 0,
                1, 1, 0, 0,   255, 255, 0, 0,   1, 2, 0, 0,
            };
            const std::uint8_t indexes[] = {
                10, 0,
                40, 120,
            };
            ByteDataPtr map = std::make_unique<std::uint8_t[]>(sizeof(cells));
            std::memcpy(map.get(), cells, sizeof(cells));
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 2, 2, {indexes});
            const util::Description desc = util::Description::parse("textureRowSize : integer = 2");

            api.scene->setCameraLookAt({4.0f, 6.0f, 10.0f}, {1.0f, 0.0f, 1.0f});
            _positioned = api.scene->addVegetation(map, {3, 3, 1}, desc, texture);
            _positioned->setPosition({-2.0f, 0.0f, 0.0f});
            _other = api.scene->addVegetation(map, {3, 3, 2}, desc, texture);
            _other->setPosition({2.0f, 0.0f, 0.0f});
            _hidden = api.scene->addVegetation(map, {3, 3, 1}, desc, texture);
            _hidden->setPosition({2.0f, 0.0f, 0.0f});
            _hidden->setEnabled(false);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 256;
        }

    private:
        core::SceneInterface::VegetationPtr _positioned;
        core::SceneInterface::VegetationPtr _other;
        core::SceneInterface::VegetationPtr _hidden;
    };
}

namespace test {
    class scene_textured_vegetation_voffset_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_textured_vegetation_voffset_test>();
        }
        void init(const API &api) override {
            const std::uint8_t cells[] = {
                1, 1, 0, 0,   255, 255, 0, 0,   1, 1, 1, 0,
                255, 255, 0, 0,   1, 2, 1, 0,   255, 255, 0, 0,
                1, 1, 2, 0,   255, 255, 0, 0,   1, 2, 2, 0,
            };
            const std::uint8_t indexes[] = {
                10, 0,
                40, 120,
            };
            ByteDataPtr map = std::make_unique<std::uint8_t[]>(sizeof(cells));
            std::memcpy(map.get(), cells, sizeof(cells));
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 2, 2, {indexes});
            const util::Description desc = util::Description::parse("textureRowSize : integer = 2\nvoffset : number[3] = 0.0 1.0 2.0");

            api.scene->setCameraLookAt({4.0f, 6.0f, 10.0f}, {1.0f, 0.0f, 1.0f});
            _positioned = api.scene->addVegetation(map, {3, 3, 1}, desc, texture);
            _positioned->setPosition({-2.0f, -1.5f, 0.0f});
            _other = api.scene->addVegetation(map, {3, 3, 2}, desc, texture);
            _other->setPosition({2.0f, -1.5f, 0.0f});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 256;
        }

    private:
        core::SceneInterface::VegetationPtr _positioned;
        core::SceneInterface::VegetationPtr _other;
    };
}

namespace test {
    class scene_foliage_vegetation_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_foliage_vegetation_test>();
        }
        void init(const API &api) override {
            const std::uint8_t cells[] = {
                1, 1, 0, 0,   255, 255, 0, 0,   1, 1, 1, 0,
                255, 255, 0, 0,   1, 2, 0, 0,   255, 255, 0, 0,
                1, 1, 2, 0,   255, 255, 0, 0,   255, 255, 0, 0,
            };
            const std::uint8_t indexes[] = {
                10, 0, 0, 40,
                0, 10, 40, 0,
                120, 0, 0, 57,
                120, 120, 0, 0,
            };
            ByteDataPtr map = std::make_unique<std::uint8_t[]>(sizeof(cells));
            std::memcpy(map.get(), cells, sizeof(cells));
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 4, 4, {indexes});
            const util::Description spaced = util::Description::parse("geometry : integer = 1\ntextureRowSize : integer = 2\nvspace : integer = 1\nvoffset : number[3] = 0.0 0.5 1.0");
            const util::Description flat = util::Description::parse("geometry : integer = 1\ntextureRowSize : integer = 2");

            api.scene->setCameraLookAt({-4.0f, 10.0f, 9.0f}, {-1.0f, 0.0f, 1.0f});
            _transformed = api.scene->addVegetation(map, {3, 3, 1}, spaced, texture);
            _transformed->setTransform(math::transform3f({0.0f, 1.0f, 0.0f}, 0.6f).translated({-4.0f, 0.0f, 0.0f}));
            _flat = api.scene->addVegetation(map, {3, 3, 1}, flat, texture);
            _flat->setPosition({1.5f, 0.0f, 0.0f});
            _hidden = api.scene->addVegetation(map, {3, 3, 1}, flat, texture);
            _hidden->setPosition({-1.0f, 0.0f, 3.0f});
            _hidden->setEnabled(false);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 256;
        }

    private:
        core::SceneInterface::VegetationPtr _transformed;
        core::SceneInterface::VegetationPtr _flat;
        core::SceneInterface::VegetationPtr _hidden;
    };
}

namespace test {
    class scene_ao_disabled_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_ao_disabled_test>();
        }
        void init(const API &api) override {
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

    private:
        core::SceneInterfacePtr _scene;
    };
}

namespace test {
    class scene_voxel_vegetation_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_voxel_vegetation_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel stone[] = {
                {0, 0, 0, 10, 0x3f, 1, 1, 1, 0},
            };
            const Voxel trunk[] = {
                {0, 0, 0, 40, 0x3f, 1, 1, 1, 0},
                {0, 1, 0, 40, 0x3f, 1, 1, 1, 0},
            };
            const std::uint8_t cells[] = {
                0, 3, 0, 0,   0, 255, 0, 0,   0, 3, 1, 0,
                0, 7, 0, 0,   0, 3, 3, 0,     0, 7, 1, 0,
                0, 3, 1, 0,   0, 255, 1, 0,   0, 3, 2, 0,
            };
            std::vector<std::pair<std::uint32_t, ByteDataPtr>> vxm;
            vxm.emplace_back(1, std::make_unique<std::uint8_t[]>(sizeof(stone)));
            vxm.emplace_back(2, std::make_unique<std::uint8_t[]>(sizeof(trunk)));
            std::memcpy(vxm[0].second.get(), stone, sizeof(stone));
            std::memcpy(vxm[1].second.get(), trunk, sizeof(trunk));
            ByteDataPtr map = std::make_unique<std::uint8_t[]>(sizeof(cells));
            std::memcpy(map.get(), cells, sizeof(cells));
            const util::Description desc = util::Description::parse("geometry : integer = 2");

            api.scene->setCameraLookAt({10.0f, 10.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _vegetation = api.scene->addVegetation(map, {3, 3, 3}, desc, vxm);
            _vegetation->setPosition({-1.0f, 0.0f, -1.0f});
            _hidden = api.scene->addVegetation(map, {3, 3, 3}, desc, vxm);
            _hidden->setPosition({-4.0f, 0.0f, 2.0f});
            _hidden->setEnabled(false);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::VegetationPtr _vegetation;
        core::SceneInterface::VegetationPtr _hidden;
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
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxel = {0, 0, 0, 10, 0x3f, 2, 2, 2, 0};
            _scene = api.scene;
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
    class scene_objects_runtime_changes_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_objects_runtime_changes_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxel = {0, 0, 0, 10, 0x3f, 1, 1, 1, 0};
            const char *shaderSrc = R"(
                const {
                    modelTransform : matrix4
                }
                vssrc {
                    output_position = _transform(float4(vertex_position.xyz, 1.0), _transform(const_modelTransform, frame_plmVPMatrix));
                }
                fssrc {
                    output_color[0] = _tex2d(0, float2(0.5, 0.5));
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT3},
                }
            };
            const float triangle[] = {
                -0.5f, -0.5f, 0.0f,
                 0.5f, -0.5f, 0.0f,
                -0.5f,  0.5f, 0.0f,
            };
            const std::uint32_t red = 0xff0000ff;

            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _released = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1));
            _released->setPosition({-2.0f, 1.5f, 0.0f});
            _toggled = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1));
            _toggled->setPosition({2.0f, 1.5f, 0.0f});
            _mesh = api.scene->addCustomMesh(layout, shaderSrc, false);
            _mesh->setGeometry(foundation::RenderTopology::TRIANGLES, triangle, 3);
            _mesh->setShaderConstants(math::transform3f::identity().translated({-2.0f, -1.5f, 0.0f}).flat);
            _mesh->setTexture(api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, {&red}));
            _box = api.scene->addBoundingBox({0.0f, 0.0f, 0.0f}, {-0.5f, -0.5f, -0.5f, 0.5f, 0.5f, 0.5f}, {0.0f, 1.0f, 0.0f, 1.0f});
            _box->setTransform(math::transform3f({0.0f, 0.0f, 1.0f}, 0.5f).translated({0.0f, 1.5f, 0.0f}));
        }
        void updateAndDraw(const API &api) override {
            const float triangle[] = {
                 0.5f, -0.5f, 0.0f,
                 0.5f,  0.5f, 0.0f,
                -0.5f,  0.5f, 0.0f,
            };
            const std::uint32_t blue = 0xffff0000;

            _released = nullptr;
            _toggled->setEnabled(false);
            api.scene->updateAndDraw(0.0f);
            _toggled->setEnabled(true);
            _mesh->setGeometry(foundation::RenderTopology::TRIANGLES, triangle, 3);
            _mesh->setShaderConstants(math::transform3f::identity().translated({0.0f, -1.5f, 0.0f}).flat);
            _mesh->setTexture(api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, {&blue}));
            _box->setPosition({2.0f, -1.5f, 0.0f});
            api.scene->updateAndDraw(0.0f);
        }
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::VoxelMeshPtr _released;
        core::SceneInterface::VoxelMeshPtr _toggled;
        core::SceneInterface::CustomMeshPtr _mesh;
        core::SceneInterface::BoundingBoxPtr _box;
    };
}

namespace test {
    class scene_set_position_after_transform_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_set_position_after_transform_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxel = {0, 0, 0, 10, 0x3f, 1, 1, 1, 0};
            const math::transform3f transform = math::transform3f({0.0f, 0.0f, 1.0f}, 0.5f).scaled({2.0f, 1.0f, 1.0f}).translated({9.0f, 9.0f, 0.0f});

            util::Description desc;
            desc.setInteger("particlesToEmit", 5);
            desc.setBool("looped", true);
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 3.0f, 0.0f));
            desc.setInteger("particleOrientation", 1);
            desc.setString("widthGraphData", "0 0.2 0");
            desc.setString("heightGraphData", "0 0.2 0");
            desc.setString("speedGraphData", "0 3 0");

            const core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();

            const std::uint32_t white = 0xffffffff;
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, {&white});

            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _mesh = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, &voxel, 1));
            _mesh->setTransform(transform);
            _mesh->setPosition({-3.0f, 1.0f, 0.0f});
            _arrows = api.scene->addArrows();
            _arrows->setArrow(0, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f});
            _arrows->setArrow(1, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 1.0f});
            _arrows->setTransform(transform);
            _arrows->setPosition({0.0f, 1.0f, 0.0f});
            _lines = api.scene->addLineSet();
            _lines->fillAsCircle(32, 0.5f, {1.0f, 1.0f, 0.0f, 1.0f});
            _lines->setTransform(transform);
            _lines->setPosition({3.0f, 1.5f, 0.0f});
            _sphere = api.scene->addBoundingSphere({0.0f, 0.0f, 0.0f}, 0.5f, {1.0f, 0.0f, 1.0f, 1.0f});
            _sphere->setTransform(transform);
            _sphere->setPosition({-3.0f, -1.5f, 0.0f});
            _particles = api.scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription());
            _particles->setTransform(transform);
            _particles->setPosition({0.0f, -1.5f, 0.0f});
            _particles->setTimings(1.5f, 0.0f, {});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::VoxelMeshPtr _mesh;
        core::SceneInterface::ArrowsPtr _arrows;
        core::SceneInterface::LineSetPtr _lines;
        core::SceneInterface::BoundingSpherePtr _sphere;
        core::SceneInterface::ParticlesPtr _particles;
    };
}

namespace test {
    class scene_set_position_resets_transform_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_set_position_resets_transform_test>();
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
            const Vertex vertexes[] = {
                {{-1.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
                {{-1.0f, 0.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
                {{ 1.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                {{ 1.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                {{-1.0f, 0.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
                {{ 1.0f, 0.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
            };
            const std::uint8_t indexes[] = {
                10, 40,
                57, 120,
            };
            const std::uint8_t texturedCells[] = {
                1, 1, 0, 0,   255, 255, 0, 0,
                255, 255, 0, 0,   1, 2, 0, 0,
            };
            const std::uint8_t voxelCells[] = {
                0, 3, 0, 0,   0, 255, 0, 0,
                0, 255, 0, 0,   0, 3, 0, 0,
            };
            const Voxel stone = {0, 0, 0, 40, 0x3f, 1, 1, 1, 0};
            const math::transform3f transform = math::transform3f({0.0f, 0.0f, 1.0f}, 0.5f).scaled({2.0f, 1.0f, 1.0f}).translated({9.0f, 9.0f, 0.0f});

            ByteDataPtr texturedMap = std::make_unique<std::uint8_t[]>(sizeof(texturedCells));
            std::memcpy(texturedMap.get(), texturedCells, sizeof(texturedCells));
            ByteDataPtr voxelMap = std::make_unique<std::uint8_t[]>(sizeof(voxelCells));
            std::memcpy(voxelMap.get(), voxelCells, sizeof(voxelCells));
            std::vector<std::pair<std::uint32_t, ByteDataPtr>> vxm;
            vxm.emplace_back(1, std::make_unique<std::uint8_t[]>(sizeof(stone)));
            std::memcpy(vxm[0].second.get(), &stone, sizeof(stone));
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 2, 2, {indexes});

            api.scene->setCameraLookAt({0.0f, 8.0f, 6.0f}, {0.0f, 0.0f, 0.0f});
            _ground = api.scene->addGroundMesh(api.rendering->createData(layouts::VTXNRMUV, vertexes, 6), texture);
            _ground->setTransform(transform);
            _ground->setPosition({-3.0f, 0.0f, 0.0f});
            _textured = api.scene->addVegetation(texturedMap, {2, 2, 1}, util::Description::parse("textureRowSize : integer = 2"), texture);
            _textured->setTransform(transform);
            _textured->setPosition({-1.0f, 0.0f, -1.0f});
            _voxel = api.scene->addVegetation(voxelMap, {2, 2, 3},util::Description::parse("geometry : integer = 2"), vxm);
            _voxel->setTransform(transform);
            _voxel->setPosition({2.0f, 0.0f, -1.0f});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::GroundMeshPtr _ground;
        core::SceneInterface::VegetationPtr _textured;
        core::SceneInterface::VegetationPtr _voxel;
    };
}

namespace test {
    class scene_custom_mesh_depth_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_custom_mesh_depth_test>();
        }
        void init(const API &api) override {
            struct Voxel {
                std::int16_t positionX, positionY, positionZ;
                std::uint8_t colorIndex, mask, scaleX, scaleY, scaleZ, reserved;
            };
            const Voxel voxels[] = {
                {2, 2, 0, 40, 0x3f, 1, 1, 1, 0},
                {2, -2, 0, 40, 0x3f, 1, 1, 1, 0},
            };
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _voxels = api.scene->addVoxelMesh(api.rendering->createData(layouts::VTXMVOX, voxels, 2));
            _meshes.push_back(addQuad(api, true, {-3.0f, 1.0f, 0.0f}, {-1.0f, 3.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 10.0f / 255.0f}));
            _meshes.push_back(addQuad(api, true, {-3.0f, -3.0f, 0.0f}, {-1.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 10.0f / 255.0f}));
            _meshes.push_back(addQuad(api, true, {-1.0f, -0.8f, -0.5f}, {1.0f, 0.8f, 0.5f}, {0.0f, 0.0f, 0.0f, 10.0f / 255.0f}));
            _meshes.push_back(addQuad(api, true, {-1.5f, -0.5f, 0.75f}, {1.5f, 0.5f, -0.75f}, {0.0f, 0.0f, 0.0f, 40.0f / 255.0f}));
            _meshes.push_back(addQuad(api, false, {-2.0f, 1.5f, -1.0f}, {2.0f, 2.5f, -1.0f}, {0.0f, 1.0f, 0.0f, 1.0f}));
            _meshes.push_back(addQuad(api, false, {-3.5f, -3.0f, 1.0f}, {3.5f, -1.0f, 1.0f}, {1.0f, 0.0f, 0.0f, 1.0f}));
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *meshOnly = framePixel(api, frame, {-2.7f, 2.7f, 0.0f});
            const std::uint8_t *voxelOnly = framePixel(api, frame, {2.3f, 2.3f, 0.5f});
            const std::uint8_t *slantedOnly = framePixel(api, frame, {0.0f, 0.7f, 0.0f});
            const std::uint8_t *otherSlantedOnly = framePixel(api, frame, {-1.3f, 0.0f, 0.65f});

            EXPECT_FALSE(pixelIs(meshOnly, 0, 255, 0));                                                  // gbuffer mesh alone: not green
            EXPECT_FALSE(pixelIs(voxelOnly, 0, 255, 0));                                                 // voxel alone: not green
            EXPECT_FALSE(pixelIs(slantedOnly, otherSlantedOnly));                                        // slanted meshes differ in lighting
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.0f, 2.0f, -1.0f}), 0, 255, 0));                // green behind gbuffer: visible in gap
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.5f, 2.0f, 0.0f}), meshOnly));                 // green behind gbuffer mesh: occluded
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {1.6f, 2.0f, 0.5f}), voxelOnly));                 // green behind voxel: occluded
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.0f, -2.0f, 0.0f}), 255, 0, 0));               // red in front of gbuffer mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.0f, -2.0f, 0.5f}), 255, 0, 0));                // red in front of voxel
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.5f, 0.0f, 0.25f}), slantedOnly));              // intersection right: first slanted is nearer
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-0.5f, 0.0f, 0.25f}), otherSlantedOnly));        // intersection left: second slanted is nearer
            return true;
        }

    protected:
        static auto addQuad(const API &api, bool renderToGBuffer, const math::vector3f &min, const math::vector3f &max, const math::vector4f &color) -> core::SceneInterface::CustomMeshPtr {
            const float vertexes[] = {
                min.x, min.y, min.z,
                max.x, min.y, max.z,
                min.x, max.y, min.z,
                max.x, max.y, max.z,
            };
            return addMesh(api, renderToGBuffer, foundation::RenderTopology::TRIANGLESTRIP, vertexes, 4, &color);
        }
        static auto addMesh(const API &api, bool renderToGBuffer, foundation::RenderTopology topology, const float *vertexes, std::uint32_t vcnt, const math::vector4f *color) -> core::SceneInterface::CustomMeshPtr {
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
            core::SceneInterface::CustomMeshPtr result = api.scene->addCustomMesh(layout, shaderSrc, renderToGBuffer);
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

    private:
        core::SceneInterface::VoxelMeshPtr _voxels;
    };
}

namespace test {
    class scene_custom_mesh_blending_test : public scene_custom_mesh_depth_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_custom_mesh_blending_test>();
        }
        ~scene_custom_mesh_blending_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            _scene = api.scene;
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 1.0f}, {1000.0f, 2000.0f});
            _scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _meshes.push_back(addQuad(api, true, {-3.0f, -1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 10.0f / 255.0f}));
            _meshes.push_back(addQuad(api, false, {-2.0f, -0.5f, 0.5f}, {0.0f, 0.5f, 0.5f}, {1.0f, 0.0f, 0.0f, 0.5f}));
            _meshes.push_back(addQuad(api, false, {0.5f, -0.5f, 0.5f}, {2.5f, 0.5f, 0.5f}, {1.0f, 0.0f, 0.0f, 0.5f}));
            _meshes.push_back(addQuad(api, false, {1.5f, -0.5f, 1.0f}, {3.5f, 0.5f, 1.0f}, {0.0f, 1.0f, 0.0f, 0.5f}));
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *meshOnly = framePixel(api, frame, {-2.7f, 0.8f, 0.0f});

            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.0f, 2.0f, 0.0f}), 0, 0, 255));                                                      // fog background: blue
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.5f, 0.0f, 0.5f}), (255 + meshOnly[0]) / 2, meshOnly[1] / 2, meshOnly[2] / 2));    // red over lit gbuffer mesh
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-0.3f, 0.0f, 0.5f}), 128, 0, 128));                                                   // first red over fog
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {1.0f, 0.0f, 0.5f}), 128, 0, 128));                                                    // second red over fog
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {3.2f, 0.0f, 1.0f}), 0, 128, 128));                                                    // green over fog
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.0f, 0.0f, 0.5f}), 64, 128, 64));                                                    // green over red in draw order
            return true;
        }

    private:
        core::SceneInterfacePtr _scene;
    };
}

namespace test {
    class scene_environment_sun_lighting_test : public scene_custom_mesh_depth_test {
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
            EXPECT_TRUE(pixelIs(framePixel(api, frame, TOP), 128, 128, 128));
            EXPECT_TRUE(pixelIs(framePixel(api, frame, RIGHT), 128, 128, 128));
            EXPECT_TRUE(pixelIs(framePixel(api, frame, FRONT), 128, 128, 128));
            return true;
        }
    };
}

namespace test {
    class scene_environment_fog_distance_test : public scene_custom_mesh_depth_test {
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

            EXPECT_FALSE(pixelIs(lit, 0, 0, 0));
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(2.3f, MESH_ROW)), lit));                         // below fogRadius.x
            EXPECT_TRUE(pixelIsFogged(framePixel(api, frame, at(3.5f, MESH_ROW)), lit, 0.15625f));         // quarter of range
            EXPECT_TRUE(pixelIsFogged(framePixel(api, frame, at(4.5f, MESH_ROW)), lit, 0.5f));             // middle of range
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(7.0f, MESH_ROW)), 0, 0, 0));                     // above fogRadius.y
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(1.5f, PARTICLES_ROW)), white));                  // particle below fogRadius.x
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(2.3f, PARTICLES_ROW)), white));
            EXPECT_TRUE(pixelIsFogged(framePixel(api, frame, at(3.5f, PARTICLES_ROW)), white, 0.15625f));
            EXPECT_TRUE(pixelIsFogged(framePixel(api, frame, at(4.5f, PARTICLES_ROW)), white, 0.5f));
            EXPECT_TRUE(pixelIs(framePixel(api, frame, at(7.0f, PARTICLES_ROW)), 0, 0, 0));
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
    class scene_custom_mesh_topology_test : public scene_custom_mesh_depth_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_custom_mesh_topology_test>();
        }
        void init(const API &api) override {
            const float lines[] = {
                -3.0f, 2.0f, 0.0f,  -2.0f, 2.0f, 0.0f,
                -1.5f, 2.0f, 0.0f,  -0.5f, 2.0f, 0.0f,
            };
            const float strip[] = {
                0.5f, 2.0f, 0.0f,  1.5f, 2.0f, 0.0f,  1.5f, 1.0f, 0.0f,  2.5f, 1.0f, 0.0f,
            };
            const float points[] = {
                -2.0f, -1.0f, 0.0f,  0.0f, -1.0f, 0.0f,  2.0f, -1.0f, 0.0f,
            };
            const math::vector4f red = {1.0f, 0.0f, 0.0f, 1.0f};
            const math::vector4f green = {0.0f, 1.0f, 0.0f, 1.0f};
            const math::vector4f blue = {0.0f, 0.0f, 1.0f, 1.0f};
            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _meshes.push_back(addMesh(api, false, foundation::RenderTopology::LINES, lines, 4, &red));
            _meshes.push_back(addMesh(api, false, foundation::RenderTopology::LINESTRIP, strip, 4, &green));
            _meshes.push_back(addMesh(api, false, foundation::RenderTopology::POINTS, points, 3, &blue));
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t RED[] = {255, 0, 0};
            const std::uint8_t GREEN[] = {0, 255, 0};
            const std::uint8_t BLUE[] = {0, 0, 255};
            const std::uint8_t *background = framePixel(api, frame, {0.0f, 0.0f, 0.0f});

            EXPECT_TRUE(pixelNear(api, frame, {-2.5f, 2.0f, 0.0f}, RED));                       // first LINES segment
            EXPECT_TRUE(pixelNear(api, frame, {-1.0f, 2.0f, 0.0f}, RED));                       // second LINES segment
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.75f, 2.0f, 0.0f}), background));    // gap between LINES segments
            EXPECT_TRUE(pixelNear(api, frame, {1.0f, 2.0f, 0.0f}, GREEN));                      // first LINESTRIP segment
            EXPECT_TRUE(pixelNear(api, frame, {1.5f, 1.5f, 0.0f}, GREEN));                      // second LINESTRIP segment
            EXPECT_TRUE(pixelNear(api, frame, {2.0f, 1.0f, 0.0f}, GREEN));                      // third LINESTRIP segment
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {1.0f, 1.5f, 0.0f}), background));      // LINESTRIP isn't filled
            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, -1.0f, 0.0f}, BLUE));                     // first point
            EXPECT_TRUE(pixelNear(api, frame, {0.0f, -1.0f, 0.0f}, BLUE));                      // second point
            EXPECT_TRUE(pixelNear(api, frame, {2.0f, -1.0f, 0.0f}, BLUE));                      // third point
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.0f, -1.0f, 0.0f}), background));    // between points
            return true;
        }
    };
}

namespace test {
    class scene_custom_mesh_geometry_reset_test : public scene_custom_mesh_depth_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<scene_custom_mesh_geometry_reset_test>();
        }
        void init(const API &api) override {
            const float triangle[] = {
                -3.0f, 0.5f, 0.0f,  -1.0f, 0.5f, 0.0f,  -3.0f, 2.5f, 0.0f,
            };
            const float restored[] = {
                2.0f, 1.0f, 0.0f,  3.0f, 1.0f, 0.0f,  2.0f, 2.0f, 0.0f,  3.0f, 2.0f, 0.0f,
            };
            const float noConstants[] = {
                -1.5f, -2.0f, 0.0f,  -0.5f, -2.0f, 0.0f,  -1.5f, -1.0f, 0.0f,  -0.5f, -1.0f, 0.0f,
            };
            const math::vector4f lit = {0.0f, 0.0f, 0.0f, 10.0f / 255.0f};
            const math::vector4f green = {0.0f, 1.0f, 0.0f, 1.0f};
            math::vector4f color = {0.0f, 0.0f, 1.0f, 1.0f};

            api.scene->setCameraLookAt({0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
            _meshes.push_back(addMesh(api, true, foundation::RenderTopology::TRIANGLES, triangle, 3, &lit));
            _meshes.back()->setGeometry(foundation::RenderTopology::LINESTRIP, triangle, 3);
            _meshes.push_back(addQuad(api, false, {0.5f, 1.0f, 0.0f}, {1.5f, 2.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f}));
            _meshes.back()->setGeometry(foundation::RenderTopology::TRIANGLESTRIP, nullptr, 0);
            _meshes.push_back(addMesh(api, false, foundation::RenderTopology::TRIANGLESTRIP, restored, 4, &green));
            _meshes.back()->setGeometry(foundation::RenderTopology::TRIANGLESTRIP, nullptr, 0);
            _meshes.back()->setGeometry(foundation::RenderTopology::TRIANGLESTRIP, restored, 4);
            _meshes.push_back(addQuad(api, false, {-3.0f, -2.0f, 0.0f}, {-2.0f, -1.0f, 0.0f}, color));
            color = {1.0f, 0.0f, 0.0f, 1.0f};
            _meshes.push_back(addMesh(api, false, foundation::RenderTopology::TRIANGLESTRIP, noConstants, 4, nullptr));
            _meshes.push_back(addQuad(api, false, {0.5f, -2.0f, 0.0f}, {1.5f, -1.0f, 0.0f}, green));
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *background = framePixel(api, frame, {0.0f, 0.0f, 0.0f});

            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, 0.5f, 0.0f}, background, false));        // LINESTRIP first segment
            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, 1.5f, 0.0f}, background, false));        // LINESTRIP second segment
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.5f, 1.0f, 0.0f}), background));      // former triangle interior
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {1.0f, 1.5f, 0.0f}), background));       // geometry removed
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {2.5f, 1.5f, 0.0f}), 0, 255, 0));        // geometry restored
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-2.5f, -1.5f, 0.0f}), 0, 0, 255));      // constants copied
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {1.0f, -1.5f, 0.0f}), 0, 255, 0));       // drawn after mesh without constants
            return true;
        }
    };
}

namespace test {
    class scene_overlay_particles_gbuffer_depth_test : public scene_custom_mesh_depth_test {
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

            EXPECT_FALSE(pixelIs(voxelOnly, 255, 255, 255));
            EXPECT_FALSE(pixelIs(meshOnly, 255, 255, 255));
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
    void registerSceneTests(TestRunner &runner) {
        REGISTER_UNIT_TEST(scene_statistics_test);
        REGISTER_UNIT_TEST(scene_render_objects_statistics_test);
        REGISTER_UNIT_TEST(scene_camera_look_at_test);
        REGISTER_UNIT_TEST(scene_screen_world_projection_test);
        REGISTER_UNIT_TEST(scene_camera_shift_test);
        REGISTER_UNIT_TEST(scene_voxel_mesh_frames_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_custom_mesh_depth_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_custom_mesh_blending_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_sun_lighting_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_sun_color_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_white_dark_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_fog_distance_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_environment_fog_camera_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_custom_mesh_topology_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_custom_mesh_geometry_reset_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_overlay_particles_gbuffer_depth_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_overlay_particles_screen_mesh_test);
        REGISTER_PIXEL_TEST("scene_tests", scene_overlay_debug_objects_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_line_square_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_custom_mesh_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_textured_custom_mesh_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_custom_mesh_indexed_geometry_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_voxel_mesh_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_voxel_mesh_scale_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_voxel_mesh_set_frame_test);
#ifndef PLATFORM_WASM
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_voxel_mesh_wireframe_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_voxel_mesh_face_mask_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_wireframe_object_types_test);
#endif
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_wireframe_disabled_object_types_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_bounding_shapes_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_environment_fog_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_mesh_effect_flame_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_arrows_and_line_set_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_line_set_indexing_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_line_set_buckets_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_ground_mesh_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_ao_enabled_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_ao_disabled_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_voxel_vegetation_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_textured_vegetation_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_textured_vegetation_voffset_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_foliage_vegetation_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_lines_drawing_disabled_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_lines_drawing_reenabled_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_objects_runtime_changes_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_set_position_after_transform_test);
        REGISTER_SCREENSHOT_TEST("scene_tests", scene_set_position_resets_transform_test);
    }
}
