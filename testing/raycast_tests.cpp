
#include "runner.h"

namespace test {
    bool raycast_sphere_hit_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 5.0f));
        desc.setNumber("radiuses", 1.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 7);
        EXPECT_NOT_EQ(shape, nullptr);

        const core::RaycastInterface::RaycastResult hit = api.raycast->rayCast(math::vector3f(0.0f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 10.0f);
        EXPECT_EQ(hit.uniqueId, 7u);
        EXPECT_EQ_F(hit.point.x, 0.0f);
        EXPECT_EQ_F(hit.point.y, 0.0f);
        EXPECT_EQ_F(hit.point.z, 4.0f);
        EXPECT_EQ_F(hit.normal.x, 0.0f);
        EXPECT_EQ_F(hit.normal.y, 0.0f);
        EXPECT_EQ_F(hit.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult miss = api.raycast->rayCast(math::vector3f(0.0f, 0.0f, 0.0f), math::vector3f(1.0f, 0.0f, 0.0f), 10.0f);
        EXPECT_EQ(miss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_rotated_box_hit_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 1.5f));
        desc.setVector3f("extents", math::vector3f(0.5f, 0.5f, 2.0f));
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 4);
        EXPECT_NOT_EQ(shape, nullptr);

        const float c = std::cos(MATH_PI / 6.0f);
        const float s = std::sin(MATH_PI / 6.0f);
        shape->setTransform({
            math::vector4f(c, 0.0f, -s, 0.0f),
            math::vector4f(0.0f, 1.0f, 0.0f, 0.0f),
            math::vector4f(s, 0.0f, c, 0.0f),
            math::vector4f(0.0f, 0.0f, 5.0f, 1.0f)
        });

        const core::RaycastInterface::RaycastResult hit = api.raycast->rayCast(math::vector3f(1.5f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 10.0f);
        EXPECT_EQ(hit.uniqueId, 4u);
        EXPECT_EQ_F(hit.point.x, 1.5f);
        EXPECT_EQ_F(hit.point.y, 0.0f);
        EXPECT_EQ_F(hit.point.z, 4.0f + 3.0f * c);
        EXPECT_EQ_F(hit.normal.x, c);
        EXPECT_EQ_F(hit.normal.y, 0.0f);
        EXPECT_EQ_F(hit.normal.z, -s);

        const core::RaycastInterface::RaycastResult miss = api.raycast->rayCast(math::vector3f(-1.5f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 10.0f);
        EXPECT_EQ(miss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const core::RaycastInterface::RaycastResult shortMiss = api.raycast->rayCast(math::vector3f(1.5f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 6.0f);
        EXPECT_EQ(shortMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_mask_and_enabled_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        desc.setNumber("radiuses", 1.0);
        desc.setVector3f("points", math::vector3f(20.0f, 0.0f, 5.0f));
        const core::RaycastInterface::ShapePtr nearShape = api.raycast->addShape(desc, 11, 1);
        desc.setVector3f("points", math::vector3f(20.0f, 0.0f, 10.0f));
        const core::RaycastInterface::ShapePtr farShape = api.raycast->addShape(desc, 12, 2);

        const math::vector3f start = math::vector3f(20.0f, 0.0f, 0.0f);
        const math::vector3f dir = math::vector3f(0.0f, 0.0f, 1.0f);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f).uniqueId, 11u);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f, 2).uniqueId, 12u);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f, 4).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        nearShape->setEnabled(false);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f).uniqueId, 12u);
        nearShape->setEnabled(true);

        nearShape->setTransform(math::transform3f::identity().translated(math::vector3f(0.0f, 5.0f, 0.0f)));
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f).uniqueId, 12u);
        const core::RaycastInterface::RaycastResult moved = api.raycast->rayCast(math::vector3f(20.0f, 5.0f, 0.0f), dir, 20.0f);
        EXPECT_EQ(moved.uniqueId, 11u);
        EXPECT_EQ_F(moved.point.z, 4.0f);
        return true;
    }

    bool raycast_compound_spheres_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        desc.setVector3f("points", math::vector3f(40.0f, 0.0f, 5.0f), false);
        desc.setVector3f("points", math::vector3f(40.0f, 0.0f, 10.0f), false);
        desc.setVector3f("points", math::vector3f(43.0f, 0.0f, 5.0f), false);
        desc.setNumber("radiuses", 1.0, false);
        desc.setNumber("radiuses", 2.0, false);
        desc.setNumber("radiuses", 0.5, false);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 21);
        EXPECT_NOT_EQ(shape, nullptr);

        const core::RaycastInterface::RaycastResult nearest = api.raycast->rayCast(math::vector3f(40.0f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(nearest.uniqueId, 21u);
        EXPECT_EQ_F(nearest.point.z, 4.0f);
        EXPECT_EQ_F(nearest.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult back = api.raycast->rayCast(math::vector3f(40.0f, 0.0f, 20.0f), math::vector3f(0.0f, 0.0f, -1.0f), 20.0f);
        EXPECT_EQ(back.uniqueId, 21u);
        EXPECT_EQ_F(back.point.z, 12.0f);
        EXPECT_EQ_F(back.normal.z, 1.0f);

        const core::RaycastInterface::RaycastResult side = api.raycast->rayCast(math::vector3f(43.0f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(side.uniqueId, 21u);
        EXPECT_EQ_F(side.point.x, 43.0f);
        EXPECT_EQ_F(side.point.z, 4.5f);
        EXPECT_EQ_F(side.normal.z, -1.0f);
        return true;
    }

    bool raycast_compound_boxes_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(40.0f, 20.0f, 5.0f), false);
        desc.setVector3f("points", math::vector3f(40.5f, 20.5f, 10.5f), false);
        desc.setVector3f("points", math::vector3f(43.0f, 20.0f, 5.0f), false);
        desc.setVector3f("extents", math::vector3f(0.5f, 0.5f, 0.5f), false);
        desc.setVector3f("extents", math::vector3f(1.0f, 1.0f, 1.0f), false);
        desc.setVector3f("extents", math::vector3f(0.5f, 0.5f, 0.5f), false);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 22);
        EXPECT_NOT_EQ(shape, nullptr);

        const core::RaycastInterface::RaycastResult nearest = api.raycast->rayCast(math::vector3f(40.0f, 20.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(nearest.uniqueId, 22u);
        EXPECT_EQ_F(nearest.point.z, 4.5f);
        EXPECT_EQ_F(nearest.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult back = api.raycast->rayCast(math::vector3f(40.0f, 20.0f, 20.0f), math::vector3f(0.0f, 0.0f, -1.0f), 20.0f);
        EXPECT_EQ(back.uniqueId, 22u);
        EXPECT_EQ_F(back.point.z, 11.5f);
        EXPECT_EQ_F(back.normal.z, 1.0f);

        const core::RaycastInterface::RaycastResult left = api.raycast->rayCast(math::vector3f(30.0f, 20.0f, 5.0f), math::vector3f(1.0f, 0.0f, 0.0f), 20.0f);
        EXPECT_EQ(left.uniqueId, 22u);
        EXPECT_EQ_F(left.point.x, 39.5f);
        EXPECT_EQ_F(left.normal.x, -1.0f);

        const core::RaycastInterface::RaycastResult right = api.raycast->rayCast(math::vector3f(50.0f, 20.0f, 5.0f), math::vector3f(-1.0f, 0.0f, 0.0f), 20.0f);
        EXPECT_EQ(right.uniqueId, 22u);
        EXPECT_EQ_F(right.point.x, 43.5f);
        EXPECT_EQ_F(right.normal.x, 1.0f);
        return true;
    }

    bool raycast_shape_lifetime_test(const API &api) {
        api.platform->setSuppressOutput(false, true);
        util::Description desc;
        desc.setVector3f("points", math::vector3f(60.0f, 0.0f, 5.0f));
        desc.setNumber("radiuses", 1.0);
        EXPECT_EQ(api.raycast->addShape(desc, 31), nullptr);

        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        core::RaycastInterface::ShapePtr released = api.raycast->addShape(desc, 31);
        desc.setVector3f("points", math::vector3f(60.0f, 0.0f, 10.0f));
        const core::RaycastInterface::ShapePtr kept = api.raycast->addShape(desc, 32);
        released = nullptr;

        const math::vector3f start = math::vector3f(60.0f, 0.0f, 0.0f);
        const math::vector3f dir = math::vector3f(0.0f, 0.0f, 1.0f);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f).uniqueId, 31u);

        api.raycast->update(0.0f);
        const core::RaycastInterface::RaycastResult hit = api.raycast->rayCast(start, dir, 20.0f);
        EXPECT_EQ(hit.uniqueId, 32u);
        EXPECT_EQ_F(hit.point.z, 9.0f);
        return true;
    }

    bool raycast_nearest_of_several_shapes_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        desc.setNumber("radiuses", 1.0);
        desc.setVector3f("points", math::vector3f(80.0f, 0.0f, 15.0f));
        const core::RaycastInterface::ShapePtr farthest =api.raycast->addShape(desc, 41);
        desc.setVector3f("points", math::vector3f(80.0f, 0.0f, 5.0f));
        const core::RaycastInterface::ShapePtr nearest = api.raycast->addShape(desc, 42);
        desc.setVector3f("points", math::vector3f(80.0f, 0.0f, 10.0f));
        const core::RaycastInterface::ShapePtr middle = api.raycast->addShape(desc, 43);

        const math::vector3f start = math::vector3f(80.0f, 0.0f, 0.0f);
        const math::vector3f dir = math::vector3f(0.0f, 0.0f, 1.0f);
        const core::RaycastInterface::RaycastResult first = api.raycast->rayCast(start, dir, 20.0f);
        EXPECT_EQ(first.uniqueId, 42u);
        EXPECT_EQ_F(first.point.z, 4.0f);

        nearest->setEnabled(false);
        const core::RaycastInterface::RaycastResult second = api.raycast->rayCast(start, dir, 20.0f);
        EXPECT_EQ(second.uniqueId, 43u);
        EXPECT_EQ_F(second.point.z, 9.0f);

        const core::RaycastInterface::RaycastResult back = api.raycast->rayCast(math::vector3f(80.0f, 0.0f, 20.0f), math::vector3f(0.0f, 0.0f, -1.0f), 20.0f);
        EXPECT_EQ(back.uniqueId, 41u);
        EXPECT_EQ_F(back.point.z, 16.0f);
        return true;
    }

    bool raycast_start_inside_sphere_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        desc.setVector3f("points", math::vector3f(100.0f, 0.0f, 5.0f));
        desc.setNumber("radiuses", 2.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 51);
        EXPECT_NOT_EQ(shape, nullptr);

        const math::vector3f start = math::vector3f(101.0f, 0.0f, 5.0f);
        const math::vector3f dir = math::vector3f(0.0f, 0.0f, 1.0f);
        const float h = std::sqrt(3.0f);
        const core::RaycastInterface::RaycastResult hit = api.raycast->rayCast(start, dir, 5.0f);
        EXPECT_EQ(hit.uniqueId, 51u);
        EXPECT_EQ_F(hit.point.x, 101.0f);
        EXPECT_EQ_F(hit.point.y, 0.0f);
        EXPECT_EQ_F(hit.point.z, 5.0f + h);
        EXPECT_EQ_F(hit.normal.x, 0.5f);
        EXPECT_EQ_F(hit.normal.y, 0.0f);
        EXPECT_EQ_F(hit.normal.z, 0.5f * h);

        const core::RaycastInterface::RaycastResult shortMiss = api.raycast->rayCast(start, dir, 1.5f);
        EXPECT_EQ(shortMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_start_inside_box_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(100.5f, 10.5f, 5.5f));
        desc.setVector3f("extents", math::vector3f(1.0f, 1.0f, 1.0f));
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 52);
        EXPECT_NOT_EQ(shape, nullptr);

        const math::vector3f start = math::vector3f(100.0f, 10.0f, 5.0f);
        const core::RaycastInterface::RaycastResult left = api.raycast->rayCast(start, math::vector3f(-1.0f, 0.0f, 0.0f), 5.0f);
        EXPECT_EQ(left.uniqueId, 52u);
        EXPECT_EQ_F(left.point.x, 99.5f);
        EXPECT_EQ_F(left.point.y, 10.0f);
        EXPECT_EQ_F(left.point.z, 5.0f);
        EXPECT_EQ_F(left.normal.x, -1.0f);
        EXPECT_EQ_F(left.normal.y, 0.0f);
        EXPECT_EQ_F(left.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult up = api.raycast->rayCast(start, math::vector3f(0.0f, 1.0f, 0.0f), 5.0f);
        EXPECT_EQ(up.uniqueId, 52u);
        EXPECT_EQ_F(up.point.y, 11.5f);
        EXPECT_EQ_F(up.normal.x, 0.0f);
        EXPECT_EQ_F(up.normal.y, 1.0f);
        EXPECT_EQ_F(up.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult shortMiss = api.raycast->rayCast(start, math::vector3f(-1.0f, 0.0f, 0.0f), 0.4f);
        EXPECT_EQ(shortMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_transformed_spheres_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f), false);
        desc.setVector3f("points", math::vector3f(2.0f, 0.0f, 0.0f), false);
        desc.setNumber("radiuses", 1.0, false);
        desc.setNumber("radiuses", 0.5, false);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 61);
        EXPECT_NOT_EQ(shape, nullptr);

        shape->setTransform({
            math::vector4f(0.0f, 0.0f, -1.0f, 0.0f),
            math::vector4f(0.0f, 1.0f, 0.0f, 0.0f),
            math::vector4f(1.0f, 0.0f, 0.0f, 0.0f),
            math::vector4f(120.0f, 0.0f, 10.0f, 1.0f)
        });

        const core::RaycastInterface::RaycastResult big = api.raycast->rayCast(math::vector3f(110.0f, 0.0f, 10.0f), math::vector3f(1.0f, 0.0f, 0.0f), 20.0f);
        EXPECT_EQ(big.uniqueId, 61u);
        EXPECT_EQ_F(big.point.x, 119.0f);
        EXPECT_EQ_F(big.point.y, 0.0f);
        EXPECT_EQ_F(big.point.z, 10.0f);
        EXPECT_EQ_F(big.normal.x, -1.0f);
        EXPECT_EQ_F(big.normal.y, 0.0f);
        EXPECT_EQ_F(big.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult small = api.raycast->rayCast(math::vector3f(120.0f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(small.uniqueId, 61u);
        EXPECT_EQ_F(small.point.x, 120.0f);
        EXPECT_EQ_F(small.point.z, 7.5f);
        EXPECT_EQ_F(small.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult unrotated = api.raycast->rayCast(math::vector3f(122.0f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(unrotated.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const core::RaycastInterface::RaycastResult untransformed = api.raycast->rayCast(math::vector3f(2.0f, -5.0f, 0.0f), math::vector3f(0.0f, 1.0f, 0.0f), 10.0f);
        EXPECT_EQ(untransformed.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_statistics_test(const API &api) {
        api.raycast->update(0.0f);
        const core::RaycastInterface::StatInfo initial = api.raycast->getStatistics();
        {
            util::Description spheresDesc;
            spheresDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
            spheresDesc.setVector3f("points", math::vector3f(120.0f, 0.0f, 5.0f));
            spheresDesc.setNumber("radiuses", 1.0);
            const core::RaycastInterface::ShapePtr sphere0 = api.raycast->addShape(spheresDesc, 61);
            const core::RaycastInterface::ShapePtr sphere1 = api.raycast->addShape(spheresDesc, 62);

            util::Description boxesDesc;
            boxesDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
            boxesDesc.setVector3f("points", math::vector3f(120.0f, 10.0f, 5.0f));
            boxesDesc.setVector3f("extents", math::vector3f(0.5f, 0.5f, 0.5f));
            const core::RaycastInterface::ShapePtr box = api.raycast->addShape(boxesDesc, 63);

            util::Description cylindersDesc;
            cylindersDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
            cylindersDesc.setVector3f("points", math::vector3f(120.0f, 20.0f, 5.0f));
            cylindersDesc.setNumber("radiuses", 1.0);
            cylindersDesc.setNumber("heights", 1.0);
            const core::RaycastInterface::ShapePtr cylinder = api.raycast->addShape(cylindersDesc, 64);

            const core::RaycastInterface::StatInfo stats = api.raycast->getStatistics();
            EXPECT_EQ(stats.spheresShapesCount, initial.spheresShapesCount + 2);
            EXPECT_EQ(stats.boxesShapesCount, initial.boxesShapesCount + 1);
            EXPECT_EQ(stats.cylindersShapesCount, initial.cylindersShapesCount + 1);
        }
        api.raycast->update(0.0f);

        const core::RaycastInterface::StatInfo after = api.raycast->getStatistics();
        EXPECT_EQ(after.spheresShapesCount, initial.spheresShapesCount);
        EXPECT_EQ(after.boxesShapesCount, initial.boxesShapesCount);
        EXPECT_EQ(after.cylindersShapesCount, initial.cylindersShapesCount);
        return true;
    }

    bool raycast_oblique_sphere_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        desc.setVector3f("points", math::vector3f(0.0f, -10.0f, 5.0f));
        desc.setNumber("radiuses", 2.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 71);
        EXPECT_NOT_EQ(shape, nullptr);

        const math::vector3f dir = math::vector3f(2.0f / 3.0f, 1.0f / 3.0f, 2.0f / 3.0f);
        const core::RaycastInterface::RaycastResult hit = api.raycast->rayCast(math::vector3f(-0.8f, -11.0f, 1.4f), dir, 10.0f);
        EXPECT_EQ(hit.uniqueId, 71u);
        EXPECT_EQ_F(hit.point.x, 1.2f);
        EXPECT_EQ_F(hit.point.y, -10.0f);
        EXPECT_EQ_F(hit.point.z, 3.4f);
        EXPECT_EQ_F(hit.normal.x, 0.6f);
        EXPECT_EQ_F(hit.normal.y, 0.0f);
        EXPECT_EQ_F(hit.normal.z, -0.8f);

        const core::RaycastInterface::RaycastResult shortMiss = api.raycast->rayCast(math::vector3f(-0.8f, -11.0f, 1.4f), dir, 2.9f);
        EXPECT_EQ(shortMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const math::vector3f tangentDir = math::vector3f(0.6f, 0.0f, 0.8f);
        const math::vector3f nearStart = math::vector3f(0.0f, -10.0f, 5.0f) + math::vector3f(0.8f, 0.0f, -0.6f) * 2.05f - tangentDir * 5.0f;
        const core::RaycastInterface::RaycastResult nearMiss = api.raycast->rayCast(nearStart, tangentDir, 10.0f);
        EXPECT_EQ(nearMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_oblique_box_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(0.5f, -19.5f, 5.5f));
        desc.setVector3f("extents", math::vector3f(1.0f, 1.0f, 1.0f));
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 72);
        EXPECT_NOT_EQ(shape, nullptr);

        const core::RaycastInterface::RaycastResult bottom = api.raycast->rayCast(math::vector3f(-1.5f, -20.5f, 2.5f), math::vector3f(2.0f / 3.0f, 1.0f / 3.0f, 2.0f / 3.0f), 10.0f);
        EXPECT_EQ(bottom.uniqueId, 72u);
        EXPECT_EQ_F(bottom.point.x, 0.5f);
        EXPECT_EQ_F(bottom.point.y, -19.5f);
        EXPECT_EQ_F(bottom.point.z, 4.5f);
        EXPECT_EQ_F(bottom.normal.x, 0.0f);
        EXPECT_EQ_F(bottom.normal.y, 0.0f);
        EXPECT_EQ_F(bottom.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult left = api.raycast->rayCast(math::vector3f(-2.5f, -21.0f, 5.5f), math::vector3f(0.8f, 0.6f, 0.0f), 10.0f);
        EXPECT_EQ(left.uniqueId, 72u);
        EXPECT_EQ_F(left.point.x, -0.5f);
        EXPECT_EQ_F(left.point.y, -19.5f);
        EXPECT_EQ_F(left.point.z, 5.5f);
        EXPECT_EQ_F(left.normal.x, -1.0f);
        EXPECT_EQ_F(left.normal.y, 0.0f);
        EXPECT_EQ_F(left.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult edgeMiss = api.raycast->rayCast(math::vector3f(-3.55f, -19.5f, 2.55f), math::vector3f(0.6f, 0.0f, 0.8f), 10.0f);
        EXPECT_EQ(edgeMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_mixed_shapes_nearest_test(const API &api) {
        util::Description spheresDesc;
        spheresDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        spheresDesc.setNumber("radiuses", 1.0);
        util::Description boxesDesc;
        boxesDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        boxesDesc.setVector3f("extents", math::vector3f(1.0f, 1.0f, 1.0f));

        spheresDesc.setVector3f("points", math::vector3f(140.0f, 0.0f, 10.0f));
        const core::RaycastInterface::ShapePtr farSphere = api.raycast->addShape(spheresDesc, 81);
        boxesDesc.setVector3f("points", math::vector3f(140.5f, 0.5f, 5.5f));
        const core::RaycastInterface::ShapePtr nearBox = api.raycast->addShape(boxesDesc, 82);
        boxesDesc.setVector3f("points", math::vector3f(150.5f, 0.5f, 10.5f));
        const core::RaycastInterface::ShapePtr farBox = api.raycast->addShape(boxesDesc, 83);
        spheresDesc.setVector3f("points", math::vector3f(150.0f, 0.0f, 5.0f));
        const core::RaycastInterface::ShapePtr nearSphere = api.raycast->addShape(spheresDesc, 84);

        const math::vector3f dir = math::vector3f(0.0f, 0.0f, 1.0f);
        const core::RaycastInterface::RaycastResult boxFirst = api.raycast->rayCast(math::vector3f(140.6f, 0.0f, 0.0f), dir, 20.0f);
        EXPECT_EQ(boxFirst.uniqueId, 82u);
        EXPECT_EQ_F(boxFirst.point.z, 4.5f);
        EXPECT_EQ_F(boxFirst.normal.x, 0.0f);
        EXPECT_EQ_F(boxFirst.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult sphereFirst = api.raycast->rayCast(math::vector3f(150.6f, 0.0f, 0.0f), dir, 20.0f);
        EXPECT_EQ(sphereFirst.uniqueId, 84u);
        EXPECT_EQ_F(sphereFirst.point.z, 4.2f);
        EXPECT_EQ_F(sphereFirst.normal.x, 0.6f);
        EXPECT_EQ_F(sphereFirst.normal.z, -0.8f);

        const core::RaycastInterface::RaycastResult sphereAhead = api.raycast->rayCast(math::vector3f(140.6f, 0.0f, 7.0f), dir, 20.0f);
        EXPECT_EQ(sphereAhead.uniqueId, 81u);
        EXPECT_EQ_F(sphereAhead.point.z, 9.2f);
        EXPECT_EQ_F(sphereAhead.normal.x, 0.6f);
        EXPECT_EQ_F(sphereAhead.normal.z, -0.8f);

        const core::RaycastInterface::RaycastResult boxAhead = api.raycast->rayCast(math::vector3f(150.6f, 0.0f, 7.0f), dir, 20.0f);
        EXPECT_EQ(boxAhead.uniqueId, 83u);
        EXPECT_EQ_F(boxAhead.point.z, 9.5f);
        EXPECT_EQ_F(boxAhead.normal.x, 0.0f);
        EXPECT_EQ_F(boxAhead.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult allBehind = api.raycast->rayCast(math::vector3f(140.6f, 0.0f, 12.0f), dir, 20.0f);
        EXPECT_EQ(allBehind.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_cylinder_hit_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        desc.setVector3f("points", math::vector3f(200.0f, 0.0f, 5.0f));
        desc.setNumber("radiuses", 1.0);
        desc.setNumber("heights", 4.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 91);
        EXPECT_NOT_EQ(shape, nullptr);

        const core::RaycastInterface::RaycastResult side = api.raycast->rayCast(math::vector3f(200.0f, 1.5f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 10.0f);
        EXPECT_EQ(side.uniqueId, 91u);
        EXPECT_EQ_F(side.point.x, 200.0f);
        EXPECT_EQ_F(side.point.y, 1.5f);
        EXPECT_EQ_F(side.point.z, 4.0f);
        EXPECT_EQ_F(side.normal.x, 0.0f);
        EXPECT_EQ_F(side.normal.y, 0.0f);
        EXPECT_EQ_F(side.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult oblique = api.raycast->rayCast(math::vector3f(200.6f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 10.0f);
        EXPECT_EQ(oblique.uniqueId, 91u);
        EXPECT_EQ_F(oblique.point.z, 4.2f);
        EXPECT_EQ_F(oblique.normal.x, 0.6f);
        EXPECT_EQ_F(oblique.normal.y, 0.0f);
        EXPECT_EQ_F(oblique.normal.z, -0.8f);

        const core::RaycastInterface::RaycastResult top = api.raycast->rayCast(math::vector3f(200.5f, 10.0f, 5.0f), math::vector3f(0.0f, -1.0f, 0.0f), 20.0f);
        EXPECT_EQ(top.uniqueId, 91u);
        EXPECT_EQ_F(top.point.x, 200.5f);
        EXPECT_EQ_F(top.point.y, 2.0f);
        EXPECT_EQ_F(top.point.z, 5.0f);
        EXPECT_EQ_F(top.normal.x, 0.0f);
        EXPECT_EQ_F(top.normal.y, 1.0f);
        EXPECT_EQ_F(top.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult bottom = api.raycast->rayCast(math::vector3f(200.0f, -10.0f, 5.0f), math::vector3f(0.0f, 1.0f, 0.0f), 20.0f);
        EXPECT_EQ(bottom.uniqueId, 91u);
        EXPECT_EQ_F(bottom.point.y, -2.0f);
        EXPECT_EQ_F(bottom.normal.y, -1.0f);

        const core::RaycastInterface::RaycastResult capEdge = api.raycast->rayCast(math::vector3f(200.0f, 4.0f, 2.0f), math::vector3f(0.0f, -0.6f, 0.8f), 10.0f);
        EXPECT_EQ(capEdge.uniqueId, 91u);
        EXPECT_EQ_F(capEdge.point.y, 2.0f);
        EXPECT_EQ_F(capEdge.point.z, 4.0f + 2.0f / 3.0f);
        EXPECT_EQ_F(capEdge.normal.y, 1.0f);

        const core::RaycastInterface::RaycastResult above = api.raycast->rayCast(math::vector3f(200.0f, 2.5f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(above.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        const core::RaycastInterface::RaycastResult below = api.raycast->rayCast(math::vector3f(200.0f, -2.5f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(below.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        const core::RaycastInterface::RaycastResult outside = api.raycast->rayCast(math::vector3f(201.5f, 10.0f, 5.0f), math::vector3f(0.0f, -1.0f, 0.0f), 20.0f);
        EXPECT_EQ(outside.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        const core::RaycastInterface::RaycastResult shortMiss = api.raycast->rayCast(math::vector3f(200.0f, 0.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 3.9f);
        EXPECT_EQ(shortMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_start_inside_cylinder_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        desc.setVector3f("points", math::vector3f(210.0f, 0.0f, 5.0f));
        desc.setNumber("radiuses", 2.0);
        desc.setNumber("heights", 2.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 92);
        EXPECT_NOT_EQ(shape, nullptr);

        const math::vector3f start = math::vector3f(210.0f, 0.0f, 5.0f);
        const core::RaycastInterface::RaycastResult side = api.raycast->rayCast(start, math::vector3f(1.0f, 0.0f, 0.0f), 5.0f);
        EXPECT_EQ(side.uniqueId, 92u);
        EXPECT_EQ_F(side.point.x, 212.0f);
        EXPECT_EQ_F(side.normal.x, 1.0f);
        EXPECT_EQ_F(side.normal.y, 0.0f);
        EXPECT_EQ_F(side.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult cap = api.raycast->rayCast(start, math::vector3f(0.0f, 1.0f, 0.0f), 5.0f);
        EXPECT_EQ(cap.uniqueId, 92u);
        EXPECT_EQ_F(cap.point.y, 1.0f);
        EXPECT_EQ_F(cap.normal.x, 0.0f);
        EXPECT_EQ_F(cap.normal.y, 1.0f);
        EXPECT_EQ_F(cap.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult shortMiss = api.raycast->rayCast(start, math::vector3f(0.0f, -1.0f, 0.0f), 0.5f);
        EXPECT_EQ(shortMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_rotated_cylinder_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f));
        desc.setNumber("radiuses", 1.0);
        desc.setNumber("heights", 4.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 93);
        EXPECT_NOT_EQ(shape, nullptr);

        const float c = std::cos(MATH_PI / 6.0f);
        const math::vector3f center = math::vector3f(0.0f, 40.0f, 5.0f);
        const math::vector3f radial = math::vector3f(c, 0.5f, 0.0f);
        const math::vector3f axis = math::vector3f(-0.5f, c, 0.0f);
        shape->setTransform({
            math::vector4f(radial, 0.0f),
            math::vector4f(axis, 0.0f),
            math::vector4f(0.0f, 0.0f, 1.0f, 0.0f),
            math::vector4f(center, 1.0f)
        });

        const math::vector3f sideStart = center + axis + radial * 0.6f - math::vector3f(0.0f, 0.0f, 5.0f);
        const core::RaycastInterface::RaycastResult side = api.raycast->rayCast(sideStart, math::vector3f(0.0f, 0.0f, 1.0f), 10.0f);
        EXPECT_EQ(side.uniqueId, 93u);
        EXPECT_EQ_F(side.point.x, sideStart.x);
        EXPECT_EQ_F(side.point.y, sideStart.y);
        EXPECT_EQ_F(side.point.z, 4.2f);
        EXPECT_EQ_F(side.normal.x, 0.6f * c);
        EXPECT_EQ_F(side.normal.y, 0.3f);
        EXPECT_EQ_F(side.normal.z, -0.8f);

        const core::RaycastInterface::RaycastResult cap = api.raycast->rayCast(center + axis * 5.0f + radial * 0.5f, axis * -1.0f, 10.0f);
        const math::vector3f capPoint = center + axis * 2.0f + radial * 0.5f;
        EXPECT_EQ(cap.uniqueId, 93u);
        EXPECT_EQ_F(cap.point.x, capPoint.x);
        EXPECT_EQ_F(cap.point.y, capPoint.y);
        EXPECT_EQ_F(cap.point.z, capPoint.z);
        EXPECT_EQ_F(cap.normal.x, axis.x);
        EXPECT_EQ_F(cap.normal.y, axis.y);
        EXPECT_EQ_F(cap.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult unrotated = api.raycast->rayCast(math::vector3f(0.9f, 41.9f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 10.0f);
        EXPECT_EQ(unrotated.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_shape_set_mask_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        desc.setNumber("radiuses", 1.0);
        desc.setVector3f("points", math::vector3f(240.0f, 0.0f, 5.0f));
        const core::RaycastInterface::ShapePtr front = api.raycast->addShape(desc, 101, 1);
        desc.setVector3f("points", math::vector3f(240.0f, 0.0f, 10.0f));
        const core::RaycastInterface::ShapePtr back = api.raycast->addShape(desc, 102, 1);

        const math::vector3f start = math::vector3f(240.0f, 0.0f, 0.0f);
        const math::vector3f dir = math::vector3f(0.0f, 0.0f, 1.0f);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f, 1).uniqueId, 101u);

        front->setMask(2);
        const core::RaycastInterface::RaycastResult behind = api.raycast->rayCast(start, dir, 20.0f, 1);
        EXPECT_EQ(behind.uniqueId, 102u);
        EXPECT_EQ_F(behind.point.z, 9.0f);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f, 2).uniqueId, 101u);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f).uniqueId, 101u);

        front->setMask(2 | 8);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f, 8 | 16).uniqueId, 101u);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f, 4 | 16).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        front->setMask(0);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 20.0f).uniqueId, 102u);

        front->setMask(1);
        const core::RaycastInterface::RaycastResult restored = api.raycast->rayCast(start, dir, 20.0f, 1);
        EXPECT_EQ(restored.uniqueId, 101u);
        EXPECT_EQ_F(restored.point.x, 240.0f);
        EXPECT_EQ_F(restored.point.y, 0.0f);
        EXPECT_EQ_F(restored.point.z, 4.0f);
        EXPECT_EQ_F(restored.normal.x, 0.0f);
        EXPECT_EQ_F(restored.normal.y, 0.0f);
        EXPECT_EQ_F(restored.normal.z, -1.0f);
        return true;
    }

    bool raycast_transformed_compound_boxes_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(0.0f, 50.0f, 0.0f), false);
        desc.setVector3f("points", math::vector3f(3.0f, 50.0f, 0.5f), false);
        desc.setVector3f("extents", math::vector3f(0.5f, 0.5f, 0.5f), false);
        desc.setVector3f("extents", math::vector3f(0.5f, 0.5f, 1.0f), false);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 111);
        EXPECT_NOT_EQ(shape, nullptr);

        shape->setTransform({
            math::vector4f(0.0f, 0.0f, -1.0f, 0.0f),
            math::vector4f(0.0f, 1.0f, 0.0f, 0.0f),
            math::vector4f(1.0f, 0.0f, 0.0f, 0.0f),
            math::vector4f(300.0f, 0.0f, 10.0f, 1.0f)
        });

        const core::RaycastInterface::RaycastResult longSide = api.raycast->rayCast(math::vector3f(310.0f, 50.0f, 7.0f), math::vector3f(-1.0f, 0.0f, 0.0f), 20.0f);
        EXPECT_EQ(longSide.uniqueId, 111u);
        EXPECT_EQ_F(longSide.point.x, 301.5f);
        EXPECT_EQ_F(longSide.normal.x, 1.0f);
        EXPECT_EQ_F(longSide.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult shortSide = api.raycast->rayCast(math::vector3f(290.0f, 50.0f, 7.0f), math::vector3f(1.0f, 0.0f, 0.0f), 20.0f);
        EXPECT_EQ(shortSide.uniqueId, 111u);
        EXPECT_EQ_F(shortSide.point.x, 299.5f);
        EXPECT_EQ_F(shortSide.normal.x, -1.0f);

        const core::RaycastInterface::RaycastResult front = api.raycast->rayCast(math::vector3f(301.0f, 50.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(front.uniqueId, 111u);
        EXPECT_EQ_F(front.point.z, 6.5f);
        EXPECT_EQ_F(front.normal.x, 0.0f);
        EXPECT_EQ_F(front.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult back = api.raycast->rayCast(math::vector3f(300.0f, 50.0f, 20.0f), math::vector3f(0.0f, 0.0f, -1.0f), 20.0f);
        EXPECT_EQ(back.uniqueId, 111u);
        EXPECT_EQ_F(back.point.z, 10.5f);
        EXPECT_EQ_F(back.normal.z, 1.0f);

        const core::RaycastInterface::RaycastResult unrotated = api.raycast->rayCast(math::vector3f(303.0f, 50.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(unrotated.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        shape->setTransform(math::transform3f::identity());
        const core::RaycastInterface::RaycastResult restored = api.raycast->rayCast(math::vector3f(10.0f, 50.0f, 1.0f), math::vector3f(-1.0f, 0.0f, 0.0f), 20.0f);
        EXPECT_EQ(restored.uniqueId, 111u);
        EXPECT_EQ_F(restored.point.x, 3.5f);
        EXPECT_EQ_F(restored.normal.x, 1.0f);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(310.0f, 50.0f, 7.0f), math::vector3f(-1.0f, 0.0f, 0.0f), 20.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_transformed_compound_cylinders_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 60.0f), false);
        desc.setVector3f("points", math::vector3f(3.0f, 0.0f, 60.0f), false);
        desc.setNumber("radiuses", 1.0, false);
        desc.setNumber("radiuses", 0.5, false);
        desc.setNumber("heights", 1.0, false);
        desc.setNumber("heights", 4.0, false);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 112);
        EXPECT_NOT_EQ(shape, nullptr);

        shape->setTransform({
            math::vector4f(0.0f, 1.0f, 0.0f, 0.0f),
            math::vector4f(-1.0f, 0.0f, 0.0f, 0.0f),
            math::vector4f(0.0f, 0.0f, 1.0f, 0.0f),
            math::vector4f(320.0f, 0.0f, 0.0f, 1.0f)
        });

        const core::RaycastInterface::RaycastResult cap = api.raycast->rayCast(math::vector3f(330.0f, 0.0f, 60.0f), math::vector3f(-1.0f, 0.0f, 0.0f), 20.0f);
        EXPECT_EQ(cap.uniqueId, 112u);
        EXPECT_EQ_F(cap.point.x, 320.5f);
        EXPECT_EQ_F(cap.normal.x, 1.0f);
        EXPECT_EQ_F(cap.normal.y, 0.0f);

        const core::RaycastInterface::RaycastResult side = api.raycast->rayCast(math::vector3f(320.3f, 0.0f, 50.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(side.uniqueId, 112u);
        EXPECT_EQ_F(side.point.z, 59.0f);
        EXPECT_EQ_F(side.normal.x, 0.0f);
        EXPECT_EQ_F(side.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult betweenCaps = api.raycast->rayCast(math::vector3f(320.8f, 0.0f, 50.0f), math::vector3f(0.0f, 0.0f, 1.0f), 20.0f);
        EXPECT_EQ(betweenCaps.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const core::RaycastInterface::RaycastResult nearest = api.raycast->rayCast(math::vector3f(320.0f, -10.0f, 60.0f), math::vector3f(0.0f, 1.0f, 0.0f), 20.0f);
        EXPECT_EQ(nearest.uniqueId, 112u);
        EXPECT_EQ_F(nearest.point.y, -1.0f);
        EXPECT_EQ_F(nearest.normal.y, -1.0f);

        const core::RaycastInterface::RaycastResult farther = api.raycast->rayCast(math::vector3f(320.0f, 10.0f, 60.0f), math::vector3f(0.0f, -1.0f, 0.0f), 20.0f);
        EXPECT_EQ(farther.uniqueId, 112u);
        EXPECT_EQ_F(farther.point.y, 3.5f);
        EXPECT_EQ_F(farther.normal.y, 1.0f);

        shape->setTransform(math::transform3f::identity());
        const core::RaycastInterface::RaycastResult restored = api.raycast->rayCast(math::vector3f(3.0f, 10.0f, 60.0f), math::vector3f(0.0f, -1.0f, 0.0f), 20.0f);
        EXPECT_EQ(restored.uniqueId, 112u);
        EXPECT_EQ_F(restored.point.y, 2.0f);
        EXPECT_EQ_F(restored.normal.y, 1.0f);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(330.0f, 0.0f, 60.0f), math::vector3f(-1.0f, 0.0f, 0.0f), 20.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_tilted_box_all_faces_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(0.5f, 0.0f, 1.0f));
        desc.setVector3f("extents", math::vector3f(1.0f, 0.5f, 1.5f));
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 113);
        EXPECT_NOT_EQ(shape, nullptr);

        const math::transform3f trfm = math::transform3f({1.0f, 0.0f, 0.0f}, MATH_PI / 4.0f).rotated({0.0f, 0.0f, 1.0f}, MATH_PI / 4.0f).translated({2.0f, -20.0f, 3.0f});
        shape->setTransform(trfm);

        const math::vector3f localCenter = math::vector3f(0.5f, 0.0f, 1.0f);
        const math::vector3f halfSizes = math::vector3f(1.0f, 0.5f, 1.5f);
        const math::vector3f center = localCenter.transformed(trfm, true);

        for (int axis = 0; axis < 3; axis++) {
            for (float sign : {-1.0f, 1.0f}) {
                math::vector3f localNormal = math::vector3f(0.0f);
                localNormal.flat[axis] = sign;
                const math::vector3f normal = localNormal.transformed(trfm);
                const math::vector3f face = (localCenter + localNormal * halfSizes.flat[axis]).transformed(trfm, true);

                const core::RaycastInterface::RaycastResult outside = api.raycast->rayCast(face + normal * 5.0f, -1.0f * normal, 10.0f);
                EXPECT_EQ(outside.uniqueId, 113u);
                EXPECT_EQ_F(outside.point.x, face.x);
                EXPECT_EQ_F(outside.point.y, face.y);
                EXPECT_EQ_F(outside.point.z, face.z);
                EXPECT_EQ_F(outside.normal.x, normal.x);
                EXPECT_EQ_F(outside.normal.y, normal.y);
                EXPECT_EQ_F(outside.normal.z, normal.z);

                const core::RaycastInterface::RaycastResult inside = api.raycast->rayCast(center, normal, 10.0f);
                EXPECT_EQ(inside.uniqueId, 113u);
                EXPECT_EQ_F(inside.point.x, face.x);
                EXPECT_EQ_F(inside.point.y, face.y);
                EXPECT_EQ_F(inside.point.z, face.z);
                EXPECT_EQ_F(inside.normal.x, normal.x);
                EXPECT_EQ_F(inside.normal.y, normal.y);
                EXPECT_EQ_F(inside.normal.z, normal.z);

                const core::RaycastInterface::RaycastResult shortMiss = api.raycast->rayCast(face + normal * 5.0f, -1.0f * normal, 4.9f);
                EXPECT_EQ(shortMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
            }
        }

        const math::vector3f alongEdge = math::vector3f(1.0f, -1.0f, 0.0f).normalized(1.0f).transformed(trfm);
        const math::vector3f nearEdge = math::vector3f(-0.55f, -0.55f, 0.7f).transformed(trfm, true);
        const core::RaycastInterface::RaycastResult edgeMiss = api.raycast->rayCast(nearEdge - alongEdge * 5.0f, alongEdge, 10.0f);
        EXPECT_EQ(edgeMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_tilted_cylinder_side_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        desc.setVector3f("points", math::vector3f(0.5f, 0.0f, 1.0f));
        desc.setNumber("radiuses", 1.0);
        desc.setNumber("heights", 3.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 114);
        EXPECT_NOT_EQ(shape, nullptr);

        const math::transform3f trfm = math::transform3f({1.0f, 0.0f, 0.0f}, MATH_PI / 4.0f).rotated({0.0f, 0.0f, 1.0f}, MATH_PI / 4.0f).translated({2.0f, -40.0f, 3.0f});
        shape->setTransform(trfm);

        const math::vector3f localCenter = math::vector3f(0.5f, 0.0f, 1.0f);

        for (int i = 0; i < 8; i++) {
            const float angle = float(i) * MATH_PI / 4.0f;
            const math::vector3f localRadial = math::vector3f(std::cos(angle), 0.0f, std::sin(angle));
            const math::vector3f normal = localRadial.transformed(trfm);

            for (float height : {-1.0f, 0.0f, 1.0f}) {
                const math::vector3f axisPoint = (localCenter + math::vector3f(0.0f, height, 0.0f)).transformed(trfm, true);
                const math::vector3f surface = (localCenter + math::vector3f(0.0f, height, 0.0f) + localRadial).transformed(trfm, true);

                const core::RaycastInterface::RaycastResult outside = api.raycast->rayCast(surface + normal * 5.0f, -1.0f * normal, 10.0f);
                EXPECT_EQ(outside.uniqueId, 114u);
                EXPECT_EQ_F(outside.point.x, surface.x);
                EXPECT_EQ_F(outside.point.y, surface.y);
                EXPECT_EQ_F(outside.point.z, surface.z);
                EXPECT_EQ_F(outside.normal.x, normal.x);
                EXPECT_EQ_F(outside.normal.y, normal.y);
                EXPECT_EQ_F(outside.normal.z, normal.z);

                const core::RaycastInterface::RaycastResult inside = api.raycast->rayCast(axisPoint, normal, 10.0f);
                EXPECT_EQ(inside.uniqueId, 114u);
                EXPECT_EQ_F(inside.point.x, surface.x);
                EXPECT_EQ_F(inside.point.y, surface.y);
                EXPECT_EQ_F(inside.point.z, surface.z);
                EXPECT_EQ_F(inside.normal.x, normal.x);
                EXPECT_EQ_F(inside.normal.y, normal.y);
                EXPECT_EQ_F(inside.normal.z, normal.z);

                const core::RaycastInterface::RaycastResult shortMiss = api.raycast->rayCast(surface + normal * 5.0f, -1.0f * normal, 4.9f);
                EXPECT_EQ(shortMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
            }
        }
        return true;
    }

    bool raycast_tilted_cylinder_caps_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        desc.setVector3f("points", math::vector3f(0.5f, 0.0f, 1.0f));
        desc.setNumber("radiuses", 1.0);
        desc.setNumber("heights", 3.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 115);
        EXPECT_NOT_EQ(shape, nullptr);

        const math::transform3f trfm = math::transform3f({1.0f, 0.0f, 0.0f}, MATH_PI / 4.0f).rotated({0.0f, 0.0f, 1.0f}, MATH_PI / 4.0f).translated({2.0f, -40.0f, 3.0f});
        shape->setTransform(trfm);

        const math::vector3f localCenter = math::vector3f(0.5f, 0.0f, 1.0f);
        const math::vector3f axis = math::vector3f(0.0f, 1.0f, 0.0f).transformed(trfm);

        for (float sign : {-1.0f, 1.0f}) {
            for (float offset : {0.0f, 0.9f}) {
                const math::vector3f normal = axis * sign;
                const math::vector3f start = (localCenter + math::vector3f(offset, 0.0f, 0.0f)).transformed(trfm, true);
                const math::vector3f cap = (localCenter + math::vector3f(offset, 1.5f * sign, 0.0f)).transformed(trfm, true);

                const core::RaycastInterface::RaycastResult outside = api.raycast->rayCast(cap + normal * 5.0f, -1.0f * normal, 10.0f);
                EXPECT_EQ(outside.uniqueId, 115u);
                EXPECT_EQ_F(outside.point.x, cap.x);
                EXPECT_EQ_F(outside.point.y, cap.y);
                EXPECT_EQ_F(outside.point.z, cap.z);
                EXPECT_EQ_F(outside.normal.x, normal.x);
                EXPECT_EQ_F(outside.normal.y, normal.y);
                EXPECT_EQ_F(outside.normal.z, normal.z);

                const core::RaycastInterface::RaycastResult inside = api.raycast->rayCast(start, normal, 10.0f);
                EXPECT_EQ(inside.uniqueId, 115u);
                EXPECT_EQ_F(inside.point.x, cap.x);
                EXPECT_EQ_F(inside.point.y, cap.y);
                EXPECT_EQ_F(inside.point.z, cap.z);
                EXPECT_EQ_F(inside.normal.x, normal.x);
                EXPECT_EQ_F(inside.normal.y, normal.y);
                EXPECT_EQ_F(inside.normal.z, normal.z);

                const core::RaycastInterface::RaycastResult shortMiss = api.raycast->rayCast(cap + normal * 5.0f, -1.0f * normal, 4.9f);
                EXPECT_EQ(shortMiss.uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
            }
        }

        const math::vector3f parallelStart = (localCenter + math::vector3f(1.05f, -5.0f, 0.0f)).transformed(trfm, true);
        EXPECT_EQ(api.raycast->rayCast(parallelStart, axis, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const math::vector3f acrossRim = math::vector3f(1.0f, -1.0f, 0.0f).normalized(1.0f).transformed(trfm);
        const math::vector3f nearRim = (localCenter + math::vector3f(1.05f, 1.55f, 0.0f)).transformed(trfm, true);
        EXPECT_EQ(api.raycast->rayCast(nearRim - acrossRim * 5.0f, acrossRim, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const math::vector3f radial = math::vector3f(1.0f, 0.0f, 0.0f).transformed(trfm);
        const math::vector3f behindStart = localCenter.transformed(trfm, true) + radial * 5.0f;
        EXPECT_EQ(api.raycast->rayCast(behindStart, radial, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_tilted_box_oblique_rays_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(0.5f, 0.0f, 1.0f));
        desc.setVector3f("extents", math::vector3f(1.0f, 0.5f, 1.5f));
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 116);
        EXPECT_NOT_EQ(shape, nullptr);

        const math::transform3f trfm = math::transform3f({1.0f, 0.0f, 0.0f}, MATH_PI / 4.0f).rotated({0.0f, 0.0f, 1.0f}, MATH_PI / 3.0f).translated({2.0f, -60.0f, 3.0f});
        shape->setTransform(trfm);

        const math::vector3f localCenter = math::vector3f(0.5f, 0.0f, 1.0f);
        const math::vector3f halfSizes = math::vector3f(1.0f, 0.5f, 1.5f);

        for (int axis = 0; axis < 3; axis++) {
            for (float sign : {-1.0f, 1.0f}) {
                const int t1 = (axis + 1) % 3;
                const int t2 = (axis + 2) % 3;
                math::vector3f localHit = localCenter;
                localHit.flat[axis] += sign * halfSizes.flat[axis];
                localHit.flat[t1] += 0.4f * halfSizes.flat[t1];
                localHit.flat[t2] -= 0.3f * halfSizes.flat[t2];
                math::vector3f localDir = math::vector3f(0.0f);
                localDir.flat[axis] = -sign * 0.8f;
                localDir.flat[t1] = 0.36f;
                localDir.flat[t2] = -0.48f;
                math::vector3f localNormal = math::vector3f(0.0f);
                localNormal.flat[axis] = sign;

                const math::vector3f hit = localHit.transformed(trfm, true);
                const math::vector3f dir = localDir.transformed(trfm);
                const math::vector3f normal = localNormal.transformed(trfm);

                const core::RaycastInterface::RaycastResult outside = api.raycast->rayCast(hit - dir * 5.0f, dir, 10.0f);
                EXPECT_EQ(outside.uniqueId, 116u);
                EXPECT_EQ_F(outside.point.x, hit.x);
                EXPECT_EQ_F(outside.point.y, hit.y);
                EXPECT_EQ_F(outside.point.z, hit.z);
                EXPECT_EQ_F(outside.normal.x, normal.x);
                EXPECT_EQ_F(outside.normal.y, normal.y);
                EXPECT_EQ_F(outside.normal.z, normal.z);

                const core::RaycastInterface::RaycastResult inside = api.raycast->rayCast(hit + dir * 0.2f, -1.0f * dir, 10.0f);
                EXPECT_EQ(inside.uniqueId, 116u);
                EXPECT_EQ_F(inside.point.x, hit.x);
                EXPECT_EQ_F(inside.point.y, hit.y);
                EXPECT_EQ_F(inside.point.z, hit.z);
                EXPECT_EQ_F(inside.normal.x, normal.x);
                EXPECT_EQ_F(inside.normal.y, normal.y);
                EXPECT_EQ_F(inside.normal.z, normal.z);

                EXPECT_EQ(api.raycast->rayCast(hit - dir * 5.0f, dir, 4.99f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
            }
        }

        const math::vector3f topHit = math::vector3f(1.4f, 0.5f, 1.0f).transformed(trfm, true);
        const math::vector3f topDir = math::vector3f(-0.48f, -0.64f, 0.6f).transformed(trfm);
        const math::vector3f topNormal = math::vector3f(0.0f, 1.0f, 0.0f).transformed(trfm);
        const core::RaycastInterface::RaycastResult top = api.raycast->rayCast(topHit - topDir * 5.0f, topDir, 10.0f);
        EXPECT_EQ(top.uniqueId, 116u);
        EXPECT_EQ_F(top.point.x, topHit.x);
        EXPECT_EQ_F(top.point.y, topHit.y);
        EXPECT_EQ_F(top.point.z, topHit.z);
        EXPECT_EQ_F(top.normal.x, topNormal.x);
        EXPECT_EQ_F(top.normal.y, topNormal.y);
        EXPECT_EQ_F(top.normal.z, topNormal.z);
        return true;
    }

    bool raycast_mixed_shapes_with_cylinders_nearest_test(const API &api) {
        util::Description cylindersDesc;
        cylindersDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        cylindersDesc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f));
        cylindersDesc.setNumber("radiuses", 1.0);
        cylindersDesc.setNumber("heights", 2.0);
        util::Description boxesDesc;
        boxesDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        boxesDesc.setVector3f("extents", math::vector3f(1.0f, 1.0f, 1.0f));

        const math::transform3f facingZ = math::transform3f({1.0f, 0.0f, 0.0f}, MATH_PI / 2.0f);
        const core::RaycastInterface::ShapePtr nearCylinder = api.raycast->addShape(cylindersDesc, 121, 2);
        nearCylinder->setTransform(facingZ.translated({400.0f, 70.0f, 5.0f}));
        boxesDesc.setVector3f("points", math::vector3f(400.5f, 70.5f, 10.5f));
        const core::RaycastInterface::ShapePtr farBox = api.raycast->addShape(boxesDesc, 122, 1);
        boxesDesc.setVector3f("points", math::vector3f(410.5f, 70.5f, 5.5f));
        const core::RaycastInterface::ShapePtr nearBox = api.raycast->addShape(boxesDesc, 123, 1);
        const core::RaycastInterface::ShapePtr farCylinder = api.raycast->addShape(cylindersDesc, 124, 2);
        farCylinder->setTransform(facingZ.translated({410.0f, 70.0f, 10.0f}));

        const math::vector3f dir = math::vector3f(0.0f, 0.0f, 1.0f);
        const core::RaycastInterface::RaycastResult cylinderFirst = api.raycast->rayCast(math::vector3f(400.5f, 70.0f, 0.0f), dir, 20.0f);
        EXPECT_EQ(cylinderFirst.uniqueId, 121u);
        EXPECT_EQ_F(cylinderFirst.point.x, 400.5f);
        EXPECT_EQ_F(cylinderFirst.point.y, 70.0f);
        EXPECT_EQ_F(cylinderFirst.point.z, 4.0f);
        EXPECT_EQ_F(cylinderFirst.normal.x, 0.0f);
        EXPECT_EQ_F(cylinderFirst.normal.y, 0.0f);
        EXPECT_EQ_F(cylinderFirst.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult boxFirst = api.raycast->rayCast(math::vector3f(410.5f, 70.0f, 0.0f), dir, 20.0f);
        EXPECT_EQ(boxFirst.uniqueId, 123u);
        EXPECT_EQ_F(boxFirst.point.z, 4.5f);

        const core::RaycastInterface::RaycastResult boxAhead = api.raycast->rayCast(math::vector3f(400.5f, 70.0f, 7.0f), dir, 20.0f);
        EXPECT_EQ(boxAhead.uniqueId, 122u);
        EXPECT_EQ_F(boxAhead.point.z, 9.5f);

        const core::RaycastInterface::RaycastResult cylinderAhead = api.raycast->rayCast(math::vector3f(410.5f, 70.0f, 7.0f), dir, 20.0f);
        EXPECT_EQ(cylinderAhead.uniqueId, 124u);
        EXPECT_EQ_F(cylinderAhead.point.z, 9.0f);
        EXPECT_EQ_F(cylinderAhead.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult masked = api.raycast->rayCast(math::vector3f(400.5f, 70.0f, 0.0f), dir, 20.0f, 1);
        EXPECT_EQ(masked.uniqueId, 122u);
        EXPECT_EQ_F(masked.point.z, 9.5f);
        EXPECT_EQ_F(masked.normal.z, -1.0f);

        nearCylinder->setEnabled(false);
        const core::RaycastInterface::RaycastResult disabled = api.raycast->rayCast(math::vector3f(400.5f, 70.0f, 0.0f), dir, 20.0f);
        EXPECT_EQ(disabled.uniqueId, 122u);
        EXPECT_EQ_F(disabled.point.z, 9.5f);
        return true;
    }

    bool raycast_cylinder_inside_sphere_nearest_test(const API &api) {
        util::Description spheresDesc;
        spheresDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        spheresDesc.setVector3f("points", math::vector3f(420.0f, 70.0f, 5.0f));
        spheresDesc.setNumber("radiuses", 3.0);
        const core::RaycastInterface::ShapePtr sphere = api.raycast->addShape(spheresDesc, 125, 1);
        util::Description cylindersDesc;
        cylindersDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        cylindersDesc.setVector3f("points", math::vector3f(420.0f, 70.0f, 5.0f));
        cylindersDesc.setNumber("radiuses", 1.0);
        cylindersDesc.setNumber("heights", 2.0);
        const core::RaycastInterface::ShapePtr cylinder = api.raycast->addShape(cylindersDesc, 126, 2);

        const math::vector3f center = math::vector3f(420.0f, 70.0f, 5.0f);
        const math::vector3f dir = math::vector3f(1.0f, 0.0f, 0.0f);
        const core::RaycastInterface::RaycastResult side = api.raycast->rayCast(center, dir, 10.0f);
        EXPECT_EQ(side.uniqueId, 126u);
        EXPECT_EQ_F(side.point.x, 421.0f);
        EXPECT_EQ_F(side.point.y, 70.0f);
        EXPECT_EQ_F(side.point.z, 5.0f);
        EXPECT_EQ_F(side.normal.x, 1.0f);
        EXPECT_EQ_F(side.normal.y, 0.0f);
        EXPECT_EQ_F(side.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult cap = api.raycast->rayCast(math::vector3f(420.5f, 70.0f, 5.0f), math::vector3f(0.0f, 1.0f, 0.0f), 10.0f);
        EXPECT_EQ(cap.uniqueId, 126u);
        EXPECT_EQ_F(cap.point.x, 420.5f);
        EXPECT_EQ_F(cap.point.y, 71.0f);
        EXPECT_EQ_F(cap.normal.y, 1.0f);

        const core::RaycastInterface::RaycastResult masked = api.raycast->rayCast(center, dir, 10.0f, 1);
        EXPECT_EQ(masked.uniqueId, 125u);
        EXPECT_EQ_F(masked.point.x, 423.0f);
        EXPECT_EQ_F(masked.normal.x, 1.0f);

        cylinder->setEnabled(false);
        const core::RaycastInterface::RaycastResult disabled = api.raycast->rayCast(center, dir, 10.0f);
        EXPECT_EQ(disabled.uniqueId, 125u);
        EXPECT_EQ_F(disabled.point.x, 423.0f);
        EXPECT_EQ_F(disabled.normal.x, 1.0f);
        return true;
    }

    bool raycast_rotated_cylinder_overlapping_box_test(const API &api) {
        util::Description cylindersDesc;
        cylindersDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        cylindersDesc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f));
        cylindersDesc.setNumber("radiuses", 1.0);
        cylindersDesc.setNumber("heights", 4.0);
        const core::RaycastInterface::ShapePtr cylinder = api.raycast->addShape(cylindersDesc, 127);
        const math::transform3f trfm = math::transform3f({0.0f, 0.0f, 1.0f}, MATH_PI / 4.0f).translated({0.0f, 70.0f, 5.0f});
        cylinder->setTransform(trfm);
        util::Description boxesDesc;
        boxesDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        boxesDesc.setVector3f("points", math::vector3f(0.5f, 70.0f, 5.5f));
        boxesDesc.setVector3f("extents", math::vector3f(0.5f, 1.0f, 1.0f));
        const core::RaycastInterface::ShapePtr box = api.raycast->addShape(boxesDesc, 128);

        const math::vector3f center = math::vector3f(0.0f, 70.0f, 5.0f);
        const math::vector3f radial = math::vector3f(1.0f, 0.0f, 0.0f).transformed(trfm);
        const math::vector3f dir = math::vector3f(0.0f, 0.0f, 1.0f);
        const float h = std::sqrt(1.0f - 0.81f);

        const core::RaycastInterface::RaycastResult onAxis = api.raycast->rayCast(center - dir * 5.0f, dir, 10.0f);
        EXPECT_EQ(onAxis.uniqueId, 127u);
        EXPECT_EQ_F(onAxis.point.z, 4.0f);
        EXPECT_EQ_F(onAxis.normal.z, -1.0f);

        const math::vector3f cylinderStart = center - radial * 0.9f - dir * 5.0f;
        const core::RaycastInterface::RaycastResult cylinderSide = api.raycast->rayCast(cylinderStart, dir, 10.0f);
        EXPECT_EQ(cylinderSide.uniqueId, 127u);
        EXPECT_EQ_F(cylinderSide.point.x, cylinderStart.x);
        EXPECT_EQ_F(cylinderSide.point.y, cylinderStart.y);
        EXPECT_EQ_F(cylinderSide.point.z, 5.0f - h);
        EXPECT_EQ_F(cylinderSide.normal.x, -0.9f * radial.x);
        EXPECT_EQ_F(cylinderSide.normal.y, -0.9f * radial.y);
        EXPECT_EQ_F(cylinderSide.normal.z, -h);

        const math::vector3f boxStart = center + radial * 0.9f - dir * 5.0f;
        const core::RaycastInterface::RaycastResult boxFace = api.raycast->rayCast(boxStart, dir, 10.0f);
        EXPECT_EQ(boxFace.uniqueId, 128u);
        EXPECT_EQ_F(boxFace.point.x, boxStart.x);
        EXPECT_EQ_F(boxFace.point.y, boxStart.y);
        EXPECT_EQ_F(boxFace.point.z, 4.5f);
        EXPECT_EQ_F(boxFace.normal.x, 0.0f);
        EXPECT_EQ_F(boxFace.normal.y, 0.0f);
        EXPECT_EQ_F(boxFace.normal.z, -1.0f);
        return true;
    }

    bool raycast_exact_length_sphere_cylinder_test(const API &api) {
        util::Description sphereDesc;
        sphereDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        sphereDesc.setVector3f("points", math::vector3f(500.0f, 100.0f, 5.0f));
        sphereDesc.setNumber("radiuses", 1.0);
        const core::RaycastInterface::ShapePtr sphere = api.raycast->addShape(sphereDesc, 131);
        util::Description cylinderDesc;
        cylinderDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        cylinderDesc.setVector3f("points", math::vector3f(510.0f, 100.0f, 5.0f));
        cylinderDesc.setNumber("radiuses", 1.0);
        cylinderDesc.setNumber("heights", 4.0);
        const core::RaycastInterface::ShapePtr cylinder = api.raycast->addShape(cylinderDesc, 132);

        const math::vector3f forward = math::vector3f(0.0f, 0.0f, 1.0f);
        const math::vector3f sphereStart = math::vector3f(500.0f, 100.0f, 0.0f);
        const core::RaycastInterface::RaycastResult sphereHit = api.raycast->rayCast(sphereStart, forward, 4.0f);
        EXPECT_EQ(sphereHit.uniqueId, 131u);
        EXPECT_EQ_F(sphereHit.point.z, 4.0f);
        EXPECT_EQ_F(sphereHit.normal.z, -1.0f);
        EXPECT_EQ(api.raycast->rayCast(sphereStart, forward, 3.99f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(sphereStart, forward, 4.0f, 0).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const math::vector3f sideStart = math::vector3f(510.0f, 100.0f, 0.0f);
        const core::RaycastInterface::RaycastResult sideHit = api.raycast->rayCast(sideStart, forward, 4.0f);
        EXPECT_EQ(sideHit.uniqueId, 132u);
        EXPECT_EQ_F(sideHit.point.z, 4.0f);
        EXPECT_EQ_F(sideHit.normal.z, -1.0f);
        EXPECT_EQ(api.raycast->rayCast(sideStart, forward, 3.99f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(sideStart, forward, 4.0f, 0).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const math::vector3f down = math::vector3f(0.0f, -1.0f, 0.0f);
        const math::vector3f capStart = math::vector3f(510.5f, 105.0f, 5.0f);
        const core::RaycastInterface::RaycastResult capHit = api.raycast->rayCast(capStart, down, 3.0f);
        EXPECT_EQ(capHit.uniqueId, 132u);
        EXPECT_EQ_F(capHit.point.x, 510.5f);
        EXPECT_EQ_F(capHit.point.y, 102.0f);
        EXPECT_EQ_F(capHit.normal.y, 1.0f);
        EXPECT_EQ(api.raycast->rayCast(capStart, down, 2.99f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(capStart, down, 3.0f, 0).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_exact_length_boxes_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(520.5f, 100.5f, 5.5f));
        desc.setVector3f("extents", math::vector3f(1.0f, 1.0f, 1.0f));
        const core::RaycastInterface::ShapePtr box = api.raycast->addShape(desc, 133);
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 1.5f));
        desc.setVector3f("extents", math::vector3f(0.5f, 0.5f, 2.0f));
        const core::RaycastInterface::ShapePtr rotated = api.raycast->addShape(desc, 134);
        rotated->setTransform({
            math::vector4f(0.0f, 0.0f, -1.0f, 0.0f),
            math::vector4f(0.0f, 1.0f, 0.0f, 0.0f),
            math::vector4f(1.0f, 0.0f, 0.0f, 0.0f),
            math::vector4f(530.0f, 100.0f, 5.0f, 1.0f)
        });

        const math::vector3f forward = math::vector3f(0.0f, 0.0f, 1.0f);
        const math::vector3f boxStart = math::vector3f(520.0f, 100.0f, 0.0f);
        const core::RaycastInterface::RaycastResult boxHit = api.raycast->rayCast(boxStart, forward, 4.5f);
        EXPECT_EQ(boxHit.uniqueId, 133u);
        EXPECT_EQ_F(boxHit.point.z, 4.5f);
        EXPECT_EQ_F(boxHit.normal.z, -1.0f);
        EXPECT_EQ(api.raycast->rayCast(boxStart, forward, 4.49f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(boxStart, forward, 4.5f, 0).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const math::vector3f rotatedStart = math::vector3f(532.0f, 100.0f, 0.0f);
        const core::RaycastInterface::RaycastResult rotatedHit = api.raycast->rayCast(rotatedStart, forward, 4.5f);
        EXPECT_EQ(rotatedHit.uniqueId, 134u);
        EXPECT_EQ_F(rotatedHit.point.x, 532.0f);
        EXPECT_EQ_F(rotatedHit.point.z, 4.5f);
        EXPECT_EQ_F(rotatedHit.normal.x, 0.0f);
        EXPECT_EQ_F(rotatedHit.normal.z, -1.0f);
        EXPECT_EQ(api.raycast->rayCast(rotatedStart, forward, 4.49f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(rotatedStart, forward, 4.5f, 0).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_exact_length_start_inside_test(const API &api) {
        util::Description sphereDesc;
        sphereDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        sphereDesc.setVector3f("points", math::vector3f(540.0f, 100.0f, 5.0f));
        sphereDesc.setNumber("radiuses", 2.0);
        const core::RaycastInterface::ShapePtr sphere = api.raycast->addShape(sphereDesc, 135);
        util::Description boxDesc;
        boxDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        boxDesc.setVector3f("points", math::vector3f(550.5f, 100.5f, 5.5f));
        boxDesc.setVector3f("extents", math::vector3f(1.0f, 1.0f, 1.0f));
        const core::RaycastInterface::ShapePtr box = api.raycast->addShape(boxDesc, 136);
        util::Description cylinderDesc;
        cylinderDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        cylinderDesc.setVector3f("points", math::vector3f(560.0f, 100.0f, 5.0f));
        cylinderDesc.setNumber("radiuses", 2.0);
        cylinderDesc.setNumber("heights", 2.0);
        const core::RaycastInterface::ShapePtr cylinder = api.raycast->addShape(cylinderDesc, 137);

        const math::vector3f right = math::vector3f(1.0f, 0.0f, 0.0f);
        const math::vector3f sphereStart = math::vector3f(540.0f, 100.0f, 5.0f);
        const core::RaycastInterface::RaycastResult sphereHit = api.raycast->rayCast(sphereStart, right, 2.0f);
        EXPECT_EQ(sphereHit.uniqueId, 135u);
        EXPECT_EQ_F(sphereHit.point.x, 542.0f);
        EXPECT_EQ_F(sphereHit.normal.x, 1.0f);
        EXPECT_EQ(api.raycast->rayCast(sphereStart, right, 1.99f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(sphereStart, right, 2.0f, 0).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const math::vector3f boxStart = math::vector3f(550.0f, 100.0f, 5.0f);
        const core::RaycastInterface::RaycastResult boxHit = api.raycast->rayCast(boxStart, right, 1.5f);
        EXPECT_EQ(boxHit.uniqueId, 136u);
        EXPECT_EQ_F(boxHit.point.x, 551.5f);
        EXPECT_EQ_F(boxHit.normal.x, 1.0f);
        EXPECT_EQ(api.raycast->rayCast(boxStart, right, 1.49f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(boxStart, right, 1.5f, 0).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        const math::vector3f cylinderStart = math::vector3f(560.0f, 100.0f, 5.0f);
        const core::RaycastInterface::RaycastResult cylinderHit = api.raycast->rayCast(cylinderStart, right, 2.0f);
        EXPECT_EQ(cylinderHit.uniqueId, 137u);
        EXPECT_EQ_F(cylinderHit.point.x, 562.0f);
        EXPECT_EQ_F(cylinderHit.normal.x, 1.0f);
        EXPECT_EQ(api.raycast->rayCast(cylinderStart, right, 1.99f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(cylinderStart, right, 2.0f, 0).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_tangent_sphere_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        desc.setVector3f("points", math::vector3f(600.0f, -100.0f, 5.0f));
        desc.setNumber("radiuses", 1.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 141);

        const math::vector3f forward = math::vector3f(0.0f, 0.0f, 1.0f);
        const core::RaycastInterface::RaycastResult tangent = api.raycast->rayCast(math::vector3f(601.0f, -100.0f, 0.0f), forward, 10.0f);
        EXPECT_EQ(tangent.uniqueId, 141u);
        EXPECT_EQ_F(tangent.point.x, 601.0f);
        EXPECT_EQ_F(tangent.point.y, -100.0f);
        EXPECT_EQ_F(tangent.point.z, 5.0f);
        EXPECT_EQ_F(tangent.normal.x, 1.0f);
        EXPECT_EQ_F(tangent.normal.y, 0.0f);
        EXPECT_EQ_F(tangent.normal.z, 0.0f);

        EXPECT_EQ(api.raycast->rayCast(math::vector3f(601.01f, -100.0f, 0.0f), forward, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_grazing_box_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(620.0f, -100.0f, 5.0f));
        desc.setVector3f("extents", math::vector3f(1.0f, 1.0f, 1.0f));
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 142);

        const math::vector3f forward = math::vector3f(0.0f, 0.0f, 1.0f);
        const core::RaycastInterface::RaycastResult minFace = api.raycast->rayCast(math::vector3f(619.0f, -100.0f, 0.0f), forward, 10.0f);
        EXPECT_EQ(minFace.uniqueId, 142u);
        EXPECT_EQ_F(minFace.point.x, 619.0f);
        EXPECT_EQ_F(minFace.point.y, -100.0f);
        EXPECT_EQ_F(minFace.point.z, 4.0f);
        EXPECT_EQ_F(minFace.normal.x, 0.0f);
        EXPECT_EQ_F(minFace.normal.y, 0.0f);
        EXPECT_EQ_F(minFace.normal.z, -1.0f);

        const math::vector3f right = math::vector3f(1.0f, 0.0f, 0.0f);
        const core::RaycastInterface::RaycastResult maxFace = api.raycast->rayCast(math::vector3f(610.0f, -99.0f, 5.0f), right, 20.0f);
        EXPECT_EQ(maxFace.uniqueId, 142u);
        EXPECT_EQ_F(maxFace.point.x, 619.0f);
        EXPECT_EQ_F(maxFace.point.y, -99.0f);
        EXPECT_EQ_F(maxFace.point.z, 5.0f);
        EXPECT_EQ_F(maxFace.normal.x, -1.0f);
        EXPECT_EQ_F(maxFace.normal.y, 0.0f);
        EXPECT_EQ_F(maxFace.normal.z, 0.0f);

        const math::vector3f backward = math::vector3f(0.0f, 0.0f, -1.0f);
        const core::RaycastInterface::RaycastResult edge = api.raycast->rayCast(math::vector3f(621.0f, -101.0f, 10.0f), backward, 10.0f);
        EXPECT_EQ(edge.uniqueId, 142u);
        EXPECT_EQ_F(edge.point.x, 621.0f);
        EXPECT_EQ_F(edge.point.y, -101.0f);
        EXPECT_EQ_F(edge.point.z, 6.0f);
        EXPECT_EQ_F(edge.normal.x, 0.0f);
        EXPECT_EQ_F(edge.normal.y, 0.0f);
        EXPECT_EQ_F(edge.normal.z, 1.0f);

        EXPECT_EQ(api.raycast->rayCast(math::vector3f(618.99f, -100.0f, 0.0f), forward, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(610.0f, -98.99f, 5.0f), right, 20.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(621.01f, -101.01f, 10.0f), backward, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_tangent_cylinder_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        desc.setVector3f("points", math::vector3f(640.0f, -100.0f, 5.0f));
        desc.setNumber("radiuses", 1.0);
        desc.setNumber("heights", 4.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 143);

        const math::vector3f forward = math::vector3f(0.0f, 0.0f, 1.0f);
        const core::RaycastInterface::RaycastResult side = api.raycast->rayCast(math::vector3f(641.0f, -100.0f, 0.0f), forward, 10.0f);
        EXPECT_EQ(side.uniqueId, 143u);
        EXPECT_EQ_F(side.point.x, 641.0f);
        EXPECT_EQ_F(side.point.y, -100.0f);
        EXPECT_EQ_F(side.point.z, 5.0f);
        EXPECT_EQ_F(side.normal.x, 1.0f);
        EXPECT_EQ_F(side.normal.y, 0.0f);
        EXPECT_EQ_F(side.normal.z, 0.0f);

        const math::vector3f up = math::vector3f(0.0f, 1.0f, 0.0f);
        const core::RaycastInterface::RaycastResult rim = api.raycast->rayCast(math::vector3f(641.0f, -105.0f, 5.0f), up, 10.0f);
        EXPECT_EQ(rim.uniqueId, 143u);
        EXPECT_EQ_F(rim.point.x, 641.0f);
        EXPECT_EQ_F(rim.point.y, -102.0f);
        EXPECT_EQ_F(rim.point.z, 5.0f);
        EXPECT_EQ_F(rim.normal.x, 0.0f);
        EXPECT_EQ_F(rim.normal.y, -1.0f);
        EXPECT_EQ_F(rim.normal.z, 0.0f);

        const core::RaycastInterface::RaycastResult capPlane = api.raycast->rayCast(math::vector3f(640.0f, -98.0f, 0.0f), forward, 10.0f);
        EXPECT_EQ(capPlane.uniqueId, 143u);
        EXPECT_EQ_F(capPlane.point.x, 640.0f);
        EXPECT_EQ_F(capPlane.point.y, -98.0f);
        EXPECT_EQ_F(capPlane.point.z, 4.0f);
        EXPECT_EQ_F(capPlane.normal.x, 0.0f);
        EXPECT_EQ_F(capPlane.normal.y, 0.0f);
        EXPECT_EQ_F(capPlane.normal.z, -1.0f);

        EXPECT_EQ(api.raycast->rayCast(math::vector3f(641.01f, -100.0f, 0.0f), forward, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(641.01f, -105.0f, 5.0f), up, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(640.0f, -97.99f, 0.0f), forward, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_grazing_rotated_box_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f));
        desc.setVector3f("extents", math::vector3f(1.0f, 2.0f, 0.5f));
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 144);
        shape->setTransform({
            math::vector4f(1.0f, 0.0f, 0.0f, 0.0f),
            math::vector4f(0.0f, 0.0f, 1.0f, 0.0f),
            math::vector4f(0.0f, -1.0f, 0.0f, 0.0f),
            math::vector4f(660.0f, -100.0f, 5.0f, 1.0f)
        });

        const math::vector3f forward = math::vector3f(0.0f, 0.0f, 1.0f);
        const core::RaycastInterface::RaycastResult face = api.raycast->rayCast(math::vector3f(660.0f, -99.5f, 0.0f), forward, 10.0f);
        EXPECT_EQ(face.uniqueId, 144u);
        EXPECT_EQ_F(face.point.x, 660.0f);
        EXPECT_EQ_F(face.point.y, -99.5f);
        EXPECT_EQ_F(face.point.z, 3.0f);
        EXPECT_EQ_F(face.normal.x, 0.0f);
        EXPECT_EQ_F(face.normal.y, 0.0f);
        EXPECT_EQ_F(face.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult edge = api.raycast->rayCast(math::vector3f(659.0f, -100.5f, 0.0f), forward, 10.0f);
        EXPECT_EQ(edge.uniqueId, 144u);
        EXPECT_EQ_F(edge.point.x, 659.0f);
        EXPECT_EQ_F(edge.point.y, -100.5f);
        EXPECT_EQ_F(edge.point.z, 3.0f);
        EXPECT_EQ_F(edge.normal.x, 0.0f);
        EXPECT_EQ_F(edge.normal.y, 0.0f);
        EXPECT_EQ_F(edge.normal.z, -1.0f);

        EXPECT_EQ(api.raycast->rayCast(math::vector3f(660.0f, -99.49f, 0.0f), forward, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(658.99f, -100.51f, 0.0f), forward, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_tangent_rotated_cylinder_test(const API &api) {
        util::Description desc;
        desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        desc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f));
        desc.setNumber("radiuses", 1.0);
        desc.setNumber("heights", 4.0);
        const core::RaycastInterface::ShapePtr shape = api.raycast->addShape(desc, 145);
        shape->setTransform({
            math::vector4f(1.0f, 0.0f, 0.0f, 0.0f),
            math::vector4f(0.0f, 0.0f, 1.0f, 0.0f),
            math::vector4f(0.0f, -1.0f, 0.0f, 0.0f),
            math::vector4f(680.0f, -100.0f, 5.0f, 1.0f)
        });

        const math::vector3f up = math::vector3f(0.0f, 1.0f, 0.0f);
        const core::RaycastInterface::RaycastResult side = api.raycast->rayCast(math::vector3f(681.0f, -105.0f, 5.0f), up, 10.0f);
        EXPECT_EQ(side.uniqueId, 145u);
        EXPECT_EQ_F(side.point.x, 681.0f);
        EXPECT_EQ_F(side.point.y, -100.0f);
        EXPECT_EQ_F(side.point.z, 5.0f);
        EXPECT_EQ_F(side.normal.x, 1.0f);
        EXPECT_EQ_F(side.normal.y, 0.0f);
        EXPECT_EQ_F(side.normal.z, 0.0f);

        const math::vector3f forward = math::vector3f(0.0f, 0.0f, 1.0f);
        const core::RaycastInterface::RaycastResult rim = api.raycast->rayCast(math::vector3f(681.0f, -100.0f, 0.0f), forward, 10.0f);
        EXPECT_EQ(rim.uniqueId, 145u);
        EXPECT_EQ_F(rim.point.x, 681.0f);
        EXPECT_EQ_F(rim.point.y, -100.0f);
        EXPECT_EQ_F(rim.point.z, 3.0f);
        EXPECT_EQ_F(rim.normal.x, 0.0f);
        EXPECT_EQ_F(rim.normal.y, 0.0f);
        EXPECT_EQ_F(rim.normal.z, -1.0f);

        const core::RaycastInterface::RaycastResult capPlane = api.raycast->rayCast(math::vector3f(680.0f, -105.0f, 7.0f), up, 10.0f);
        EXPECT_EQ(capPlane.uniqueId, 145u);
        EXPECT_EQ_F(capPlane.point.x, 680.0f);
        EXPECT_EQ_F(capPlane.point.y, -101.0f);
        EXPECT_EQ_F(capPlane.point.z, 7.0f);
        EXPECT_EQ_F(capPlane.normal.x, 0.0f);
        EXPECT_EQ_F(capPlane.normal.y, -1.0f);
        EXPECT_EQ_F(capPlane.normal.z, 0.0f);

        EXPECT_EQ(api.raycast->rayCast(math::vector3f(681.01f, -105.0f, 5.0f), up, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(681.01f, -100.0f, 0.0f), forward, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(680.0f, -105.0f, 7.01f), up, 10.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
        return true;
    }

    bool raycast_many_shapes_along_long_ray_test(const API &api) {
        util::Description spheresDesc;
        spheresDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        spheresDesc.setNumber("radiuses", 0.3);

        std::vector<core::RaycastInterface::ShapePtr> around;
        for (float x = 396.0f; x < 500.0f; x += 1.0f) {
            for (const math::vector3f offset : {math::vector3f(0.0f, 1.0f, 0.0f), math::vector3f(0.0f, -1.0f, 0.0f), math::vector3f(0.0f, 0.0f, 1.0f)}) {
                spheresDesc.setVector3f("points", math::vector3f(x, 200.0f, 0.0f) + offset);
                around.emplace_back(api.raycast->addShape(spheresDesc, 120));
            }
        }

        spheresDesc.setNumber("radiuses", 0.5);
        spheresDesc.setVector3f("points", math::vector3f(410.0f, 200.0f, 0.0f));
        core::RaycastInterface::ShapePtr removed = api.raycast->addShape(spheresDesc, 121);
        removed = nullptr;
        api.raycast->update(0.0f);

        spheresDesc.setVector3f("points", math::vector3f(420.0f, 200.0f, 0.0f));
        const core::RaycastInterface::ShapePtr masked = api.raycast->addShape(spheresDesc, 122, 2);
        spheresDesc.setVector3f("points", math::vector3f(430.0f, 200.0f, 0.0f));
        const core::RaycastInterface::ShapePtr nearSphere = api.raycast->addShape(spheresDesc, 123, 1);

        util::Description cylinderDesc;
        cylinderDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        cylinderDesc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f));
        cylinderDesc.setNumber("radiuses", 0.5);
        cylinderDesc.setNumber("heights", 2.0);
        const core::RaycastInterface::ShapePtr cylinder = api.raycast->addShape(cylinderDesc, 124);
        cylinder->setTransform(math::transform3f({0.0f, 0.0f, 1.0f}, MATH_PI / 2.0f).translated({450.0f, 200.0f, 0.0f}));

        util::Description boxDesc;
        boxDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        boxDesc.setVector3f("points", math::vector3f(470.0f, 200.0f, 0.0f));
        boxDesc.setVector3f("extents", math::vector3f(5.0f, 5.0f, 5.0f));
        const core::RaycastInterface::ShapePtr bigBox = api.raycast->addShape(boxDesc, 125);

        const math::vector3f start = math::vector3f(395.0f, 200.0f, 0.0f);
        const math::vector3f dir = math::vector3f(1.0f, 0.0f, 0.0f);
        const core::RaycastInterface::RaycastResult sphereHit = api.raycast->rayCast(start, dir, 100.0f, 1);
        EXPECT_EQ(sphereHit.uniqueId, 123u);
        EXPECT_EQ_F(sphereHit.point.x, 429.5f);

        const core::RaycastInterface::RaycastResult maskedHit = api.raycast->rayCast(start, dir, 100.0f, 2);
        EXPECT_EQ(maskedHit.uniqueId, 122u);
        EXPECT_EQ_F(maskedHit.point.x, 419.5f);

        nearSphere->setEnabled(false);
        const core::RaycastInterface::RaycastResult cylinderHit = api.raycast->rayCast(start, dir, 100.0f, 1);
        EXPECT_EQ(cylinderHit.uniqueId, 124u);
        EXPECT_EQ_F(cylinderHit.point.x, 449.0f);
        EXPECT_EQ_F(cylinderHit.normal.x, -1.0f);

        cylinder->setEnabled(false);
        const core::RaycastInterface::RaycastResult boxHit = api.raycast->rayCast(start, dir, 100.0f, 1);
        EXPECT_EQ(boxHit.uniqueId, 125u);
        EXPECT_EQ_F(boxHit.point.x, 465.0f);
        EXPECT_EQ_F(boxHit.normal.x, -1.0f);
        EXPECT_EQ(api.raycast->rayCast(start, dir, 60.0f, 1).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);

        nearSphere->setEnabled(true);
        cylinder->setEnabled(true);
        const core::RaycastInterface::RaycastResult backHit = api.raycast->rayCast(math::vector3f(500.0f, 200.0f, 0.0f), dir * -1.0f, 100.0f, 1);
        EXPECT_EQ(backHit.uniqueId, 125u);
        EXPECT_EQ_F(backHit.point.x, 475.0f);
        EXPECT_EQ_F(backHit.normal.x, 1.0f);

        nearSphere->setTransform(math::transform3f::identity().translated(math::vector3f(0.0f, 5.0f, 0.0f)));
        EXPECT_EQ(api.raycast->rayCast(start, dir, 100.0f, 1).uniqueId, 124u);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(395.0f, 205.0f, 0.0f), dir, 100.0f, 1).uniqueId, 123u);

        bigBox->setTransform(math::transform3f::identity().translated(math::vector3f(-40.0f, 0.0f, 0.0f)));
        const core::RaycastInterface::RaycastResult movedBoxHit = api.raycast->rayCast(start, dir, 100.0f, 1);
        EXPECT_EQ(movedBoxHit.uniqueId, 125u);
        EXPECT_EQ_F(movedBoxHit.point.x, 425.0f);
        return true;
    }
}

namespace test {
    class raycast_cylinder_visual_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<raycast_cylinder_visual_test>();
        }
        void init(const API &api) override {
            api.scene->setLinesDrawingEnabled(true);
            api.scene->setCameraLookAt({0.0f, 6.0f, 10.0f}, {0.0f, 0.0f, 0.0f});

            util::Description desc;
            desc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
            desc.setVector3f("points", math::vector3f(-3.0f, 0.0f, 0.0f), false);
            desc.setVector3f("points", math::vector3f(3.0f, 0.0f, 0.0f), false);
            desc.setNumber("radiuses", 1.0, false);
            desc.setNumber("radiuses", 2.0, false);
            desc.setNumber("heights", 3.0, false);
            desc.setNumber("heights", 1.0, false);
            _upright = api.raycast->addShape(desc, 1);

            util::Description rotatedDesc;
            rotatedDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
            rotatedDesc.setVector3f("points", math::vector3f(0.0f, 0.0f, 0.0f));
            rotatedDesc.setNumber("radiuses", 0.5);
            rotatedDesc.setNumber("heights", 4.0);
            _rotated = api.raycast->addShape(rotatedDesc, 2);
            _rotated->setTransform(math::transform3f({0.0f, 0.0f, 1.0f}, MATH_PI / 6.0f).translated({0.0f, 0.0f, -2.0f}));
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::RaycastInterface::ShapePtr _upright;
        core::RaycastInterface::ShapePtr _rotated;
    };
}

namespace test {
    bool raycast_space_cell_size_test(const API &api) {
        util::Description spheresDesc;
        spheresDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::SPHERES));
        spheresDesc.setVector3f("points", math::vector3f(400.0f, 0.0f, 5.0f));
        spheresDesc.setNumber("radiuses", 1.0);
        const core::RaycastInterface::ShapePtr sphere = api.raycast->addShape(spheresDesc, 121);
        spheresDesc.setVector3f("points", math::vector3f(400.0f, 0.0f, 2.0f));
        const core::RaycastInterface::ShapePtr disabled = api.raycast->addShape(spheresDesc, 122);
        disabled->setEnabled(false);

        util::Description boxesDesc;
        boxesDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        boxesDesc.setVector3f("points", math::vector3f(400.0f, 0.0f, 15.0f));
        boxesDesc.setVector3f("extents", math::vector3f(3.0f, 3.0f, 3.0f));
        const core::RaycastInterface::ShapePtr box = api.raycast->addShape(boxesDesc, 123);

        const math::vector3f dir = math::vector3f(0.0f, 0.0f, 1.0f);
        auto check = [&]() {
            const core::RaycastInterface::RaycastResult first = api.raycast->rayCast(math::vector3f(400.0f, 0.0f, 0.0f), dir, 30.0f);
            EXPECT_EQ(first.uniqueId, 121u);
            EXPECT_EQ_F(first.point.z, 4.0f);
            const core::RaycastInterface::RaycastResult second = api.raycast->rayCast(math::vector3f(402.0f, 2.0f, 0.0f), dir, 30.0f);
            EXPECT_EQ(second.uniqueId, 123u);
            EXPECT_EQ_F(second.point.z, 12.0f);
            EXPECT_EQ(api.raycast->rayCast(math::vector3f(404.0f, 0.0f, 0.0f), dir, 30.0f).uniqueId, core::RaycastInterface::INVALID_UNIQUE_ID);
            return true;
        };

        for (float size : {1.0f, 0.25f, 8.0f, 1.0f}) {
            api.raycast->setSpaceCellSize(size);
            if (!check()) {
                return false;
            }
        }
        return true;
    }

    bool raycast_transform_while_disabled_test(const API &api) {
        api.raycast->update(0.0f);
        const core::RaycastInterface::StatInfo initial = api.raycast->getStatistics();

        util::Description boxDesc;
        boxDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::BOXES));
        boxDesc.setVector3f("points", math::vector3f(0.0f, 0.0f, 500.0f));
        boxDesc.setVector3f("extents", math::vector3f(1.0f, 2.0f, 1.0f));
        core::RaycastInterface::ShapePtr box = api.raycast->addShape(boxDesc, 151);

        util::Description cylinderDesc;
        cylinderDesc.setInteger("type", std::int64_t(core::RaycastInterface::ShapeType::CYLINDERS));
        cylinderDesc.setVector3f("points", math::vector3f(0.0f, 0.0f, 520.0f));
        cylinderDesc.setNumber("radiuses", 1.0);
        cylinderDesc.setNumber("heights", 2.0);
        const core::RaycastInterface::ShapePtr cylinder = api.raycast->addShape(cylinderDesc, 152);

        const math::transform3f trfm = {
            math::vector4f(0.0f, 1.0f, 0.0f, 0.0f),
            math::vector4f(-1.0f, 0.0f, 0.0f, 0.0f),
            math::vector4f(0.0f, 0.0f, 1.0f, 0.0f),
            math::vector4f(30.0f, 0.0f, 0.0f, 1.0f)
        };
        box->setEnabled(false);
        cylinder->setEnabled(false);
        box->setTransform(trfm);
        cylinder->setTransform(trfm);

        const math::vector3f oldDir = math::vector3f(0.0f, 1.0f, 0.0f);
        const math::vector3f newDir = math::vector3f(-1.0f, 0.0f, 0.0f);
        const std::uint64_t none = core::RaycastInterface::INVALID_UNIQUE_ID;
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(0.0f, -10.0f, 500.0f), oldDir, 20.0f).uniqueId, none);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(0.0f, -10.0f, 520.0f), oldDir, 20.0f).uniqueId, none);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(50.0f, 0.0f, 500.0f), newDir, 40.0f).uniqueId, none);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(50.0f, 0.0f, 520.0f), newDir, 40.0f).uniqueId, none);

        box->setEnabled(false);
        box->setEnabled(true);
        box->setEnabled(true);
        cylinder->setEnabled(true);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(0.0f, -10.0f, 500.0f), oldDir, 20.0f).uniqueId, none);
        EXPECT_EQ(api.raycast->rayCast(math::vector3f(0.0f, -10.0f, 520.0f), oldDir, 20.0f).uniqueId, none);

        const core::RaycastInterface::RaycastResult boxHit = api.raycast->rayCast(math::vector3f(50.0f, 0.0f, 500.0f), newDir, 40.0f);
        EXPECT_EQ(boxHit.uniqueId, 151u);
        EXPECT_EQ_F(boxHit.point.x, 32.0f);
        EXPECT_EQ_F(boxHit.normal.x, 1.0f);
        const core::RaycastInterface::RaycastResult cylinderHit = api.raycast->rayCast(math::vector3f(50.0f, 0.0f, 520.0f), newDir, 40.0f);
        EXPECT_EQ(cylinderHit.uniqueId, 152u);
        EXPECT_EQ_F(cylinderHit.point.x, 31.0f);
        EXPECT_EQ_F(cylinderHit.normal.x, 1.0f);

        box->setEnabled(false);
        EXPECT_EQ(api.raycast->getStatistics().boxesShapesCount, initial.boxesShapesCount + 1);
        box = nullptr;
        api.raycast->update(0.0f);
        EXPECT_EQ(api.raycast->getStatistics().boxesShapesCount, initial.boxesShapesCount);
        return true;
    }
}

namespace test {
    void registerRaycastTests(TestRunner& runner) {
        REGISTER_UNIT_TEST(raycast_sphere_hit_test);
        REGISTER_UNIT_TEST(raycast_rotated_box_hit_test);
        REGISTER_UNIT_TEST(raycast_mask_and_enabled_test);
        REGISTER_UNIT_TEST(raycast_compound_spheres_test);
        REGISTER_UNIT_TEST(raycast_compound_boxes_test);
        REGISTER_UNIT_TEST(raycast_shape_lifetime_test);
        REGISTER_UNIT_TEST(raycast_nearest_of_several_shapes_test);
        REGISTER_UNIT_TEST(raycast_start_inside_sphere_test);
        REGISTER_UNIT_TEST(raycast_start_inside_box_test);
        REGISTER_UNIT_TEST(raycast_transformed_spheres_test);
        REGISTER_UNIT_TEST(raycast_statistics_test);
        REGISTER_UNIT_TEST(raycast_oblique_sphere_test);
        REGISTER_UNIT_TEST(raycast_oblique_box_test);
        REGISTER_UNIT_TEST(raycast_mixed_shapes_nearest_test);
        REGISTER_UNIT_TEST(raycast_cylinder_hit_test);
        REGISTER_UNIT_TEST(raycast_start_inside_cylinder_test);
        REGISTER_UNIT_TEST(raycast_rotated_cylinder_test);
        REGISTER_UNIT_TEST(raycast_shape_set_mask_test);
        REGISTER_UNIT_TEST(raycast_transformed_compound_boxes_test);
        REGISTER_UNIT_TEST(raycast_transformed_compound_cylinders_test);
        REGISTER_UNIT_TEST(raycast_tilted_box_all_faces_test);
        REGISTER_UNIT_TEST(raycast_tilted_cylinder_side_test);
        REGISTER_UNIT_TEST(raycast_tilted_cylinder_caps_test);
        REGISTER_UNIT_TEST(raycast_tilted_box_oblique_rays_test);
        REGISTER_UNIT_TEST(raycast_mixed_shapes_with_cylinders_nearest_test);
        REGISTER_UNIT_TEST(raycast_cylinder_inside_sphere_nearest_test);
        REGISTER_UNIT_TEST(raycast_rotated_cylinder_overlapping_box_test);
        REGISTER_UNIT_TEST(raycast_exact_length_sphere_cylinder_test);
        REGISTER_UNIT_TEST(raycast_exact_length_boxes_test);
        REGISTER_UNIT_TEST(raycast_exact_length_start_inside_test);
        REGISTER_UNIT_TEST(raycast_tangent_sphere_test);
        REGISTER_UNIT_TEST(raycast_grazing_box_test);
        REGISTER_UNIT_TEST(raycast_tangent_cylinder_test);
        REGISTER_UNIT_TEST(raycast_grazing_rotated_box_test);
        REGISTER_UNIT_TEST(raycast_tangent_rotated_cylinder_test);
        REGISTER_UNIT_TEST(raycast_many_shapes_along_long_ray_test);
        REGISTER_UNIT_TEST(raycast_space_cell_size_test);
        REGISTER_UNIT_TEST(raycast_transform_while_disabled_test);
        REGISTER_SCREENSHOT_TEST("raycast_tests", raycast_cylinder_visual_test);
    }
}
