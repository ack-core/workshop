
#include "foundation/platform.h"
#include "foundation/rendering.h"
#include "providers/resource_provider.h"
#include "providers/fontatlas_provider.h"
#include "core/scene.h"
#include "core/world.h"
#include "core/raycast.h"
#include "core/simulation.h"
#include "ui/stage.h"
#include "ui/extensions.h"

#if defined(IS_GAME) || defined(IS_EDITOR)
#include "game/state_manager.h"
#elif defined(IS_TESTS)
#include "testing/runner.h"
#endif

foundation::PlatformInterfacePtr platform;
foundation::RenderingInterfacePtr rendering;
resource::ResourceProviderPtr resourceProvider;
resource::FontAtlasProviderPtr fontAtlasProvider;
core::SceneInterfacePtr scene;
core::WorldInterfacePtr world;
core::RaycastInterfacePtr raycast;
core::SimulationInterfacePtr simulation;
ui::StageInterfacePtr stage;

#if defined(IS_GAME) || defined(IS_EDITOR)
game::StateManagerPtr stateManager;

extern "C" void initialize() {
    platform = foundation::PlatformInterface::instance();
    platform->loadFile(resource::PREFAB_BIN, [](std::unique_ptr<std::uint8_t[]>&& prefabsData, std::size_t prefabsSize) {
        rendering = foundation::RenderingInterface::instance(platform);
        resourceProvider = resource::ResourceProvider::instance(platform, rendering);
        resourceProvider->setPrefabsData(prefabsData.get(), prefabsSize);
        fontAtlasProvider = resource::FontAtlasProvider::instance(platform, rendering);
        scene = core::SceneInterface::instance(platform, rendering);
        raycast = core::RaycastInterface::instance(platform, scene);
        simulation = core::SimulationInterface::instance(platform, scene);
        world = core::WorldInterface::instance(platform, resourceProvider, scene, raycast, simulation);
        stage = ui::StageInterface::instance(platform, rendering, resourceProvider, fontAtlasProvider);
        ui::extensions::registerExtensions(*stage);

        stateManager = game::StateManager::instance(platform, resourceProvider, fontAtlasProvider, scene, world, raycast, simulation, stage);
        stateManager->switchToState("default");

        platform->setLoop([](float dtSec) {
            dtSec = std::min(dtSec, 0.035f);
            stateManager->update(dtSec);
            raycast->update(dtSec);
            simulation->update(dtSec);
            world->update(dtSec);

            scene->updateAndDraw(dtSec);
            stage->updateAndDraw(dtSec);
            rendering->presentFrame();

            resourceProvider->update(dtSec);
            fontAtlasProvider->update(dtSec);
        });
    });
}

extern "C" void deinitialize() {
    stateManager = nullptr;
    stage = nullptr;
    world = nullptr;
    simulation = nullptr;
    raycast = nullptr;
    scene = nullptr;
    fontAtlasProvider = nullptr;
    resourceProvider = nullptr;
    rendering = nullptr;
    platform = nullptr;
}

#elif defined(IS_TESTS)
std::unique_ptr<test::TestRunner> testRunner;

extern "C" void initialize() {
    platform = foundation::PlatformInterface::instance();
    rendering = foundation::RenderingInterface::instance(platform);
    resourceProvider = resource::ResourceProvider::instance(platform, rendering);
    scene = core::SceneInterface::instance(platform, rendering);
    raycast = core::RaycastInterface::instance(platform, scene);
    simulation = core::SimulationInterface::instance(platform, scene);
    fontAtlasProvider = resource::FontAtlasProvider::instance(platform, rendering);
    stage = ui::StageInterface::instance(platform, rendering, resourceProvider, fontAtlasProvider);
    ui::extensions::registerExtensions(*stage);

    testRunner = std::make_unique<test::TestRunner>(platform, rendering, resourceProvider, fontAtlasProvider, scene, raycast, simulation, stage);
    test::registerMathTests(*testRunner);
    test::registerUtilTests(*testRunner);
    test::registerShaderTests(*testRunner);
    test::registerPlatformTests(*testRunner);
    test::registerRenderingTests(*testRunner);
    test::registerRenderingObjectsTests(*testRunner);
    test::registerResourceProviderTests(*testRunner);
    test::registerFontAtlasProviderTests(*testRunner);
    test::registerSceneTests(*testRunner);
    test::registerSceneObjectsTests(*testRunner);
    test::registerRaycastTests(*testRunner);
    test::registerSimulationTests(*testRunner);
    test::registerWorldTests(*testRunner);
    test::registerEmitterBakerTests(*testRunner);
    test::registerStageTests(*testRunner);
    test::registerStageObjectsTests(*testRunner);

    platform->setLoop([](float dtSec) {
        testRunner->nextFrame(dtSec);
    });
}

extern "C" void deinitialize() {
    testRunner = nullptr;
    stage = nullptr;
    world = nullptr;
    simulation = nullptr;
    raycast = nullptr;
    scene = nullptr;
    fontAtlasProvider = nullptr;
    resourceProvider = nullptr;
    rendering = nullptr;
    platform = nullptr;
}
#endif



