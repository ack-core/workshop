
#include "runner.h"
#include "core/emitter_baker.h"
#include <cstring>

namespace {
    util::Description makeEmitterDesc() {
        util::Description desc;
        desc.setInteger("emissionTimeMs", 1000);
        desc.setInteger("particleLifeTimeMs", 1000);
        desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE100));
        desc.setInteger("particlesToEmit", 10);
        desc.setBool("looped", false);
        desc.setInteger("randomSeed", 1);
        desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
        desc.setVector3f("startShapeArgs", math::vector3f(1.0f, 0.0f, 0.0f));
        desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
        desc.setVector3f("endShapeArgs", math::vector3f(1.0f, 0.0f, 0.0f));
        desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
        desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::SHUFFLED));
        desc.setString("emissionGraphData", "0 1 0");
        desc.setString("widthGraphData", "0 1 0");
        desc.setString("heightGraphData", "0 2 0");
        desc.setString("speedGraphData", "0 5 0");
        desc.setString("alphaGraphData", "0 1 0");
        return desc;
    }

    // Looped emitter: particles rise from a point 10 units up during 1 second, baked with 20 ms frames (50 particles, 50 columns)
    //
    core::EmitterBakerPtr makeRisingFromPointBaker(const char *emissionGraph = "0 1 0", const char *speedGraph = "0 10 0") {
        util::Description desc;
        desc.setInteger("emissionTimeMs", 1000);
        desc.setInteger("particleLifeTimeMs", 1000);
        desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
        desc.setInteger("particlesToEmit", 50);
        desc.setBool("looped", true);
        desc.setInteger("randomSeed", 1);
        desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
        desc.setVector3f("startShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
        desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
        desc.setVector3f("endShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
        desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
        desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::RANDOM));
        desc.setInteger("particleOrientation", 1);
        desc.setString("emissionGraphData", emissionGraph);
        desc.setString("widthGraphData", "0 0.5 0");
        desc.setString("heightGraphData", "0 0.5 0");
        desc.setString("speedGraphData", speedGraph);
        desc.setString("alphaGraphData", "0 1 0");

        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        baker->setParameters(desc);
        baker->refresh();
        return baker;
    }

    const std::uint8_t *getMapPixel(const core::EmitterBaker &baker, std::uint32_t particle, std::uint32_t column, std::uint32_t pixel) {
        const std::uint32_t row = particle * core::VERTICAL_PIXELS_PER_PARTICLE + pixel;
        return baker.getMapRaw() + (std::size_t(row) * baker.getMapWidth() + column) * 4;
    }

    // Map pixel 3 of particle: alpha, reserved, history, mask
    //
    const std::uint8_t *getMapPixel3(const core::EmitterBaker &baker, std::uint32_t particle, std::uint32_t column) {
        return getMapPixel(baker, particle, column, 3);
    }

    // Particle is born once with zero history, history grows by one every frame (column) and doesn't exceed position history size
    //
    bool checkMapHistory(const test::API &api, const core::EmitterBaker &baker) {
        const std::uint32_t width = baker.getMapWidth();
        const std::uint32_t particles = baker.getMapHeight() / core::VERTICAL_PIXELS_PER_PARTICLE;

        for (std::uint32_t p = 0; p < particles; p++) {
            std::uint32_t births = 0;

            for (std::uint32_t i = 0; i < width; i++) {
                const std::uint8_t *m3 = getMapPixel3(baker, p, i);

                if (m3[3] & 3) {
                    EXPECT_LT(m3[2], core::MAX_PARTICLES_POSITION_HISTORY);

                    if (m3[3] & 128) {
                        EXPECT_EQ(m3[2], 0);
                        births++;
                    }
                    else {
                        const std::uint8_t *prev = getMapPixel3(baker, p, (i + width - 1) % width);
                        EXPECT_TRUE(prev[3] & 3);
                        EXPECT_EQ(m3[2], prev[2] + 1);
                    }
                }
            }

            EXPECT_EQ(births, 1u);
        }
        return true;
    }

    // Particle is newborn (mask 1) from its birth column to the map end and old (mask 2) after wrapping to the map start
    //
    bool checkMapMasks(const test::API &api, const core::EmitterBaker &baker) {
        const std::uint32_t width = baker.getMapWidth();
        const std::uint32_t particles = baker.getMapHeight() / core::VERTICAL_PIXELS_PER_PARTICLE;

        for (std::uint32_t p = 0; p < particles; p++) {
            for (std::uint32_t i = 0; i < width; i++) {
                const std::uint8_t *m3 = getMapPixel3(baker, p, i);

                if (m3[3] & 3) {
                    EXPECT_EQ(m3[3] & 3, m3[2] <= i ? 1 : 2);
                }
            }
        }
        return true;
    }

    auto makeWhiteTexture(const test::API &api) -> foundation::RenderTexturePtr {
        const std::uint32_t white = 0xffffffff;
        return api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { &white });
    }

    auto framePixel(const test::API &api, const std::uint8_t *frame, const math::vector3f &position) -> const std::uint8_t * {
        const math::vector2f p = api.scene->getScreenCoordinates(position);
        const std::size_t x = std::size_t(p.x * float(foundation::TESTING_RENDER_WIDTH) / api.platform->getScreenWidth());
        const std::size_t y = std::size_t(p.y * float(foundation::TESTING_RENDER_HEIGHT) / api.platform->getScreenHeight());
        return frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
    }

    // Looped emitter: particles fly from a point to the point 'offset' (10 units) away during 1 second
    //
    core::EmitterBakerPtr makeFlyingFromPointBaker(const math::vector3f &offset, std::int64_t particles, const char *widthGraph, const char *heightGraph, const char *alphaGraph) {
        util::Description desc;
        desc.setInteger("emissionTimeMs", 1000);
        desc.setInteger("particleLifeTimeMs", 1000);
        desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
        desc.setInteger("particlesToEmit", particles);
        desc.setBool("looped", true);
        desc.setInteger("randomSeed", 1);
        desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
        desc.setVector3f("startShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
        desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
        desc.setVector3f("endShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
        desc.setVector3f("endShapeOffset", offset);
        desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::LINEAR));
        desc.setString("emissionGraphData", "0 1 0");
        desc.setString("widthGraphData", widthGraph);
        desc.setString("heightGraphData", heightGraph);
        desc.setString("speedGraphData", "0 10 0");
        desc.setString("alphaGraphData", alphaGraph);

        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        baker->setParameters(desc);
        baker->refresh();
        return baker;
    }
}

namespace test {
    bool emitter_baker_map_test(const API &api) {
        // Map size: width = frames in cycle * cycles in row, height = VERTICAL_PIXELS_PER_PARTICLE * particles (* cycles in row if looped)
        // Map texture: none before refresh, the same one until next refresh
        //
        util::Description desc = makeEmitterDesc();
        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        baker->setParameters(desc);
        EXPECT_EQ(baker->getMap(api.rendering), nullptr);

        baker->refresh();
        EXPECT_EQ(baker->getMapWidth(), 20u);
        EXPECT_EQ(baker->getMapHeight(), core::VERTICAL_PIXELS_PER_PARTICLE * 10u);

        const foundation::RenderTexturePtr map = baker->getMap(api.rendering);
        EXPECT_NOT_EQ(map, nullptr);
        EXPECT_EQ(map, baker->getMap(api.rendering));
        EXPECT_EQ(map->getWidth(), baker->getMapWidth());
        EXPECT_EQ(map->getHeight(), baker->getMapHeight());

        desc.setBool("looped", true);
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_EQ(baker->getMapWidth(), 10u);
        EXPECT_EQ(baker->getMapHeight(), core::VERTICAL_PIXELS_PER_PARTICLE * 10u);
        EXPECT_NOT_EQ(map, baker->getMap(api.rendering));

        desc.setInteger("particleLifeTimeMs", 2500);
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_EQ(baker->getMapWidth(), 30u);
        EXPECT_EQ(baker->getMapHeight(), core::VERTICAL_PIXELS_PER_PARTICLE * 30u);
        return true;
    }

    bool emitter_baker_baking_test(const API &api) {
        // Particles fly from start shape towards end shape, max size comes from width/height graphs
        // Description keeps parameters and follows end shape offset
        // The same parameters give the same map, other random seed gives other map
        //
        auto sameMaps = [](const core::EmitterBakerPtr &a, const core::EmitterBakerPtr &b) {
            const std::size_t size = std::size_t(a->getMapWidth()) * a->getMapHeight() * 4;
            return a->getMapWidth() == b->getMapWidth() && a->getMapHeight() == b->getMapHeight() && std::memcmp(a->getMapRaw(), b->getMapRaw(), size) == 0;
        };

        util::Description desc = makeEmitterDesc();
        core::EmitterBakerPtr baker0 = core::makeEmitterBaker();
        baker0->setParameters(desc);
        baker0->refresh();
        EXPECT_EQ_F(baker0->getMaxSize().x, 1.0f);
        EXPECT_EQ_F(baker0->getMaxSize().y, 2.0f);
        EXPECT_TRUE(baker0->getMaxXYZ().y > 0.0f);
        EXPECT_TRUE(baker0->getMaxXYZ().y <= 5.0f);
        EXPECT_TRUE(baker0->getMinXYZ().x < 0.0f);
        EXPECT_TRUE(baker0->getMaxXYZ().x > 0.0f);
        EXPECT_EQ(baker0->getDescription().getInteger("particlesToEmit", 0), 10);

        baker0->setEndShapeOffset(math::vector3f(1.0f, 2.0f, 3.0f));
        const math::vector3f offset = baker0->getDescription().getVector3f("endShapeOffset", {});
        EXPECT_EQ_F(offset.x, 1.0f);
        EXPECT_EQ_F(offset.y, 2.0f);
        EXPECT_EQ_F(offset.z, 3.0f);

        desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::RANDOM));
        core::EmitterBakerPtr baker1 = core::makeEmitterBaker();
        baker0->setParameters(desc);
        baker0->refresh();
        baker1->setParameters(desc);
        baker1->refresh();
        EXPECT_TRUE(sameMaps(baker0, baker1));

        desc.setInteger("randomSeed", 2);
        baker1->setParameters(desc);
        baker1->refresh();
        EXPECT_FALSE(sameMaps(baker0, baker1));
        return true;
    }

    bool emitter_baker_baking_time_test(const API &api) {
        // Map width is frames count of the baked time: lifetime if looped, emission + lifetime otherwise
        // Map texture has the same size
        //
        util::Description desc = makeEmitterDesc();
        desc.setInteger("emissionTimeMs", 500);
        core::EmitterBakerPtr baker = core::makeEmitterBaker();

        auto bakeWidth = [&](core::EmitterBaker::BakingTime type, bool looped) {
            desc.setInteger("bakingFrameType", std::int64_t(type));
            desc.setBool("looped", looped);
            baker->setParameters(desc);
            baker->refresh();
            const foundation::RenderTexturePtr &map = baker->getMap(api.rendering);
            return map->getWidth() == baker->getMapWidth() && map->getHeight() == baker->getMapHeight() ? map->getWidth() : 0;
        };

        EXPECT_EQ(bakeWidth(core::EmitterBaker::BakingTime::BAKE10, false), 150u);
        EXPECT_EQ(bakeWidth(core::EmitterBaker::BakingTime::BAKE20, false), 75u);
        EXPECT_EQ(bakeWidth(core::EmitterBaker::BakingTime::BAKE50, false), 30u);
        EXPECT_EQ(bakeWidth(core::EmitterBaker::BakingTime::BAKE100, false), 15u);
        EXPECT_EQ(bakeWidth(core::EmitterBaker::BakingTime::BAKE10, true), 100u);
        EXPECT_EQ(bakeWidth(core::EmitterBaker::BakingTime::BAKE20, true), 50u);
        EXPECT_EQ(bakeWidth(core::EmitterBaker::BakingTime::BAKE50, true), 20u);
        EXPECT_EQ(bakeWidth(core::EmitterBaker::BakingTime::BAKE100, true), 10u);
        return true;
    }

    bool emitter_baker_graph_values_test(const API &api) {
        // Empty size graphs give default size 1, spread raises max size, size above 99 and alpha above 1 are clamped
        // Alpha spread gives different alpha per particle, negative speed moves particles away from end shape
        //
        util::Description desc = makeEmitterDesc();
        desc.setString("widthGraphData", "");
        desc.setString("heightGraphData", "");
        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_EQ_F(baker->getMaxSize().x, 1.0f);
        EXPECT_EQ_F(baker->getMaxSize().y, 1.0f);

        desc.setString("widthGraphData", "0 1 0.5");
        desc.setString("heightGraphData", "0 150 0");
        desc.setString("alphaGraphData", "0 2 0");
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_EQ_F(baker->getMaxSize().x, 1.5f);
        EXPECT_EQ_F(baker->getMaxSize().y, 99.0f);
        EXPECT_EQ(getMapPixel3(*baker, 0, 0)[0], 255);

        desc.setString("alphaGraphData", "0 0.5 0.5");
        desc.setString("speedGraphData", "0 -5 0");
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_NOT_EQ(getMapPixel3(*baker, 0, 1)[0], getMapPixel3(*baker, 1, 1)[0]);
        EXPECT_EQ_F(baker->getMaxXYZ().y, 0.0f);
        EXPECT_TRUE(baker->getMinXYZ().y < 0.0f);
        return true;
    }

    bool emitter_baker_angle_graph_test(const API &api) {
        // Map pixel 1 keeps angle as 127.5 * (sin + 1) and 127.5 * (cos + 1)
        //
        util::Description desc = makeEmitterDesc();
        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_EQ(getMapPixel(*baker, 0, 0, 1)[2], 127);
        EXPECT_EQ(getMapPixel(*baker, 0, 0, 1)[3], 255);
        EXPECT_EQ(baker->getDescription().getString("angleGraphData", "x"), "");

        desc.setString("angleGraphData", "0 90 0");
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_EQ(getMapPixel(*baker, 0, 0, 1)[2], 255);
        EXPECT_EQ(getMapPixel(*baker, 0, 0, 1)[3], 127);
        EXPECT_EQ(baker->getDescription().getString("angleGraphData", ""), "0 90 0");
        return true;
    }

    bool emitter_baker_color_graph_test(const API &api) {
        // Map pixel 4 keeps particle RGB color and reserved 255, white without color graph
        // Single color is constant, two colors are interpolated per channel over lifetime
        //
        auto checkColor = [&api](const core::EmitterBaker &baker, std::uint32_t column, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
            const std::uint8_t *m4 = getMapPixel(baker, 0, column, 4);
            EXPECT_EQ(m4[0], r);
            EXPECT_EQ(m4[1], g);
            EXPECT_EQ(m4[2], b);
            EXPECT_EQ(m4[3], 255);
            return true;
        };

        util::Description desc = makeEmitterDesc();
        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_TRUE(checkColor(*baker, 0, 255, 255, 255));
        EXPECT_TRUE(checkColor(*baker, 5, 255, 255, 255));
        EXPECT_EQ(baker->getDescription().getString("colorGraphData", "x"), "");

        desc.setString("colorGraphData", "0 0xffaabb");
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_TRUE(checkColor(*baker, 0, 0xff, 0xaa, 0xbb));
        EXPECT_TRUE(checkColor(*baker, 9, 0xff, 0xaa, 0xbb));

        desc.setString("colorGraphData", "0 0xff0000 1 0x0000ff");
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_TRUE(checkColor(*baker, 0, 255, 0, 0));
        EXPECT_TRUE(checkColor(*baker, 5, 128, 0, 128));
        EXPECT_EQ(baker->getDescription().getString("colorGraphData", ""), "0 0xff0000 1 0x0000ff");
        return true;
    }

    bool emitter_baker_defaults_and_partial_parameters_test(const API &api) {
        // Fresh baker has default parameters and bakes with them, partial parameters keep the omitted ones
        //
        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        const util::Description &result = baker->getDescription();
        EXPECT_EQ(result.getInteger("emissionTimeMs", 0), 1000);
        EXPECT_EQ(result.getInteger("particleLifeTimeMs", 0), 1000);
        EXPECT_EQ(result.getInteger("bakingFrameType", 0), std::int64_t(core::EmitterBaker::BakingTime::BAKE10));
        EXPECT_EQ(result.getInteger("particlesToEmit", 0), 5);
        EXPECT_TRUE(result.getBool("looped", false));
        EXPECT_EQ(result.getInteger("randomSeed", -1), 0);
        EXPECT_EQ(result.getInteger("startShapeType", 0), std::int64_t(core::EmitterBaker::ShapeType::DISK));
        EXPECT_EQ(result.getInteger("endShapeType", 0), std::int64_t(core::EmitterBaker::ShapeType::DISK));
        EXPECT_FALSE(result.getBool("startShapeFill", true));
        EXPECT_FALSE(result.getBool("endShapeFill", true));
        EXPECT_EQ_F(result.getVector3f("startShapeArgs", {1, 1, 1}).max(), 0.0f);
        EXPECT_EQ_F(result.getVector3f("endShapeArgs", {1, 1, 1}).max(), 0.0f);
        EXPECT_EQ_F(result.getVector3f("endShapeOffset", {}).y, 10.0f);
        EXPECT_EQ(result.getInteger("shapeDistributionType", 0), std::int64_t(core::EmitterBaker::ShapeDistribution::RANDOM));
        EXPECT_EQ(result.getString("widthGraphData"), nullptr);
        EXPECT_EQ(result.getString("colorGraphData"), nullptr);

        baker->refresh();
        EXPECT_EQ(baker->getMapWidth(), 100u);
        EXPECT_EQ(baker->getMapHeight(), core::VERTICAL_PIXELS_PER_PARTICLE * 5u);
        EXPECT_EQ_F(baker->getMaxSize().x, 1.0f);
        EXPECT_EQ_F(baker->getMaxSize().y, 1.0f);
        EXPECT_EQ_F(baker->getMinXYZ().y, 0.0f);
        EXPECT_TRUE(std::fabs(baker->getMaxXYZ().y - 9.9f) < 0.01f);
        EXPECT_TRUE(std::fabs(baker->getMaxXYZ().x) < 0.001f);
        EXPECT_TRUE(std::fabs(baker->getMaxXYZ().z) < 0.001f);
        EXPECT_EQ(getMapPixel(*baker, 0, 0, 3)[0], 255);
        EXPECT_EQ(getMapPixel(*baker, 0, 0, 4)[1], 255);
        EXPECT_EQ(baker->getMap(api.rendering)->getWidth(), 100u);

        util::Description desc;
        desc.setInteger("particlesToEmit", 8);
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_EQ(baker->getMapWidth(), 100u);
        EXPECT_EQ(baker->getMapHeight(), core::VERTICAL_PIXELS_PER_PARTICLE * 8u);

        desc = {};
        desc.setBool("looped", false);
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_EQ(baker->getMapWidth(), 200u);
        EXPECT_EQ(baker->getMapHeight(), core::VERTICAL_PIXELS_PER_PARTICLE * 8u);

        desc = {};
        desc.setString("widthGraphData", "0 3 0");
        desc.setString("colorGraphData", "0 0xff0000");
        baker->setParameters(desc);
        baker->setParameters({});
        baker->refresh();
        EXPECT_EQ(result.getString("widthGraphData", ""), "0 3 0");
        EXPECT_EQ(result.getString("colorGraphData", ""), "0 0xff0000");
        EXPECT_EQ_F(baker->getMaxSize().x, 3.0f);
        EXPECT_EQ(getMapPixel(*baker, 0, 0, 4)[1], 0);
        EXPECT_EQ(result.getInteger("textureFrames", 0), 1);
        EXPECT_EQ(result.getInteger("particleOrientation", -1), 0);
        EXPECT_FALSE(result.getBool("additiveBlend", true));
        EXPECT_EQ(result.getString("texture", "x"), "");
        return true;
    }

    bool emitter_baker_texture_index_graph_test(const API &api) {
        // Map pixel 3 keeps rounded texture frame index, 0 without index graph, rising from 0 to 3 over 10 frames lifetime
        //
        util::Description desc = makeEmitterDesc();
        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        baker->setParameters(desc);
        baker->refresh();
        EXPECT_EQ(getMapPixel3(*baker, 0, 0)[1], 0);
        EXPECT_EQ(getMapPixel3(*baker, 0, 9)[1], 0);
        EXPECT_EQ(baker->getDescription().getString("textureIndexGraphData", "x"), "");
        EXPECT_EQ(baker->getDescription().getInteger("textureFrames", 0), 1);

        desc.setString("textureIndexGraphData", "0 0 0 1 3 0");
        desc.setInteger("textureFrames", 4);
        baker->setParameters(desc);
        baker->refresh();
        const std::uint8_t expected[10] = {0, 0, 1, 1, 1, 2, 2, 2, 2, 3};
        for (std::uint32_t k = 0; k < 10; k++) {
            EXPECT_EQ(getMapPixel3(*baker, 0, k)[1], expected[k]);
        }
        EXPECT_EQ(baker->getDescription().getString("textureIndexGraphData", ""), "0 0 0 1 3 0");
        EXPECT_EQ(baker->getDescription().getInteger("textureFrames", 0), 4);
        return true;
    }

    bool emitter_baker_map_position_size_encoding_test(const API &api) {
        // Point emitter: particle rises 0.5 units per frame, width grows from 1 to 3 during lifetime
        // Map pixel 0 keeps position, pixel 2 keeps size as hi/low bytes of value normalized by bounds and max size
        //
        util::Description desc = makeEmitterDesc();
        desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
        desc.setVector3f("startShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
        desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
        desc.setVector3f("endShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
        desc.setString("widthGraphData", "0 1 0 1 3 0");
        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        baker->setParameters(desc);
        baker->refresh();

        const math::vector3f minXYZ = baker->getMinXYZ();
        const math::vector3f maxXYZ = baker->getMaxXYZ();
        const math::vector2f maxSize = baker->getMaxSize();
        EXPECT_EQ_F(minXYZ.x, 0.0f);
        EXPECT_EQ_F(minXYZ.y, 0.0f);
        EXPECT_EQ_F(minXYZ.z, 0.0f);
        EXPECT_EQ_F(maxXYZ.y, 4.5f);
        EXPECT_EQ_F(maxSize.x, 3.0f);
        EXPECT_EQ_F(maxSize.y, 2.0f);

        auto decode = [](const std::uint8_t *bytes, float range) {
            return (float(bytes[0]) + float(bytes[1]) / 255.0f) / 255.0f * range;
        };

        for (std::uint32_t k = 0; k < 10; k++) {
            const std::uint8_t *m0 = getMapPixel(*baker, 0, k, 0);
            const std::uint8_t *m1 = getMapPixel(*baker, 0, k, 1);
            const std::uint8_t *m2 = getMapPixel(*baker, 0, k, 2);
            EXPECT_TRUE(std::fabs(minXYZ.y + decode(m0 + 2, maxXYZ.y - minXYZ.y) - 0.5f * float(k)) < 0.001f);
            EXPECT_TRUE(std::fabs(decode(m2, maxSize.x) - (1.0f + 0.2f * float(k))) < 0.001f);
            EXPECT_EQ(m0[0] + m0[1] + m1[0] + m1[1], 0);
            EXPECT_EQ(m2[2], 255);
            EXPECT_EQ(m2[3], 0);
            EXPECT_EQ(getMapPixel3(*baker, 0, k)[1], 0);
        }
        for (std::uint32_t p = 0; p < 10; p++) {
            for (std::uint32_t k = 0; k < baker->getMapWidth(); k++) {
                const std::uint8_t mask = getMapPixel3(*baker, p, k)[3];
                EXPECT_TRUE(k != p || mask == 129);
                EXPECT_TRUE((k >= p && k < p + 10) || mask == 128);
            }
        }

        EXPECT_EQ_F(baker->getDescription().getVector3f("minXYZ", {1.0f, 1.0f, 1.0f}).y, minXYZ.y);
        EXPECT_EQ_F(baker->getDescription().getVector3f("maxXYZ", {}).y, maxXYZ.y);
        EXPECT_EQ_F(baker->getDescription().getVector2f("maxSize", {}).x, maxSize.x);
        EXPECT_EQ_F(baker->getDescription().getVector2f("maxSize", {}).y, maxSize.y);
        return true;
    }

    bool emitter_baker_sphere_shape_test(const API &api) {
        // Motionless particles start from sphere of diameter 4: on its surface without fill, inside it with fill
        //
        for (bool fill : {false, true}) {
            util::Description desc = makeEmitterDesc();
            desc.setInteger("particlesToEmit", 200);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::SPHERE));
            desc.setBool("startShapeFill", fill);
            desc.setVector3f("startShapeArgs", math::vector3f(4.0f, 0.0f, 0.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("endShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setString("speedGraphData", "0 0 0");
            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();

            const math::vector3f minXYZ = baker->getMinXYZ();
            const math::vector3f maxXYZ = baker->getMaxXYZ();
            const math::vector3f range = maxXYZ - minXYZ;
            for (int i = 0; i < 3; i++) {
                EXPECT_TRUE(minXYZ.flat[i] >= -2.0f && minXYZ.flat[i] < -1.5f);
                EXPECT_TRUE(maxXYZ.flat[i] <= 2.0f && maxXYZ.flat[i] > 1.5f);
            }

            auto decode = [](const std::uint8_t *bytes, float range) {
                return (float(bytes[0]) + float(bytes[1]) / 255.0f) / 255.0f * range;
            };

            float minRadius = 2.0f;
            for (std::uint32_t p = 0; p < 200; p++) {
                for (std::uint32_t k = 0; k < baker->getMapWidth(); k++) {
                    if (getMapPixel3(*baker, p, k)[3] & 3) {
                        const std::uint8_t *m0 = getMapPixel(*baker, p, k, 0);
                        const std::uint8_t *m1 = getMapPixel(*baker, p, k, 1);
                        const math::vector3f position = minXYZ + math::vector3f(decode(m0, range.x), decode(m0 + 2, range.y), decode(m1, range.z));
                        const float radius = position.length();
                        EXPECT_TRUE(radius < 2.01f);
                        EXPECT_TRUE(fill || radius > 1.99f);
                        minRadius = std::min(minRadius, radius);
                    }
                }
            }
            EXPECT_TRUE(!fill || minRadius < 1.0f);
        }
        return true;
    }

    bool emitter_baker_render_options_test(const API &api) {
        // Description keeps orientation, blending and texture from parameters and keeps them if later parameters omit them
        //
        util::Description desc = makeEmitterDesc();
        desc.setInteger("particleOrientation", 3);
        desc.setBool("additiveBlend", true);
        desc.setString("texture", "particles/spark");
        core::EmitterBakerPtr baker = core::makeEmitterBaker();
        baker->setParameters(desc);
        EXPECT_EQ(baker->getDescription().getInteger("particleOrientation", 0), 3);
        EXPECT_TRUE(baker->getDescription().getBool("additiveBlend", false));
        EXPECT_EQ(baker->getDescription().getString("texture", ""), "particles/spark");

        baker->setParameters(makeEmitterDesc());
        baker->refresh();
        EXPECT_EQ(baker->getDescription().getInteger("particleOrientation", 0), 3);
        EXPECT_TRUE(baker->getDescription().getBool("additiveBlend", false));
        EXPECT_EQ(baker->getDescription().getString("texture", ""), "particles/spark");
        return true;
    }
}

namespace test {
    class emitter_baker_rising_from_square_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_rising_from_square_test>();
        }
        void init(const API &api) override {
            // Looped emitter: particles rise from filled 10x10 square to the same square 10 units above and fade out
            //
            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 200);
            desc.setBool("looped", true);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
            desc.setBool("startShapeFill", true);
            desc.setVector3f("startShapeArgs", math::vector3f(10.0f, 0.0f, 10.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
            desc.setBool("endShapeFill", true);
            desc.setVector3f("endShapeArgs", math::vector3f(10.0f, 0.0f, 10.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::SHUFFLED));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 0.5 0 1 0.2 0");
            desc.setString("heightGraphData", "0 0.5 0 1 0.2 0");
            desc.setString("speedGraphData", "0 10 0");
            desc.setString("alphaGraphData", "0 1 0 1 0 0");

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();
            desc.setVector3f("minXYZ", baker->getMinXYZ());
            desc.setVector3f("maxXYZ", baker->getMaxXYZ());
            desc.setVector2f("maxSize", baker->getMaxSize());

            const std::uint32_t white = 0xffffffff;
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { &white });

            api.scene->setCameraLookAt({20.0f, 20.0f, 20.0f}, {0.0f, 5.0f, 0.0f});
            _particles = api.scene->addParticles(texture, baker->getMap(api.rendering), desc);
            _particles->setTimings(0.5f, 0.0f, {});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::ParticlesPtr _particles;
    };
}

namespace test {
    class emitter_baker_expanding_from_disk_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_expanding_from_disk_test>();
        }
        void init(const API &api) override {
            // Particles move linearly from small disk outline to the large disk outline 5 units above forming a spiral cone
            //
            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 100);
            desc.setBool("looped", false);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("startShapeArgs", math::vector3f(2.0f, 0.0f, 0.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("endShapeArgs", math::vector3f(20.0f, 0.0f, 0.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 5.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::LINEAR));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 0.4 0");
            desc.setString("heightGraphData", "0 0.4 0");
            desc.setString("speedGraphData", "0 10 0");
            desc.setString("alphaGraphData", "0 1 0");

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();
            desc.setVector3f("minXYZ", baker->getMinXYZ());
            desc.setVector3f("maxXYZ", baker->getMaxXYZ());
            desc.setVector2f("maxSize", baker->getMaxSize());

            const std::uint32_t white = 0xffffffff;
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { &white });

            api.scene->setCameraLookAt({15.0f, 20.0f, 15.0f}, {0.0f, 2.5f, 0.0f});
            _particles = api.scene->addParticles(texture, baker->getMap(api.rendering), desc);
            _particles->setTimings(0.875f, 0.0f, {});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::ParticlesPtr _particles;
    };
}

namespace test {
    class emitter_baker_trailing_from_point_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_trailing_from_point_test>();
        }
        void init(const API &api) override {
            // Emitter has moved from x = -10 to x = 10 during the last second: particles keep rising where they were born forming a diagonal line
            //
            const core::EmitterBakerPtr baker = makeRisingFromPointBaker();
            _mapValid = checkMapHistory(api, *baker);

            std::vector<math::vector3f> positionHistory;
            for (std::size_t i = 0; i < 50; i++) {
                positionHistory.emplace_back(10.0f - 0.4f * float(i + 1), 0.0f, 0.0f);
            }

            api.scene->setCameraLookAt({0.0f, 5.0f, 30.0f}, {0.0f, 5.0f, 0.0f});
            _particles = api.scene->addParticles(makeWhiteTexture(api), baker->getMap(api.rendering), baker->getDescription());
            _particles->setPosition({10.0f, 0.0f, 0.0f});
            _particles->setTimings(1.5f, 0.0f, positionHistory);
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return _mapValid && outOfThresholdPixelCount <= 128;
        }

    private:
        bool _mapValid = false;
        core::SceneInterface::ParticlesPtr _particles;
    };
}

namespace test {
    class emitter_baker_starting_fading_from_point_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_starting_fading_from_point_test>();
        }
        void init(const API &api) override {
            // Left emitter started 0.3 seconds ago: only the lower part of the column exists
            // Right emitter stopped 0.5 seconds ago: only the upper part of the column remains
            //
            const core::EmitterBakerPtr baker = makeRisingFromPointBaker();
            _mapValid = checkMapMasks(api, *baker);

            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            api.scene->setCameraLookAt({0.0f, 5.0f, 30.0f}, {0.0f, 5.0f, 0.0f});

            _starting = api.scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription());
            _starting->setPosition({-8.0f, 0.0f, 0.0f});
            _starting->setTimings(0.3f, 0.0f, {});

            _fading = api.scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription());
            _fading->setPosition({8.0f, 0.0f, 0.0f});
            _fading->setTimings(1.5f, 0.5f, {});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return _mapValid && outOfThresholdPixelCount <= 128;
        }

    private:
        bool _mapValid = false;
        core::SceneInterface::ParticlesPtr _starting;
        core::SceneInterface::ParticlesPtr _fading;
    };
}

namespace test {
    class emitter_baker_looped_fading_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_looped_fading_test>();
        }
        void init(const API &api) override {
            // Emitters in the fourth cycle with fading 0, 0.25, 0.75 and 1.5 seconds from left to right:
            // full column, column without lower quarter, only upper quarter of column, nothing
            //
            const core::EmitterBakerPtr baker = makeRisingFromPointBaker();
            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            const float fadingTimes[] = {0.0f, 0.25f, 0.75f, 1.5f};

            api.scene->setCameraLookAt({0.0f, 5.0f, 30.0f}, {0.0f, 5.0f, 0.0f});

            for (std::size_t i = 0; i < 4; i++) {
                _particles[i] = api.scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription());
                _particles[i]->setPosition({-7.5f + 5.0f * float(i), 0.0f, 0.0f});
                _particles[i]->setTimings(3.7f, fadingTimes[i], {});
            }
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::ParticlesPtr _particles[4];
    };
}

namespace test {
    class emitter_baker_slowing_from_point_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_slowing_from_point_test>();
        }
        void init(const API &api) override {
            // Left emitter has constant graphs: full uniform column
            // Right emitter emits only in the second half of cycle and particles slow down to zero speed:
            // short column at the bottom from the current cycle and dense cluster just below 5 units from the previous one
            //
            const core::EmitterBakerPtr constant = makeRisingFromPointBaker();
            const core::EmitterBakerPtr graphs = makeRisingFromPointBaker("0 0 0 0.5 0 0 0.5 1 0 1 1 0", "0 10 0 1 0 0");
            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);

            api.scene->setCameraLookAt({0.0f, 5.0f, 30.0f}, {0.0f, 5.0f, 0.0f});

            _constant = api.scene->addParticles(texture, constant->getMap(api.rendering), constant->getDescription());
            _constant->setPosition({-5.0f, 0.0f, 0.0f});
            _constant->setTimings(1.75f, 0.0f, {});

            _graphs = api.scene->addParticles(texture, graphs->getMap(api.rendering), graphs->getDescription());
            _graphs->setPosition({5.0f, 0.0f, 0.0f});
            _graphs->setTimings(1.75f, 0.0f, {});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::ParticlesPtr _constant;
        core::SceneInterface::ParticlesPtr _graphs;
    };
}

namespace test {
    class emitter_baker_rising_from_square_outline_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_rising_from_square_outline_test>();
        }
        void init(const API &api) override {
            // Looped emitter: particles rise from 10x10 square outline to the same outline 10 units above
            // Particles are evenly placed along the perimeter in birth order forming a square spiral without particles inside
            //
            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 200);
            desc.setBool("looped", true);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
            desc.setBool("startShapeFill", false);
            desc.setVector3f("startShapeArgs", math::vector3f(10.0f, 0.0f, 10.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
            desc.setBool("endShapeFill", false);
            desc.setVector3f("endShapeArgs", math::vector3f(10.0f, 0.0f, 10.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::LINEAR));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 0.4 0");
            desc.setString("heightGraphData", "0 0.4 0");
            desc.setString("speedGraphData", "0 10 0");
            desc.setString("alphaGraphData", "0 1 0");

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();

            api.scene->setCameraLookAt({20.0f, 25.0f, 20.0f}, {0.0f, 5.0f, 0.0f});
            _particles = api.scene->addParticles(makeWhiteTexture(api), baker->getMap(api.rendering), baker->getDescription());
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
        core::SceneInterface::ParticlesPtr _particles;
    };
}

namespace test {
    class emitter_baker_particles_transform_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_particles_transform_test>();
        }
        void init(const API &api) override {
            // Three instances of the same emitter: particles rise from 4 units wide line to the same line 10 units above
            // Left one is rotated around Z and translated: tilted column with tilted start line
            // Middle one is disabled: nothing is drawn, right one is untransformed: vertical column
            //
            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 100);
            desc.setBool("looped", true);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
            desc.setBool("startShapeFill", true);
            desc.setVector3f("startShapeArgs", math::vector3f(4.0f, 0.0f, 0.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
            desc.setBool("endShapeFill", true);
            desc.setVector3f("endShapeArgs", math::vector3f(4.0f, 0.0f, 0.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::RANDOM));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 0.4 0");
            desc.setString("heightGraphData", "0 0.4 0");
            desc.setString("speedGraphData", "0 10 0");
            desc.setString("alphaGraphData", "0 1 0");

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();

            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            api.scene->setCameraLookAt({0.0f, 5.0f, 30.0f}, {0.0f, 5.0f, 0.0f});

            for (auto &particles : _particles) {
                particles = api.scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription());
                particles->setTimings(1.5f, 0.0f, {});
            }

            _particles[0]->setTransform(math::transform3f({0.0f, 0.0f, 1.0f}, -0.5f).translated({-6.0f, 1.0f, 0.0f}));
            _particles[1]->setEnabled(false);
            _particles[2]->setPosition({6.0f, 0.0f, 0.0f});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 256;
        }

    private:
        core::SceneInterface::ParticlesPtr _particles[3];
    };
}

namespace test {
    class emitter_baker_rising_from_filled_disk_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_rising_from_filled_disk_test>();
        }
        void init(const API &api) override {
            // Looped emitter: particles rise from random points of filled disk (diameter 10) toward random points of the same disk far above
            // Paths are almost vertical, so particles fill the whole volume of 10 units high cylinder, not only its surface
            //
            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 1000);
            desc.setBool("looped", true);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setBool("startShapeFill", true);
            desc.setVector3f("startShapeArgs", math::vector3f(10.0f, 0.0f, 0.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setBool("endShapeFill", true);
            desc.setVector3f("endShapeArgs", math::vector3f(10.0f, 0.0f, 0.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 100.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::RANDOM));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 0.15 0");
            desc.setString("heightGraphData", "0 0.15 0");
            desc.setString("speedGraphData", "0 10 0");
            desc.setString("alphaGraphData", "0 1 0");

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();

            api.scene->setCameraLookAt({0.0f, 12.0f, 22.0f}, {0.0f, 5.0f, 0.0f});
            _particles = api.scene->addParticles(makeWhiteTexture(api), baker->getMap(api.rendering), baker->getDescription());
            _particles->setTimings(1.5f, 0.0f, {});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 512;
        }

    private:
        core::SceneInterface::ParticlesPtr _particles;
    };
}

namespace test {
    class emitter_baker_expanding_sideways_from_disk_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_expanding_sideways_from_disk_test>();
        }
        void init(const API &api) override {
            // End shape offset is changed from vertical to +X before refresh: disk outlines become perpendicular to X
            // Particles move linearly from small disk outline to the larger one 10 units to the right forming a cone lying along X
            //
            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 100);
            desc.setBool("looped", false);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("startShapeArgs", math::vector3f(2.0f, 0.0f, 0.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("endShapeArgs", math::vector3f(10.0f, 0.0f, 0.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::LINEAR));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 0.4 0");
            desc.setString("heightGraphData", "0 0.4 0");
            desc.setString("speedGraphData", "0 10 0");
            desc.setString("alphaGraphData", "0 1 0");

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->setEndShapeOffset(math::vector3f(10.0f, 0.0f, 0.0f));
            baker->refresh();
            _boundsValid = checkSidewaysBounds(api, *baker);

            api.scene->setCameraLookAt({4.5f, 10.0f, 18.0f}, {4.5f, 0.0f, 0.0f});
            _particles = api.scene->addParticles(makeWhiteTexture(api), baker->getMap(api.rendering), baker->getDescription());
            _particles->setTimings(0.875f, 0.0f, {});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return _boundsValid && outOfThresholdPixelCount <= 128;
        }

    private:
        // Cone lies along X: starts at x = 0, goes ~9 units along X, disks spread ~4.6 units in Y and Z
        //
        static bool checkSidewaysBounds(const API &api, const core::EmitterBaker &baker) {
            EXPECT_EQ_F(baker.getMinXYZ().x, 0.0f);
            EXPECT_TRUE(baker.getMaxXYZ().x > 9.0f);
            EXPECT_TRUE(baker.getMaxXYZ().y > 4.0f);
            EXPECT_TRUE(baker.getMaxXYZ().y < 5.0f);
            EXPECT_TRUE(baker.getMinXYZ().y < -4.0f);
            EXPECT_TRUE(baker.getMinXYZ().y > -5.0f);
            EXPECT_TRUE(baker.getMaxXYZ().z > 4.0f);
            EXPECT_TRUE(baker.getMaxXYZ().z < 5.0f);
            EXPECT_TRUE(baker.getMinXYZ().z < -4.0f);
            EXPECT_TRUE(baker.getMinXYZ().z > -5.0f);
            return true;
        }

        bool _boundsValid = false;
        core::SceneInterface::ParticlesPtr _particles;
    };
}

namespace test {
    class emitter_baker_standing_on_cube_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_standing_on_cube_test>();
        }
        void init(const API &api) override {
            // Zero speed: particles stay at their start points on 8x8x8 box
            // Left emitter isn't filled: points only on cube faces, right emitter is filled: points through the whole volume
            //
            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 1000);
            desc.setBool("looped", true);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
            desc.setVector3f("startShapeArgs", math::vector3f(8.0f, 8.0f, 8.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::BOX));
            desc.setVector3f("endShapeArgs", math::vector3f(8.0f, 8.0f, 8.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::RANDOM));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 0.15 0");
            desc.setString("heightGraphData", "0 0.15 0");
            desc.setString("speedGraphData", "0 0 0");
            desc.setString("alphaGraphData", "0 1 0");

            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            api.scene->setCameraLookAt({0.0f, 16.0f, 30.0f}, {0.0f, 0.0f, 0.0f});

            for (std::size_t i = 0; i < 2; i++) {
                desc.setBool("startShapeFill", i == 1);
                core::EmitterBakerPtr baker = core::makeEmitterBaker();
                baker->setParameters(desc);
                baker->refresh();
                _boundsValid[i] = checkCubeBounds(api, *baker);

                _particles[i] = api.scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription());
                _particles[i]->setPosition({-6.0f + 12.0f * float(i), 0.0f, 0.0f});
                _particles[i]->setTimings(1.5f, 0.0f, {});
            }
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return _boundsValid[0] && _boundsValid[1] && outOfThresholdPixelCount <= 512;
        }

    private:
        // Cube 8x8x8 centered at origin: bounds are about -4/+4 on every axis
        //
        static bool checkCubeBounds(const API &api, const core::EmitterBaker &baker) {
            for (int i = 0; i < 3; i++) {
                EXPECT_TRUE(baker.getMinXYZ().flat[i] > -4.01f);
                EXPECT_TRUE(baker.getMinXYZ().flat[i] < -3.9f);
                EXPECT_TRUE(baker.getMaxXYZ().flat[i] < 4.01f);
                EXPECT_TRUE(baker.getMaxXYZ().flat[i] > 3.9f);
            }
            return true;
        }

        bool _boundsValid[2] = {};
        core::SceneInterface::ParticlesPtr _particles[2];
    };
}

namespace test {
    class emitter_baker_rotated_from_point_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_rotated_from_point_test>();
        }
        void init(const API &api) override {
            // Zero speed: large particles stay at the emitter point
            // Left emitter has constant 0 degrees angle: square, right emitter has constant 35 degrees angle: rotated square
            //
            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 10);
            desc.setBool("looped", true);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("startShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("endShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::RANDOM));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 6 0");
            desc.setString("heightGraphData", "0 6 0");
            desc.setString("speedGraphData", "0 0 0");
            desc.setString("alphaGraphData", "0 1 0");

            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            const char *angleGraphs[] = {"0 0 0", "0 35 0"};
            api.scene->setCameraLookAt({0.0f, 0.0f, 30.0f}, {0.0f, 0.0f, 0.0f});

            for (std::size_t i = 0; i < 2; i++) {
                desc.setString("angleGraphData", angleGraphs[i]);
                core::EmitterBakerPtr baker = core::makeEmitterBaker();
                baker->setParameters(desc);
                baker->refresh();

                _particles[i] = api.scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription());
                _particles[i]->setPosition({-6.0f + 12.0f * float(i), 0.0f, 0.0f});
                _particles[i]->setTimings(1.5f, 0.0f, {});
            }
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::ParticlesPtr _particles[2];
    };
}

namespace test {
    class emitter_baker_long_lived_from_point_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_long_lived_from_point_test>();
        }
        void init(const API &api) override {
            // Particles live 1.5 seconds with 0.5 seconds emission cycle and rise 15 units
            // Left looped emitter: continuous uniform column of particles from 3 overlapping cycles
            // Middle emitter isn't looped, stopped emission 0.5 seconds ago: only 5..10 units part of the column
            // Right emitter isn't looped, all particles are dead: nothing
            //
            const core::EmitterBakerPtr looped = makeLongLivedBaker(true);
            const core::EmitterBakerPtr single = makeLongLivedBaker(false);
            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            _mapValid = checkLongLivedMap(api, *looped);

            api.scene->setCameraLookAt({0.0f, 7.5f, 35.0f}, {0.0f, 7.5f, 0.0f});

            _looped = api.scene->addParticles(texture, looped->getMap(api.rendering), looped->getDescription());
            _looped->setPosition({-5.0f, 0.0f, 0.0f});
            _looped->setTimings(3.7f, 0.0f, {});

            _stopped = api.scene->addParticles(texture, single->getMap(api.rendering), single->getDescription());
            _stopped->setTimings(1.0f, 0.0f, {});

            _dead = api.scene->addParticles(texture, single->getMap(api.rendering), single->getDescription());
            _dead->setPosition({5.0f, 0.0f, 0.0f});
            _dead->setTimings(2.2f, 0.0f, {});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return _mapValid && outOfThresholdPixelCount <= 256;
        }

    private:
        // Particle lives 3 emission cycles: map keeps 3 cycles in row for 3 times more particles
        //
        static core::EmitterBakerPtr makeLongLivedBaker(bool looped) {
            util::Description desc;
            desc.setInteger("emissionTimeMs", 500);
            desc.setInteger("particleLifeTimeMs", 1500);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 25);
            desc.setBool("looped", looped);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("startShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("endShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::RANDOM));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 0.5 0");
            desc.setString("heightGraphData", "0 0.5 0");
            desc.setString("speedGraphData", "0 10 0");
            desc.setString("alphaGraphData", "0 1 0");

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();
            return baker;
        }

        static bool checkLongLivedMap(const API &api, const core::EmitterBaker &baker) {
            EXPECT_EQ(baker.getMapWidth(), 75u);
            EXPECT_EQ(baker.getMapHeight(), core::VERTICAL_PIXELS_PER_PARTICLE * 25u * 3u);
            return checkMapHistory(api, baker) && checkMapMasks(api, baker);
        }

        bool _mapValid = false;
        core::SceneInterface::ParticlesPtr _looped;
        core::SceneInterface::ParticlesPtr _stopped;
        core::SceneInterface::ParticlesPtr _dead;
    };
}

namespace test {
    class emitter_baker_oriented_from_point_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_oriented_from_point_test>();
        }
        void init(const API &api) override {
            // Tall thin particles (0.2 x 1.0) fly 10 units along X, camera looks down -Z
            // Upper row: CAMERA orientation, upright quads
            // Lower row: AXIS orientation, quads stretched along the flight direction (horizontal)
            // Right column: WORLD orientation, emitter turned by -90 degrees around X (normal faces camera) and -90 around Z (flies up):
            // quads are turned with the emitter, stretched along its X (vertical)
            //
            const core::EmitterBakerPtr baker = makeFlyingFromPointBaker({10.0f, 0.0f, 0.0f}, 8, "0 0.2 0", "0 1 0", "0 1 0");
            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            util::Description desc = baker->getDescription();

            api.scene->setCameraLookAt({0.0f, 0.0f, 30.0f}, {0.0f, 0.0f, 0.0f});

            for (std::size_t i = 0; i < 3; i++) {
                desc.setInteger("particleOrientation", std::int64_t(i + 1));
                _particles[i] = api.scene->addParticles(texture, baker->getMap(api.rendering), desc);
                _particles[i]->setTimings(1.5f, 0.0f, {});
            }

            _particles[0]->setPosition({-8.0f, 3.0f, 0.0f});
            _particles[1]->setPosition({-8.0f, -3.0f, 0.0f});
            _particles[2]->setTransform((math::transform3f({1.0f, 0.0f, 0.0f}, -0.5f * MATH_PI) * math::transform3f({0.0f, 0.0f, 1.0f}, -0.5f * MATH_PI)).translated({6.0f, -5.0f, 0.0f}));
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 128;
        }

    private:
        core::SceneInterface::ParticlesPtr _particles[3];
    };
}

namespace test {
    class emitter_baker_additive_blend_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<emitter_baker_additive_blend_test>();
        }
        void init(const API &api) override {
            // Two columns of 4 big gray half-transparent quads, each overlapping the next one
            // Left one is mixed: not brighter than the texture, right one is additive: overlaps sum up above the texture brightness
            //
            const core::EmitterBakerPtr baker = makeFlyingFromPointBaker({0.0f, 10.0f, 0.0f}, 4, "0 4 0", "0 4 0", "0 0.5 0");
            const std::uint32_t gray = 0xff808080;
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { &gray });
            util::Description desc = baker->getDescription();
            desc.setInteger("particleOrientation", 1);

            api.scene->setCameraLookAt({0.0f, 5.0f, 30.0f}, {0.0f, 5.0f, 0.0f});

            for (std::size_t i = 0; i < 2; i++) {
                desc.setBool("additiveBlend", i == 1);
                _particles[i] = api.scene->addParticles(texture, baker->getMap(api.rendering), desc);
                _particles[i]->setPosition({-5.0f + 10.0f * float(i), 0.0f, 0.0f});
                _particles[i]->setTimings(1.5f, 0.0f, {});
            }
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::uint8_t *background = framePixel(api, frame, {0.0f, 6.25f, 0.0f});
            const std::uint8_t *mixed = framePixel(api, frame, {-5.0f, 6.25f, 0.0f});
            const std::uint8_t *additive = framePixel(api, frame, {5.0f, 6.25f, 0.0f});

            EXPECT_TRUE(mixed[0] > background[0]);
            EXPECT_TRUE(mixed[0] <= std::max(int(background[0]), 0x80) + 4);
            EXPECT_TRUE(additive[0] > mixed[0] + 16);
            return true;
        }

    private:
        core::SceneInterface::ParticlesPtr _particles[2];
    };
}

namespace test {
    class emitter_baker_color_over_lifetime_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<emitter_baker_color_over_lifetime_test>();
        }
        void init(const API &api) override {
            // Three columns of particles rising 10 units: white, red to blue over lifetime, gray texture tinted with constant color
            //
            const std::uint32_t white = 0xffffffff;
            const std::uint32_t gray = 0xff808080;
            const char *colorGraphs[3] = {"", "0 0xff0000 1 0x0000ff", "0 0x40ff80"};
            const std::uint32_t *texels[3] = {&white, &white, &gray};
            util::Description desc = makeRisingFromPointBaker()->getDescription();
            desc.setInteger("particlesToEmit", 10);

            api.scene->setCameraLookAt({0.0f, 5.0f, 30.0f}, {0.0f, 5.0f, 0.0f});

            for (std::size_t i = 0; i < 3; i++) {
                const core::EmitterBakerPtr baker = core::makeEmitterBaker();
                desc.setString("colorGraphData", colorGraphs[i]);
                baker->setParameters(desc);
                baker->refresh();
                _particles[i] = api.scene->addParticles(api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { texels[i] }), baker->getMap(api.rendering), desc);
                _particles[i]->setPosition({-4.0f + 4.0f * float(i), 0.0f, 0.0f});
                _particles[i]->setTimings(1.5f, 0.0f, {});
            }
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const auto isClose = [](const std::uint8_t *pixel, int r, int g, int b, int tolerance) {
                return std::abs(pixel[0] - r) <= tolerance && std::abs(pixel[1] - g) <= tolerance && std::abs(pixel[2] - b) <= tolerance;
            };
            const std::uint8_t *corner = frame;

            EXPECT_TRUE(isClose(framePixel(api, frame, {-4.0f, 5.0f, 0.0f}), 255, 255, 255, 4));
            EXPECT_TRUE(isClose(framePixel(api, frame, {0.0f, 0.0f, 0.0f}), 255, 0, 0, 24));
            EXPECT_TRUE(isClose(framePixel(api, frame, {0.0f, 5.0f, 0.0f}), 128, 0, 128, 24));
            EXPECT_TRUE(isClose(framePixel(api, frame, {0.0f, 9.0f, 0.0f}), 26, 0, 230, 24));

            for (int i = 1; i < 9; i++) {
                const std::uint8_t *lower = framePixel(api, frame, {0.0f, float(i), 0.0f});
                const std::uint8_t *upper = framePixel(api, frame, {0.0f, float(i + 1), 0.0f});
                EXPECT_LT(upper[0], lower[0]);
                EXPECT_LT(lower[2], upper[2]);
                EXPECT_LT(upper[1], 5);
            }
            for (int i = 1; i < 10; i += 4) {
                EXPECT_TRUE(isClose(framePixel(api, frame, {4.0f, float(i), 0.0f}), 32, 128, 64, 4));
            }

            for (float x = -4.0f; x < 5.0f; x += 2.0f) {
                EXPECT_TRUE(isClose(framePixel(api, frame, {x, 4.5f, 0.0f}), corner[0], corner[1], corner[2], 0));
            }
            return true;
        }

    private:
        core::SceneInterface::ParticlesPtr _particles[3];
    };
}

namespace test {
    class emitter_baker_texture_frames_strip_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<emitter_baker_texture_frames_strip_test>();
        }
        void init(const API &api) override {
            // Static particles with 4x1 red-green-blue-yellow strip texture, from left to right:
            // 4 frames without index graph: red, index 1: green, index 2: blue, index 7 is clamped to the last frame: yellow
            // 1 frame: the whole strip is stretched across the particle as 4 vertical bands
            //
            const foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 4, 1, { STRIP });
            const char *indexGraphs[5] = {"", "0 1 0", "0 2 0", "0 7 0", ""};
            util::Description desc = makeRisingFromPointBaker("0 1 0", "0 0 0")->getDescription();
            desc.setString("widthGraphData", "0 3 0");
            desc.setString("heightGraphData", "0 3 0");

            api.scene->setCameraLookAt({0.0f, 0.0f, 30.0f}, {0.0f, 0.0f, 0.0f});

            for (std::size_t i = 0; i < 5; i++) {
                const core::EmitterBakerPtr baker = core::makeEmitterBaker();
                desc.setString("textureIndexGraphData", indexGraphs[i]);
                desc.setInteger("textureFrames", i < 4 ? 4 : 1);
                baker->setParameters(desc);
                baker->refresh();
                _particles[i] = api.scene->addParticles(texture, baker->getMap(api.rendering), baker->getDescription());
                _particles[i]->setPosition({-8.0f + 4.0f * float(i), 0.0f, 0.0f});
                _particles[i]->setTimings(1.5f, 0.0f, {});
            }
        }
        void updateAndDraw(const API &api) override {}
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const auto isTexel = [&api, frame](float x, std::size_t index) {
                const std::uint8_t *pixel = framePixel(api, frame, {x, 0.0f, 0.0f});
                const std::uint8_t *texel = reinterpret_cast<const std::uint8_t *>(&STRIP[index]);
                return std::abs(pixel[0] - texel[0]) <= 4 && std::abs(pixel[1] - texel[1]) <= 4 && std::abs(pixel[2] - texel[2]) <= 4;
            };

            EXPECT_TRUE(isTexel(-9.0f, 0));     // no index graph: frame 0 on the left side
            EXPECT_TRUE(isTexel(-7.0f, 0));     // no index graph: frame 0 on the right side
            EXPECT_TRUE(isTexel(-4.0f, 1));     // index 1: frame 1
            EXPECT_TRUE(isTexel(0.0f, 2));      // index 2: frame 2
            EXPECT_TRUE(isTexel(4.0f, 3));      // index 7: clamped to the last frame
            EXPECT_TRUE(isTexel(6.875f, 0));    // 1 frame: first band
            EXPECT_TRUE(isTexel(7.625f, 1));    // 1 frame: second band
            EXPECT_TRUE(isTexel(8.375f, 2));    // 1 frame: third band
            EXPECT_TRUE(isTexel(9.125f, 3));    // 1 frame: fourth band
            return true;
        }

    private:
        static constexpr std::uint32_t STRIP[4] = {0xff0000ff, 0xff00ff00, 0xffff0000, 0xff00ffff};
        core::SceneInterface::ParticlesPtr _particles[5];
    };
}

namespace test {
    class emitter_baker_burst_from_disk_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_burst_from_disk_test>();
        }
        void init(const API &api) override {
            // Particles are born at once and fly 10 units per second from disk outline (radius 4) to the disk outline above
            // Left emitter isn't looped, expands to radius 10: single expanding ring
            // Right emitter is looped with 0.5 seconds cycle and doesn't expand: three separate rings 5 units apart
            // Middle emitter isn't looped and all its particles are dead: nothing
            //
            const core::EmitterBakerPtr single = makeBurstBaker(false, 20.0f, "0 0 0");
            const core::EmitterBakerPtr empty = makeBurstBaker(false, 20.0f, "0 0 0 1 0 0");
            const core::EmitterBakerPtr looped = makeBurstBaker(true, 8.0f, "0 0 0");
            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            _mapValid = checkBurstMap(api, *single) && checkBurstMap(api, *empty) && checkBurstMap(api, *looped);

            api.scene->setCameraLookAt({0.0f, 18.0f, 38.0f}, {-1.0f, 6.0f, 0.0f});

            _single = api.scene->addParticles(texture, single->getMap(api.rendering), single->getDescription());
            _single->setPosition({-9.0f, 0.0f, 0.0f});
            _single->setTimings(0.5f, 0.0f, {});

            _dead = api.scene->addParticles(texture, single->getMap(api.rendering), single->getDescription());
            _dead->setTimings(2.2f, 0.0f, {});

            _looped = api.scene->addParticles(texture, looped->getMap(api.rendering), looped->getDescription());
            _looped->setPosition({7.0f, 0.0f, 0.0f});
            _looped->setTimings(3.7f, 0.0f, {});
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return _mapValid && outOfThresholdPixelCount <= 128;
        }

    private:
        // Zero-volume emission graph: every particle of a cycle is born in the first frame of the cycle
        // Particles move from disk outline (radius 4) to disk outline of 'endDiameter' 10 units above
        //
        static core::EmitterBakerPtr makeBurstBaker(bool looped, float endDiameter, const char *emissionGraph) {
            util::Description desc;
            desc.setInteger("emissionTimeMs", 500);
            desc.setInteger("particleLifeTimeMs", 1500);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 40);
            desc.setBool("looped", looped);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("startShapeArgs", math::vector3f(8.0f, 0.0f, 0.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("endShapeArgs", math::vector3f(endDiameter, 0.0f, 0.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::LINEAR));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", emissionGraph);
            desc.setString("widthGraphData", "0 0.4 0");
            desc.setString("heightGraphData", "0 0.4 0");
            desc.setString("speedGraphData", "0 10 0");
            desc.setString("alphaGraphData", "0 1 0");

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();
            return baker;
        }

        // Every particle has the only birth mark (129) in the first column of its cycle (25 columns per cycle)
        //
        static bool checkBurstMap(const API &api, const core::EmitterBaker &baker) {
            const std::uint32_t particles = baker.getMapHeight() / core::VERTICAL_PIXELS_PER_PARTICLE;

            for (std::uint32_t p = 0; p < particles; p++) {
                std::uint32_t births = 0;

                for (std::uint32_t i = 0; i < baker.getMapWidth(); i++) {
                    const std::uint8_t mask = getMapPixel3(baker, p, i)[3];

                    if ((mask & 128) && (mask & 3)) {
                        EXPECT_EQ(i, p / 40 * 25);
                        EXPECT_EQ(mask, 129);
                        births++;
                    }
                }

                EXPECT_EQ(births, 1u);
            }
            return true;
        }

        bool _mapValid = false;
        core::SceneInterface::ParticlesPtr _single;
        core::SceneInterface::ParticlesPtr _dead;
        core::SceneInterface::ParticlesPtr _looped;
    };
}

namespace test {
    class emitter_baker_converging_to_point_from_square_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_converging_to_point_from_square_test>();
        }
        void init(const API &api) override {
            // Start and end shapes have different types, particles are placed linearly in birth order
            // Left: from a point to 10x10 square outline 10 units above: square spiral pyramid
            // Middle: from 10x10 square outline to a point 10 units above: inverted pyramid with apex at the top
            // Right: from disk outline (radius 6) tilted perpendicular to the diagonal offset (7, 7, 0) to axis-aligned 6x6 square outline
            //
            using ShapeType = core::EmitterBaker::ShapeType;
            const core::EmitterBakerPtr fanning = makeShapeToShapeBaker(ShapeType::DISK, 0.0f, ShapeType::BOX, 10.0f, {0.0f, 10.0f, 0.0f});
            const core::EmitterBakerPtr converging = makeShapeToShapeBaker(ShapeType::BOX, 10.0f, ShapeType::DISK, 0.0f, {0.0f, 10.0f, 0.0f});
            const core::EmitterBakerPtr diagonal = makeShapeToShapeBaker(ShapeType::DISK, 12.0f, ShapeType::BOX, 6.0f, {7.0f, 7.0f, 0.0f});
            const core::EmitterBakerPtr bakers[] = {fanning, converging, diagonal};
            const float positions[] = {-12.0f, 0.0f, 10.0f};
            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            _boundsValid = [&] {
                EXPECT_TRUE(fanning->getMaxXYZ().x > 4.0f);                             // fanning: ~4.4 in X near y = 8.8
                EXPECT_TRUE(fanning->getMaxXYZ().x < 5.0f);                             // fanning: square isn't reached (9.8 of ~11..12 units path)
                EXPECT_TRUE(fanning->getMinXYZ().z < -4.0f);                            // fanning: ~4.4 in Z near y = 8.8
                EXPECT_TRUE(fanning->getMinXYZ().z > -5.0f);                            // fanning: square isn't reached
                EXPECT_EQ_F(fanning->getMinXYZ().y, 0.0f);                              // fanning: starts from the point
                EXPECT_TRUE(fanning->getMaxXYZ().y > 8.5f);                             // fanning: rises ~8.8
                EXPECT_EQ_F(converging->getMaxXYZ().x, 5.0f);                           // converging: starts from the square in X
                EXPECT_EQ_F(converging->getMinXYZ().z, -5.0f);                          // converging: starts from the square in Z
                EXPECT_EQ_F(converging->getMinXYZ().y, 0.0f);                           // converging: starts at the ground
                EXPECT_TRUE(converging->getMaxXYZ().y > 8.5f);                          // converging: rises ~8.8
                EXPECT_TRUE(converging->getMaxXYZ().y < 10.0f);                         // converging: point isn't reached
                EXPECT_TRUE(diagonal->getMaxXYZ().x > 6.0f);                            // diagonal: approaches the box around (7, 7) in X
                EXPECT_TRUE(diagonal->getMaxXYZ().y > 6.0f);                            // diagonal: approaches the box around (7, 7) in Y
                EXPECT_TRUE(diagonal->getMinXYZ().x > -4.5f);                           // diagonal: disk tilted around Z, x = -4.2
                EXPECT_TRUE(diagonal->getMinXYZ().y > -4.5f);                           // diagonal: disk tilted around Z, y = -4.2
                EXPECT_TRUE(diagonal->getMaxXYZ().x + diagonal->getMinXYZ().x > 2.0f);  // diagonal: skewed towards the offset in X
                EXPECT_TRUE(diagonal->getMaxXYZ().y + diagonal->getMinXYZ().y > 1.5f);  // diagonal: skewed towards the offset in Y
                EXPECT_TRUE(diagonal->getMaxXYZ().z > 5.5f);                            // diagonal: disk radius 6 along Z
                EXPECT_TRUE(diagonal->getMinXYZ().z < -5.5f);                           // diagonal: disk radius 6 along Z
                return true;
            }();

            api.scene->setCameraLookAt({0.0f, 20.0f, 48.0f}, {0.0f, 4.0f, 0.0f});

            for (std::size_t i = 0; i < 3; i++) {
                _particles[i] = api.scene->addParticles(texture, bakers[i]->getMap(api.rendering), bakers[i]->getDescription());
                _particles[i]->setPosition({positions[i], 0.0f, 0.0f});
                _particles[i]->setTimings(1.5f, 0.0f, {});
            }
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return _boundsValid && outOfThresholdPixelCount <= 256;
        }

    private:
        // Looped emitter: particles fly 10 units during 1 second from 'start' shape to 'end' shape at 'offset'
        //
        static auto makeShapeToShapeBaker(core::EmitterBaker::ShapeType startType, float startSize, core::EmitterBaker::ShapeType endType, float endSize, const math::vector3f &offset) -> core::EmitterBakerPtr {
            auto shapeArgs = [](core::EmitterBaker::ShapeType type, float size) {
                return type == core::EmitterBaker::ShapeType::BOX ? math::vector3f(size, 0.0f, size) : math::vector3f(size, 0.0f, 0.0f);
            };

            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", 200);
            desc.setBool("looped", true);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(startType));
            desc.setVector3f("startShapeArgs", shapeArgs(startType, startSize));
            desc.setInteger("endShapeType", std::int64_t(endType));
            desc.setVector3f("endShapeArgs", shapeArgs(endType, endSize));
            desc.setVector3f("endShapeOffset", offset);
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::LINEAR));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", "0 0.3 0");
            desc.setString("heightGraphData", "0 0.3 0");
            desc.setString("speedGraphData", "0 10 0");
            desc.setString("alphaGraphData", "0 1 0");

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();
            return baker;
        }

        bool _boundsValid = false;
        core::SceneInterface::ParticlesPtr _particles[3];
    };
}

namespace test {
    class emitter_baker_spread_from_point_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<emitter_baker_spread_from_point_test>();
        }
        void init(const API &api) override {
            // Looped emitters rising from a point, from left to right:
            // speed spread 5..15: particles of the same age are at different heights, uneven column up to ~15 units
            // size spread 0.2..1.0: squares of different sizes
            // angle spread -45..45: differently rotated squares
            //
            const core::EmitterBakerPtr speed = makeSpreadBaker(50, "0 0.3 0", "0 10 5", "");
            const core::EmitterBakerPtr size = makeSpreadBaker(12, "0 0.6 0.4", "0 10 0", "");
            const core::EmitterBakerPtr rotated = makeSpreadBaker(10, "0 0.8 0", "0 10 0", "0 0 45");
            const core::EmitterBakerPtr bakers[] = {speed, size, rotated};
            const foundation::RenderTexturePtr texture = makeWhiteTexture(api);
            _mapValid = [&] {
                EXPECT_TRUE(speed->getMaxXYZ().y > 11.0f);  // speed: column rises above 10 units
                EXPECT_TRUE(speed->getMaxXYZ().y < 15.0f);  // speed: but not above 15 units
                EXPECT_EQ_F(size->getMaxSize().x, size->getMaxSize().y);
                for (std::uint32_t p = 0; p < size->getMapHeight() / core::VERTICAL_PIXELS_PER_PARTICLE; p++) {
                    for (std::uint32_t i = 0; i < size->getMapWidth(); i++) {
                        const std::uint8_t *m2 = getMapPixel(*size, p, i, 2);
                        EXPECT_TRUE(m2[0] == m2[2] && m2[1] == m2[3]);  // size: width == height
                    }
                }
                return true;
            }();

            api.scene->setCameraLookAt({0.0f, 7.5f, 22.0f}, {0.0f, 7.5f, 0.0f});

            for (std::size_t i = 0; i < 3; i++) {
                _particles[i] = api.scene->addParticles(texture, bakers[i]->getMap(api.rendering), bakers[i]->getDescription());
                _particles[i]->setPosition({-5.0f + 5.0f * float(i), 0.0f, 0.0f});
                _particles[i]->setTimings(1.5f, 0.0f, {});
            }
        }
        void updateAndDraw(const API &api) override {}
        std::uint8_t getThreshold() const override {
            return 16;
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return _mapValid && outOfThresholdPixelCount <= 256;
        }

    private:
        // Looped emitter: particles rise from a point 10 units up during 1 second
        //
        static auto makeSpreadBaker(std::int64_t particles, const char *sizeGraph, const char *speedGraph, const char *angleGraph) -> core::EmitterBakerPtr {
            util::Description desc;
            desc.setInteger("emissionTimeMs", 1000);
            desc.setInteger("particleLifeTimeMs", 1000);
            desc.setInteger("bakingFrameType", std::int64_t(core::EmitterBaker::BakingTime::BAKE20));
            desc.setInteger("particlesToEmit", particles);
            desc.setBool("looped", true);
            desc.setInteger("randomSeed", 1);
            desc.setInteger("startShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("startShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setInteger("endShapeType", std::int64_t(core::EmitterBaker::ShapeType::DISK));
            desc.setVector3f("endShapeArgs", math::vector3f(0.0f, 0.0f, 0.0f));
            desc.setVector3f("endShapeOffset", math::vector3f(0.0f, 10.0f, 0.0f));
            desc.setInteger("shapeDistributionType", std::int64_t(core::EmitterBaker::ShapeDistribution::RANDOM));
            desc.setInteger("particleOrientation", 1);
            desc.setString("emissionGraphData", "0 1 0");
            desc.setString("widthGraphData", sizeGraph);
            desc.setString("heightGraphData", sizeGraph);
            desc.setString("speedGraphData", speedGraph);
            desc.setString("alphaGraphData", "0 1 0");
            desc.setString("angleGraphData", angleGraph);

            core::EmitterBakerPtr baker = core::makeEmitterBaker();
            baker->setParameters(desc);
            baker->refresh();
            return baker;
        }

        bool _mapValid = false;
        core::SceneInterface::ParticlesPtr _particles[3];
    };
}

// Screenshot tests are named by visual effect: emitter_baker_<motion>_from_<start shape>_test
//
namespace test {
    void registerEmitterBakerTests(TestRunner &runner) {
        REGISTER_UNIT_TEST(emitter_baker_map_test);
        REGISTER_UNIT_TEST(emitter_baker_baking_test);
        REGISTER_UNIT_TEST(emitter_baker_baking_time_test);
        REGISTER_UNIT_TEST(emitter_baker_graph_values_test);
        REGISTER_UNIT_TEST(emitter_baker_angle_graph_test);
        REGISTER_UNIT_TEST(emitter_baker_color_graph_test);
        REGISTER_UNIT_TEST(emitter_baker_defaults_and_partial_parameters_test);
        REGISTER_UNIT_TEST(emitter_baker_texture_index_graph_test);
        REGISTER_UNIT_TEST(emitter_baker_map_position_size_encoding_test);
        REGISTER_UNIT_TEST(emitter_baker_sphere_shape_test);
        REGISTER_UNIT_TEST(emitter_baker_render_options_test);
        REGISTER_PIXEL_TEST("emitter_baker_tests", emitter_baker_additive_blend_test);
        REGISTER_PIXEL_TEST("emitter_baker_tests", emitter_baker_color_over_lifetime_test);
        REGISTER_PIXEL_TEST("emitter_baker_tests", emitter_baker_texture_frames_strip_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_rising_from_square_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_expanding_from_disk_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_trailing_from_point_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_starting_fading_from_point_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_looped_fading_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_slowing_from_point_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_rising_from_square_outline_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_particles_transform_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_rising_from_filled_disk_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_expanding_sideways_from_disk_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_standing_on_cube_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_rotated_from_point_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_long_lived_from_point_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_oriented_from_point_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_burst_from_disk_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_converging_to_point_from_square_test);
        REGISTER_SCREENSHOT_TEST("emitter_baker_tests", emitter_baker_spread_from_point_test);
    }
}
