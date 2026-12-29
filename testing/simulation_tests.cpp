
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

    core::SimulationInterface::BodyPtr addTestObstacle(const test::API &api, std::initializer_list<math::vector3f> points, const math::vector3f &position) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::ObstaclePolygonXZ));
        for (const math::vector3f &point : points) {
            desc.setVector3f("points", point, false);
        }
        core::SimulationInterface::BodyPtr body = api.simulation->addBody(desc);
        body->setTransform(math::transform3f::identity().translated(position));
        return body;
    }

    core::SimulationInterface::BodyPtr addTestObstacleU(const test::API &api, const math::vector3f &position) {
        return addTestObstacle(api, {{0, 0, 0}, {6, 0, 0}, {6, 0, 4}, {4, 0, 4}, {4, 0, 1}, {2, 0, 1}, {2, 0, 4}, {0, 0, 4}}, position);
    }

    float getTestYaw(const core::SimulationInterface::BodyPtr &body) {
        const math::vector3f axisX = body->getTransform().v0.xyz;
        return std::atan2(axisX.z, axisX.x);
    }
}

namespace test {
    bool simulation_circle_moves_by_velocity_test(const API &api) {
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

    bool simulation_circle_obstacle_stop_and_slide_test(const API &api) {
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

    bool simulation_circle_obstacle_inactive_bodies_test(const API &api) {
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

    bool simulation_circle_impulse_fades_test(const API &api) {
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

    bool simulation_circle_impulse_fade_rate_test(const API &api) {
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

    bool simulation_circle_impulse_accumulation_test(const API &api) {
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

    bool simulation_circle_gravity_test(const API &api) {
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

    bool simulation_circle_gravity_parabola_test(const API &api) {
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

    bool simulation_circle_damping_test(const API &api) {
        core::SimulationInterface::BodyPtr damped = addTestCircle(api, {0, 0, 0}, {10, 0, 0});
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0, 0, 10}, {0, 0, 0});
        pushed->addImpulse({1, 0, 0}, 1.0f);
        damped->setDamping(50.0f);
        pushed->setDamping(50.0f);

        api.simulation->update(0.1f);

        EXPECT_EQ_F(damped->getTransform().v3.x, 0.933033f);
        EXPECT_EQ_F(damped->getVelocity().x, 9.33033f);
        EXPECT_EQ_F(pushed->getTransform().v3.x, 0.1f);
        return true;
    }

    bool simulation_circles_individual_damping_test(const API &api) {
        core::SimulationInterface::BodyPtr half = addTestCircle(api, {0, 0, 0}, {10, 0, 0});
        core::SimulationInterface::BodyPtr quarter = addTestCircle(api, {0, 0, 10}, {10, 0, 0});
        core::SimulationInterface::BodyPtr free = addTestCircle(api, {0, 0, 20}, {10, 0, 0});
        half->setDamping(50.0f);
        quarter->setDamping(25.0f);

        api.simulation->update(0.1f);

        EXPECT_EQ_F(half->getVelocity().x, 9.33033f);
        EXPECT_EQ_F(quarter->getVelocity().x, 8.70551f);
        EXPECT_EQ_F(free->getVelocity().x, 10.0f);
        return true;
    }

    bool simulation_circles_collision_test(const API &api) {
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

    bool simulation_circles_space_cell_size_test(const API &api) {
        core::SimulationInterface::BodyPtr a = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr b = addTestCircle(api, {0.6f, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr c = addTestCircle(api, {0, 0, 10}, {0, 0, 0});
        core::SimulationInterface::BodyPtr d = addTestCircle(api, {1.1f, 0, 10}, {0, 0, 0});

        api.simulation->setSpaceCellSize(0.1f);
        api.simulation->update(0.1f);
        api.simulation->setSpaceCellSize(1.0f);

        EXPECT_EQ_F(a->getTransform().v3.x, -0.2f);
        EXPECT_EQ_F(b->getTransform().v3.x, 0.8f);
        EXPECT_EQ_F(c->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(d->getTransform().v3.x, 1.1f);
        return true;
    }

    bool simulation_circles_mass_response_test(const API &api) {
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

    bool simulation_circles_distance_constraint_test(const API &api) {
        api.platform->setSuppressOutput(false, true);
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0, 0, 0}, {1, 0, 0});
        core::SimulationInterface::BodyPtr follower = addTestCircle(api, {2, 0, 0}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addCircleCircleConstraintXZ(pushed, follower, 2.0f);
        EXPECT_TRUE(constraint != nullptr);
        EXPECT_TRUE(api.simulation->addCircleCircleConstraintXZ(pushed, pushed, 2.0f) == nullptr);
        EXPECT_TRUE(api.simulation->addCircleCircleConstraintXZ(pushed, addTestWall(api), 2.0f) == nullptr);
        EXPECT_TRUE(api.simulation->addCircleCircleConstraintXZ(addTestConvex(api, {0, 0, 10}), follower, 2.0f) == nullptr);
        EXPECT_TRUE(api.simulation->addCircleCircleConstraintXZ(pushed, nullptr, 2.0f) == nullptr);

        for (int i = 0; i < 10; i++) {
            api.simulation->update(0.1f);
            const math::vector3f d = follower->getTransform().v3.xyz - pushed->getTransform().v3.xyz;
            EXPECT_LT(std::fabs(d.xz.length() - 2.0f), 1.0e-4f);
        }

        EXPECT_TRUE(follower->getTransform().v3.x > 2.0f);
        return true;
    }

    bool simulation_body_properties_test(const API &api) {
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

    bool simulation_obstacle_transform_test(const API &api) {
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

    bool simulation_polygon_obstacle_edges_test(const API &api) {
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

    bool simulation_body_initial_state_test(const API &api) {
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

    bool simulation_released_constraint_and_body_test(const API &api) {
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0, 0, 60}, {1, 0, 0});
        core::SimulationInterface::BodyPtr follower = addTestCircle(api, {-2, 0, 60}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addCircleCircleConstraintXZ(pushed, follower, 2.0f);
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

    bool simulation_statistics_test(const API &api) {
        api.simulation->update(0.0f);
        const core::SimulationInterface::StatInfo before = api.simulation->getStatistics();
        {
            core::SimulationInterface::BodyPtr wall = addTestWall(api);
            core::SimulationInterface::BodyPtr circle0 = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
            core::SimulationInterface::BodyPtr circle1 = addTestCircle(api, {-2, 0, 0}, {0, 0, 0});
            core::SimulationInterface::ConstraintPtr constraint = api.simulation->addCircleCircleConstraintXZ(circle0, circle1, 2.0f);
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

    bool simulation_statistics_collision_checks_test(const API &api) {
        api.simulation->update(0.0f);
        EXPECT_EQ(api.simulation->getStatistics().collisionChecksCount, 0);

        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr circle0 = addTestCircle(api, {0, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr circle1 = addTestCircle(api, {0.6f, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr disabledCircle = addTestCircle(api, {-0.6f, 0, 0}, {0, 0, 0});
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, -5});
        core::SimulationInterface::BodyPtr disabledConvex = addTestConvex(api, {0, 0, -5.5f});
        disabledCircle->setEnabled(false);
        disabledConvex->setEnabled(false);
        api.simulation->update(0.0f);

        EXPECT_EQ(api.simulation->getStatistics().collisionChecksCount, 6);
        return true;
    }

    bool simulation_velocity_y_ignored_test(const API &api) {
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

    bool simulation_disabled_obstacle_test(const API &api) {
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

    bool simulation_collision_derived_velocity_test(const API &api) {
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

    bool simulation_constraint_body_states_test(const API &api) {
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

        core::SimulationInterface::ConstraintPtr anchored = api.simulation->addCircleCircleConstraintXZ(anchor, swinging, 2.0f);
        core::SimulationInterface::ConstraintPtr weighted = api.simulation->addCircleCircleConstraintXZ(light, heavy, 2.0f);
        core::SimulationInterface::ConstraintPtr infinite = api.simulation->addCircleCircleConstraintXZ(infiniteA, infiniteB, 2.0f);
        core::SimulationInterface::ConstraintPtr inactive = api.simulation->addCircleCircleConstraintXZ(enabled, disabled, 2.0f);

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

    bool simulation_constraint_released_body_test(const API &api) {
        api.simulation->update(0.0f);
        const std::size_t constraintsBefore = api.simulation->getStatistics().constraintsCount;
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {0, 0, 0}, {1, 0, 0});
        core::SimulationInterface::BodyPtr follower = addTestCircle(api, {-2, 0, 0}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addCircleCircleConstraintXZ(pushed, follower, 2.0f);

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

    bool simulation_convex_properties_test(const API &api) {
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

    bool simulation_convex_keeps_orientation_test(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 310}, 0.5f);
        const math::vector3f axisX = convex->getTransform().v0.xyz;
        convex->setVelocity({1, 0, 1});
        api.simulation->update(0.1f);
        api.simulation->update(0.1f);

        EXPECT_LT((convex->getTransform().v0.xyz - axisX).length(), 1.0e-4f);
        EXPECT_LT((convex->getTransform().v3.xyz - math::vector3f(0.2f, 0, 310.2f)).length(), 1.0e-4f);
        return true;
    }

    bool simulation_convex_obstacle_test(const API &api) {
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

    bool simulation_convex_circle_collision_test(const API &api) {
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

    bool simulation_convexes_collision_test(const API &api) {
        core::SimulationInterface::BodyPtr a = addTestConvex(api, {0, 0, 340});
        core::SimulationInterface::BodyPtr b = addTestConvex(api, {1.8f, 0, 340});

        api.simulation->update(0.1f);
        EXPECT_LT(std::fabs(a->getTransform().v3.x + 0.1f), 1.0e-4f);
        EXPECT_LT(std::fabs(b->getTransform().v3.x - 1.9f), 1.0e-4f);
        return true;
    }

    bool simulation_convex_off_center_hit_test(const API &api) {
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

    bool simulation_convex_center_of_mass_test(const API &api) {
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

    bool simulation_convex_mass_response_test(const API &api) {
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

    bool simulation_convex_gravity_test(const API &api) {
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

    bool simulation_convex_damping_and_impulse_test(const API &api) {
        core::SimulationInterface::BodyPtr damped = addTestConvex(api, {0, 0, 415});
        core::SimulationInterface::BodyPtr pushed = addTestConvex(api, {0, 0, 420});
        damped->setVelocity({10, 0, 0});
        pushed->addImpulse({1, 0, 0}, 1.0f);
        damped->setDamping(50.0f);
        pushed->setDamping(50.0f);

        api.simulation->update(0.1f);

        EXPECT_EQ_F(damped->getVelocity().x, 9.33033f);
        EXPECT_EQ_F(pushed->getTransform().v3.x, 0.1f);
        EXPECT_EQ_F(pushed->getVelocity().x, 0.0f);
        return true;
    }

    bool simulation_convex_spin_stops_on_transform_test(const API &api) {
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

    bool simulation_convex_obstacle_corner_rotation_test(const API &api) {
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 0}, 0.3f);
        const float yaw = getTestYaw(convex);
        convex->setVelocity({1, 0, 0});
        bool rotated = false;
        float maxCornerX = 0.0f;

        api.simulation->setGravity({1, 0, 0});
        for (int i = 0; i < 100; i++) {
            api.simulation->update(0.1f);
            rotated = rotated || std::fabs(getTestYaw(convex) - yaw) > 1.0e-3f;
            for (const math::vector3f &corner : {math::vector3f(-1, 0, -0.5f), math::vector3f(1, 0, -0.5f), math::vector3f(1, 0, 0.5f), math::vector3f(-1, 0, 0.5f)}) {
                maxCornerX = std::max(maxCornerX, corner.transformed(convex->getTransform(), true).x);
            }
        }
        api.simulation->setGravity({0, 0, 0});

        EXPECT_TRUE(rotated);
        EXPECT_LT(maxCornerX, 2.0f + 1.0e-3f);
        EXPECT_LT(std::fabs(std::fabs(convex->getTransform().v0.x) - 1.0f), 1.0e-3f);
        EXPECT_LT(std::fabs(convex->getTransform().v3.x - 1.0f), 1.0e-3f);
        return true;
    }

    bool simulation_convex_obstacle_spin_after_disable_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", int(core::SimulationInterface::ShapeType::ObstaclePolygonXZ));
        desc.setVector3f("points", math::vector3f(0.9f, 0.0f, 600.3f), false);
        desc.setVector3f("points", math::vector3f(1.3f, 0.0f, 599.9f), false);
        desc.setVector3f("points", math::vector3f(1.7f, 0.0f, 600.3f), false);
        desc.setVector3f("points", math::vector3f(1.3f, 0.0f, 600.7f), false);
        core::SimulationInterface::BodyPtr corner = api.simulation->addBody(desc);
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 600});

        api.simulation->update(0.1f);
        corner->setEnabled(false);
        const float a0 = getTestYaw(convex);
        api.simulation->update(0.1f);
        const float a1 = getTestYaw(convex);

        EXPECT_LT(1.0e-3f, std::fabs(a0));
        EXPECT_LT(0.0f, (a1 - a0) * a0);
        return true;
    }

    bool simulation_convex_spin_damping_test(const API &api) {
        const auto spinStep = [&api](float z, float damping) {
            core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, z});
            core::SimulationInterface::BodyPtr hitter = addTestCircle(api, {1.3f, 0, z + 0.4f}, {0, 0, 0});
            api.simulation->update(0.1f);
            hitter->setEnabled(false);
            const float a0 = getTestYaw(convex);
            convex->setDamping(damping);
            api.simulation->update(0.1f);
            return getTestYaw(convex) - a0;
        };

        const float full = spinStep(610.0f, 100.0f);
        const float damped = spinStep(620.0f, 50.0f);
        EXPECT_LT(1.0e-3f, std::fabs(full));
        EXPECT_LT(std::fabs(damped / full - 0.93303f), 1.0e-3f);
        return true;
    }

    bool simulation_convexes_inactive_states_test(const API &api) {
        core::SimulationInterface::BodyPtr fixed = addTestConvex(api, {0, 0, 630});
        core::SimulationInterface::BodyPtr pushed = addTestConvex(api, {1.8f, 0, 630});
        core::SimulationInterface::BodyPtr fixedA = addTestConvex(api, {0, 0, 640});
        core::SimulationInterface::BodyPtr fixedB = addTestConvex(api, {1.8f, 0, 640});
        core::SimulationInterface::BodyPtr enabled = addTestConvex(api, {0, 0, 650});
        core::SimulationInterface::BodyPtr disabled = addTestConvex(api, {1.8f, 0, 650});
        fixed->setMovable(false);
        fixedA->setMovable(false);
        fixedB->setMovable(false);
        disabled->setEnabled(false);

        api.simulation->update(0.1f);
        EXPECT_EQ_F(fixed->getTransform().v3.x, 0.0f);
        EXPECT_LT(std::fabs(pushed->getTransform().v3.x - 2.0f), 1.0e-4f);
        EXPECT_LT((pushed->getTransform().v0.xyz - math::vector3f(1, 0, 0)).length(), 1.0e-4f);
        EXPECT_EQ_F(fixedA->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(fixedB->getTransform().v3.x, 1.8f);
        EXPECT_EQ_F(enabled->getTransform().v3.x, 0.0f);
        EXPECT_EQ_F(disabled->getTransform().v3.x, 1.8f);

        disabled->setEnabled(true);
        api.simulation->update(0.1f);
        EXPECT_LT(std::fabs(enabled->getTransform().v3.x + 0.1f), 1.0e-4f);
        EXPECT_LT(std::fabs(disabled->getTransform().v3.x - 1.9f), 1.0e-4f);
        return true;
    }

    bool simulation_circle_inside_obstacle_pushout_test(const API &api) {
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

    bool simulation_concave_obstacle_circles_test(const API &api) {
        core::SimulationInterface::BodyPtr shapeL = addTestObstacle(api, {{0, 0, 4}, {1, 0, 4}, {1, 0, 1}, {4, 0, 1}, {4, 0, 0}, {0, 0, 0}}, {0, 0, 1000});
        core::SimulationInterface::BodyPtr shapeU = addTestObstacleU(api, {0, 0, 1010});
        core::SimulationInterface::BodyPtr notchL = addTestCircle(api, {2.5f, 0, 1002.5f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr cornerL = addTestCircle(api, {2.8f, 0, 1001.3f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr notchU = addTestCircle(api, {3.0f, 0, 1013.5f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr innerU = addTestCircle(api, {2.3f, 0, 1012.3f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr outerU = addTestCircle(api, {-0.3f, 0, 1012.0f}, {0, 0, 0});

        api.simulation->update(0.1f);
        EXPECT_EQ_F(notchL->getTransform().v3.x, 2.5f);
        EXPECT_EQ_F(notchL->getTransform().v3.z, 1002.5f);
        EXPECT_EQ_F(cornerL->getTransform().v3.x, 2.8f);
        EXPECT_LT(std::fabs(cornerL->getTransform().v3.z - 1001.5f), 1.0e-3f);
        EXPECT_EQ_F(notchU->getTransform().v3.x, 3.0f);
        EXPECT_EQ_F(notchU->getTransform().v3.z, 1013.5f);
        EXPECT_LT(std::fabs(innerU->getTransform().v3.x - 2.5f), 1.0e-3f);
        EXPECT_EQ_F(innerU->getTransform().v3.z, 1012.3f);
        EXPECT_LT(std::fabs(outerU->getTransform().v3.x + 0.5f), 1.0e-3f);
        EXPECT_EQ_F(outerU->getTransform().v3.z, 1012.0f);
        return true;
    }

    bool simulation_concave_obstacle_convexes_test(const API &api) {
        core::SimulationInterface::BodyPtr shapeU = addTestObstacleU(api, {0, 0, 1100});
        core::SimulationInterface::BodyPtr notch = addTestConvex(api, {3.0f, 0, 1102.5f}, 1.5707963f);
        core::SimulationInterface::BodyPtr outer = addTestConvex(api, {6.3f, 0, 1102.0f}, 1.5707963f);
        const float notchYaw = getTestYaw(notch);
        const float outerYaw = getTestYaw(outer);

        api.simulation->update(0.1f);
        EXPECT_EQ_F(notch->getTransform().v3.x, 3.0f);
        EXPECT_EQ_F(notch->getTransform().v3.z, 1102.5f);
        EXPECT_EQ_F(getTestYaw(notch), notchYaw);
        EXPECT_LT(std::fabs(outer->getTransform().v3.x - 6.5f), 1.0e-3f);
        EXPECT_LT(std::fabs(outer->getTransform().v3.z - 1102.0f), 1.0e-3f);
        EXPECT_LT(std::fabs(getTestYaw(outer) - outerYaw), 1.0e-3f);
        return true;
    }

    bool simulation_circle_obstacle_transform_storage_test(const API &api) {
        const math::transform3f tilted = math::transform3f({1, 0, 0}, 0.7853982f).translated({1, 2, 503});
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {}, {});
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        circle->setTransform(tilted);
        wall->setTransform(tilted.translated({0, 0, 100}));

        EXPECT_TRUE(circle->getType() == core::SimulationInterface::ShapeType::CircleXZ);
        EXPECT_TRUE(wall->getType() == core::SimulationInterface::ShapeType::ObstaclePolygonXZ);
        EXPECT_EQ_F(wall->getRadius(), 0.0f);

        for (int i = 0; i < 16; i++) {
            EXPECT_EQ_F(circle->getTransform().block.data[i], tilted.block.data[i]);
            EXPECT_EQ_F(wall->getTransform().block.data[i], tilted.translated({0, 0, 100}).block.data[i]);
        }

        circle->setVelocity({1, 0, 0});
        api.simulation->update(0.5f);
        const math::transform3f moved = tilted.translated({0.5f, 0, 0});

        for (int i = 0; i < 16; i++) {
            EXPECT_EQ_F(circle->getTransform().block.data[i], moved.block.data[i]);
        }
        return true;
    }

    bool simulation_convex_transform_storage_test(const API &api) {
        core::SimulationInterface::BodyPtr tiltedX = addTestConvex(api, {});
        core::SimulationInterface::BodyPtr tiltedZ = addTestConvex(api, {});
        tiltedX->setTransform(math::transform3f({1, 0, 0}, 0.7853982f).translated({1, 2, 520}));
        tiltedZ->setTransform(math::transform3f({0, 0, 1}, 0.7853982f).translated({1, 2, 530}));

        const math::transform3f expectedX = math::transform3f::identity().translated({1, 2, 520});
        const math::transform3f expectedZ = math::transform3f::identity().translated({1, 2, 530});

        for (int i = 0; i < 16; i++) {
            EXPECT_EQ_F(tiltedX->getTransform().block.data[i], expectedX.block.data[i]);
            EXPECT_EQ_F(tiltedZ->getTransform().block.data[i], expectedZ.block.data[i]);
        }

        tiltedX->setVelocity({1, 0, 1});
        tiltedZ->setVelocity({1, 0, 1});
        api.simulation->update(0.5f);

        for (int i = 0; i < 16; i++) {
            EXPECT_EQ_F(tiltedX->getTransform().block.data[i], expectedX.translated({0.5f, 0, 0.5f}).block.data[i]);
            EXPECT_EQ_F(tiltedZ->getTransform().block.data[i], expectedZ.translated({0.5f, 0, 0.5f}).block.data[i]);
        }
        return true;
    }

    bool simulation_circle_convex_constraint_test(const API &api) {
        api.platform->setSuppressOutput(false, true);
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 500});
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {2.5f, 0, 499.5f}, {1, 0, 0});
        core::SimulationInterface::BodyPtr otherA = addTestCircle(api, {0, 0, 510}, {0, 0, 0});
        core::SimulationInterface::BodyPtr otherB = addTestCircle(api, {2, 0, 510}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr other = api.simulation->addCircleCircleConstraintXZ(otherA, otherB, 2.0f);
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addCircleConvexConstraintXZ(circle, convex, 1, 1.5f);
        EXPECT_TRUE(constraint != nullptr);
        EXPECT_TRUE(api.simulation->addCircleConvexConstraintXZ(convex, circle, 1, 1.5f) == nullptr);
        EXPECT_TRUE(api.simulation->addCircleConvexConstraintXZ(circle, otherA, 1, 1.5f) == nullptr);
        EXPECT_TRUE(api.simulation->addCircleConvexConstraintXZ(circle, addTestWall(api), 1, 1.5f) == nullptr);
        EXPECT_TRUE(api.simulation->addCircleConvexConstraintXZ(circle, nullptr, 1, 1.5f) == nullptr);
        EXPECT_TRUE(api.simulation->addCircleConvexConstraintXZ(circle, convex, 4, 1.5f) == nullptr);
        EXPECT_TRUE(api.simulation->addCircleConvexConstraintXZ(otherA, convex, 1, 1.5f) == nullptr);

        for (int i = 0; i < 10; i++) {
            api.simulation->update(0.1f);
            const math::vector3f vertex = math::vector3f(1, 0, -0.5f).transformed(convex->getTransform(), true);
            EXPECT_LT(std::fabs((circle->getTransform().v3.xyz - vertex).xz.length() - 1.5f), 1.0e-2f);
        }

        EXPECT_TRUE(convex->getTransform().v3.x > 0.0f);
        return true;
    }

    bool simulation_circle_convex_constraint_rotation_test(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 520});
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {1, 0, 518}, {0, 0, -1});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addCircleConvexConstraintXZ(circle, convex, 1, 1.5f);

        for (int i = 0; i < 5; i++) {
            api.simulation->update(0.1f);
            const math::vector3f vertex = math::vector3f(1, 0, -0.5f).transformed(convex->getTransform(), true);
            EXPECT_LT(std::fabs((circle->getTransform().v3.xyz - vertex).xz.length() - 1.5f), 1.0e-2f);
        }

        EXPECT_LT(1.0e-3f, std::fabs(convex->getTransform().v0.z));
        EXPECT_TRUE(convex->getTransform().v3.z < 520.0f);
        return true;
    }

    bool simulation_circle_convex_constraint_released_test(const API &api) {
        api.simulation->update(0.0f);
        const std::size_t constraintsBefore = api.simulation->getStatistics().constraintsCount;
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 530});
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {2.5f, 0, 529.5f}, {1, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addCircleConvexConstraintXZ(circle, convex, 1, 1.5f);

        api.simulation->update(0.1f);
        EXPECT_EQ(api.simulation->getStatistics().constraintsCount, constraintsBefore + 1);

        constraint = nullptr;
        const math::vector3f position = circle->getTransform().v3.xyz;
        const math::vector3f velocity = circle->getVelocity();
        api.simulation->update(1.0f);
        EXPECT_EQ(api.simulation->getStatistics().constraintsCount, constraintsBefore);
        EXPECT_LT((circle->getTransform().v3.xyz - position - velocity).length(), 1.0e-4f);
        return true;
    }

    bool simulation_constrained_circles_no_collision_test(const API &api) {
        core::SimulationInterface::BodyPtr tiedA = addTestCircle(api, {0, 0, 600}, {0, 0, 0});
        core::SimulationInterface::BodyPtr tiedB = addTestCircle(api, {0.6f, 0, 600}, {0, 0, 0});
        core::SimulationInterface::BodyPtr freeA = addTestCircle(api, {0, 0, 605}, {0, 0, 0});
        core::SimulationInterface::BodyPtr freeB = addTestCircle(api, {0.6f, 0, 605}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addCircleCircleConstraintXZ(tiedA, tiedB, 0.6f);

        api.simulation->update(0.1f);
        EXPECT_EQ_F(freeA->getTransform().v3.x, -0.2f);
        EXPECT_EQ_F(freeB->getTransform().v3.x, 0.8f);

        for (int i = 0; i < 5; i++) {
            EXPECT_EQ_F(tiedA->getTransform().v3.x, 0.0f);
            EXPECT_EQ_F(tiedB->getTransform().v3.x, 0.6f);
            api.simulation->update(0.1f);
        }
        return true;
    }

    bool simulation_constrained_circle_convex_no_collision_test(const API &api) {
        core::SimulationInterface::BodyPtr tiedConvex = addTestConvex(api, {0, 0, 620});
        core::SimulationInterface::BodyPtr freeConvex = addTestConvex(api, {0, 0, 630});
        core::SimulationInterface::BodyPtr tied = addTestCircle(api, {1.2f, 0, 620}, {0, 0, 0});
        core::SimulationInterface::BodyPtr pushed = addTestCircle(api, {1.2f, 0, 630}, {0, 0, 0});
        tiedConvex->setMovable(false);
        freeConvex->setMovable(false);
        core::SimulationInterface::ConstraintPtr constraint = api.simulation->addCircleConvexConstraintXZ(tied, tiedConvex, 1, std::sqrt(0.29f));

        api.simulation->update(0.1f);
        EXPECT_EQ_F(pushed->getTransform().v3.x, 1.5f);

        for (int i = 0; i < 5; i++) {
            EXPECT_EQ_F(tied->getTransform().v3.x, 1.2f);
            EXPECT_LT(std::fabs(tied->getTransform().v3.z - 620.0f), 1.0e-4f);
            api.simulation->update(0.1f);
        }
        return true;
    }

    bool simulation_constraint_chain_no_collision_test(const API &api) {
        api.platform->setSuppressOutput(false, true);
        core::SimulationInterface::BodyPtr a = addTestCircle(api, {0, 0, 640}, {0, 0, 0});
        core::SimulationInterface::BodyPtr b = addTestCircle(api, {0.3f, 0, 640 + std::sqrt(3.91f)}, {0, 0, 0});
        core::SimulationInterface::BodyPtr c = addTestCircle(api, {0.6f, 0, 640}, {0, 0, 0});
        core::SimulationInterface::BodyPtr d = addTestCircle(api, {0.3f, 0, 639.6f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr e = addTestCircle(api, {0, 0, 650}, {0, 0, 0});
        core::SimulationInterface::BodyPtr f = addTestCircle(api, {2, 0, 650}, {0, 0, 0});
        core::SimulationInterface::ConstraintPtr ab = api.simulation->addCircleCircleConstraintXZ(a, b, 2.0f);
        core::SimulationInterface::ConstraintPtr bc = api.simulation->addCircleCircleConstraintXZ(b, c, 2.0f);
        core::SimulationInterface::ConstraintPtr ef = api.simulation->addCircleCircleConstraintXZ(e, f, 2.0f);
        EXPECT_TRUE(bc != nullptr);
        EXPECT_TRUE(api.simulation->addCircleCircleConstraintXZ(a, e, 2.0f) == nullptr);
        d->setEnabled(false);

        api.simulation->update(0.1f);
        EXPECT_LT(std::fabs(a->getTransform().v3.x), 1.0e-4f);
        EXPECT_LT(std::fabs(c->getTransform().v3.x - 0.6f), 1.0e-4f);

        d->setEnabled(true);
        api.simulation->update(0.1f);
        EXPECT_LT(d->getTransform().v3.z, 639.6f - 1.0e-3f);
        EXPECT_LT(640.0f + 1.0e-3f, a->getTransform().v3.z);
        EXPECT_LT(640.0f + 1.0e-3f, c->getTransform().v3.z);
        return true;
    }

    bool simulation_circles_different_radii_test(const API &api) {
        core::SimulationInterface::BodyPtr small = addTestCircle(api, {0, 0, 660}, {0, 0, 0});
        core::SimulationInterface::BodyPtr big = addTestCircle(api, {1.6f, 0, 660}, {0, 0, 0}, 1.0f, 1.5f);
        core::SimulationInterface::BodyPtr touchingA = addTestCircle(api, {0, 0, 670}, {0, 0, 0});
        core::SimulationInterface::BodyPtr touchingB = addTestCircle(api, {1.5f, 0, 670}, {0, 0, 0}, 1.0f, 1.0f);
        core::SimulationInterface::BodyPtr lower = addTestCircle(api, {0, 0, 680}, {0, 0, 0});
        core::SimulationInterface::BodyPtr upper = addTestCircle(api, {0, 1, 680}, {0, 0, 0});

        api.simulation->update(0.1f);
        EXPECT_EQ_F(small->getTransform().v3.x, -0.2f);
        EXPECT_EQ_F(big->getTransform().v3.x, 1.8f);

        for (int i = 0; i < 5; i++) {
            api.simulation->update(0.1f);
            EXPECT_EQ_F(touchingA->getTransform().v3.x, 0.0f);
            EXPECT_EQ_F(touchingB->getTransform().v3.x, 1.5f);
            EXPECT_EQ_F(lower->getTransform().v3.x, 0.0f);
            EXPECT_EQ_F(lower->getTransform().v3.z, 680.0f);
            EXPECT_EQ_F(upper->getTransform().v3.x, 0.0f);
            EXPECT_EQ_F(upper->getTransform().v3.z, 680.0f);
        }
        return true;
    }

    bool simulation_circle_radius_contact_boundaries_test(const API &api) {
        core::SimulationInterface::BodyPtr wall = addTestWall(api);
        core::SimulationInterface::BodyPtr resting = addTestCircle(api, {1.0f, 0, -8}, {0, 0, 0}, 1.0f, 1.0f);
        core::SimulationInterface::BodyPtr overlapping = addTestCircle(api, {1.5f, 0, -5}, {0, 0, 0}, 1.0f, 1.0f);
        core::SimulationInterface::BodyPtr point = addTestCircle(api, {0, 0, 0}, {1, 0, 0}, 1.0f, 0.0f);
        core::SimulationInterface::BodyPtr pointSideA = addTestCircle(api, {1, 0, -0.5f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr pointSideB = addTestCircle(api, {1, 0, 0.5f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr thin = addTestCircle(api, {0, 0, 5}, {1, 0, 0}, 1.0f, 0.1f);
        core::SimulationInterface::BodyPtr thinSideA = addTestCircle(api, {1, 0, 4.5f}, {0, 0, 0});
        core::SimulationInterface::BodyPtr thinSideB = addTestCircle(api, {1, 0, 5.5f}, {0, 0, 0});

        api.simulation->update(0.1f);
        EXPECT_EQ_F(overlapping->getTransform().v3.x, 1.0f);

        for (int i = 0; i < 30; i++) {
            api.simulation->update(0.1f);
        }

        EXPECT_EQ_F(resting->getTransform().v3.x, 1.0f);
        EXPECT_EQ_F(point->getTransform().v3.x, 2.0f);
        EXPECT_EQ_F(point->getTransform().v3.z, 0.0f);
        EXPECT_EQ_F(pointSideA->getTransform().v3.x, 1.0f);
        EXPECT_EQ_F(pointSideA->getTransform().v3.z, -0.5f);
        EXPECT_EQ_F(pointSideB->getTransform().v3.x, 1.0f);
        EXPECT_EQ_F(pointSideB->getTransform().v3.z, 0.5f);
        EXPECT_LT(thinSideA->getTransform().v3.z, 4.5f - 1.0e-3f);
        EXPECT_LT(5.5f + 1.0e-3f, thinSideB->getTransform().v3.z);
        return true;
    }

    bool simulation_variable_step_circle_velocity_test(const API &api) {
        const math::vector3f velocity = {2, 0, -1};
        core::SimulationInterface::BodyPtr body = addTestCircle(api, {0, 0, 0}, velocity);

        for (float dt : {0.1f, 0.5f, 0.02f}) {
            const math::vector3f position = body->getTransform().v3.xyz;
            api.simulation->update(dt);
            EXPECT_LT((body->getTransform().v3.xyz - position - velocity * dt).length(), 1.0e-4f);
            EXPECT_LT((body->getVelocity() - velocity).length(), 1.0e-4f);
        }
        return true;
    }

    bool simulation_variable_step_damping_and_gravity_test(const API &api) {
        core::SimulationInterface::BodyPtr split = addTestCircle(api, {0, 0, 0}, {4, 0, 0});
        core::SimulationInterface::BodyPtr single = addTestCircle(api, {0, 0, 10}, {4, 0, 0});
        split->setDamping(25.0f);
        single->setDamping(25.0f);

        single->setEnabled(false);
        api.simulation->update(0.25f);
        api.simulation->update(0.75f);
        split->setEnabled(false);
        single->setEnabled(true);
        api.simulation->update(1.0f);
        single->setEnabled(false);
        EXPECT_EQ_F(split->getVelocity().x, 1.0f);
        EXPECT_EQ_F(single->getVelocity().x, 1.0f);

        core::SimulationInterface::BodyPtr falling = addTestCircle(api, {0, 0, 20}, {0, 0, 0});
        api.simulation->setGravity({1, 0, 0});
        api.simulation->update(0.2f);
        api.simulation->update(0.3f);
        api.simulation->setGravity({0, 0, 0});
        EXPECT_EQ_F(falling->getVelocity().x, 0.5f);
        return true;
    }

    bool simulation_variable_step_convex_spin_test(const API &api) {
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 900});
        core::SimulationInterface::BodyPtr hitter = addTestCircle(api, {1.3f, 0, 900.4f}, {0, 0, 0});

        api.simulation->update(0.1f);
        hitter->setEnabled(false);
        const float a0 = getTestYaw(convex);
        api.simulation->update(0.1f);
        const float a1 = getTestYaw(convex);
        api.simulation->update(0.4f);
        const float a2 = getTestYaw(convex);

        EXPECT_LT(1.0e-3f, std::fabs(a1 - a0));
        EXPECT_LT(std::fabs((a2 - a1) / (a1 - a0) - 4.0f), 1.0e-3f);
        return true;
    }

    bool simulation_zero_step_stops_bodies_test(const API &api) {
        core::SimulationInterface::BodyPtr circle = addTestCircle(api, {0, 0, 0}, {2, 0, -1});
        core::SimulationInterface::BodyPtr convex = addTestConvex(api, {0, 0, 910});
        core::SimulationInterface::BodyPtr hitter = addTestCircle(api, {1.3f, 0, 910.4f}, {0, 0, 0});

        api.simulation->update(0.1f);
        hitter->setEnabled(false);
        api.simulation->update(0.1f);
        const math::vector3f circlePos = circle->getTransform().v3.xyz;
        const math::vector3f convexPos = convex->getTransform().v3.xyz;
        const float yaw = getTestYaw(convex);
        EXPECT_LT(1.0e-3f, convex->getVelocity().length());

        api.simulation->update(0.0f);
        EXPECT_EQ_F((circle->getTransform().v3.xyz - circlePos).length(), 0.0f);
        EXPECT_EQ_F((convex->getTransform().v3.xyz - convexPos).length(), 0.0f);
        EXPECT_EQ_F(getTestYaw(convex), yaw);
        EXPECT_EQ_F(circle->getVelocity().length(), 0.0f);
        EXPECT_EQ_F(convex->getVelocity().length(), 0.0f);

        api.simulation->update(0.1f);
        EXPECT_EQ_F((circle->getTransform().v3.xyz - circlePos).length(), 0.0f);
        EXPECT_EQ_F((convex->getTransform().v3.xyz - convexPos).length(), 0.0f);
        EXPECT_EQ_F(getTestYaw(convex), yaw);
        return true;
    }
}

namespace test {
    class simulation_circle_obstacle_visual_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<simulation_circle_obstacle_visual_test>();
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
        REGISTER_UNIT_TEST(simulation_circle_moves_by_velocity_test);
        REGISTER_UNIT_TEST(simulation_circle_obstacle_stop_and_slide_test);
        REGISTER_UNIT_TEST(simulation_circle_obstacle_inactive_bodies_test);
        REGISTER_UNIT_TEST(simulation_circle_impulse_fades_test);
        REGISTER_UNIT_TEST(simulation_circle_impulse_fade_rate_test);
        REGISTER_UNIT_TEST(simulation_circle_impulse_accumulation_test);
        REGISTER_UNIT_TEST(simulation_circle_gravity_test);
        REGISTER_UNIT_TEST(simulation_circle_gravity_parabola_test);
        REGISTER_UNIT_TEST(simulation_circle_damping_test);
        REGISTER_UNIT_TEST(simulation_circles_individual_damping_test);
        REGISTER_UNIT_TEST(simulation_circles_collision_test);
        REGISTER_UNIT_TEST(simulation_circles_space_cell_size_test);
        REGISTER_UNIT_TEST(simulation_circles_mass_response_test);
        REGISTER_UNIT_TEST(simulation_circles_distance_constraint_test);
        REGISTER_UNIT_TEST(simulation_body_properties_test);
        REGISTER_UNIT_TEST(simulation_obstacle_transform_test);
        REGISTER_UNIT_TEST(simulation_polygon_obstacle_edges_test);
        REGISTER_UNIT_TEST(simulation_body_initial_state_test);
        REGISTER_UNIT_TEST(simulation_released_constraint_and_body_test);
        REGISTER_UNIT_TEST(simulation_statistics_test);
        REGISTER_UNIT_TEST(simulation_statistics_collision_checks_test);
        REGISTER_UNIT_TEST(simulation_velocity_y_ignored_test);
        REGISTER_UNIT_TEST(simulation_disabled_obstacle_test);
        REGISTER_UNIT_TEST(simulation_collision_derived_velocity_test);
        REGISTER_UNIT_TEST(simulation_constraint_body_states_test);
        REGISTER_UNIT_TEST(simulation_constraint_released_body_test);
        REGISTER_UNIT_TEST(simulation_convex_properties_test);
        REGISTER_UNIT_TEST(simulation_convex_keeps_orientation_test);
        REGISTER_UNIT_TEST(simulation_convex_obstacle_test);
        REGISTER_UNIT_TEST(simulation_convex_circle_collision_test);
        REGISTER_UNIT_TEST(simulation_convexes_collision_test);
        REGISTER_UNIT_TEST(simulation_convex_off_center_hit_test);
        REGISTER_UNIT_TEST(simulation_convex_center_of_mass_test);
        REGISTER_UNIT_TEST(simulation_convex_mass_response_test);
        REGISTER_UNIT_TEST(simulation_convex_gravity_test);
        REGISTER_UNIT_TEST(simulation_convex_damping_and_impulse_test);
        REGISTER_UNIT_TEST(simulation_convex_spin_stops_on_transform_test);
        REGISTER_UNIT_TEST(simulation_convex_obstacle_corner_rotation_test);
        REGISTER_UNIT_TEST(simulation_convex_obstacle_spin_after_disable_test);
        REGISTER_UNIT_TEST(simulation_convex_spin_damping_test);
        REGISTER_UNIT_TEST(simulation_convexes_inactive_states_test);
        REGISTER_UNIT_TEST(simulation_circle_inside_obstacle_pushout_test);
        REGISTER_UNIT_TEST(simulation_concave_obstacle_circles_test);
        REGISTER_UNIT_TEST(simulation_concave_obstacle_convexes_test);
        REGISTER_UNIT_TEST(simulation_circle_obstacle_transform_storage_test);
        REGISTER_UNIT_TEST(simulation_convex_transform_storage_test);
        REGISTER_UNIT_TEST(simulation_circle_convex_constraint_test);
        REGISTER_UNIT_TEST(simulation_circle_convex_constraint_rotation_test);
        REGISTER_UNIT_TEST(simulation_circle_convex_constraint_released_test);
        REGISTER_UNIT_TEST(simulation_constrained_circles_no_collision_test);
        REGISTER_UNIT_TEST(simulation_constrained_circle_convex_no_collision_test);
        REGISTER_UNIT_TEST(simulation_constraint_chain_no_collision_test);
        REGISTER_UNIT_TEST(simulation_circles_different_radii_test);
        REGISTER_UNIT_TEST(simulation_circle_radius_contact_boundaries_test);
        REGISTER_UNIT_TEST(simulation_variable_step_circle_velocity_test);
        REGISTER_UNIT_TEST(simulation_variable_step_damping_and_gravity_test);
        REGISTER_UNIT_TEST(simulation_variable_step_convex_spin_test);
        REGISTER_UNIT_TEST(simulation_zero_step_stops_bodies_test);
        REGISTER_SCREENSHOT_TEST("simulation_tests", simulation_circle_obstacle_visual_test);
    }
}
