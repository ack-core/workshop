
#include "runner.h"
#include "foundation/layouts.h"
#include "core/emitter_baker.h"

namespace test {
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
            api.resourceProvider->getOrLoadVoxelMesh("scene_objects_tests/scene_voxel_mesh_face_mask_test", [this](const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
                _mesh = _scene->addVoxelMesh(voxels, frameOffsets, desc);
                _mesh->setPosition({-16.0f, 0.0f, -16.0f});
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
        core::SceneInterfacePtr _scene;
        core::SceneInterface::VoxelMeshPtr _mesh;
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
    class scene_bounding_box_drawing_modes_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_bounding_box_drawing_modes_test>();
        }
        void init(const API &api) override {
            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 0.0f, 6.0f}, {0.0f, 0.0f, 0.0f});

            for (std::size_t i = 0; i < 3; i++) {
                _boxes[i] = api.scene->addBoundingBox({float(i) * 1.6f - 1.6f, 0.0f, 0.0f}, {-0.6f, -1.0f, -0.6f, 0.6f, 1.0f, 0.6f}, {0.0f, 1.0f, 0.0f, 1.0f});
                _boxes[i]->setDrawingMode(DrawingMode::DOTTED);
            }
        }
        void updateAndDraw(const API &api) override {
            _boxes[0]->setDrawingMode(DrawingMode::CONTINUOUS);
            _boxes[1]->setDrawingMode(DrawingMode::CORNERS);
            _boxes[2]->setDrawingMode(DrawingMode::DOTTED);
            api.scene->updateAndDraw(0.0f);
        }
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        using DrawingMode = core::SceneInterface::BoundingBox::DrawingMode;
        core::SceneInterface::BoundingBoxPtr _boxes[3];
    };
}

namespace test {
    class scene_mesh_effect_flame_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_mesh_effect_flame_test>();
        }
        ~scene_mesh_effect_flame_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            _scene = api.scene;
            _scene->setEnvironment({0.3f, 0.3f, 0.3f, 1.0f}, {0.5f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {9000.0f, 10000.0f});
            api.platform->setSuppressOutput(true, false);
            api.scene->setCameraLookAt({12.0f, 12.0f, 12.0f}, {0.0f, 3.0f, 0.0f});
            api.resourceProvider->getOrLoadVoxelMesh("scene_objects_tests/scene_mesh_effect_flame_test_knight", [this, scene = api.scene](const foundation::RenderDataPtr &voxels, const std::vector<std::uint32_t> &frameOffsets, const util::Description &desc) {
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
        core::SceneInterfacePtr _scene;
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
    class scene_voxel_vegetation_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_voxel_vegetation_test>();
        }
        ~scene_voxel_vegetation_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            _scene = api.scene;
            _scene->setEnvironment({0.3f, 0.3f, 0.3f, 1.0f}, {0.5f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {9000.0f, 10000.0f});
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
        core::SceneInterfacePtr _scene;
        core::SceneInterface::VegetationPtr _vegetation;
        core::SceneInterface::VegetationPtr _hidden;
    };
}

namespace test {
    class scene_objects_runtime_changes_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<scene_objects_runtime_changes_test>();
        }
        ~scene_objects_runtime_changes_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            _scene = api.scene;
            _scene->setEnvironment({0.3f, 0.3f, 0.3f, 1.0f}, {0.5f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {9000.0f, 10000.0f});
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
        core::SceneInterfacePtr _scene;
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
        ~scene_set_position_after_transform_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            _scene = api.scene;
            _scene->setEnvironment({0.3f, 0.3f, 0.3f, 1.0f}, {0.5f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {9000.0f, 10000.0f});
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
        core::SceneInterfacePtr _scene;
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
        ~scene_set_position_resets_transform_test() override {
            _scene->setEnvironment({0.75f, 0.75f, 0.75f, 1.0f}, {0.6f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1000.0f, 2000.0f});
        }
        void init(const API &api) override {
            _scene = api.scene;
            _scene->setEnvironment({0.3f, 0.3f, 0.3f, 1.0f}, {0.5f, 1.0f, 0.3f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {9000.0f, 10000.0f});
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
        core::SceneInterfacePtr _scene;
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
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.5f, 0.0f, 0.5f}), (255 + meshOnly[0]) / 2, meshOnly[1] / 2, meshOnly[2] / 2));     // red over lit gbuffer mesh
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
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.75f, 2.0f, 0.0f}), background));     // gap between LINES segments
            EXPECT_TRUE(pixelNear(api, frame, {1.0f, 2.0f, 0.0f}, GREEN));                      // first LINESTRIP segment
            EXPECT_TRUE(pixelNear(api, frame, {1.5f, 1.5f, 0.0f}, GREEN));                      // second LINESTRIP segment
            EXPECT_TRUE(pixelNear(api, frame, {2.0f, 1.0f, 0.0f}, GREEN));                      // third LINESTRIP segment
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {1.0f, 1.5f, 0.0f}), background));       // LINESTRIP isn't filled
            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, -1.0f, 0.0f}, BLUE));                     // first point
            EXPECT_TRUE(pixelNear(api, frame, {0.0f, -1.0f, 0.0f}, BLUE));                      // second point
            EXPECT_TRUE(pixelNear(api, frame, {2.0f, -1.0f, 0.0f}, BLUE));                      // third point
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {-1.0f, -1.0f, 0.0f}), background));     // between points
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

            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, 0.5f, 0.0f}, background, false));         // LINESTRIP first segment
            EXPECT_TRUE(pixelNear(api, frame, {-2.0f, 1.5f, 0.0f}, background, false));         // LINESTRIP second segment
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
    void registerSceneObjectsTests(TestRunner &runner) {
        REGISTER_UNIT_TEST(scene_voxel_mesh_frames_test);
        REGISTER_PIXEL_TEST("scene_objects_tests", scene_custom_mesh_depth_test);
        REGISTER_PIXEL_TEST("scene_objects_tests", scene_custom_mesh_blending_test);
        REGISTER_PIXEL_TEST("scene_objects_tests", scene_custom_mesh_topology_test);
        REGISTER_PIXEL_TEST("scene_objects_tests", scene_custom_mesh_geometry_reset_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_line_square_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_custom_mesh_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_textured_custom_mesh_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_custom_mesh_indexed_geometry_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_voxel_mesh_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_voxel_mesh_scale_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_voxel_mesh_set_frame_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_voxel_mesh_wireframe_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_voxel_mesh_face_mask_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_bounding_shapes_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_bounding_box_drawing_modes_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_mesh_effect_flame_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_arrows_and_line_set_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_line_set_indexing_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_line_set_buckets_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_ground_mesh_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_voxel_vegetation_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_textured_vegetation_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_textured_vegetation_voffset_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_foliage_vegetation_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_objects_runtime_changes_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_set_position_after_transform_test);
        REGISTER_SCREENSHOT_TEST("scene_objects_tests", scene_set_position_resets_transform_test);
    }
}

