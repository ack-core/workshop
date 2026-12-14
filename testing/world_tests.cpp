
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
    void registerWorldTests(TestRunner &runner) {
        REGISTER_STEP_TEST(world_statistics_test);
    }
}
