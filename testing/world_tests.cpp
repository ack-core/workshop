
#include "runner.h"

namespace test {
    class world_statistics_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<world_statistics_test>();
        }
        void init(const API &api) override {
            std::vector<std::uint8_t> data = {'P', 'R', 'E', 'F', 'A', 'B', 'S', '!', 1, 0, 0, 0};
            for (const std::string str : {PREFAB, "root { type : integer = 10 resourcePath : string = \"resource_provider_tests/resource_provider_voxel_mesh_loading_test\" }"}) {
                const std::uint32_t size = std::uint32_t(str.length() + 5);
                data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&size), reinterpret_cast<const std::uint8_t *>(&size) + 4);
                data.insert(data.end(), str.begin(), str.end());
                data.push_back(0);
            }
            _provider = resource::ResourceProvider::instance(api.platform, api.rendering);
            _provider->setPrefabsData(data.data(), data.size());
            _world = core::WorldInterface::instance(api.platform, _provider, api.scene, api.raycast, api.simulation);
            _world->update(0.0f);
            _initial = _world->getStatistics();

            _unnamed = _world->createObject(PREFAB);
            _world->createObject(PREFAB, 0xffffffffffffffff, "first");
            _world->createObject(PREFAB, 0xffffffffffffffff, "second");
            _unnamed->loadResources([](core::WorldInterface::Object &) {});
            _world->getObject("first")->loadResources([](core::WorldInterface::Object &) {});
            _world->update(0.0f);
            _created = _world->getStatistics();
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_initial.namedObjectsCount, 0);
            EXPECT_EQ(_initial.unnamedObjectsCount, 0);
            EXPECT_EQ(_initial.loadedObjectsCount, 0);
            EXPECT_EQ(_created.namedObjectsCount, 2);
            EXPECT_EQ(_created.unnamedObjectsCount, 1);
            EXPECT_EQ(_created.loadedObjectsCount, 1);      // 'second' has nothing requested

            _provider->update(0.0f);
            _world->update(0.0f);
            EXPECT_EQ(_world->getStatistics().loadedObjectsCount, 3);

            _world->removeObject("first");
            _world->removeObject("second");
            _unnamed = nullptr;
            _world->update(0.0f);
            EXPECT_EQ(_world->getStatistics().namedObjectsCount, 0);
            EXPECT_EQ(_world->getStatistics().unnamedObjectsCount, 0);
            EXPECT_EQ(_world->getStatistics().loadedObjectsCount, 0);
            return true;
        }

    private:
        static constexpr const char *PREFAB = "prefabs/voxel";

        resource::ResourceProviderPtr _provider;
        core::WorldInterfacePtr _world;
        core::WorldInterface::ObjectPtr _unnamed;
        core::WorldInterface::StatInfo _initial;
        core::WorldInterface::StatInfo _created;
    };
}

namespace test {
    class world_object_mesh_effect_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<world_object_mesh_effect_test>();
        }
        ~world_object_mesh_effect_test() override {
            _plain = nullptr;
            _effected = nullptr;
            _world->update(0.0f);
        }
        void init(const API &api) override {
            const std::string node = "type : integer = 10 resourcePath : string = \"scene_objects_tests/scene_mesh_effect_flame_test_knight\"";
            std::vector<std::uint8_t> data = {'P', 'R', 'E', 'F', 'A', 'B', 'S', '!', 1, 0, 0, 0};
            for (const std::string str : {std::string(PREFAB), "a {" + node + "} b {" + node + " parentIndex : integer = 0 }"}) {
                const std::uint32_t size = std::uint32_t(str.length() + 5);
                data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&size), reinterpret_cast<const std::uint8_t *>(&size) + 4);
                data.insert(data.end(), str.begin(), str.end());
                data.push_back(0);
            }
            api.resourceProvider->setPrefabsData(data.data(), data.size());
            api.scene->setCameraLookAt({0.0f, 20.0f, 40.0f}, {0.0f, 3.0f, 0.0f});
            _effect = api.scene->addMeshEffect(1, R"(
                fndef effect(float4 color, float2 uv, float2 uvCenter, float4 args) -> float4 {
                    return _lerp(color, float4(args.xyz, 1.0), cover(uv));
                }
            )");
            _world = core::WorldInterface::instance(api.platform, api.resourceProvider, api.scene, api.raycast, api.simulation);
            _plain = _world->createObject(PREFAB);
            _plain->setPosition({-12.0f, 0.0f, 0.0f});
            _effected = _world->createObject(PREFAB);
            _effected->setLocalTransform("b", math::transform3f::identity().translated({12.0f, 0.0f, 0.0f}));
            _effected->setMeshEffect(1, {1.0f, 0.0f, 1.0f});
            _world->update(0.0f);
            _plain->loadResources([](core::WorldInterface::Object &) {});
            _effected->loadResources([](core::WorldInterface::Object &) {});
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {0.0f, 3.0f, 0.0f}), 255, 0, 255));       // effected object root node
            EXPECT_TRUE(pixelIs(framePixel(api, frame, {12.0f, 3.0f, 0.0f}), 255, 0, 255));      // effected object child node
            EXPECT_FALSE(pixelIs(framePixel(api, frame, {-12.0f, 3.0f, 0.0f}), 255, 0, 255));    // plain object untouched
            EXPECT_FALSE(pixelIs(framePixel(api, frame, {-6.0f, 3.0f, 0.0f}), 255, 0, 255));     // background between objects
            return true;
        }

    private:
        static constexpr const char *PREFAB = "prefabs/knights";

        static auto framePixel(const API &api, const std::uint8_t *frame, const math::vector3f &position) -> const std::uint8_t * {
            const math::vector2f p = api.scene->getScreenCoordinates(position);
            const std::size_t x = std::size_t(p.x * float(foundation::TESTING_RENDER_WIDTH) / api.platform->getScreenWidth());
            const std::size_t y = std::size_t(p.y * float(foundation::TESTING_RENDER_HEIGHT) / api.platform->getScreenHeight());
            return frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
        }
        static bool pixelIs(const std::uint8_t *p, int r, int g, int b) {
            return std::abs(p[0] - r) <= 8 && std::abs(p[1] - g) <= 8 && std::abs(p[2] - b) <= 8;
        }

        core::SceneInterface::MeshEffectPtr _effect;
        core::WorldInterfacePtr _world;
        core::WorldInterface::ObjectPtr _plain;
        core::WorldInterface::ObjectPtr _effected;
    };
}

namespace test {
    class world_object_collision_body_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<world_object_collision_body_test>();
        }
        void init(const API &api) override {
            std::vector<std::uint8_t> data = {'P', 'R', 'E', 'F', 'A', 'B', 'S', '!', 2, 0, 0, 0};
            for (const std::string str : {
                PLAIN, "root { type : integer = 10 resourcePath : string = \"resource_provider_tests/resource_provider_voxel_mesh_loading_test\" }",
                COLLIDING, "root { type : integer = 31 resourcePath : string = \"world_tests/world_object_collision_body_test_circle\" }"
            }) {
                const std::uint32_t size = std::uint32_t(str.length() + 5);
                data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&size), reinterpret_cast<const std::uint8_t *>(&size) + 4);
                data.insert(data.end(), str.begin(), str.end());
                data.push_back(0);
            }
            _provider = resource::ResourceProvider::instance(api.platform, api.rendering);
            _provider->setPrefabsData(data.data(), data.size());
            _world = core::WorldInterface::instance(api.platform, _provider, api.scene, api.raycast, api.simulation);
            _plain = _world->createObject(PLAIN);
            _colliding = _world->createObject(COLLIDING);
            _initialBodyEmpty = _colliding->getCollisionBody() == nullptr;
            _colliding->loadResources([](core::WorldInterface::Object &) {});
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_initialBodyEmpty);
            EXPECT_TRUE(_colliding->isLoaded());
            EXPECT_TRUE(_plain->getCollisionBody() == nullptr);
            EXPECT_TRUE(_colliding->getCollisionBody() != nullptr);
            EXPECT_EQ_F(_colliding->getCollisionBody()->getRadius(), 0.5f);

            _plain = nullptr;
            _colliding = nullptr;
            _world->update(0.0f);
            return true;
        }

    private:
        static constexpr const char *PLAIN = "prefabs/plain";
        static constexpr const char *COLLIDING = "prefabs/colliding";

        resource::ResourceProviderPtr _provider;
        core::WorldInterfacePtr _world;
        core::WorldInterface::ObjectPtr _plain;
        core::WorldInterface::ObjectPtr _colliding;
        bool _initialBodyEmpty = false;
    };
}

namespace test {
    class world_object_position_and_direction_xz_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<world_object_position_and_direction_xz_test>();
        }
        void init(const API &api) override {
            std::vector<std::uint8_t> data = {'P', 'R', 'E', 'F', 'A', 'B', 'S', '!', 1, 0, 0, 0};
            for (const std::string str : {PREFAB, "root { type : integer = 10 resourcePath : string = \"resource_provider_tests/resource_provider_voxel_mesh_loading_test\" }"}) {
                const std::uint32_t size = std::uint32_t(str.length() + 5);
                data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&size), reinterpret_cast<const std::uint8_t *>(&size) + 4);
                data.insert(data.end(), str.begin(), str.end());
                data.push_back(0);
            }
            _provider = resource::ResourceProvider::instance(api.platform, api.rendering);
            _provider->setPrefabsData(data.data(), data.size());
            _world = core::WorldInterface::instance(api.platform, _provider, api.scene, api.raycast, api.simulation);
            _object = _world->createObject(PREFAB);
        }
        bool testResult(const API &api) override {
            _object->setPositionAndDirectionXZ({1.0f, 2.0f, 3.0f}, {3.0f, 5.0f, -4.0f});
            EXPECT_TRUE(isPlaced(api, _object->getWorldTransform(), {1.0f, 2.0f, 3.0f}, {0.6f, 0.0f, -0.8f}));

            _object->setPositionAndDirectionXZ({-4.0f, 0.0f, 5.0f}, {-2.0f, 0.0f, 0.0f});
            EXPECT_TRUE(isPlaced(api, _object->getWorldTransform(), {-4.0f, 0.0f, 5.0f}, {-1.0f, 0.0f, 0.0f}));

            _object->setPositionAndDirectionXZ({7.0f, 1.0f, -2.0f}, {0.0f, 3.0f, 0.0f});
            EXPECT_TRUE(isPlaced(api, _object->getWorldTransform(), {7.0f, 1.0f, -2.0f}, {-1.0f, 0.0f, 0.0f}));

            _object = nullptr;
            _world->update(0.0f);
            return true;
        }

    private:
        static constexpr const char *PREFAB = "prefabs/plain";

        static bool isPlaced(const API &api, const math::transform3f &trfm, const math::vector3f &position, const math::vector3f &front) {
            const math::vector3f actual = math::vector3f(1.0f, 0.0f, 0.0f).transformed(trfm);
            EXPECT_EQ_F(trfm.m41, position.x);
            EXPECT_EQ_F(trfm.m42, position.y);
            EXPECT_EQ_F(trfm.m43, position.z);
            EXPECT_EQ_F(actual.x, front.x);
            EXPECT_EQ_F(actual.y, front.y);
            EXPECT_EQ_F(actual.z, front.z);
            return true;
        }

        resource::ResourceProviderPtr _provider;
        core::WorldInterfacePtr _world;
        core::WorldInterface::ObjectPtr _object;
    };
}

namespace test {
    class world_object_node_hierarchy_transform_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<world_object_node_hierarchy_transform_test>();
        }
        void init(const API &api) override {
            const std::string node = "type : integer = 30 resourcePath : string = \"none\" ";
            const std::string prefab =
                "a {" + node + "transform : vector4f[4] = 0 0 1 0  0 1 0 0  -1 0 0 0  1 0 0 1 }"
                "b {" + node + "parentIndex : integer = 0 transform : vector4f[4] = 1 0 0 0  0 1 0 0  0 0 1 0  0 0 2 1 }"
                "c {" + node + "parentIndex : integer = 1 }";
            std::vector<std::uint8_t> data = {'P', 'R', 'E', 'F', 'A', 'B', 'S', '!', 1, 0, 0, 0};
            for (const std::string str : {std::string(PREFAB), prefab}) {
                const std::uint32_t size = std::uint32_t(str.length() + 5);
                data.insert(data.end(), reinterpret_cast<const std::uint8_t *>(&size), reinterpret_cast<const std::uint8_t *>(&size) + 4);
                data.insert(data.end(), str.begin(), str.end());
                data.push_back(0);
            }
            _provider = resource::ResourceProvider::instance(api.platform, api.rendering);
            _provider->setPrefabsData(data.data(), data.size());
            _world = core::WorldInterface::instance(api.platform, _provider, api.scene, api.raycast, api.simulation);
            _object = _world->createObject(PREFAB);
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(isAt(_object->getWorldTransform("b"), {-1.0f, 0.0f, 0.0f}));
            EXPECT_TRUE(isAt(_object->getWorldTransform("c"), {-1.0f, 0.0f, 0.0f}));
            EXPECT_TRUE(isAt(_object->getLocalTransform("c"), {0.0f, 0.0f, 0.0f}));
            EXPECT_TRUE(&_object->getWorldTransform() == &_object->getWorldTransform("a"));
            EXPECT_FALSE(_object->isNodeExist("d"));
            EXPECT_TRUE(isAt(_object->getWorldTransform("d"), {0.0f, 0.0f, 0.0f}));

            _object->setPosition({5.0f, 1.0f, 0.0f});
            EXPECT_TRUE(_object->getWorldPosition().distanceTo({5.0f, 1.0f, 0.0f}) < EPS);
            EXPECT_TRUE(isAt(_object->getWorldTransform("b"), {-1.0f, 0.0f, 0.0f}));
            _world->update(0.0f);
            EXPECT_TRUE(isAt(_object->getWorldTransform("b"), {3.0f, 1.0f, 0.0f}));
            EXPECT_TRUE(isAt(_object->getWorldTransform("c"), {3.0f, 1.0f, 0.0f}));

            _object->setLocalTransform("b", math::transform3f::identity().translated({0.0f, 3.0f, 0.0f}));
            EXPECT_TRUE(isAt(_object->getLocalTransform("b"), {0.0f, 3.0f, 0.0f}));
            EXPECT_TRUE(isAt(_object->getWorldTransform("c"), {3.0f, 1.0f, 0.0f}));
            _world->update(0.0f);
            EXPECT_TRUE(isAt(_object->getWorldTransform("c"), {5.0f, 4.0f, 0.0f}));

            _object = nullptr;
            _world->update(0.0f);
            return true;
        }

    private:
        static constexpr const char *PREFAB = "prefabs/hierarchy";
        static constexpr float EPS = 1.0e-5f;

        static bool isAt(const math::transform3f &trfm, const math::vector3f &position) {
            return math::vector3f(trfm.m41, trfm.m42, trfm.m43).distanceTo(position) < EPS;
        }

        resource::ResourceProviderPtr _provider;
        core::WorldInterfacePtr _world;
        core::WorldInterface::ObjectPtr _object;
    };
}

namespace test {
    void registerWorldTests(TestRunner &runner) {
        REGISTER_STEP_TEST(world_statistics_test);
        REGISTER_STEP_TEST(world_object_collision_body_test);
        REGISTER_STEP_TEST(world_object_position_and_direction_xz_test);
        REGISTER_STEP_TEST(world_object_node_hierarchy_transform_test);
        REGISTER_PIXEL_TEST("world_tests", world_object_mesh_effect_test);
    }
}
