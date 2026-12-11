
#include "runner.h"

namespace {
    core::SimulationInterface::BodyPtr addTestCircle(const test::API &api, const math::vector3f &position, const math::vector3f &velocity, float mass = 1.0f, float radius = 0.5f) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::CircleXZ));
        desc.setNumber("mass", mass);
        desc.setNumber("radius", radius);

        core::SimulationInterface::BodyPtr body = api.simulation->addBody(desc);
        body->setTransform(math::transform3f::identity().translated(position));
        body->setVelocity(velocity);
        return body;
    }

    core::SimulationInterface::BodyPtr addTestQuad(const test::API &api, const math::vector3f &position, float angle = 0.0f, float mass = 1.0f) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::QuadXZ));
        desc.setNumber("mass", mass);
        desc.setNumber("halfWidth", 0.5);
        desc.setNumber("halfLength", 1.0);

        core::SimulationInterface::BodyPtr body = api.simulation->addBody(desc);
        body->setTransform(math::transform3f({0, 1, 0}, angle).translated(position));
        return body;
    }

    core::SimulationInterface::BodyPtr addSizedQuad(const test::API &api, const math::vector3f &position, float angle) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::QuadXZ));
        desc.setNumber("halfWidth", 2.0);
        desc.setNumber("halfLength", 0.25);

        core::SimulationInterface::BodyPtr body = api.simulation->addBody(desc);
        body->setTransform(math::transform3f({0, 1, 0}, angle).translated(position));
        return body;
    }

    core::SimulationInterface::BodyPtr addTestConvex(const test::API &api, const math::vector3f &position, float angle = 0.0f, const math::vector3f &center = {0, 0, 0}, float mass = 1.0f) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::ConvexXZ));
        desc.setNumber("mass", mass);
        desc.setVector3f("center", center);
        desc.setVector3f("points", math::vector3f(-1.0f, 0.0f, -0.5f), false);
        desc.setVector3f("points", math::vector3f(1.0f, 0.0f, -0.5f), false);
        desc.setVector3f("points", math::vector3f(1.0f, 0.0f, 0.5f), false);
        desc.setVector3f("points", math::vector3f(-1.0f, 0.0f, 0.5f), false);

        core::SimulationInterface::BodyPtr body = api.simulation->addBody(desc);
        body->setTransform(math::transform3f({0, 1, 0}, angle).translated(position));
        return body;
    }

    core::SimulationInterface::BodyPtr addTestWall(const test::API &api) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::ObstaclePolygonXZ));
        desc.setVector3f("points", math::vector3f(2.0f, 0.0f, -10.0f), false);
        desc.setVector3f("points", math::vector3f(2.0f, 0.0f, 10.0f), false);
        desc.setVector3f("points", math::vector3f(4.0f, 0.0f, 10.0f), false);
        desc.setVector3f("points", math::vector3f(4.0f, 0.0f, -10.0f), false);
        return api.simulation->addBody(desc);
    }
}

namespace test {
    bool simulationCircleMovesByVelocity(const API &api) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::CircleXZ));
        desc.setNumber("mass", 1.0);
        desc.setNumber("radius", 0.5);

        core::SimulationInterface::BodyPtr body = api.simulation->addBody(desc);
        EXPECT_TRUE(body != nullptr);

        body->setVelocity({1, 0, 0});
        api.simulation->update(0.033f);

        const math::vector3f position = body->getTransform().v3.xyz;
        EXPECT_EQ_F(position.x, 0.033f);
        EXPECT_EQ_F(position.y, 0.0f);
        EXPECT_EQ_F(position.z, 0.0f);
        return true;
    }

    bool simulationCircleObstacleStopAndSlide(const API &api) {
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr stopping = addTestCircle(api, {0, 0, 0}, {1, 0, 0});
        core::SimulationInterface::BodyPtr sliding = addTestCircle(api, {0, 0, -5}, {1, 0, 1});
        EXPECT_TRUE(wall != nullptr);

        for (int i = 0; i < 30; i++) {
            api.simulation->update(0.1f);
            EXPECT_LT(stopping->getTransform().v3.x, 1.5f + 1.0e-4f);
            EXPECT_LT(sliding->getTransform().v3.x, 1.5f + 1.0e-4f);
        }

        const math::vector3f stopPos = stopping->getTransform().v3.xyz;
        const math::vector3f slidePos = sliding->getTransform().v3.xyz;
        EXPECT_LT(std::fabs(stopPos.x - 1.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(stopPos.z), 1.0e-4f);
        EXPECT_LT(std::fabs(slidePos.x - 1.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(slidePos.z + 2.0f), 1.0e-4f);
        return true;
    }

    bool simulationCircleObstacleInactiveBodies(const API &api) {
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr disabled = addTestCircle(api, {1.8f, 0, 0}, {1, 0, 0});
        core::SimulationInterface::BodyPtr fixed = addTestCircle(api, {1.8f, 0, 3}, {1, 0, 0});
        disabled->setEnabled(false);
        fixed->setMovable(false);

        for (int i = 0; i < 5; i++) {
            api.simulation->update(0.1f);
        }

        const math::vector3f disabledPos = disabled->getTransform().v3.xyz;
        const math::vector3f fixedPos = fixed->getTransform().v3.xyz;
        EXPECT_EQ_F(disabledPos.x, 1.8f);
        EXPECT_EQ_F(disabledPos.z, 0.0f);
        EXPECT_EQ_F(fixedPos.x, 1.8f);
        EXPECT_EQ_F(fixedPos.z, 3.0f);
        return true;
    }

    bool simulationCircleImpulseFades(const API &api) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::CircleXZ));
        desc.setNumber("mass", 1.0);
        desc.setNumber("radius", 0.5);

        core::SimulationInterface::BodyPtr body = api.simulation->addBody(desc);
        EXPECT_TRUE(body != nullptr);

        body->addImpulse({1, 0, 0}, 1.0f);
        api.simulation->update(0.1f);
        const float step1 = body->getTransform().v3.x;
        EXPECT_EQ_F(step1, 0.1f);
        EXPECT_EQ_F(body->getVelocity().x, 0.0f);

        api.simulation->update(0.1f);
        const float step2 = body->getTransform().v3.x - step1;
        EXPECT_TRUE(step2 > 0.0f && step2 < step1);

        body->setVelocity({0, 0, 0});
        api.simulation->update(0.1f);
        const float step3 = body->getTransform().v3.x - step1 - step2;
        EXPECT_TRUE(step3 > 0.0f && step3 < step2);
        return true;
    }

    bool simulationCircleImpulseFadeRate(const API &api) {
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr moving = addTestCircle(api, {0, 0, 10}, {1, 0, 0});
        pushed->addImpulse({2, 0, 0}, 1.0f);
        moving->addImpulse({2, 0, 0}, 1.0f);

        const float pushedSteps[] = {1.0f, 0.1f, 0.01f};
        const float movingSteps[] = {1.5f, 0.6f, 0.51f};
        for (int i = 0; i < 3; i++) {
            const float pushedX = pushed->getTransform().v3.x;
            const float movingX = moving->getTransform().v3.x;
            api.simulation->update(0.5f);
            EXPECT_EQ_F(pushed->getTransform().v3.x - pushedX, pushedSteps[i]);
            EXPECT_EQ_F(moving->getTransform().v3.x - movingX, movingSteps[i]);
            EXPECT_EQ_F(pushed->getVelocity().x, 0.0f);
            EXPECT_EQ_F(moving->getVelocity().x, 1.0f);
        }
        return true;
    }

    bool simulationCircleImpulseAccumulation(const API &api) {
        core::SimulationInterface::BodyPtr summed = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr instant = addTestCircle(api, {0, 0, 10}, {0, 0, 0});
        core::SimulationInterface::BodyPtr disabled = addTestCircle(api, {0, 0, 20}, {0, 0, 0});
        core::SimulationInterface::BodyPtr fixed = addTestCircle(api, {0, 0, 30}, {0, 0, 0});
        summed->addImpulse({1, 0, 0}, 1.0f);
        summed->addImpulse({0, 0, 1}, 0.5f);
        instant->addImpulse({1, 0, 0}, 0.0f);
        disabled->addImpulse({1, 0, 0}, 1.0f);
        disabled->setEnabled(false);
        fixed->addImpulse({1, 0, 0}, 1.0f);
        fixed->setMovable(false);

        api.simulation->update(0.25f);
        EXPECT_EQ_F(summed->getTransform().v3.x, 0.25f);
        EXPECT_EQ_F(summed->getTransform().v3.z, 0.25f);
        EXPECT_EQ_F(instant->getTransform().v3.x, 0.25f);

        api.simulation->update(0.25f);
        EXPECT_EQ_F(summed->getTransform().v3.x, 0.275f);
        EXPECT_EQ_F(summed->getTransform().v3.z, 0.275f);
        EXPECT_EQ_F(instant->getTransform().v3.x, 0.25f);
        EXPECT_EQ_F(disabled->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(fixed->getTransform().v3.x, 0.0f);

        disabled->setEnabled(true);
        api.simulation->update(0.25f);
        EXPECT_EQ_F(disabled->getTransform().v3.x, 0.25f);
        EXPECT_EQ_F(fixed->getTransform().v3.x, 0.0f);
        return true;
    }

    bool simulationCircleGravity(const API &api) {
        core::SimulationInterface::BodyPtr falling = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr disabled = addTestCircle(api, {5, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr fixed = addTestCircle(api, {-5, 0, 0}, {0, 0, 0});
        disabled->setEnabled(false);
        fixed->setMovable(false);

        api.simulation->setGravity({0, -5, 2});
        api.simulation->update(0.1f);
        EXPECT_EQ_F(falling->getTransform().v3.z, 0.02f);
        api.simulation->update(0.1f);
        api.simulation->setGravity({0, 0, 0});

        const math::vector3f position = falling->getTransform().v3.xyz;
        EXPECT_EQ_F(position.x, 0.0f);
        EXPECT_EQ_F(position.y, 0.0f);
        EXPECT_EQ_F(position.z, 0.06f);
        EXPECT_EQ_F(falling->getVelocity().z, 0.4f);
        EXPECT_EQ_F(disabled->getTransform().v3.z, 0.0f);
        EXPECT_EQ_F(fixed->getTransform().v3.z, 0.0f);
        return true;
    }

    bool simulationCircleGravityParabola(const API &api) {
        core::SimulationInterface::BodyPtr body = addTestCircle(api, {0, 0, 0}, {10, 0, -10});
        api.simulation->setGravity({0, 0, 10});

        const float expectedZ[] = {-2.5f, -2.5f, 0.0f, 5.0f};
        for (int i = 0; i < 4; i++) {
            api.simulation->update(0.5f);
            EXPECT_EQ_F(body->getTransform().v3.x, 5.0f * float(i + 1));
            EXPECT_EQ_F(body->getTransform().v3.z, expectedZ[i]);
        }

        api.simulation->setGravity({0, 0, 0});
        return true;
    }

    bool simulationCircleDamping(const API &api) {
        core::SimulationInterface::BodyPtr damped = addTestCircle(api, {0, 0, 0}, {10, 0, 0});
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0, 0, 10}, {0, 0, 0});
        pushed->addImpulse({1, 0, 0}, 1.0f);

        api.simulation->setDamping(50.0f);
        api.simulation->update(0.1f);
        api.simulation->setDamping(100.0f);

        EXPECT_EQ_F(damped->getTransform().v3.x, 0.933033f);
        EXPECT_EQ_F(damped->getVelocity().x, 9.33033f);
        EXPECT_EQ_F(pushed->getTransform().v3.x, 0.1f);
        return true;
    }

    bool simulationCirclesCollision(const API &api) {
        core::SimulationInterface::BodyPtr movableA = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr movableB = addTestCircle(api, {0.6f, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr fixed = addTestCircle(api, {0, 0, 10}, {0, 0, 0});
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0.6f, 0, 10}, {0, 0, 0});
        core::SimulationInterface::BodyPtr disabled = addTestCircle(api, {0, 0, 20}, {0, 0, 0});
        core::SimulationInterface::BodyPtr untouched = addTestCircle(api, {0.6f, 0, 20}, {0, 0, 0});
        fixed->setMovable(false);
        disabled->setEnabled(false);

        api.simulation->update(0.1f);

        EXPECT_EQ_F(movableA->getTransform().v3.x, -0.2f);
        EXPECT_EQ_F(movableB->getTransform().v3.x, 0.8f);
        EXPECT_EQ_F(fixed->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(pushed->getTransform().v3.x, 1.0f);
        EXPECT_EQ_F(disabled->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(untouched->getTransform().v3.x, 0.6f);
        return true;
    }

    bool simulationCirclesMassResponse(const API &api) {
        core::SimulationInterface::BodyPtr light = addTestCircle(api, {0, 0, 0}, {0, 0, 0}, 1.0f);
        core::SimulationInterface::BodyPtr heavy = addTestCircle(api, {0.6f, 0, 0}, {0, 0, 0}, 3.0f);
        core::SimulationInterface::BodyPtr infinite = addTestCircle(api, {0, 0, 10}, {0, 0, 0}, 0.5f);
        core::SimulationInterface::BodyPtr finite = addTestCircle(api, {0.6f, 0, 10}, {0, 0, 0}, 100.0f);
        core::SimulationInterface::BodyPtr infiniteA = addTestCircle(api, {0, 0, 20}, {0, 0, 0}, 0.0f);
        core::SimulationInterface::BodyPtr infiniteB = addTestCircle(api, {0.6f, 0, 20}, {0, 0, 0}, 0.9f);

        api.simulation->update(0.1f);

        EXPECT_EQ_F(light->getTransform().v3.x, -0.3f);
        EXPECT_EQ_F(heavy->getTransform().v3.x, 0.7f);
        EXPECT_EQ_F(infinite->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(finite->getTransform().v3.x, 1.0f);
        EXPECT_EQ_F(infiniteA->getTransform().v3.x, -0.2f);
        EXPECT_EQ_F(infiniteB->getTransform().v3.x, 0.8f);
        return true;
    }

    bool simulationCirclesDistanceConstraint(const API &api) {
        api.platform->setSuppressOutput(false, true);
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0, 0, 0}, {1, 0, 0});
        core::SimulationInterface::BodyPtr follower = addTestCircle(api, {2, 0, 0}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addConstraint(pushed, follower, 2.0f);
        EXPECT_TRUE(constraint != nullptr);
        EXPECT_TRUE(api.simulation->addConstraint(pushed, pushed, 2.0f) == nullptr);

        for (int i = 0; i < 10; i++) {
            api.simulation->update(0.1f);
            const math::vector3f d = follower->getTransform().v3.xyz - pushed->getTransform().v3.xyz;
            EXPECT_LT(std::fabs(d.xz.length() - 2.0f), 1.0e-4f);
        }

        EXPECT_TRUE(follower->getTransform().v3.x > 2.0f);
        return true;
    }

    bool simulationCircleObstacleDistanceConstraint(const API &api) {
        api.platform->setSuppressOutput(false, true);
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {-2, 0, 0}, {0, 0, 1});
        wall->setTransform(math::transform3f::identity());
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addConstraint(wall, circle, 2.0f);
        EXPECT_TRUE(constraint != nullptr);
        EXPECT_TRUE(api.simulation->addConstraint(wall, addTestWall(api), 2.0f) == nullptr);

        for (int i = 0; i < 10; i++) {
            api.simulation->update(0.1f);
            EXPECT_LT(std::fabs(circle->getTransform().v3.xz.length() - 2.0f), 1.0e-4f);
        }

        EXPECT_TRUE(circle->getTransform().v3.z > 0.0f);
        return true;
    }

    bool simulationBodyProperties(const API &api) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::CircleXZ));
        core::SimulationInterface::BodyPtr defaultCircle = api.simulation->addBody(desc);
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {0, 0, 0}, {2, 3, -1});
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        EXPECT_EQ_F(defaultCircle->getRadius(), 1.0f);
        EXPECT_EQ_F(circle->getRadius(), 0.5f);

        EXPECT_EQ_F(circle->getVelocity().x, 2.0f);
        EXPECT_EQ_F(circle->getVelocity().y, 0.0f);
        EXPECT_EQ_F(circle->getVelocity().z, -1.0f);

        defaultCircle->setEnabled(false);
        api.simulation->update(0.5f);
        EXPECT_EQ_F(circle->getVelocity().x, 2.0f);
        EXPECT_EQ_F(circle->getVelocity().y, 0.0f);
        EXPECT_EQ_F(circle->getVelocity().z, -1.0f);

        wall->setVelocity({1, 0, 1});
        EXPECT_EQ_F(wall->getVelocity().x, 0.0f);
        EXPECT_EQ_F(wall->getVelocity().y, 0.0f);
        EXPECT_EQ_F(wall->getVelocity().z, 0.0f);
        return true;
    }

    bool simulationObstacleTransform(const API &api) {
        api.platform->setSuppressOutput(false, true);
        core::SimulationInterface::BodyPtr moved = addTestWall(api);
        core::SimulationInterface::BodyPtr tiltedX = addTestWall(api);
        core::SimulationInterface::BodyPtr tiltedZ = addTestWall(api);
        moved->setTransform(math::transform3f({0, 1, 0}, 1.5707963f).translated({0, 0, 1}));
        tiltedX->setTransform(math::transform3f({1, 0, 0}, 0.7853982f).translated({0, 0, 20}));
        tiltedZ->setTransform(math::transform3f({0, 0, 1}, 0.7853982f).translated({0, 0, 40}));

        core::SimulationInterface::BodyPtr blocked = addTestCircle(api, {0, 0, 0}, {0, 0, 1});
        core::SimulationInterface::BodyPtr passing = addTestCircle(api, {0, 0, -5}, {1, 0, 0});
        core::SimulationInterface::BodyPtr stoppedX = addTestCircle(api, {0, 0, 20}, {1, 0, 0});
        core::SimulationInterface::BodyPtr stoppedZ = addTestCircle(api, {0, 0, 40}, {1, 0, 0});

        for (int i = 0; i < 30; i++) {
            api.simulation->update(0.1f);
        }

        EXPECT_LT(std::fabs(blocked->getTransform().v3.z - 2.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(passing->getTransform().v3.x - 3.0f), 1.0e-4f);
        EXPECT_LT(std::fabs(stoppedX->getTransform().v3.x - 1.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(stoppedZ->getTransform().v3.x - 1.5f), 1.0e-4f);

        util::Description desc;
        desc.setInteger("type", 100);
        EXPECT_TRUE(api.simulation->addBody(desc) == nullptr);
        return true;
    }

    bool simulationPolygonObstacleEdges(const API &api) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::ObstaclePolygonXZ));
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f), false);
        desc.setVector3f("points", math::vector3f(4.0f, 0.0f, 0.0f), false);
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 4.0f), false);
        core::SimulationInterface::BodyPtr triangle = api.simulation->addBody(desc);
        triangle->setTransform(math::transform3f({0, 1, 0}, 1.5707963f));

        core::SimulationInterface::BodyPtr sliding = addTestCircle(api, {-4, 0, 2}, {1, 0, 0});
        core::SimulationInterface::BodyPtr cornered = addTestCircle(api, {0.3f, 0, 4.6f}, {0, 0, -1});
        const float halfSqrt2 = 0.7071068f;

        api.simulation->update(0.3f);
        EXPECT_LT(std::fabs(cornered->getTransform().v3.x - 0.5f * halfSqrt2), 1.0e-4f);
        EXPECT_LT(std::fabs(cornered->getTransform().v3.z - 4.0f - 0.5f * halfSqrt2), 1.0e-4f);

        for (int i = 0; i < 9; i++) {
            api.simulation->update(0.3f);
            const math::vector3f pos = sliding->getTransform().v3.xyz;
            EXPECT_LT(0.5f - 1.0e-4f, (pos.z - pos.x - 4.0f) * halfSqrt2);
        }

        EXPECT_LT(std::fabs(sliding->getTransform().v3.x + 1.5f + 0.5f * halfSqrt2), 1.0e-4f);
        EXPECT_LT(std::fabs(sliding->getTransform().v3.z - 2.5f - 0.5f * halfSqrt2), 1.0e-4f);
        EXPECT_LT(std::fabs(sliding->getVelocity().x - 0.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(sliding->getVelocity().z - 0.5f), 1.0e-4f);
        return true;
    }

    bool simulationBodyInitialState(const API &api) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::CircleXZ));
        core::SimulationInterface::BodyPtr circle = api.simulation->addBody(desc);
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        const math::transform3f identity = math::transform3f::identity();

        for (int i = 0; i < 16; i++) {
            EXPECT_EQ_F(circle->getTransform().block.data[i], identity.block.data[i]);
            EXPECT_EQ_F(wall->getTransform().block.data[i], identity.block.data[i]);
        }

        EXPECT_EQ_F(circle->getVelocity().length(), 0.0f);
        circle->setVelocity({1, 0, 1});
        circle->setTransform(identity.translated({0, 0, 50}));
        EXPECT_EQ_F(circle->getVelocity().length(), 0.0f);
        return true;
    }

    bool simulationReleasedConstraintAndBody(const API &api) {
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0, 0, 60}, {1, 0, 0});
        core::SimulationInterface::BodyPtr follower = addTestCircle(api, {-2, 0, 60}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addConstraint(pushed, follower, 2.0f);
        core::SimulationInterface::BodyPtr staying = addTestCircle(api, {0, 0, 70}, {0, 0, 0});
        core::SimulationInterface::BodyPtr released = addTestCircle(api, {0.6f, 0, 70}, {0, 0, 0});

        constraint = nullptr;
        released = nullptr;
        api.simulation->update(1.0f);

        EXPECT_EQ_F(pushed->getTransform().v3.x, 1.0f);
        EXPECT_EQ_F(follower->getTransform().v3.x, -2.0f);
        EXPECT_EQ_F(staying->getTransform().v3.x, 0.0f);
        return true;
    }

    bool simulationStatistics(const API &api) {
        api.simulation->update(0.0f);
        const core::SimulationInterface::StatInfo before = api.simulation->getStatistics();
        {
            core::SimulationInterface::BodyPtr wall = addTestWall(api);
            core::SimulationInterface::BodyPtr circle0 = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
            core::SimulationInterface::BodyPtr circle1 = addTestCircle(api, {-2, 0, 0}, {0, 0, 0});
            core::SimulationInterface::ConstraintPtr constraint = api.simulation->addConstraint(circle0, circle1, 2.0f);
            api.simulation->update(0.0f);

            const core::SimulationInterface::StatInfo stats = api.simulation->getStatistics();
            EXPECT_EQ(stats.circlesXZCount, before.circlesXZCount + 2);
            EXPECT_EQ(stats.obstaclesXZCount, before.obstaclesXZCount + 1);
            EXPECT_EQ(stats.constraintsCount, before.constraintsCount + 1);
        }
        api.simulation->update(0.0f);

        const core::SimulationInterface::StatInfo after = api.simulation->getStatistics();
        EXPECT_EQ(after.circlesXZCount, before.circlesXZCount);
        EXPECT_EQ(after.obstaclesXZCount, before.obstaclesXZCount);
        EXPECT_EQ(after.constraintsCount, before.constraintsCount);
        return true;
    }

    bool simulationStatisticsCollisionChecks(const API &api) {
        api.simulation->update(0.0f);
        EXPECT_EQ(api.simulation->getStatistics().collisionChecksCount, 0);

        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr circle0 = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr circle1 = addTestCircle(api, {0.6f, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr disabledCircle = addTestCircle(api, {-0.6f, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr quad = addTestQuad(api, {0, 0, -5});
        core::SimulationInterface::BodyPtr disabledQuad = addTestQuad(api, {0, 0, -5.5f});
        disabledCircle->setEnabled(false);
        disabledQuad->setEnabled(false);
        api.simulation->update(0.0f);

        EXPECT_EQ(api.simulation->getStatistics().collisionChecksCount, 6);
        return true;
    }

    bool simulationVelocityYIgnored(const API &api) {
        core::SimulationInterface::BodyPtr moving = addTestCircle(api, {-10, 1, 0}, {1, 5, 1});
        core::SimulationInterface::BodyPtr movingRef = addTestCircle(api, {-10, 1, 10}, {1, 0, 1});
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {-10, 1, 20}, {0, 0, 0});
        core::SimulationInterface::BodyPtr pushedRef = addTestCircle(api, {-10, 1, 30}, {0, 0, 0});
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        pushed->addImpulse({1, 5, 0}, 1.0f);
        pushedRef->addImpulse({1, 0, 0}, 1.0f);
        wall->setVelocity({1, 5, 1});
        wall->addImpulse({1, 5, 1}, 1.0f);

        for (int i = 0; i < 3; i++) {
            api.simulation->update(0.1f);
            EXPECT_EQ_F(moving->getTransform().v3.y, 1.0f);
            EXPECT_EQ_F(pushed->getTransform().v3.y, 1.0f);
            EXPECT_EQ_F(moving->getVelocity().y, 0.0f);
            EXPECT_EQ_F(pushed->getVelocity().y, 0.0f);
            EXPECT_EQ_F(moving->getTransform().v3.x, movingRef->getTransform().v3.x);
            EXPECT_EQ_F(moving->getTransform().v3.z, movingRef->getTransform().v3.z - 10.0f);
            EXPECT_EQ_F(pushed->getTransform().v3.x, pushedRef->getTransform().v3.x);
            EXPECT_EQ_F(pushed->getTransform().v3.z, pushedRef->getTransform().v3.z - 10.0f);
        }

        const math::transform3f identity = math::transform3f::identity();
        for (int i = 0; i < 16; i++) {
            EXPECT_EQ_F(wall->getTransform().block.data[i], identity.block.data[i]);
        }
        EXPECT_EQ_F(wall->getVelocity().length(), 0.0f);
        return true;
    }

    bool simulationDisabledObstacle(const API &api) {
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {0, 0, 0}, {1, 0, 0});
        wall->setEnabled(false);

        for (int i = 0; i < 7; i++) {
            api.simulation->update(0.5f);
            EXPECT_EQ_F(circle->getTransform().v3.x, 0.5f * float(i + 1));
            EXPECT_EQ_F(circle->getVelocity().x, 1.0f);
            EXPECT_EQ_F(circle->getVelocity().z, 0.0f);
        }

        circle->setVelocity({0, 0, 0});
        wall->setEnabled(true);
        api.simulation->update(0.1f);

        EXPECT_EQ_F(circle->getTransform().v3.x, 4.5f);
        EXPECT_EQ_F(circle->getTransform().v3.z, 0.0f);
        return true;
    }

    bool simulationCollisionDerivedVelocity(const API &api) {
        core::SimulationInterface::BodyPtr left = addTestCircle(api, {0, 0, 10}, {0, 0, 0});
        core::SimulationInterface::BodyPtr right = addTestCircle(api, {0.5f, 0, 10}, {0, 0, 0});
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr stopped = addTestCircle(api, {1.25f, 0, 0}, {1, 0, 1});

        api.simulation->update(0.25f);
        EXPECT_EQ_F(left->getTransform().v3.x, -0.25f);
        EXPECT_EQ_F(right->getTransform().v3.x, 0.75f);
        EXPECT_EQ_F(left->getVelocity().x, -1.0f);
        EXPECT_EQ_F(right->getVelocity().x, 1.0f);
        EXPECT_EQ_F(stopped->getVelocity().x, 1.0f);

        api.simulation->update(0.25f);
        EXPECT_EQ_F(left->getTransform().v3.x, -0.5f);
        EXPECT_EQ_F(right->getTransform().v3.x, 1.0f);
        EXPECT_EQ_F(left->getVelocity().x, -1.0f);
        EXPECT_EQ_F(right->getVelocity().x, 1.0f);
        EXPECT_EQ_F(stopped->getTransform().v3.x, 1.5f);
        EXPECT_EQ_F(stopped->getVelocity().x, 0.0f);
        EXPECT_EQ_F(stopped->getVelocity().z, 1.0f);

        api.simulation->update(0.25f);
        EXPECT_EQ_F(stopped->getTransform().v3.x, 1.5f);
        EXPECT_EQ_F(stopped->getTransform().v3.z, 0.75f);
        EXPECT_EQ_F(stopped->getVelocity().x, 0.0f);
        EXPECT_EQ_F(stopped->getVelocity().z, 1.0f);
        return true;
    }

    bool simulationQuadProperties(const API &api) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::QuadXZ));
        core::SimulationInterface::BodyPtr quad = api.simulation->addBody(desc);
        EXPECT_TRUE(quad != nullptr);
        EXPECT_TRUE(quad->getType() == core::SimulationInterface::ShapeType::QuadXZ);
        EXPECT_EQ_F(quad->getRadius(), 0.0f);

        const math::transform3f identity = math::transform3f::identity();
        for (int i = 0; i < 16; i++) {
            EXPECT_EQ_F(quad->getTransform().block.data[i], identity.block.data[i]);
        }

        quad->setVelocity({1, 0, 0});
        quad->setTransform(math::transform3f({1, 0, 0}, 0.5f) * math::transform3f({0, 1, 0}, 1.5707963f).translated({3, 1, 4}));
        const math::transform3f trfm = quad->getTransform();
        EXPECT_EQ_F(quad->getVelocity().length(), 0.0f);
        EXPECT_LT((trfm.v3.xyz - math::vector3f(3, 1, 4)).length(), 1.0e-4f);
        EXPECT_LT((trfm.v2.xyz - math::vector3f(-1, 0, 0)).length(), 1.0e-4f);
        EXPECT_LT((trfm.v1.xyz - math::vector3f(0, 1, 0)).length(), 1.0e-4f);
        return true;
    }

    bool simulationQuadKeepsOrientation(const API &api) {
        core::SimulationInterface::BodyPtr quad = addTestQuad(api, {0, 0, 100});
        quad->setVelocity({1, 0, 1});
        api.simulation->update(0.1f);

        EXPECT_LT((quad->getTransform().v2.xyz - math::vector3f(0, 0, 1)).length(), 1.0e-4f);
        EXPECT_LT((quad->getTransform().v3.xyz - math::vector3f(0.1f, 0, 100.1f)).length(), 1.0e-4f);
        return true;
    }

    bool simulationQuadKeepsSpinning(const API &api) {
        core::SimulationInterface::BodyPtr quad = addTestQuad(api, {0, 0, 150});
        core::SimulationInterface::BodyPtr hitter = addTestCircle(api, {0.8f, 0, 150.8f}, {0, 0, 0});
        const auto angle = [&quad] {
            const math::vector3f forward = quad->getTransform().v2.xyz;
            return std::atan2(forward.x, forward.z);
        };

        api.simulation->update(0.1f);
        hitter->setEnabled(false);
        const float a0 = angle();
        api.simulation->update(0.1f);
        const float a1 = angle();
        api.simulation->update(0.1f);
        const float a2 = angle();

        EXPECT_LT(1.0e-3f, std::fabs(a0));
        EXPECT_LT(std::fabs(a2 - a1 - (a1 - a0)), 1.0e-4f);
        EXPECT_LT(0.0f, (a1 - a0) * a0);
        return true;
    }

    bool simulationQuadGravity(const API &api) {
        core::SimulationInterface::BodyPtr quad = addTestQuad(api, {20, 0, 0});
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {25, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr disabled = addTestQuad(api, {30, 0, 0});
        core::SimulationInterface::BodyPtr fixed = addTestQuad(api, {35, 0, 0});
        disabled->setEnabled(false);
        fixed->setMovable(false);

        api.simulation->setGravity({0, 0, 2});
        api.simulation->update(0.1f);
        EXPECT_EQ_F(quad->getTransform().v3.z, 0.02f);
        EXPECT_EQ_F(circle->getTransform().v3.z, 0.02f);
        api.simulation->update(0.1f);
        api.simulation->setGravity({0, 0, 0});

        EXPECT_EQ_F(quad->getTransform().v3.x, 20.0f);
        EXPECT_EQ_F(quad->getTransform().v3.z, 0.06f);
        EXPECT_EQ_F(circle->getTransform().v3.z, 0.06f);
        EXPECT_EQ_F(quad->getVelocity().z, 0.4f);
        EXPECT_EQ_F(circle->getVelocity().z, 0.4f);
        EXPECT_EQ_F(disabled->getTransform().v3.z, 0.0f);
        EXPECT_EQ_F(fixed->getTransform().v3.z, 0.0f);
        return true;
    }

    bool simulationQuadImpulseFades(const API &api) {
        core::SimulationInterface::BodyPtr quad = addTestQuad(api, {20, 0, 10});
        quad->addImpulse({1, 0, 0}, 1.0f);

        api.simulation->update(0.1f);
        const float step1 = quad->getTransform().v3.x - 20.0f;
        EXPECT_EQ_F(step1, 0.1f);
        EXPECT_EQ_F(quad->getVelocity().x, 0.0f);

        api.simulation->update(0.1f);
        const float step2 = quad->getTransform().v3.x - 20.0f - step1;
        EXPECT_TRUE(step2 > 0.0f && step2 < step1);
        EXPECT_EQ_F(quad->getVelocity().x, 0.0f);
        return true;
    }

    bool simulationQuadDamping(const API &api) {
        core::SimulationInterface::BodyPtr moving = addTestQuad(api, {20, 0, 20});
        core::SimulationInterface::BodyPtr spinning = addTestQuad(api, {20, 0, 30});
        core::SimulationInterface::BodyPtr hitter = addTestCircle(api, {20.8f, 0, 30.8f}, {0, 0, 0});
        const auto angle = [&spinning] {
            const math::vector3f forward = spinning->getTransform().v2.xyz;
            return std::atan2(forward.x, forward.z);
        };

        api.simulation->update(0.1f);
        hitter->setEnabled(false);
        moving->setVelocity({10, 0, 0});
        const float a0 = angle();

        api.simulation->setDamping(50.0f);
        api.simulation->update(0.1f);
        const float a1 = angle();
        EXPECT_EQ_F(moving->getVelocity().x, 9.33033f);
        api.simulation->update(0.1f);
        const float a2 = angle();
        api.simulation->setDamping(100.0f);

        EXPECT_LT(1.0e-3f, std::fabs(a0));
        EXPECT_LT(0.0f, (a1 - a0) * a0);
        EXPECT_LT(0.0f, (a2 - a1) * a0);
        EXPECT_LT(std::fabs(a2 - a1), std::fabs(a1 - a0));
        return true;
    }

    bool simulationQuadCircleCollision(const API &api) {
        core::SimulationInterface::BodyPtr quad = addTestQuad(api, {0, 0, 110});
        core::SimulationInterface::BodyPtr side = addTestCircle(api, {0.8f, 0, 110}, {0, 0, 0});
        core::SimulationInterface::BodyPtr front = addTestCircle(api, {0, 0, 111.3f}, {0, 0, 0});
        quad->setMovable(false);

        api.simulation->update(0.1f);
        EXPECT_EQ_F(side->getTransform().v3.x, 1.0f);
        EXPECT_EQ_F(side->getTransform().v3.z, 110.0f);
        EXPECT_EQ_F(front->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(front->getTransform().v3.z, 111.5f);
        EXPECT_EQ_F(quad->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(quad->getTransform().v3.z, 110.0f);

        quad->setMovable(true);
        side->setTransform(math::transform3f::identity().translated({0.8f, 0, 110}));
        api.simulation->update(0.1f);
        EXPECT_EQ_F(side->getTransform().v3.x, 0.9f);
        EXPECT_EQ_F(quad->getTransform().v3.x, -0.1f);
        return true;
    }

    bool simulationQuadsCollision(const API &api) {
        core::SimulationInterface::BodyPtr centerA = addTestQuad(api, {0, 0, 120});
        core::SimulationInterface::BodyPtr centerB = addTestQuad(api, {0.8f, 0, 120});
        core::SimulationInterface::BodyPtr target = addTestQuad(api, {0, 0, 130});
        core::SimulationInterface::BodyPtr hitter = addTestQuad(api, {0.9f, 0, 130.8f}, 0.0f, 100.0f);

        api.simulation->update(0.1f);
        EXPECT_EQ_F(centerA->getTransform().v3.x, -0.1f);
        EXPECT_EQ_F(centerB->getTransform().v3.x, 0.9f);
        EXPECT_LT((centerA->getTransform().v2.xyz - math::vector3f(0, 0, 1)).length(), 1.0e-4f);
        EXPECT_LT((centerB->getTransform().v2.xyz - math::vector3f(0, 0, 1)).length(), 1.0e-4f);

        const math::vector3f forward = target->getTransform().v2.xyz;
        EXPECT_LT(forward.x, -1.0e-3f);
        EXPECT_LT(target->getTransform().v3.x, 0.0f);
        return true;
    }

    bool simulationQuadObstacle(const API &api) {
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr straight = addTestQuad(api, {0, 0, 0});
        core::SimulationInterface::BodyPtr sliding = addTestQuad(api, {0, 0, -5});
        straight->setVelocity({1, 0, 0});
        sliding->setVelocity({1, 0, 1});

        for (int i = 0; i < 30; i++) {
            api.simulation->update(0.1f);
            for (const core::SimulationInterface::BodyPtr &quad : {straight, sliding}) {
                const math::transform3f trfm = quad->getTransform();
                const float extentX = 0.5f * std::fabs(trfm.v0.x) + std::fabs(trfm.v2.x);
                EXPECT_LT(trfm.v3.x + extentX, 2.0f + 1.0e-3f);
            }
        }

        EXPECT_LT(std::fabs(straight->getTransform().v3.x - 1.5f), 1.0e-4f);
        EXPECT_LT((straight->getTransform().v2.xyz - math::vector3f(0, 0, 1)).length(), 1.0e-4f);
        EXPECT_TRUE(sliding->getTransform().v3.z > -2.1f);
        EXPECT_TRUE(sliding->getTransform().v2.z > 0.9f);
        return true;
    }

    bool simulationQuadPullsTiedCircle(const API &api) {
        api.platform->setSuppressOutput(false, true);
        core::SimulationInterface::BodyPtr quad = addTestQuad(api, {0, 0, 140});
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {0, 0, 137}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addConstraint(quad, circle, 3.0f);
        EXPECT_TRUE(constraint != nullptr);
        EXPECT_TRUE(api.simulation->addConstraint(quad, addTestQuad(api, {0, 0, 150}), 3.0f) == nullptr);

        quad->setVelocity({0, 0, 1});
        for (int i = 0; i < 10; i++) {
            api.simulation->update(0.1f);
            const math::vector3f d = quad->getTransform().v3.xyz - circle->getTransform().v3.xyz;
            EXPECT_LT(std::fabs(d.xz.length() - 3.0f), 1.0e-4f);
        }

        EXPECT_TRUE(circle->getTransform().v3.z > 137.0f);
        return true;
    }

    bool simulationConstraintBodyStates(const API &api) {
        core::SimulationInterface::BodyPtr anchor = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr swinging = addTestCircle(api, {2, 0, 0}, {0, 0, 1});
        core::SimulationInterface::BodyPtr light = addTestCircle(api, {0, 0, 10}, {-1, 0, 0}, 1.0f);
        core::SimulationInterface::BodyPtr heavy = addTestCircle(api, {2, 0, 10}, {1, 0, 0}, 3.0f);
        core::SimulationInterface::BodyPtr infiniteA = addTestCircle(api, {0, 0, 20}, {-1, 0, 0}, 0.0f);
        core::SimulationInterface::BodyPtr infiniteB = addTestCircle(api, {2, 0, 20}, {1, 0, 0}, 0.5f);
        core::SimulationInterface::BodyPtr enabled =addTestCircle(api, {0, 0, 30}, {1, 0, 0});
        core::SimulationInterface::BodyPtr disabled = addTestCircle(api, {-2, 0, 30}, {0, 0, 0});
        anchor->setMovable(false);
        disabled->setEnabled(false);

        core::SimulationInterface::ConstraintPtr anchored = api.simulation->addConstraint(anchor, swinging, 2.0f);
        core::SimulationInterface::ConstraintPtr weighted = api.simulation->addConstraint(light, heavy, 2.0f);
        core::SimulationInterface::ConstraintPtr infinite = api.simulation->addConstraint(infiniteA, infiniteB, 2.0f);
        core::SimulationInterface::ConstraintPtr inactive = api.simulation->addConstraint(enabled, disabled, 2.0f);

        api.simulation->update(0.1f);
        EXPECT_EQ_F(light->getTransform().v3.x, 0.05f);
        EXPECT_EQ_F(heavy->getTransform().v3.x, 2.05f);
        EXPECT_EQ_F(infiniteA->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(infiniteB->getTransform().v3.x, 2.0f);

        for (int i = 0; i < 4; i++) {
            api.simulation->update(0.1f);
            EXPECT_LT(std::fabs(swinging->getTransform().v3.xz.length() - 2.0f), 1.0e-4f);
            EXPECT_EQ_F(anchor->getTransform().v3.x, 0.0f);
            EXPECT_EQ_F(anchor->getTransform().v3.z, 0.0f);
        }

        EXPECT_TRUE(swinging->getTransform().v3.z > 0.0f);
        EXPECT_EQ_F(enabled->getTransform().v3.x, 0.5f);
        EXPECT_EQ_F(disabled->getTransform().v3.x, -2.0f);
        return true;
    }

    bool simulationConstraintReleasedBody(const API &api) {
        api.simulation->update(0.0f);
        const std::size_t constraintsBefore = api.simulation->getStatistics().constraintsCount;
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0, 0, 0}, {1, 0, 0});
        core::SimulationInterface::BodyPtr follower = addTestCircle(api, {-2, 0, 0}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addConstraint(pushed, follower, 2.0f);

        api.simulation->update(0.1f);
        EXPECT_EQ(api.simulation->getStatistics().constraintsCount, constraintsBefore + 1);
        EXPECT_EQ_F(pushed->getTransform().v3.x, 0.05f);
        EXPECT_EQ_F(follower->getTransform().v3.x, -1.95f);

        follower = nullptr;
        const float velocity = pushed->getVelocity().x;
        api.simulation->update(1.0f);
        EXPECT_EQ(api.simulation->getStatistics().constraintsCount, constraintsBefore);
        EXPECT_EQ_F(pushed->getTransform().v3.x, 0.05f + velocity);
        return true;
    }

    bool simulationQuadDescriptionContacts(const API &api) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::QuadXZ));
        core::SimulationInterface::BodyPtr unit = api.simulation->addBody(desc);
        unit->setTransform(math::transform3f::identity().translated({0, 0, 200}));
        core::SimulationInterface::BodyPtr sized = addSizedQuad(api, {0, 0, 210}, 0.0f);
        core::SimulationInterface::BodyPtr rotated = addSizedQuad(api, {0, 0, 220}, 1.5707963f);
        unit->setMovable(false);
        sized->setMovable(false);
        rotated->setMovable(false);

        core::SimulationInterface::BodyPtr unitX = addTestCircle(api, {1.3f, 0, 200}, {0, 0, 0});
        core::SimulationInterface::BodyPtr unitZ = addTestCircle(api, {0, 0, 201.3f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr sizedX = addTestCircle(api, {2.3f, 0, 210}, {0, 0, 0});
        core::SimulationInterface::BodyPtr sizedZ = addTestCircle(api, {0, 0, 210.6f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr rotatedX = addTestCircle(api, {0.6f, 0, 220}, {0, 0, 0});
        core::SimulationInterface::BodyPtr rotatedZ = addTestCircle(api, {0, 0, 222.3f}, {0, 0, 0});

        api.simulation->update(0.1f);
        EXPECT_LT(std::fabs(unitX->getTransform().v3.x - 1.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(unitZ->getTransform().v3.z - 201.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(sizedX->getTransform().v3.x - 2.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(sizedZ->getTransform().v3.z - 210.75f), 1.0e-4f);
        EXPECT_LT(std::fabs(rotatedX->getTransform().v3.x - 0.75f), 1.0e-4f);
        EXPECT_LT(std::fabs(rotatedZ->getTransform().v3.z - 222.5f), 1.0e-4f);
        return true;
    }

    bool simulationQuadDescriptionObstacle(const API &api) {
        api.simulation->update(0.0f);
        const std::size_t quadsBefore = api.simulation->getStatistics().quadsXZCount;
        {
            core::SimulationInterface::BodyPtr wall = addTestWall(api);
            core::SimulationInterface::BodyPtr sized = addSizedQuad(api, {-2, 0, -5}, 0.0f);
            core::SimulationInterface::BodyPtr rotated = addSizedQuad(api, {-2, 0, 5}, 1.5707963f);
            sized->setVelocity({1, 0, 0});
            rotated->setVelocity({1, 0, 0});

            for (int i = 0; i < 40; i++) {
                api.simulation->update(0.1f);
            }

            EXPECT_EQ(api.simulation->getStatistics().quadsXZCount, quadsBefore + 2);
            EXPECT_LT(std::fabs(sized->getTransform().v3.x), 1.0e-4f);
            EXPECT_LT(std::fabs(rotated->getTransform().v3.x - 1.75f), 1.0e-4f);
        }
        api.simulation->update(0.0f);
        EXPECT_EQ(api.simulation->getStatistics().quadsXZCount, quadsBefore);
        return true;
    }

    bool simulationConvexProperties(const API &api) {
        api.simulation->update(0.0f);
        const std::size_t convexesBefore = api.simulation->getStatistics().convexesXZCount;
        {
            core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 300}, 1.5707963f);
            EXPECT_TRUE(convex->getType() == core::SimulationInterface::ShapeType::ConvexXZ);
            EXPECT_EQ_F(convex->getRadius(), 0.0f);
            EXPECT_LT((convex->getTransform().v0.xyz - math::vector3f(0, 0, 1)).length(), 1.0e-4f);
            convex->setMovable(false);

            core::SimulationInterface::BodyPtr alongZ = addTestCircle(api, {0, 0, 301.3f}, {0, 0, 0});
            core::SimulationInterface::BodyPtr alongX = addTestCircle(api, {0.8f, 0, 300}, {0, 0, 0});
            api.simulation->update(0.1f);

            EXPECT_EQ(api.simulation->getStatistics().convexesXZCount, convexesBefore + 1);
            EXPECT_LT(std::fabs(alongZ->getTransform().v3.z - 301.5f), 1.0e-4f);
            EXPECT_LT(std::fabs(alongX->getTransform().v3.x - 1.0f), 1.0e-4f);
        }
        api.simulation->update(0.0f);
        EXPECT_EQ(api.simulation->getStatistics().convexesXZCount, convexesBefore);
        return true;
    }

    bool simulationConvexKeepsOrientation(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 310}, 0.5f);
        const math::vector3f axisX = convex->getTransform().v0.xyz;
        convex->setVelocity({1, 0, 1});
        api.simulation->update(0.1f);
        api.simulation->update(0.1f);

        EXPECT_LT((convex->getTransform().v0.xyz - axisX).length(), 1.0e-4f);
        EXPECT_LT((convex->getTransform().v3.xyz - math::vector3f(0.2f, 0, 310.2f)).length(), 1.0e-4f);
        return true;
    }

    bool simulationConvexObstacle(const API &api) {
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 0});
        convex->setVelocity({1, 0, 0});

        for (int i = 0; i < 30; i++) {
            api.simulation->update(0.1f);
            EXPECT_LT(convex->getTransform().v3.x + 1.0f, 2.0f + 1.0e-3f);
        }

        EXPECT_LT(std::fabs(convex->getTransform().v3.x - 1.0f), 1.0e-4f);
        EXPECT_LT((convex->getTransform().v0.xyz - math::vector3f(1, 0, 0)).length(), 1.0e-4f);
        return true;
    }

    bool simulationConvexCircleCollision(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 320});
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {1.3f, 0, 320}, {0, 0, 0});
        convex->setMovable(false);

        api.simulation->update(0.1f);
        EXPECT_EQ_F(circle->getTransform().v3.x, 1.5f);
        EXPECT_EQ_F(convex->getTransform().v3.x, 0.0f);

        convex->setMovable(true);
        circle->setTransform(math::transform3f::identity().translated({1.3f, 0, 320}));
        api.simulation->update(0.1f);
        EXPECT_EQ_F(circle->getTransform().v3.x, 1.4f);
        EXPECT_EQ_F(convex->getTransform().v3.x, -0.1f);
        EXPECT_LT((convex->getTransform().v0.xyz - math::vector3f(1, 0, 0)).length(), 1.0e-4f);
        return true;
    }

    bool simulationConvexQuadCollision(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 330});
        core::SimulationInterface::BodyPtr quad = addTestQuad(api, {1.4f, 0, 330});
        convex->setMovable(false);

        api.simulation->update(0.1f);
        EXPECT_LT(std::fabs(quad->getTransform().v3.x - 1.5f), 1.0e-4f);
        EXPECT_LT((quad->getTransform().v2.xyz - math::vector3f(0, 0, 1)).length(), 1.0e-4f);
        EXPECT_EQ_F(convex->getTransform().v3.x, 0.0f);
        return true;
    }

    bool simulationConvexesCollision(const API &api) {
        core::SimulationInterface::BodyPtr a = addTestConvex(api, {0, 0, 340});
        core::SimulationInterface::BodyPtr b = addTestConvex(api, {1.8f, 0, 340});

        api.simulation->update(0.1f);
        EXPECT_LT(std::fabs(a->getTransform().v3.x + 0.1f), 1.0e-4f);
        EXPECT_LT(std::fabs(b->getTransform().v3.x - 1.9f), 1.0e-4f);
        return true;
    }

    bool simulationConvexOffCenterHit(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 350});
        core::SimulationInterface::BodyPtr hitter = addTestCircle(api, {1.3f, 0, 350.4f}, {0, 0, 0});
        const auto angle = [&convex] {
            const math::vector3f axisX = convex->getTransform().v0.xyz;
            return std::atan2(axisX.z, axisX.x);
        };

        api.simulation->update(0.1f);
        hitter->setEnabled(false);
        const float a0 = angle();
        api.simulation->update(0.1f);
        const float a1 = angle();

        EXPECT_LT(1.0e-3f, std::fabs(a0));
        EXPECT_LT(0.0f, (a1 - a0) * a0);
        return true;
    }

    bool simulationConvexCenterOfMass(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 360}, 1.5707963f, {0.5f, 0, 0});
        core::SimulationInterface::BodyPtr front = addTestCircle(api, {0, 0, 360.8f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr back = addTestCircle(api, {0, 0, 358.2f}, {0, 0, 0});
        convex->setMovable(false);

        api.simulation->update(0.1f);
        EXPECT_LT((convex->getTransform().v3.xyz - math::vector3f(0, 0, 360)).length(), 1.0e-4f);
        EXPECT_LT(std::fabs(front->getTransform().v3.z - 361.0f), 1.0e-4f);
        EXPECT_LT(std::fabs(back->getTransform().v3.z - 358.0f), 1.0e-4f);
        return true;
    }

    bool simulationConvexMassResponse(const API &api) {
        core::SimulationInterface::BodyPtr heavy = addTestConvex(api, {0, 0, 400}, 0.0f, {0, 0, 0}, 3.0f);
        core::SimulationInterface::BodyPtr infinite = addTestConvex(api, {0, 0, 405}, 0.0f, {0, 0, 0}, 0.0f);
        core::SimulationInterface::BodyPtr heavyHitter = addTestCircle(api, {1.3f, 0, 400}, {0, 0, 0});
        core::SimulationInterface::BodyPtr infiniteHitter = addTestCircle(api, {1.3f, 0, 405}, {0, 0, 0});

        api.simulation->update(0.1f);
        EXPECT_LT(std::fabs(heavy->getTransform().v3.x + 0.05f), 1.0e-4f);
        EXPECT_LT(std::fabs(heavyHitter->getTransform().v3.x - 1.45f), 1.0e-4f);
        EXPECT_EQ_F(infinite->getTransform().v3.x, 0.0f);
        EXPECT_LT(std::fabs(infiniteHitter->getTransform().v3.x - 1.5f), 1.0e-4f);
        return true;
    }

    bool simulationConvexGravity(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {70, 0, 0});
        core::SimulationInterface::BodyPtr disabled = addTestConvex(api, {75, 0, 0});
        core::SimulationInterface::BodyPtr fixed = addTestConvex(api, {80, 0, 0});
        disabled->setEnabled(false);
        fixed->setMovable(false);

        api.simulation->setGravity({0, 0, 2});
        api.simulation->update(0.1f);
        EXPECT_EQ_F(convex->getTransform().v3.z, 0.02f);
        api.simulation->update(0.1f);
        api.simulation->setGravity({0, 0, 0});

        EXPECT_EQ_F(convex->getTransform().v3.z, 0.06f);
        EXPECT_EQ_F(convex->getVelocity().z, 0.4f);
        EXPECT_LT((convex->getTransform().v0.xyz - math::vector3f(1, 0, 0)).length(), 1.0e-4f);
        EXPECT_EQ_F(disabled->getTransform().v3.z, 0.0f);
        EXPECT_EQ_F(fixed->getTransform().v3.z, 0.0f);
        return true;
    }

    bool simulationConvexDampingAndImpulse(const API &api) {
        core::SimulationInterface::BodyPtr damped = addTestConvex(api, {0, 0, 415});
        core::SimulationInterface::BodyPtr pushed = addTestConvex(api, {0, 0, 420});
        damped->setVelocity({10, 0, 0});
        pushed->addImpulse({1, 0, 0}, 1.0f);

        api.simulation->setDamping(50.0f);
        api.simulation->update(0.1f);
        api.simulation->setDamping(100.0f);

        EXPECT_EQ_F(damped->getVelocity().x, 9.33033f);
        EXPECT_EQ_F(pushed->getTransform().v3.x, 0.1f);
        EXPECT_EQ_F(pushed->getVelocity().x, 0.0f);
        return true;
    }

    bool simulationConvexSpinStopsOnTransform(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 430});
        core::SimulationInterface::BodyPtr hitter = addTestCircle(api, {1.3f, 0, 430.4f}, {0, 0, 0});

        api.simulation->update(0.1f);
        hitter->setEnabled(false);
        convex->setTransform(convex->getTransform());
        const math::vector3f axisX = convex->getTransform().v0.xyz;
        EXPECT_LT(1.0e-3f, std::fabs(axisX.z));

        api.simulation->update(0.1f);
        api.simulation->update(0.1f);
        EXPECT_LT((convex->getTransform().v0.xyz - axisX).length(), 1.0e-4f);
        return true;
    }

    bool simulationConvexPullsTiedCircle(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 440});
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {0, 0, 437}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addConstraint(convex, circle, 3.0f);
        EXPECT_TRUE(constraint != nullptr);

        convex->setVelocity({0, 0, 1});
        for (int i = 0; i < 10; i++) {
            api.simulation->update(0.1f);
            const math::vector3f d = convex->getTransform().v3.xyz - circle->getTransform().v3.xyz;
            EXPECT_LT(std::fabs(d.xz.length() - 3.0f), 1.0e-4f);
        }

        EXPECT_TRUE(circle->getTransform().v3.z > 437.0f);
        return true;
    }

    bool simulationCircleInsideObstaclePushout(const API &api) {
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr nearLeft = addTestCircle(api, {2.4f, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr nearRight = addTestCircle(api, {3.7f, 0, 3}, {0, 0, 0});
        core::SimulationInterface::BodyPtr fixed = addTestCircle(api, {3.0f, 0, 6}, {0, 0, 0});
        fixed->setMovable(false);

        api.simulation->update(0.1f);
        EXPECT_EQ_F(nearLeft->getTransform().v3.x, 1.5f);
        EXPECT_EQ_F(nearLeft->getTransform().v3.z, 0.0f);
        EXPECT_EQ_F(nearLeft->getVelocity().x, -9.0f);
        EXPECT_EQ_F(nearRight->getTransform().v3.x, 4.5f);
        EXPECT_EQ_F(nearRight->getTransform().v3.z, 3.0f);
        EXPECT_EQ_F(nearRight->getVelocity().x, 8.0f);
        EXPECT_EQ_F(fixed->getTransform().v3.x, 3.0f);
        EXPECT_EQ_F(fixed->getTransform().v3.z, 6.0f);
        return true;
    }

    bool simulationCircleInsideQuadPushout(const API &api) {
        core::SimulationInterface::BodyPtr quad = addTestQuad(api, {0, 0, 300});
        core::SimulationInterface::BodyPtr side = addTestQuad(api, {0, 0, 310});
        core::SimulationInterface::BodyPtr rotatedA = addTestQuad(api, {0, 0, 320}, 1.5707963f);
        core::SimulationInterface::BodyPtr rotatedB = addTestQuad(api, {0, 0, 330}, 1.5707963f);
        core::SimulationInterface::BodyPtr alongX = addTestCircle(api, {0.3f, 0, 300.2f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr alongZ = addTestCircle(api, {0.1f, 0, 310.8f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr rotatedZ = addTestCircle(api, {0.2f, 0, 320.3f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr rotatedX = addTestCircle(api, {0.8f, 0, 330.1f}, {0, 0, 0});
        for (const core::SimulationInterface::BodyPtr &body : {quad, side, rotatedA, rotatedB}) {
            body->setMovable(false);
        }

        api.simulation->update(0.1f);
        EXPECT_LT(std::fabs(alongX->getTransform().v3.x - 1.0f), 1.0e-4f);
        EXPECT_LT(std::fabs(alongX->getTransform().v3.z - 300.2f), 1.0e-4f);
        EXPECT_LT(std::fabs(alongZ->getTransform().v3.x - 0.1f), 1.0e-4f);
        EXPECT_LT(std::fabs(alongZ->getTransform().v3.z - 311.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(rotatedZ->getTransform().v3.x - 0.2f), 1.0e-4f);
        EXPECT_LT(std::fabs(rotatedZ->getTransform().v3.z - 321.0f), 1.0e-4f);
        EXPECT_LT(std::fabs(rotatedX->getTransform().v3.x - 1.5f), 1.0e-4f);
        EXPECT_LT(std::fabs(rotatedX->getTransform().v3.z - 330.1f), 1.0e-4f);
        EXPECT_LT(std::fabs(quad->getTransform().v3.x), 1.0e-4f);
        return true;
    }
}

namespace test {
    class simulation_debug_visual_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<simulation_debug_visual_test>();
        }
        void init(const API &api) override {
            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 10.0f, 4.0f}, {0.0f, 0.0f, 0.0f});

            _small = addTestCircle(api, {-3.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 0.0f});
            _big = addTestCircle(api, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 1.0f, 1.0f);
            _big->setTransform(math::transform3f::identity().translated({-3.0f, 0.0f, 2.0f}));

            util::Description desc;
            desc.setInteger("type", int(core::SimulationInterface::ShapeType::ObstaclePolygonXZ));
            desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f), false);
            desc.setVector3f("points", math::vector3f(3.0f, 0.0f, 0.0f), false);
            desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 1.0f), false);
            _triangle = api.simulation->addBody(desc);
            _triangle->setTransform(math::transform3f({0, 1, 0}, 1.5707963f).translated({2.0f, 0.0f, -2.0f}));

            core::SimulationInterface::BodyPtr released = addTestCircle(api, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f});
            released->setTransform(math::transform3f::identity().translated({0.0f, 0.0f, 2.0f}));
            api.simulation->update(0.0f);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 64;
        }

    private:
        core::SimulationInterface::BodyPtr _small;
        core::SimulationInterface::BodyPtr _big;
        core::SimulationInterface::BodyPtr _triangle;
    };
}

namespace test {
    void registerSimulationTests(TestRunner &runner) {
        REGISTER_UNIT_TEST(simulationCircleMovesByVelocity);
        REGISTER_UNIT_TEST(simulationCircleObstacleStopAndSlide);
        REGISTER_UNIT_TEST(simulationCircleObstacleInactiveBodies);
        REGISTER_UNIT_TEST(simulationCircleImpulseFades);
        REGISTER_UNIT_TEST(simulationCircleImpulseFadeRate);
        REGISTER_UNIT_TEST(simulationCircleImpulseAccumulation);
        REGISTER_UNIT_TEST(simulationCircleGravity);
        REGISTER_UNIT_TEST(simulationCircleGravityParabola);
        REGISTER_UNIT_TEST(simulationCircleDamping);
        REGISTER_UNIT_TEST(simulationCirclesCollision);
        REGISTER_UNIT_TEST(simulationCirclesMassResponse);
        REGISTER_UNIT_TEST(simulationCirclesDistanceConstraint);
        REGISTER_UNIT_TEST(simulationCircleObstacleDistanceConstraint);
        REGISTER_UNIT_TEST(simulationBodyProperties);
        REGISTER_UNIT_TEST(simulationObstacleTransform);
        REGISTER_UNIT_TEST(simulationPolygonObstacleEdges);
        REGISTER_UNIT_TEST(simulationBodyInitialState);
        REGISTER_UNIT_TEST(simulationReleasedConstraintAndBody);
        REGISTER_UNIT_TEST(simulationStatistics);
        REGISTER_UNIT_TEST(simulationStatisticsCollisionChecks);
        REGISTER_UNIT_TEST(simulationVelocityYIgnored);
        REGISTER_UNIT_TEST(simulationDisabledObstacle);
        REGISTER_UNIT_TEST(simulationCollisionDerivedVelocity);
        REGISTER_UNIT_TEST(simulationQuadProperties);
        REGISTER_UNIT_TEST(simulationQuadKeepsOrientation);
        REGISTER_UNIT_TEST(simulationQuadKeepsSpinning);
        REGISTER_UNIT_TEST(simulationQuadGravity);
        REGISTER_UNIT_TEST(simulationQuadImpulseFades);
        REGISTER_UNIT_TEST(simulationQuadDamping);
        REGISTER_UNIT_TEST(simulationQuadCircleCollision);
        REGISTER_UNIT_TEST(simulationQuadsCollision);
        REGISTER_UNIT_TEST(simulationQuadObstacle);
        REGISTER_UNIT_TEST(simulationQuadPullsTiedCircle);
        REGISTER_UNIT_TEST(simulationConstraintBodyStates);
        REGISTER_UNIT_TEST(simulationConstraintReleasedBody);
        REGISTER_UNIT_TEST(simulationQuadDescriptionContacts);
        REGISTER_UNIT_TEST(simulationQuadDescriptionObstacle);
        REGISTER_UNIT_TEST(simulationConvexProperties);
        REGISTER_UNIT_TEST(simulationConvexKeepsOrientation);
        REGISTER_UNIT_TEST(simulationConvexObstacle);
        REGISTER_UNIT_TEST(simulationConvexCircleCollision);
        REGISTER_UNIT_TEST(simulationConvexQuadCollision);
        REGISTER_UNIT_TEST(simulationConvexesCollision);
        REGISTER_UNIT_TEST(simulationConvexOffCenterHit);
        REGISTER_UNIT_TEST(simulationConvexCenterOfMass);
        REGISTER_UNIT_TEST(simulationConvexMassResponse);
        REGISTER_UNIT_TEST(simulationConvexGravity);
        REGISTER_UNIT_TEST(simulationConvexDampingAndImpulse);
        REGISTER_UNIT_TEST(simulationConvexSpinStopsOnTransform);
        REGISTER_UNIT_TEST(simulationConvexPullsTiedCircle);
        REGISTER_UNIT_TEST(simulationCircleInsideObstaclePushout);
        REGISTER_UNIT_TEST(simulationCircleInsideQuadPushout);
        REGISTER_SCREENSHOT_TEST("simulation_tests", simulation_debug_visual_test);
    }
}
