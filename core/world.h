
#pragma once
#include "foundation/util.h"
#include "foundation/math.h"
#include "foundation/platform.h"
#include "providers/resource_provider.h"
#include "core/scene.h"
#include "raycast.h"
#include "simulation.h"

#include <memory>
#include <forward_list>

namespace core {
    class WorldInterface {
    public:
        enum class NodeType : std::size_t {
            PREFAB    = 0,
            ANIMATION = 1,
            VOXEL     = 10, //
            LOWPOLY   = 11,
            GROUND    = 12, //
            PARTICLES = 20, // TODO: angle, transparency rendering
            TRAILS    = 21,
            LIGHT     = 22,
            DECALS    = 23,
            IMPOSTERS = 24,
            RAYCAST   = 30, // TODO: extended moving tool
            COLLISION = 31, // TODO: space-tree
            HELPER    = 32, 
            SOUND     = 40,
            HAPTIC    = 41,
            _count
        };

        struct StatInfo {
            std::size_t namedObjectsCount = 0;
            std::size_t unnamedObjectsCount = 0;
            std::size_t loadedObjectsCount = 0;
        };

    public:
        static std::shared_ptr<WorldInterface> instance(
            const foundation::PlatformInterfacePtr &platform,
            const resource::ResourceProviderPtr &resources,
            const core::SceneInterfacePtr &scene,
            const core::RaycastInterfacePtr &raycast,
            const core::SimulationInterfacePtr &simulation
        );
        
    public:
        struct Object;
        using ObjectPtr = std::shared_ptr<Object>;
        
        struct Object {
            virtual auto getId() const -> std::uint64_t = 0;
            virtual auto getTypeMask() const -> std::uint64_t = 0;
            virtual bool isLoaded() const = 0;
            virtual bool isNodeExist(const char *nodeName) const = 0;
            
            virtual void loadResources(util::callback<void(core::WorldInterface::Object &)> &&completion) = 0;
            virtual void unloadResources() = 0;
            virtual void setEnabled(bool enabled) = 0;
            virtual void setEnabled(const char *nodeName, bool enabled) = 0;
            virtual void setResourcePath(const char *nodeName, const char *path) = 0;
            virtual void setRaycastMask(const char *nodeName, std::uint64_t mask) = 0;
            virtual void setMeshEffect(const std::optional<std::uint8_t> &id, const math::vector3f &args = {0.0f, 0.0f, 0.0f}) = 0;

            virtual void setPosition(const math::vector3f &pos) = 0;
            virtual void setTransform(const math::transform3f &trfm) = 0;
            virtual void setPositionAndDirectionXZ(const math::vector3f &position, const math::vector3f &direction) = 0;
            virtual void setLocalTransform(const char *nodeName, const math::transform3f &trfm) = 0;
            virtual auto getLocalTransform(const char *nodeName) const -> const math::transform3f & = 0;
            virtual auto getWorldTransform(const char *nodeName) const -> const math::transform3f & = 0;
            virtual auto getWorldTransform() const -> const math::transform3f & = 0;
            virtual auto getWorldPosition() const -> const math::vector3f = 0;
            virtual void setVelocity(const math::vector3f &v) = 0;
            virtual auto getVelocity() const -> const math::vector3f = 0;
            virtual void setAnimationScale(float scale) = 0;
            virtual void setImmovable(bool immovable) = 0;
            virtual auto getCollisionBody() const -> const core::SimulationInterface::BodyPtr & = 0;
            
            // Play animation
            // @name - name of the animation node
            //     or name of the mesh animation concatenated with the node name: 'root.voxel.mesh:animationName'
            //     or name of the particles node
            //
            // @completion    - callback is called when animation ends or instantly if animation wasn't found.
            // callback is called at the end of every cycle of looped particles or looped animations
            //
            virtual void play(const char *name, bool looped, util::callback<void(WorldInterface::Object &)> &&completion = {}) = 0;
            
            virtual ~Object() = default;
        };
        
    public:
        virtual auto getObject(const char *name) -> ObjectPtr = 0;

        // Create game object
        // @prefabPath - name of the prefab
        // @typeMask   - game specific type. Used as mask in raycast.
        // @name       - object's name. Named objects stay in the world even if no pointers in the game code keep them.
        //
        virtual auto createObject(const char *prefabPath, std::uint64_t typeMask = 0xffffffffffffffff, const char *name = nullptr) -> ObjectPtr = 0;
        virtual void removeObject(const char *name) = 0;
        virtual void update(float dtSec) = 0;

        // Returns counters usable in statistics and testing. Counters are refreshed by update
        //
        virtual auto getStatistics() const -> const StatInfo & = 0;

    public:
        virtual ~WorldInterface() = default;
    };
    
    using WorldInterfacePtr = std::shared_ptr<WorldInterface>;
}

