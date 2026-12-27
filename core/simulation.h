
#pragma once
#include <memory>
#include "foundation/math.h"
#include "foundation/platform.h"
#include "scene.h"

namespace core {
    // Interface provides 2D physics simulation on XZ plane. Simulation keeps bodies alive while user holds their pointers.
    // Every body has a debug visual, drawn if scene lines drawing enabled
    //
    class SimulationInterface {
    public:
        enum class ShapeType {
            CircleXZ = 1,           // dynamic circle, collides with circles, convexes and obstacles
            ObstaclePolygonXZ,      // static closed simple (convex or concave) polygon, pushes circles and convexes out
            ConvexXZ,               // dynamic convex polygon, collides with circles, convexes and obstacles
        };

    public:
        static std::shared_ptr<SimulationInterface> instance(const foundation::PlatformInterfacePtr &platform, const core::SceneInterfacePtr &scene);
        
    public:
        struct Body {
            // Disabled body doesn't move and doesn't collide
            //
            virtual void setEnabled(bool enabled) = 0;

            // Unmovable body stays in place but still pushes others. No effect on obstacles
            //
            virtual void setMovable(bool movable) = 0;

            virtual auto getType() const -> ShapeType = 0;
            virtual auto getRadius() const -> float = 0;
            virtual auto getTransform() const -> const math::transform3f = 0;

            // Teleport body and reset its velocity. Obstacles and convexes take translation and Y-rotation only
            //
            virtual void setTransform(const math::transform3f &trfm) = 0;

            // @return velocity in units per second, derived from the last position change. Zero for obstacles
            //
            virtual auto getVelocity() const -> const math::vector3f = 0;

            // Set velocity in units per second, Y is ignored. No effect on obstacles
            //
            virtual void setVelocity(const math::vector3f &v) = 0;

            // Add extra velocity that fades exponentially, Y is ignored. No effect on obstacles
            // @impulse     - initial velocity in units per second
            // @timeSec     - time to fade down to 1% of the initial value
            //
            virtual void addImpulse(const math::vector3f &impulse, float timeSec) = 0;

            // Set damping of body velocity. Impulses are not affected. Default is 100. No effect on obstacles
            // @percent - how much of velocity is left after 1 second
            //
            virtual void setDamping(float percent) = 0;

            virtual ~Body() = default;
        };
        
        struct Constraint {
            virtual ~Constraint() = default;
        };

        using BodyPtr = std::shared_ptr<Body>;
        using ConstraintPtr = std::shared_ptr<Constraint>;

        struct StatInfo {
            std::size_t circlesXZCount = 0;
            std::size_t convexesXZCount = 0;
            std::size_t obstaclesXZCount = 0;
            std::size_t constraintsCount = 0;
            std::size_t collisionChecksCount = 0;
        };

    public:
        // Create body. Body starts with identity transform, enabled and with zero velocity
        // @desc - body description:
        //         type   : integer, ShapeType value
        // 
        //         CircleXZ:
        //           radius : number, default 1.0
        //           mass   : number, default 0.0. Defines share of collision response between circles.
        //                    Mass < 1.0 means infinite mass: the circle is not pushed by finite-mass circles.
        //                    Two infinite-mass circles push each other equally
        // 
        //         ConvexXZ:
        //           points : vector3f, repeated, convex polygon vertices in local space (Y is ignored), +X is the base direction
        //           center : vector3f, default {0, 0, 0}, center of mass in local space. Transform position is the center of mass
        //           mass   : number, default 0.0, same as for CircleXZ
        //           Convex rotates around its center of mass only by collisions or setTransform
        // 
        //         ObstaclePolygonXZ:
        //           points : vector3f, repeated, polygon vertices in local space (Y is ignored), any winding.
        //                    Polygon can be concave but must be simple (no self-intersections)
        //
        // @return nullptr if type is unknown
        //
        virtual auto addBody(const util::Description &desc) -> BodyPtr = 0;

        // Create rigid constraint keeping two circles at fixed XZ distance. Constraint lives while user holds its pointer
        // @return nullptr if bodies are not two different circles
        //
        virtual auto addCircleCircleConstraintXZ(const BodyPtr &a, const BodyPtr &b, float distance) -> ConstraintPtr = 0;

        // Create rigid constraint keeping circle at fixed XZ distance from convex vertex. Constraint lives while user holds its pointer
        // Constrained circle and convex don't collide with each other
        // @return nullptr if bodies are not a circle and a convex or vertex index is out of range
        //
        virtual auto addCircleConvexConstraintXZ(const BodyPtr &circleBody, const BodyPtr &convexBody, std::size_t convexVertexIndex, float distance) -> ConstraintPtr = 0;

        // Set global gravity applied to enabled movable bodies regardless of mass. Default is {0, 0, 0}
        // @gravity - direction of gravity, length is velocity gained per second. Y is ignored by XZ bodies
        //
        virtual void setGravity(const math::vector3f &gravity) = 0;

        // Set size of the smallest space cell used to find colliding circles. Default is 1.0. Existing bodies are kept
        // @size - size in units, best value is close to the typical circle diameter
        //
        virtual void setSpaceCellSize(float size) = 0;

        // Move bodies and resolve collisions
        //
        virtual void update(float dtSec) = 0;

        // Returns counters usable in statistics and testing. Counters are refreshed by update
        //
        virtual auto getStatistics() const -> const StatInfo & = 0;

    public:
        virtual ~SimulationInterface() = default;
    };
    
    using SimulationInterfacePtr = std::shared_ptr<SimulationInterface>;
}

