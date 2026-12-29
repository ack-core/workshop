
#include "runner.h"

namespace test {
    bool rendering_uniquty_test(const API &api) {
        EXPECT_EQ(api.rendering.get(), foundation::RenderingInterface::instance(api.platform).get());
        return true;
    }

    bool rendering_back_buffer_size_test(const API &api) {
        const math::vector2f size = api.rendering->getBackBufferSize();
        EXPECT_EQ(size.x, api.platform->getScreenWidth());
        EXPECT_EQ(size.y, api.platform->getScreenHeight());
        return true;
    }

    bool rendering_statistics_test(const API &api) {
        const foundation::RenderingInterface::StatInfo before = api.rendering->getStatistics();
        const char *shaderSrc = R"(
            vssrc {
                output_position = float4(vertex_position, 0.5, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const foundation::InputLayout layout = foundation::InputLayout {
            .attributes = {
                {"position", foundation::InputAttributeFormat::FLOAT2},
            }
        };
        const float vertexes[] = { 0.0f, 0.0f };
        const std::uint32_t pixel = 0xffffffff;
        {
            foundation::RenderShaderPtr shader = api.rendering->createShader(shaderSrc, layout);
            foundation::RenderShaderPtr sameShader = api.rendering->createShader(shaderSrc, layout);
            foundation::RenderTexturePtr texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { &pixel });
            foundation::RenderTargetPtr target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 4, 4, true);
            foundation::RenderDataPtr data = api.rendering->createData(layout, vertexes, 1);

            const foundation::RenderingInterface::StatInfo &stats = api.rendering->getStatistics();
            EXPECT_NOT_EQ(shader, nullptr);
            EXPECT_EQ(shader, sameShader);
            EXPECT_EQ(stats.shadersCount, before.shadersCount + 1);
            EXPECT_EQ(stats.texturesCount, before.texturesCount + 3);
            EXPECT_EQ(stats.targetsCount, before.targetsCount + 1);
            EXPECT_EQ(stats.dataCount, before.dataCount + 1);
            EXPECT_EQ(stats.objectsCount, before.objectsCount + 6);
        }
        const foundation::RenderingInterface::StatInfo &after = api.rendering->getStatistics();
        EXPECT_EQ(after.shadersCount, before.shadersCount);
        EXPECT_EQ(after.texturesCount, before.texturesCount);
        EXPECT_EQ(after.targetsCount, before.targetsCount);
        EXPECT_EQ(after.dataCount, before.dataCount);
        EXPECT_EQ(after.objectsCount, before.objectsCount);
        return true;
    }

    bool rendering_data_repeat_with_indexes_rejected_test(const API &api) {
        api.platform->setSuppressOutput(false, true);
        const foundation::RenderingInterface::StatInfo before = api.rendering->getStatistics();
        const foundation::InputLayout repeat4 = { .repeat = 4, .attributes = {{"position", foundation::InputAttributeFormat::FLOAT2}} };
        const foundation::InputLayout repeat2 = { .repeat = 2, .attributes = {{"position", foundation::InputAttributeFormat::FLOAT2}} };
        const foundation::InputLayout repeat1 = { .repeat = 1, .attributes = {{"position", foundation::InputAttributeFormat::FLOAT2}} };
        const foundation::InputLayout empty = { .repeat = 4 };
        const float vertexes[] = { 0.0f, 0.0f, 1.0f, 1.0f };
        const std::uint32_t indexes[] = { 0, 1 };
        {
            EXPECT_EQ(api.rendering->createData(repeat4, vertexes, 2, indexes, 2), nullptr);
            EXPECT_EQ(api.rendering->getStatistics().dataCount, before.dataCount);
            EXPECT_EQ(api.rendering->getStatistics().objectsCount, before.objectsCount);
            EXPECT_EQ(api.rendering->createData(repeat2, vertexes, 2, indexes, 2), nullptr);
            EXPECT_EQ(api.rendering->createData(empty, vertexes, 2, indexes, 2), nullptr);
            EXPECT_EQ(api.rendering->getStatistics().dataCount, before.dataCount);

            const foundation::RenderDataPtr plain = api.rendering->createData(repeat4, vertexes, 2);
            EXPECT_NOT_EQ(plain, nullptr);
            EXPECT_EQ(plain->getVertexCount(), 2);
            EXPECT_EQ(plain->getIndexCount(), 0);
            EXPECT_EQ(plain->getStride(), 8);
            EXPECT_EQ(api.rendering->getStatistics().dataCount, before.dataCount + 1);

            const foundation::RenderDataPtr indexed = api.rendering->createData(repeat1, vertexes, 2, indexes, 2);
            EXPECT_NOT_EQ(indexed, nullptr);
            EXPECT_EQ(indexed->getIndexCount(), 2);
        }
        EXPECT_EQ(api.rendering->getStatistics().dataCount, before.dataCount);
        return true;
    }

    bool rendering_shader_cache_by_source_test(const API &api) {
        const std::size_t before = api.rendering->getStatistics().shadersCount;
        const std::string src = R"(
            fixed {
                quad[4] : float2 = [-1.0, -1.0][1.0, -1.0][-1.0, 1.0][1.0, 1.0]
            }
            vssrc {
                output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 0.0, 0.0, 1.0);
            }
        )";
        const std::string copy = src;
        const std::string spaced = src + " ";
        const char *invalidSrc = "fixed { ids[3] : int4 = [0, 1, 2, 3] } vssrc { output_position = float4(0.0, 0.0, 0.5, 1.0); }";
        {
            const foundation::RenderShaderPtr shader = api.rendering->createShader(src.data(), foundation::InputLayout { .repeat = 4 });
            EXPECT_NOT_EQ(shader, nullptr);
            EXPECT_NOT_EQ(copy.data(), src.data());
            EXPECT_EQ(api.rendering->createShader(copy.data(), foundation::InputLayout { .repeat = 4 }), shader);
            EXPECT_EQ(api.rendering->getStatistics().shadersCount, before + 1);

            const foundation::RenderShaderPtr other = api.rendering->createShader(spaced.data(), foundation::InputLayout { .repeat = 4 });
            EXPECT_NOT_EQ(other, nullptr);
            EXPECT_NOT_EQ(other, shader);
            EXPECT_EQ(api.rendering->getStatistics().shadersCount, before + 2);

            const foundation::RenderShaderPtr relayout = api.rendering->createShader(src.data(), foundation::InputLayout { .repeat = 3 });
            EXPECT_EQ(relayout, shader);
            EXPECT_EQ(relayout->getInputLayout().repeat, 4);
            EXPECT_EQ(api.rendering->getStatistics().shadersCount, before + 2);

            EXPECT_EQ(api.rendering->createShader(invalidSrc, foundation::InputLayout { .repeat = 1 }, true), nullptr);
            EXPECT_EQ(api.rendering->createShader(invalidSrc, foundation::InputLayout { .repeat = 1 }, true), nullptr);
            EXPECT_EQ(api.rendering->getStatistics().shadersCount, before + 2);
        }
        EXPECT_EQ(api.rendering->getStatistics().shadersCount, before);
        const foundation::RenderShaderPtr recreated = api.rendering->createShader(src.data(), foundation::InputLayout { .repeat = 4 });
        EXPECT_NOT_EQ(recreated, nullptr);
        EXPECT_EQ(api.rendering->getStatistics().shadersCount, before + 1);
        return true;
    }
}

namespace test {
    class rendering_fill_green_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_fill_green_test>();
        }
        void init(const API &api) override {}
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 1.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {

            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const std::size_t topLeft = 0;
            const std::size_t middle = ((foundation::TESTING_RENDER_HEIGHT / 2) * foundation::TESTING_RENDER_WIDTH + foundation::TESTING_RENDER_WIDTH / 2) * 4;

            for (std::size_t offset : { topLeft, middle }) {
                EXPECT_EQ(frame[offset + 0], 0);
                EXPECT_EQ(frame[offset + 1], 255);
                EXPECT_EQ(frame[offset + 2], 0);
                EXPECT_EQ(frame[offset + 3], 255);
            }
            return true;
        }
    };
}

namespace test {
    class rendering_white_line_on_black_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_white_line_on_black_test>();
        }
        void init(const API &api) override {
            // Diagonal line in the top-left corner, 0.1 margin from screen edges in NDC
            //
            const char *shaderSrc = R"(
                fixed {
                    line[2] : float2 = [-0.9, 0.9][-0.4, 0.4]
                }
                vssrc {
                    output_position = float4(fixed_line[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 2
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::LINES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            struct Pixel {
                std::size_t x, y;
                bool white;
            };
            const Pixel pixels[] = {
                { 30, 30, true }, { 90, 90, true }, { 150, 150, true },     // on the line
                { 20, 20, false }, { 90, 80, false }, { 160, 160, false },  // beyond ends and aside
            };

            for (const Pixel &pixel : pixels) {
                const std::size_t offset = (pixel.y * foundation::TESTING_RENDER_WIDTH + pixel.x) * 4;
                EXPECT_EQ(frame[offset + 0], pixel.white ? 255 : 0);
                EXPECT_EQ(frame[offset + 1], pixel.white ? 255 : 0);
                EXPECT_EQ(frame[offset + 2], pixel.white ? 255 : 0);
                EXPECT_EQ(frame[offset + 3], 255);
            }
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_red_triangle_on_black_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_red_triangle_on_black_test>();
        }
        void init(const API &api) override {
            // Triangle in the top-left corner, 0.1 margin from screen edges in NDC
            //
            const char *shaderSrc = R"(
                fixed {
                    triangle[3] : float2 = [-0.9, 0.9][-0.4, 0.9][-0.9, 0.4]
                }
                vssrc {
                    output_position = float4(fixed_triangle[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 0.0, 0.0, 1.0);
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 3
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            struct Pixel {
                std::size_t x, y;
                bool red;
            };
            const Pixel pixels[] = {
                { 30, 30, true }, { 140, 30, true }, { 30, 140, true },     // inside corners
                { 90, 20, false }, { 20, 90, false }, { 95, 95, false },    // outside edges
            };

            for (const Pixel &pixel : pixels) {
                const std::size_t offset = (pixel.y * foundation::TESTING_RENDER_WIDTH + pixel.x) * 4;
                EXPECT_EQ(frame[offset + 0], pixel.red ? 255 : 0);
                EXPECT_EQ(frame[offset + 1], 0);
                EXPECT_EQ(frame[offset + 2], 0);
                EXPECT_EQ(frame[offset + 3], 255);
            }
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_strip_quads_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_strip_quads_test>();
        }
        void init(const API &api) override {
            // Two strip quads: red in the top-left, green in the bottom-right, 0.1 margin from screen edges and center in NDC
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.8][0.8, 0.8][0.0, 0.0][0.8, 0.0]
                    offset[2] : float2 = [-0.9, 0.1][0.1, -0.9]
                    color[2] : float4 = [1.0, 0.0, 0.0, 1.0][0.0, 1.0, 0.0, 1.0]
                }
                inout {
                    color : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + fixed_offset[vertex_ID], 0.5, 1.0);
                    output_color = fixed_color[vertex_ID];
                }
                fssrc {
                    output_color[0] = input_color;
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 4
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(2);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == 0 && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(35, 35, 255, 0));    // red quad: top-left (1st triangle)
            EXPECT_TRUE(pixelIs(220, 35, 255, 0));   // red quad: top-right
            EXPECT_TRUE(pixelIs(35, 220, 255, 0));   // red quad: bottom-left
            EXPECT_TRUE(pixelIs(220, 220, 255, 0));  // red quad: bottom-right (2nd triangle)
            EXPECT_TRUE(pixelIs(128, 128, 255, 0));  // red quad: center
            EXPECT_TRUE(pixelIs(291, 291, 0, 255));  // green quad: top-left (1st triangle)
            EXPECT_TRUE(pixelIs(476, 291, 0, 255));  // green quad: top-right
            EXPECT_TRUE(pixelIs(291, 476, 0, 255));  // green quad: bottom-left
            EXPECT_TRUE(pixelIs(476, 476, 0, 255));  // green quad: bottom-right (2nd triangle)
            EXPECT_TRUE(pixelIs(384, 384, 0, 255));  // green quad: center
            EXPECT_TRUE(pixelIs(15, 128, 0, 0));     // outside red quad: left
            EXPECT_TRUE(pixelIs(240, 128, 0, 0));    // outside red quad: right
            EXPECT_TRUE(pixelIs(128, 240, 0, 0));    // outside red quad: bottom
            EXPECT_TRUE(pixelIs(496, 384, 0, 0));    // outside green quad: right
            EXPECT_TRUE(pixelIs(384, 496, 0, 0));    // outside green quad: bottom
            EXPECT_TRUE(pixelIs(384, 128, 0, 0));    // empty top-right corner
            EXPECT_TRUE(pixelIs(128, 384, 0, 0));    // empty bottom-left corner
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_shader_constants_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_shader_constants_test>();
        }
        void init(const API &api) override {
            const char *shaderSrc = R"(
                fixed {
                    triangle[3] : float2 = [-0.9, 0.9][-0.4, 0.9][-0.9, 0.4]
                }
                const {
                    offset : float4
                    color : float4
                }
                vssrc {
                    output_position = float4(fixed_triangle[repeat_ID], 0.5, 1.0) + const_offset;
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 3
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
            _frameId = api.rendering->getStatistics().frameId;
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);

                const Constants left = { { 0.0f, 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f, 1.0f } };
                const Constants right = { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 1.0f } };

                rendering.applyShaderConstants(&left);
                rendering.draw(1);
                rendering.applyShaderConstants(&right);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            EXPECT_TRUE(isPixel(frame, 40, 40, 255, 0));    // first draw, red triangle
            EXPECT_TRUE(isPixel(frame, 300, 40, 0, 255));   // second draw, blue triangle
            EXPECT_TRUE(isPixel(frame, 220, 40, 0, 0));     // between triangles
            EXPECT_TRUE(isPixel(frame, 40, 300, 0, 0));     // below first triangle
            EXPECT_TRUE(isPixel(frame, 300, 300, 0, 0));    // below second triangle
            EXPECT_LT(_frameId, api.rendering->getStatistics().frameId);
            EXPECT_LT(5, api.rendering->getStatistics().lastFrameVertices);
            return true;
        }

    private:
        struct Constants {
            math::vector4f offset;
            math::vector4f color;
        };

        static bool isPixel(const std::uint8_t *frame, std::size_t x, std::size_t y, std::uint8_t r, std::uint8_t b) {
            const std::uint8_t *pixel = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
            return pixel[0] == r && pixel[1] == 0 && pixel[2] == b && pixel[3] == 255;
        }

        foundation::RenderShaderPtr _shader;
        std::uint64_t _frameId = 0;
    };
}

namespace test {
    class rendering_blend_types_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_blend_types_test>();
        }
        void init(const API &api) override {
            // Overlapping semi-transparent red and blue quads: mixing on the top half, additive on the bottom half
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.8][0.8, 0.8][0.0, 0.0][0.8, 0.0]
                }
                const {
                    offset : float4
                    color : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0) + const_offset;
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 4
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawPair(rendering, foundation::BlendType::MIXING, 0.1f);
                drawPair(rendering, foundation::BlendType::ADDITIVE, -0.9f);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            EXPECT_TRUE(isPixel(frame, 77, 128, 128, 0));     // mixing: red only
            EXPECT_TRUE(isPixel(frame, 179, 128, 64, 128));   // mixing: blue over red
            EXPECT_TRUE(isPixel(frame, 282, 128, 0, 128));    // mixing: blue only
            EXPECT_TRUE(isPixel(frame, 77, 384, 128, 0));     // additive: red only
            EXPECT_TRUE(isPixel(frame, 179, 384, 128, 128));  // additive: blue plus red
            EXPECT_TRUE(isPixel(frame, 282, 384, 0, 128));    // additive: blue only
            EXPECT_TRUE(isPixel(frame, 450, 128, 0, 0));      // empty
            return true;
        }

    private:
        struct Constants {
            math::vector4f offset;
            math::vector4f color;
        };

        void drawPair(foundation::RenderingInterface &rendering, foundation::BlendType blendType, float y) {
            const Constants red = { { -0.9f, y, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f, 0.5f } };
            const Constants blue = { { -0.5f, y, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.5f } };

            rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, blendType, foundation::DepthBehavior::DISABLED);
            rendering.applyShaderConstants(&red);
            rendering.draw(1);
            rendering.applyShaderConstants(&blue);
            rendering.draw(1);
        }

        static bool isPixel(const std::uint8_t *frame, std::size_t x, std::size_t y, int r, int b) {
            const std::uint8_t *pixel = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
            return std::abs(pixel[0] - r) < 3 && pixel[1] == 0 && std::abs(pixel[2] - b) < 3;
        }

        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_blend_into_target_alpha_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_blend_into_target_alpha_test>();
        }
        void init(const API &api) override {
            // Two-texture target cleared with semi-transparent color: mixing quad on the top-left, additive quad on the top-right
            // Screen quarters: texture 0 rgb, texture 0 alpha, texture 1 rgb, texture 1 alpha
            //
            const char *quadSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, -1.0][1.0, -1.0]
                }
                const {
                    offset : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 0.0, 0.0, 0.5);
                    output_color[1] = float4(0.0, 1.0, 0.0, 0.25);
                }
            )";
            const char *screenSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    offset : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    float4 c = _tex2d(0, input_uv);
                    output_color[0] = float4(_lerp(c.rgb, float3(c.a, c.a, c.a), const_offset.z), 1.0);
                }
            )";
            _quadShader = api.rendering->createShader(quadSrc, foundation::InputLayout { .repeat = 4 });
            _screenShader = api.rendering->createShader(screenSrc, foundation::InputLayout { .repeat = 4 });
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 2, 64, 64, false);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(_target, nullptr, math::color{ 0.0f, 0.5f, 1.0f, 0.5f }, [&](foundation::RenderingInterface &rendering) {
                const math::vector4f left = { -1.0f, 1.0f, 0.0f, 0.0f };
                const math::vector4f right = { 0.0f, 1.0f, 0.0f, 0.0f };

                rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&left);
                rendering.draw(1);
                rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::ADDITIVE, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&right);
                rendering.draw(1);
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_screenShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);

                for (std::uint32_t i = 0; i < 4; i++) {
                    const math::vector4f offset = { float(i % 2) - 1.0f, 1.0f - float(i / 2), float(i % 2), 0.0f };
                    rendering.applyTextures({ { _target->getTexture(i / 2), foundation::SamplerType::NEAREST } });
                    rendering.applyShaderConstants(&offset);
                    rendering.draw(1);
                }
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_quadShader, nullptr);
            EXPECT_NOT_EQ(_screenShader, nullptr);
            EXPECT_NOT_EQ(_target, nullptr);

            const std::size_t w = foundation::TESTING_RENDER_WIDTH;
            const std::size_t h = foundation::TESTING_RENDER_HEIGHT;

            auto pixelIs = [frame, w, h](std::size_t quarter, std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + ((quarter / 2 * h / 2 + y * h / 8) * w + quarter % 2 * w / 2 + x * w / 8) * 4;
                return std::abs(p[0] - r) < 3 && std::abs(p[1] - g) < 3 && std::abs(p[2] - b) < 3;
            };

            EXPECT_TRUE(pixelIs(0, 1, 1, 128, 64, 128));    // texture 0 rgb: mixing
            EXPECT_TRUE(pixelIs(0, 3, 1, 128, 128, 255));   // texture 0 rgb: additive
            EXPECT_TRUE(pixelIs(0, 1, 3, 0, 128, 255));     // texture 0 rgb: clear
            EXPECT_TRUE(pixelIs(0, 3, 3, 0, 128, 255));     // texture 0 rgb: clear
            EXPECT_TRUE(pixelIs(1, 1, 1, 128, 128, 128));   // texture 0 alpha: mixing
            EXPECT_TRUE(pixelIs(1, 3, 1, 255, 255, 255));   // texture 0 alpha: additive
            EXPECT_TRUE(pixelIs(1, 1, 3, 128, 128, 128));   // texture 0 alpha: clear
            EXPECT_TRUE(pixelIs(1, 3, 3, 128, 128, 128));   // texture 0 alpha: clear
            EXPECT_TRUE(pixelIs(2, 1, 1, 0, 159, 191));     // texture 1 rgb: mixing
            EXPECT_TRUE(pixelIs(2, 3, 1, 0, 191, 255));     // texture 1 rgb: additive
            EXPECT_TRUE(pixelIs(2, 1, 3, 0, 128, 255));     // texture 1 rgb: clear
            EXPECT_TRUE(pixelIs(2, 3, 3, 0, 128, 255));     // texture 1 rgb: clear
            EXPECT_TRUE(pixelIs(3, 1, 1, 112, 112, 112));   // texture 1 alpha: mixing
            EXPECT_TRUE(pixelIs(3, 3, 1, 191, 191, 191));   // texture 1 alpha: additive
            EXPECT_TRUE(pixelIs(3, 1, 3, 128, 128, 128));   // texture 1 alpha: clear
            EXPECT_TRUE(pixelIs(3, 3, 3, 128, 128, 128));   // texture 1 alpha: clear
            return true;
        }

    private:
        foundation::RenderShaderPtr _quadShader;
        foundation::RenderShaderPtr _screenShader;
        foundation::RenderTargetPtr _target;
    };
}

namespace test {
    class rendering_depth_behavior_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_depth_behavior_test>();
        }
        void init(const API &api) override {
            // Near red and far green quads overlapping in each quadrant of the target with z-buffer, then target texture drawn as fullscreen quad
            //
            const char *quadSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, -1.0][1.0, -1.0]
                }
                const {
                    offset : float4
                    color : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, const_offset.z, 1.0);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const char *screenSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 1.0][1.0, 1.0][-1.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            _quadShader = api.rendering->createShader(quadSrc, foundation::InputLayout { .repeat = 4 });
            _screenShader = api.rendering->createShader(screenSrc, foundation::InputLayout { .repeat = 4 });
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 64, 64, true);
        }
        void updateAndDraw(const API &api) override {
            using foundation::DepthBehavior;

            api.rendering->forTarget(_target, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawQuad(rendering, DepthBehavior::TEST_AND_WRITE, -1.0f, 1.0f, true);
                drawQuad(rendering, DepthBehavior::TEST_AND_WRITE, -1.0f, 1.0f, false);
                drawQuad(rendering, DepthBehavior::TEST_AND_WRITE, -1.0f, 0.0f, false);
                drawQuad(rendering, DepthBehavior::TEST_AND_WRITE, -1.0f, 0.0f, true);
                drawQuad(rendering, DepthBehavior::TEST_ONLY, 0.0f, 1.0f, true);
                drawQuad(rendering, DepthBehavior::TEST_AND_WRITE, 0.0f, 1.0f, false);
                drawQuad(rendering, DepthBehavior::TEST_AND_WRITE, 0.0f, 0.0f, true);
                drawQuad(rendering, DepthBehavior::TEST_ONLY, 0.0f, 0.0f, false);
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_screenShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, DepthBehavior::DISABLED);
                rendering.applyTextures({ { _target->getTexture(0), foundation::SamplerType::NEAREST } });
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_quadShader, nullptr);
            EXPECT_NOT_EQ(_screenShader, nullptr);
            EXPECT_NOT_EQ(_target, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == 0 && p[3] == 255;
            };

            const std::size_t w = foundation::TESTING_RENDER_WIDTH;
            const std::size_t h = foundation::TESTING_RENDER_HEIGHT;

            EXPECT_TRUE(pixelIs(w / 4, h / 4, 255, 0));           // test and write: near drawn first stays visible
            EXPECT_TRUE(pixelIs(w / 4, h * 3 / 4, 255, 0));       // test and write: near drawn last overwrites far
            EXPECT_TRUE(pixelIs(w * 3 / 4, h / 4, 0, 255));       // test only: near doesn't write depth, far overwrites it
            EXPECT_TRUE(pixelIs(w * 3 / 4, h * 3 / 4, 255, 0));   // test only: far fails depth test against near
            return true;
        }

    private:
        struct Constants {
            math::vector4f offset;
            math::vector4f color;
        };

        // near quad is red, far quad is green
        //
        void drawQuad(foundation::RenderingInterface &rendering, foundation::DepthBehavior depthBehavior, float x, float y, bool isNear) {
            const Constants constants = { { x, y, isNear ? 0.8f : 0.2f, 0.0f }, { isNear ? 1.0f : 0.0f, isNear ? 0.0f : 1.0f, 0.0f, 1.0f } };
            rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, depthBehavior);
            rendering.applyShaderConstants(&constants);
            rendering.draw(1);
        }

        foundation::RenderShaderPtr _quadShader;
        foundation::RenderShaderPtr _screenShader;
        foundation::RenderTargetPtr _target;
    };
}

namespace test {
    class rendering_target_no_clear_and_depth_override_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_target_no_clear_and_depth_override_test>();
        }
        void init(const API &api) override {
            // First target: red top-left quad, then without color clear - near green bottom half
            // Second target: far yellow fullscreen quad tested against first target's depth
            // Targets are drawn on the left and right halves of the screen
            //
            const char *quadSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, -1.0][1.0, -1.0]
                }
                const {
                    offset : float4
                    color : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] * const_offset.w + const_offset.xy, const_offset.z, 1.0);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const char *screenSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 1.0][1.0, 1.0][0.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    offset : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            _quadShader = api.rendering->createShader(quadSrc, foundation::InputLayout { .repeat = 4 });
            _screenShader = api.rendering->createShader(screenSrc, foundation::InputLayout { .repeat = 4 });
            _first = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 64, 64, true);
            _second = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 64, 64, true);
        }
        void updateAndDraw(const API &api) override {
            using foundation::DepthBehavior;

            api.rendering->forTarget(_first, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawQuad(rendering, DepthBehavior::DISABLED, { -1.0f, 1.0f, 0.5f, 1.0f }, { 1.0f, 0.0f, 0.0f, 1.0f });
            });
            api.rendering->forTarget(_first, nullptr, std::nullopt, [&](foundation::RenderingInterface &rendering) {
                drawQuad(rendering, DepthBehavior::TEST_AND_WRITE, { -1.0f, 0.0f, 0.8f, 2.0f }, { 0.0f, 1.0f, 0.0f, 1.0f });
            });
            api.rendering->forTarget(_second, _first->getDepth(), math::color{ 0.0f, 0.0f, 1.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawQuad(rendering, DepthBehavior::TEST_ONLY, { -1.0f, 1.0f, 0.5f, 2.0f }, { 1.0f, 1.0f, 0.0f, 1.0f });
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawScreen(rendering, _first, -1.0f);
                drawScreen(rendering, _second, 0.0f);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_quadShader, nullptr);
            EXPECT_NOT_EQ(_screenShader, nullptr);
            EXPECT_NOT_EQ(_first, nullptr);
            EXPECT_NOT_EQ(_second, nullptr);
            EXPECT_NOT_EQ(_first->getDepth(), nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            const std::size_t w = foundation::TESTING_RENDER_WIDTH;
            const std::size_t h = foundation::TESTING_RENDER_HEIGHT;

            EXPECT_TRUE(pixelIs(w / 8, h / 4, 255, 0, 0));          // first: red kept without clear
            EXPECT_TRUE(pixelIs(w * 3 / 8, h / 4, 0, 0, 0));        // first: cleared at first pass
            EXPECT_TRUE(pixelIs(w / 4, h * 3 / 4, 0, 255, 0));      // first: green drawn without clear
            EXPECT_TRUE(pixelIs(w * 3 / 4, h / 4, 255, 255, 0));    // second: yellow passes empty depth
            EXPECT_TRUE(pixelIs(w * 3 / 4, h * 3 / 4, 0, 0, 255));  // second: yellow rejected by first's depth
            return true;
        }

    private:
        struct Constants {
            math::vector4f offset;
            math::vector4f color;
        };

        void drawQuad(foundation::RenderingInterface &rendering, foundation::DepthBehavior depthBehavior, const math::vector4f &offset, const math::vector4f &color) {
            const Constants constants = { offset, color };
            rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, depthBehavior);
            rendering.applyShaderConstants(&constants);
            rendering.draw(1);
        }
        void drawScreen(foundation::RenderingInterface &rendering, const foundation::RenderTargetPtr &target, float x) {
            const math::vector4f offset = { x, 0.0f, 0.0f, 0.0f };
            rendering.applyShader(_screenShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
            rendering.applyShaderConstants(&offset);
            rendering.applyTextures({ { target->getTexture(0), foundation::SamplerType::NEAREST } });
            rendering.draw(1);
        }

        foundation::RenderShaderPtr _quadShader;
        foundation::RenderShaderPtr _screenShader;
        foundation::RenderTargetPtr _first;
        foundation::RenderTargetPtr _second;
    };
}

namespace test {
    class rendering_target_chain_and_reuse_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_target_chain_and_reuse_test>();
        }
        void init(const API &api) override {
            // A (64x32): blue with red top-left quarter, sampled into B (32x64) with green bottom-right quarter
            // B goes to the left half of the screen, then A is redrawn (blue with yellow bottom-right) to the right half
            //
            const char *quadSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, -1.0][1.0, -1.0]
                }
                const {
                    offset : float4
                    color : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const char *textureSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 1.0][1.0, 1.0][0.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    offset : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID].x * const_offset.z + const_offset.x, fixed_quad[repeat_ID].y, 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            _quadShader = api.rendering->createShader(quadSrc, foundation::InputLayout { .repeat = 4 });
            _textureShader = api.rendering->createShader(textureSrc, foundation::InputLayout { .repeat = 4 });
            _a = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 64, 32, false);
            _b = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 32, 64, false);
        }
        void updateAndDraw(const API &api) override {
            const math::color blue = { 0.0f, 0.0f, 1.0f, 1.0f };

            api.rendering->forTarget(_a, nullptr, blue, [&](foundation::RenderingInterface &rendering) {
                drawQuad(rendering, { -1.0f, 1.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f, 1.0f });
            });
            api.rendering->forTarget(_b, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawTexture(rendering, _a, -1.0f, 2.0f);
                drawQuad(rendering, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 1.0f });
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawTexture(rendering, _b, -1.0f, 1.0f);
            });
            api.rendering->forTarget(_a, nullptr, blue, [&](foundation::RenderingInterface &rendering) {
                drawQuad(rendering, { 0.0f, 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f, 1.0f });
            });
            api.rendering->forTarget(nullptr, nullptr, std::nullopt, [&](foundation::RenderingInterface &rendering) {
                drawTexture(rendering, _a, 0.0f, 1.0f);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_quadShader, nullptr);
            EXPECT_NOT_EQ(_textureShader, nullptr);
            EXPECT_NOT_EQ(_a, nullptr);
            EXPECT_NOT_EQ(_b, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            const std::size_t w = foundation::TESTING_RENDER_WIDTH;
            const std::size_t h = foundation::TESTING_RENDER_HEIGHT;

            EXPECT_TRUE(pixelIs(w / 8, h / 4, 255, 0, 0));              // B: first A's red top-left quarter
            EXPECT_TRUE(pixelIs(w * 3 / 8, h / 4, 0, 0, 255));          // B: first A's blue top-right
            EXPECT_TRUE(pixelIs(w / 8, h * 3 / 4, 0, 0, 255));          // B: first A's blue bottom-left
            EXPECT_TRUE(pixelIs(w * 3 / 8, h * 3 / 4, 0, 255, 0));      // B: own green bottom-right
            EXPECT_TRUE(pixelIs(w * 5 / 8, h / 4, 0, 0, 255));          // redrawn A: red is gone
            EXPECT_TRUE(pixelIs(w * 7 / 8, h / 4, 0, 0, 255));          // redrawn A: blue top-right
            EXPECT_TRUE(pixelIs(w * 7 / 8, h * 3 / 4, 255, 255, 0));    // redrawn A: yellow bottom-right
            return true;
        }

    private:
        struct Constants {
            math::vector4f offset;
            math::vector4f color;
        };

        void drawQuad(foundation::RenderingInterface &rendering, const math::vector4f &offset, const math::vector4f &color) {
            const Constants constants = { offset, color };
            rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
            rendering.applyShaderConstants(&constants);
            rendering.draw(1);
        }
        void drawTexture(foundation::RenderingInterface &rendering, const foundation::RenderTargetPtr &target, float x, float width) {
            const math::vector4f offset = { x, 0.0f, width, 0.0f };
            rendering.applyShader(_textureShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
            rendering.applyShaderConstants(&offset);
            rendering.applyTextures({ { target->getTexture(0), foundation::SamplerType::NEAREST } });
            rendering.draw(1);
        }

        foundation::RenderShaderPtr _quadShader;
        foundation::RenderShaderPtr _textureShader;
        foundation::RenderTargetPtr _a;
        foundation::RenderTargetPtr _b;
    };
}

namespace test {
    class rendering_points_and_line_strip_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_points_and_line_strip_test>();
        }
        void init(const API &api) override {
            // White strip 'Г' in the top-left quarter
            //
            const char *stripSrc = R"(
                fixed {
                    strip[3] : float2 = [-0.9, 0.7][-0.3, 0.7][-0.3, 0.1]
                }
                vssrc {
                    output_position = float4(fixed_strip[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
                }
            )";
            // White points at pixel centers (320, 64), (384, 64), (448, 64)
            //
            const char *pointsSrc = R"(
                fixed {
                    points[3] : float2 = [0.251953125, 0.748046875][0.501953125, 0.748046875][0.751953125, 0.748046875]
                }
                vssrc {
                    output_position = float4(fixed_points[vertex_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
                }
            )";
            const char *dynamicSrc = R"(
                const {
                    color : float4
                }
                vssrc {
                    output_position = float4(vertex_position, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            _stripShader = api.rendering->createShader(stripSrc, foundation::InputLayout { .repeat = 3 });
            _pointsShader = api.rendering->createShader(pointsSrc, foundation::InputLayout {});
            _dynamicShader = api.rendering->createShader(dynamicSrc, _layout);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                const math::vector4f red = { 1.0f, 0.0f, 0.0f, 1.0f };
                const math::vector4f green = { 0.0f, 1.0f, 0.0f, 1.0f };
                const float strip[] = { -0.9f, -0.3f, -0.3f, -0.3f, -0.3f, -0.9f };
                const float points[] = { 0.251953125f, -0.751953125f, 0.501953125f, -0.751953125f, 0.751953125f, -0.751953125f };

                rendering.applyShader(_stripShader, foundation::RenderTopology::LINESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(1);
                rendering.applyShader(_pointsShader, foundation::RenderTopology::POINTS, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(3);
                rendering.applyShader(_dynamicShader, foundation::RenderTopology::LINESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&red);
                rendering.draw(strip, 3);
                rendering.applyShader(_dynamicShader, foundation::RenderTopology::POINTS, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&green);
                rendering.draw(points, 3);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_stripShader, nullptr);
            EXPECT_NOT_EQ(_pointsShader, nullptr);
            EXPECT_NOT_EQ(_dynamicShader, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(100, 76, 255, 255, 255));   // fixed strip: 1st segment
            EXPECT_TRUE(pixelIs(179, 150, 255, 255, 255));  // fixed strip: 2nd segment
            EXPECT_TRUE(pixelIs(102, 153, 0, 0, 0));        // fixed strip: no closing segment
            EXPECT_TRUE(pixelIs(100, 90, 0, 0, 0));         // fixed strip: below 1st segment
            EXPECT_TRUE(pixelIs(320, 64, 255, 255, 255));   // fixed points: 1st
            EXPECT_TRUE(pixelIs(384, 64, 255, 255, 255));   // fixed points: 2nd
            EXPECT_TRUE(pixelIs(448, 64, 255, 255, 255));   // fixed points: 3rd
            EXPECT_TRUE(pixelIs(321, 64, 0, 0, 0));         // fixed points: right of 1st
            EXPECT_TRUE(pixelIs(384, 65, 0, 0, 0));         // fixed points: below 2nd
            EXPECT_TRUE(pixelIs(416, 64, 0, 0, 0));         // fixed points: between 2nd and 3rd
            EXPECT_TRUE(pixelIs(100, 332, 255, 0, 0));      // dynamic strip: 1st segment
            EXPECT_TRUE(pixelIs(179, 410, 255, 0, 0));      // dynamic strip: 2nd segment
            EXPECT_TRUE(pixelIs(102, 409, 0, 0, 0));        // dynamic strip: no closing segment
            EXPECT_TRUE(pixelIs(320, 448, 0, 255, 0));      // dynamic points: 1st
            EXPECT_TRUE(pixelIs(384, 448, 0, 255, 0));      // dynamic points: 2nd
            EXPECT_TRUE(pixelIs(448, 448, 0, 255, 0));      // dynamic points: 3rd
            EXPECT_TRUE(pixelIs(447, 448, 0, 0, 0));        // dynamic points: left of 3rd
            EXPECT_TRUE(pixelIs(320, 447, 0, 0, 0));        // dynamic points: above 1st
            EXPECT_TRUE(pixelIs(352, 448, 0, 0, 0));        // dynamic points: between 1st and 2nd
            return true;
        }

    private:
        const foundation::InputLayout _layout = foundation::InputLayout {
            .attributes = {
                {"position", foundation::InputAttributeFormat::FLOAT2},
            }
        };

        foundation::RenderShaderPtr _stripShader;
        foundation::RenderShaderPtr _pointsShader;
        foundation::RenderShaderPtr _dynamicShader;
    };
}

namespace test {
    class rendering_multiple_texture_slots_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_multiple_texture_slots_test>();
        }
        void init(const API &api) override {
            // Two half-screen quads sampling three 2x1 textures at u = 0.375: NEAREST gives the left texel, LINEAR gives 3/4 left + 1/4 right
            // Output channels are taken from different slots: r from slot 0, g from slot 6, b from slot 7. Other slots are fillers
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 1.0][1.0, 1.0][0.0, -1.0][1.0, -1.0]
                }
                const {
                    offset : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                }
                fssrc {
                    float2 uv = float2(0.375, 0.5);
                    output_color[0] = float4(_tex2d(0, uv).r, _tex2d(6, uv).g, _tex2d(7, uv).b, 1.0);
                }
            )";
            const std::uint32_t red[] = { 0xff0000ff, 0xff000000 };
            const std::uint32_t green[] = { 0xff000000, 0xff00ff00 };
            const std::uint32_t blue[] = { 0xffff0000, 0xff000000 };
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            _red = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 1, { red });
            _green = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 1, { green });
            _blue = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 1, { blue });
        }
        void updateAndDraw(const API &api) override {
            const math::vector4f left = { -1.0f, 0.0f, 0.0f, 0.0f };
            const math::vector4f right = { 0.0f, 0.0f, 0.0f, 0.0f };
            const std::pair<foundation::RenderTexturePtr, foundation::SamplerType> filler = { _red, foundation::SamplerType::NEAREST };
            const std::vector<std::pair<foundation::RenderTexturePtr, foundation::SamplerType>> textures = {
                { _red, foundation::SamplerType::LINEAR },
                filler, filler, filler, filler, filler,
                { _green, foundation::SamplerType::NEAREST },
                { _blue, foundation::SamplerType::LINEAR },
            };
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&left);
                rendering.applyTextures({
                    { _red, foundation::SamplerType::NEAREST },
                    filler, filler, filler, filler, filler,
                    { _green, foundation::SamplerType::LINEAR },
                    { _blue, foundation::SamplerType::NEAREST },
                });
                rendering.draw(1);
                rendering.applyShaderConstants(&right);
                rendering.applyTextures(textures);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            const std::uint8_t *l = frame + (foundation::TESTING_RENDER_HEIGHT / 2 * foundation::TESTING_RENDER_WIDTH + foundation::TESTING_RENDER_WIDTH / 4) * 4;
            const std::uint8_t *r = frame + (foundation::TESTING_RENDER_HEIGHT / 2 * foundation::TESTING_RENDER_WIDTH + foundation::TESTING_RENDER_WIDTH * 3 / 4) * 4;
            auto isLinear = [](std::uint8_t v, int expected) { return std::abs(int(v) - expected) <= 3; };

            EXPECT_EQ(l[0], 255);               // initializer_list, slot 0 NEAREST
            EXPECT_TRUE(isLinear(l[1], 64));    // initializer_list, slot 6 LINEAR
            EXPECT_EQ(l[2], 255);               // initializer_list, slot 7 NEAREST
            EXPECT_TRUE(isLinear(r[0], 191));   // vector, slot 0 LINEAR
            EXPECT_EQ(r[1], 0);                 // vector, slot 6 NEAREST
            EXPECT_TRUE(isLinear(r[2], 191));   // vector, slot 7 LINEAR
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _red;
        foundation::RenderTexturePtr _green;
        foundation::RenderTexturePtr _blue;
    };
}

namespace test {
    class rendering_frame_constants_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_frame_constants_test>();
        }
        void init(const API &api) override {
            // Same centered quad moved by each frame matrix: red by plm, green by std, blue by inv
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-0.2, 0.2][0.2, 0.2][-0.2, -0.2][0.2, -0.2]
                    color[3] : float4 = [1.0, 0.0, 0.0, 1.0][0.0, 1.0, 0.0, 1.0][0.0, 0.0, 1.0, 1.0]
                }
                inout {
                    color : float4
                }
                vssrc {
                    float4 p = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                    float4 plmPos = _transform(p, frame_plmVPMatrix);
                    float4 stdPos = _transform(p, frame_stdVPMatrix);
                    float4 invPos = _transform(p, frame_invVPMatrix);
                    output_position = _select(_select(plmPos, stdPos, vertex_ID == 1), invPos, vertex_ID == 2);
                    output_color = fixed_color[vertex_ID];
                }
                fssrc {
                    output_color[0] = input_color;
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 4
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
        }
        void updateAndDraw(const API &api) override {
            const math::transform3f vp = math::transform3f::identity().translated({ -0.5f, 0.5f, 0.0f });
            const math::transform3f ivp = math::transform3f::identity().translated({ 0.0f, -0.5f, 0.0f });
            api.rendering->updateFrameConstants(vp, _svp, ivp, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(3);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(128, 128, 255, 0, 0));  // plm: top-left
            EXPECT_TRUE(pixelIs(384, 128, 0, 255, 0));  // std: top-right
            EXPECT_TRUE(pixelIs(256, 384, 0, 0, 255));  // inv: bottom-center
            EXPECT_TRUE(pixelIs(256, 256, 0, 0, 0));    // untransformed position
            EXPECT_TRUE(pixelIs(256, 128, 0, 0, 0));    // between top quads

            const math::transform3f svp = api.rendering->getStdVPMatrix();
            EXPECT_EQ_F(svp.m41, _svp.m41);
            EXPECT_EQ_F(svp.m42, _svp.m42);
            return true;
        }

    private:
        const math::transform3f _svp = math::transform3f::identity().translated({ 0.5f, 0.5f, 0.0f });
        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_frame_rt_bounds_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_frame_rt_bounds_test>();
        }
        void init(const API &api) override {
            // Rects are given in pixels and converted to NDC with frame_rtBounds, so their placement depends on it
            //
            const char *rectSrc = R"(
                fixed {
                    corner[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    rect : float4
                    color : float4
                }
                vssrc {
                    float2 pixel = const_rect.xy + fixed_corner[repeat_ID] * const_rect.zw;
                    output_position = float4(pixel * float2(2.0, -2.0) / frame_rtBounds.xy + float2(-1.0, 1.0), 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const char *blitSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 0.0][1.0, 0.0][-1.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            _rectShader = api.rendering->createShader(rectSrc, foundation::InputLayout { .repeat = 4 });
            _blitShader = api.rendering->createShader(blitSrc, foundation::InputLayout { .repeat = 4 });
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 64, 32, false);
        }
        void updateAndDraw(const API &api) override {
            const Constants red = { { 256.0f, 0.0f, 256.0f, 256.0f }, { 1.0f, 0.0f, 0.0f, 1.0f } };
            const Constants green = { { 0.0f, 0.0f, 32.0f, 16.0f }, { 0.0f, 1.0f, 0.0f, 1.0f } };
            const Constants white = { { 0.0f, 0.0f, 256.0f, 256.0f }, { 1.0f, 1.0f, 1.0f, 1.0f } };

            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_rectShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&red);
                rendering.draw(1);
            });
            api.rendering->forTarget(_target, nullptr, math::color{ 0.0f, 0.0f, 1.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_rectShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&green);
                rendering.draw(1);
            });
            api.rendering->forTarget(nullptr, nullptr, std::nullopt, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_blitShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _target->getTexture(0), foundation::SamplerType::NEAREST } });
                rendering.draw(1);
                rendering.applyShader(_rectShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&white);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_rectShader, nullptr);
            EXPECT_NOT_EQ(_blitShader, nullptr);
            EXPECT_NOT_EQ(_target, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(384, 128, 255, 0, 0));      // back buffer pass: red rect at top-right quadrant
            EXPECT_TRUE(pixelIs(260, 4, 255, 0, 0));        // back buffer pass: red rect top-left corner
            EXPECT_TRUE(pixelIs(128, 128, 255, 255, 255));  // next back buffer pass: white rect at top-left quadrant
            EXPECT_TRUE(pixelIs(252, 252, 255, 255, 255));  // next back buffer pass: white rect bottom-right corner
            EXPECT_TRUE(pixelIs(128, 320, 0, 255, 0));      // target pass: green rect at target top-left quarter
            EXPECT_TRUE(pixelIs(252, 380, 0, 255, 0));      // target pass: green rect bottom-right corner
            EXPECT_TRUE(pixelIs(384, 320, 0, 0, 255));      // target pass: cleared right half
            EXPECT_TRUE(pixelIs(128, 448, 0, 0, 255));      // target pass: cleared bottom half
            return true;
        }

    private:
        struct Constants {
            math::vector4f rect;
            math::vector4f color;
        };

        foundation::RenderShaderPtr _rectShader;
        foundation::RenderShaderPtr _blitShader;
        foundation::RenderTargetPtr _target;
    };
}

namespace test {
    class rendering_culling_rect_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_culling_rect_test>();
        }
        void init(const API &api) override {
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 1.0][1.0, 1.0][-1.0, -1.0][1.0, -1.0]
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 0.0, 0.0, 1.0);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.setCullingRect({ 64.0f, 32.0f }, { 192.0f, 128.0f });
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == 0 && p[2] == 0 && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(64, 32, 255));
            EXPECT_TRUE(pixelIs(191, 127, 255));
            EXPECT_TRUE(pixelIs(128, 80, 255));
            EXPECT_TRUE(pixelIs(63, 80, 0));
            EXPECT_TRUE(pixelIs(192, 80, 0));
            EXPECT_TRUE(pixelIs(128, 31, 0));
            EXPECT_TRUE(pixelIs(128, 128, 0));
            EXPECT_TRUE(pixelIs(128, 400, 0));
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_culling_rect_pass_scope_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_culling_rect_pass_scope_test>();
        }
        void init(const API &api) override {
            const char *rectSrc = R"(
                fixed {
                    corner[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    rect : float4
                    color : float4
                }
                vssrc {
                    float2 pixel = const_rect.xy + fixed_corner[repeat_ID] * const_rect.zw;
                    output_position = float4(pixel * float2(2.0, -2.0) / frame_rtBounds.xy + float2(-1.0, 1.0), 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const char *blitSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 0.0][1.0, 0.0][-1.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            _rectShader = api.rendering->createShader(rectSrc, foundation::InputLayout { .repeat = 4 });
            _blitShader = api.rendering->createShader(blitSrc, foundation::InputLayout { .repeat = 4 });
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 128, 64, false);
        }
        void updateAndDraw(const API &api) override {
            const Constants green = { { 0.0f, 0.0f, 128.0f, 64.0f }, { 0.0f, 1.0f, 0.0f, 1.0f } };
            const Constants white = { { 0.0f, 0.0f, 512.0f, 256.0f }, { 1.0f, 1.0f, 1.0f, 1.0f } };
            const Constants red = { { 256.0f, 0.0f, 256.0f, 512.0f }, { 1.0f, 0.0f, 0.0f, 1.0f } };

            api.rendering->forTarget(_target, nullptr, math::color{ 0.0f, 0.0f, 1.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.setCullingRect({ 0.0f, 0.0f }, { 32.0f, 16.0f });
                rendering.applyShader(_rectShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&green);
                rendering.draw(1);
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_rectShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&white);
                rendering.draw(1);
            });
            api.rendering->forTarget(nullptr, nullptr, std::nullopt, [&](foundation::RenderingInterface &rendering) {
                rendering.setCullingRect({ 0.0f, 288.0f }, { 256.0f, 512.0f });
                rendering.applyShader(_blitShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _target->getTexture(0), foundation::SamplerType::NEAREST } });
                rendering.draw(1);
                rendering.applyShader(_rectShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&red);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_rectShader, nullptr);
            EXPECT_NOT_EQ(_blitShader, nullptr);
            EXPECT_NOT_EQ(_target, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(4, 4, 255, 255, 255));      // next pass: no culling at top-left
            EXPECT_TRUE(pixelIs(508, 252, 255, 255, 255));  // next pass: no culling at bottom-right, red is culled
            EXPECT_TRUE(pixelIs(64, 304, 0, 255, 0));       // target pass: rect from target's top-left
            EXPECT_TRUE(pixelIs(124, 316, 0, 255, 0));      // target pass: rect's bottom-right corner
            EXPECT_TRUE(pixelIs(160, 304, 0, 0, 255));      // target pass: culled right of rect
            EXPECT_TRUE(pixelIs(64, 352, 0, 0, 255));       // target pass: culled below rect
            EXPECT_TRUE(pixelIs(64, 272, 0, 0, 0));         // shader switch: blit culled above rect
            EXPECT_TRUE(pixelIs(384, 384, 0, 0, 0));        // shader switch: blit and red culled right of rect
            return true;
        }

    private:
        struct Constants {
            math::vector4f rect;
            math::vector4f color;
        };

        foundation::RenderShaderPtr _rectShader;
        foundation::RenderShaderPtr _blitShader;
        foundation::RenderTargetPtr _target;
    };
}

namespace test {
    class rendering_wireframe_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_wireframe_test>();
        }
        void init(const API &api) override {
            // Top-left shapes moved to screen quarters by const offset
            //
            const std::string shaderSrc = R"(
                const {
                    offset : float4
                    color : float4
                }
                vssrc {
                    output_position = float4(fixed_shape[repeat_ID], 0.5, 1.0) + const_offset;
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const std::string triangle = "fixed { shape[3] : float2 = [-0.9, 0.9][-0.4, 0.9][-0.9, 0.4] }";
            const std::string quad = "fixed { shape[4] : float2 = [-0.9, 0.9][-0.4, 0.9][-0.9, 0.4][-0.4, 0.4] }";
            _triangle = api.rendering->createShader((triangle + shaderSrc).c_str(), foundation::InputLayout { .repeat = 3 });
            _quad = api.rendering->createShader((quad + shaderSrc).c_str(), foundation::InputLayout { .repeat = 4 });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                auto draw = [&](const foundation::RenderShaderPtr &shader, foundation::RenderTopology topology, const Constants &constants) {
                    rendering.applyShader(shader, topology, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                    rendering.applyShaderConstants(&constants);
                    rendering.draw(1);
                };
                rendering.setWireframeEnabled(true);
                draw(_triangle, foundation::RenderTopology::TRIANGLES, { { 0.0f, 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f, 1.0f } });
                draw(_quad, foundation::RenderTopology::TRIANGLESTRIP, { { 1.3f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 1.0f } });
                draw(_quad, foundation::RenderTopology::LINES, { { 0.0f, -1.3f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 1.0f } });
                rendering.setWireframeEnabled(false);
                draw(_triangle, foundation::RenderTopology::TRIANGLES, { { 1.3f, -1.3f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 1.0f } });
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_triangle, nullptr);
            EXPECT_NOT_EQ(_quad, nullptr);

            EXPECT_TRUE(nearPixel(frame, 90, 25, 255, 0, 0));       // red triangle: top edge
            EXPECT_TRUE(nearPixel(frame, 25, 90, 255, 0, 0));       // red triangle: left edge
            EXPECT_TRUE(isPixel(frame, 60, 60, 0, 0, 0));           // red triangle: interior
            EXPECT_TRUE(nearPixel(frame, 422, 25, 0, 255, 0));      // green strip: top edge
            EXPECT_TRUE(nearPixel(frame, 422, 89, 0, 255, 0));      // green strip: shared diagonal
            EXPECT_TRUE(isPixel(frame, 390, 40, 0, 0, 0));          // green strip: 1st triangle interior
            EXPECT_TRUE(isPixel(frame, 450, 120, 0, 0, 0));         // green strip: 2nd triangle interior
            EXPECT_TRUE(nearPixel(frame, 90, 358, 255, 255, 255));  // white lines: top
            EXPECT_TRUE(nearPixel(frame, 90, 486, 255, 255, 255));  // white lines: bottom
            EXPECT_TRUE(isPixel(frame, 390, 390, 0, 0, 255));       // blue triangle after disabling: filled
            return true;
        }

    private:
        struct Constants {
            math::vector4f offset;
            math::vector4f color;
        };

        static bool isPixel(const std::uint8_t *frame, std::size_t x, std::size_t y, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
            const std::uint8_t *pixel = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
            return pixel[0] == r && pixel[1] == g && pixel[2] == b && pixel[3] == 255;
        }
        static bool nearPixel(const std::uint8_t *frame, std::size_t x, std::size_t y, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
            for (std::size_t i = y - 1; i <= y + 1; i++) {
                for (std::size_t c = x - 1; c <= x + 1; c++) {
                    if (isPixel(frame, c, i, r, g, b)) return true;
                }
            }
            return false;
        }

        foundation::RenderShaderPtr _triangle;
        foundation::RenderShaderPtr _quad;
    };
}

namespace test {
    class rendering_wireframe_state_scope_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_wireframe_state_scope_test>();
        }
        void init(const API &api) override {
            // Shapes by rect in pixels of the current target: strip quad and its first triangle
            //
            const std::string shaderSrc = R"(
                const {
                    rect : float4
                    color : float4
                }
                vssrc {
                    float2 pixel = const_rect.xy + fixed_corner[repeat_ID] * const_rect.zw;
                    output_position = float4(pixel * float2(2.0, -2.0) / frame_rtBounds.xy + float2(-1.0, 1.0), 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const char *blitSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 0.0][0.0, 0.0][-1.0, -1.0][0.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            const std::string quad = "fixed { corner[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0] }";
            const std::string triangle = "fixed { corner[3] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0] }";
            _quad = api.rendering->createShader((quad + shaderSrc).c_str(), foundation::InputLayout { .repeat = 4 });
            _triangle = api.rendering->createShader((triangle + shaderSrc).c_str(), foundation::InputLayout { .repeat = 3 });
            _blit = api.rendering->createShader(blitSrc, foundation::InputLayout { .repeat = 4 });
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 128, 128, false);
        }
        void updateAndDraw(const API &api) override {
            const foundation::RenderTopology strip = foundation::RenderTopology::TRIANGLESTRIP;
            const math::color black = { 0.0f, 0.0f, 0.0f, 1.0f };
            const Constants red = { { 16.0f, 16.0f, 96.0f, 96.0f }, { 1.0f, 0.0f, 0.0f, 1.0f } };
            const Constants green = { { 288.0f, 32.0f, 192.0f, 192.0f }, { 0.0f, 1.0f, 0.0f, 1.0f } };
            const Constants blue = { { 32.0f, 32.0f, 192.0f, 192.0f }, { 0.0f, 0.0f, 1.0f, 1.0f } };
            const Constants blueMoved = { { 288.0f, 288.0f, 192.0f, 192.0f }, { 0.0f, 0.0f, 1.0f, 1.0f } };
            const auto draw = [](foundation::RenderingInterface &rendering, const foundation::RenderShaderPtr &shader, foundation::RenderTopology topology, const Constants &constants) {
                rendering.applyShader(shader, topology, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&constants);
                rendering.draw(1);
            };

            api.rendering->forTarget(_target, nullptr, black, [&](foundation::RenderingInterface &rendering) {
                rendering.setWireframeEnabled(true);
                draw(rendering, _quad, strip, red);
            });
            api.rendering->forTarget(nullptr, nullptr, black, [&](foundation::RenderingInterface &rendering) {
                draw(rendering, _quad, strip, blue);
                draw(rendering, _triangle, foundation::RenderTopology::TRIANGLES, green);
            });
            _firstFrame = api.rendering->presentFrame();
            api.rendering->forTarget(nullptr, nullptr, black, [&](foundation::RenderingInterface &rendering) {
                draw(rendering, _quad, strip, blue);
                rendering.setWireframeEnabled(false);
                draw(rendering, _quad, strip, blueMoved);
                rendering.applyShader(_blit, strip, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _target->getTexture(0), foundation::SamplerType::NEAREST } });
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_quad, nullptr);
            EXPECT_NOT_EQ(_triangle, nullptr);
            EXPECT_NOT_EQ(_blit, nullptr);
            EXPECT_NOT_EQ(_target, nullptr);
            EXPECT_NOT_EQ(_firstFrame, nullptr);

            const std::uint8_t *first = _firstFrame.get();
            auto isPixel = [](const std::uint8_t *frame, std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };
            auto nearPixel = [&](const std::uint8_t *frame, std::size_t x, std::size_t y, int r, int g, int b) {
                for (std::size_t i = y - 1; i <= y + 1; i++) {
                    for (std::size_t c = x - 1; c <= x + 1; c++) {
                        if (isPixel(frame, c, i, r, g, b)) return true;
                    }
                }
                return false;
            };

            EXPECT_TRUE(nearPixel(first, 128, 32, 0, 0, 255));     // 1st frame, pass after target: blue top edge
            EXPECT_TRUE(isPixel(first, 80, 80, 0, 0, 0));          // 1st frame, pass after target: blue 1st triangle interior
            EXPECT_TRUE(isPixel(first, 180, 180, 0, 0, 0));        // 1st frame, pass after target: blue 2nd triangle interior
            EXPECT_TRUE(nearPixel(first, 384, 32, 0, 255, 0));     // 1st frame, shader switch: green top edge
            EXPECT_TRUE(nearPixel(first, 288, 128, 0, 255, 0));    // 1st frame, shader switch: green left edge
            EXPECT_TRUE(isPixel(first, 330, 80, 0, 0, 0));         // 1st frame, shader switch: green interior
            EXPECT_TRUE(nearPixel(frame, 128, 32, 0, 0, 255));     // 2nd frame: blue top edge
            EXPECT_TRUE(isPixel(frame, 80, 80, 0, 0, 0));          // 2nd frame: blue 1st triangle interior
            EXPECT_TRUE(isPixel(frame, 180, 180, 0, 0, 0));        // 2nd frame: blue 2nd triangle interior
            EXPECT_TRUE(isPixel(frame, 330, 330, 0, 0, 255));      // 2nd frame, disabled: blue 1st triangle filled
            EXPECT_TRUE(isPixel(frame, 430, 430, 0, 0, 255));      // 2nd frame, disabled: blue 2nd triangle filled
            EXPECT_TRUE(isPixel(frame, 384, 32, 0, 0, 0));         // 2nd frame: no green
            EXPECT_TRUE(nearPixel(frame, 128, 288, 255, 0, 0));    // target blit: red top edge
            EXPECT_TRUE(nearPixel(frame, 32, 384, 255, 0, 0));     // target blit: red left edge
            EXPECT_TRUE(isPixel(frame, 80, 336, 0, 0, 0));         // target blit: red 1st triangle interior
            EXPECT_TRUE(isPixel(frame, 180, 436, 0, 0, 0));        // target blit: red 2nd triangle interior
            return true;
        }

    private:
        struct Constants {
            math::vector4f rect;
            math::vector4f color;
        };

        foundation::RenderShaderPtr _quad;
        foundation::RenderShaderPtr _triangle;
        foundation::RenderShaderPtr _blit;
        foundation::RenderTargetPtr _target;
        std::unique_ptr<std::uint8_t[]> _firstFrame;
    };
}

namespace test {
    class rendering_wireframe_draw_paths_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_wireframe_draw_paths_test>();
        }
        void init(const API &api) override {
            // Instances shifted right by instance_ID
            //
            const char *shaderSrc = R"(
                const {
                    color : float4
                }
                vssrc {
                    output_position = float4(vertex_position + float2(0.6 * float(instance_ID), 0.0), 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const float triangle[] = { -0.9f, 0.9f, -0.5f, 0.9f, -0.9f, 0.5f };
            const float quad[] = { -0.9f, 0.3f, -0.5f, 0.3f, -0.9f, -0.1f, -0.5f, -0.1f };
            const std::uint32_t indexes[9] = { 0, 1, 3, 0, 1, 2, 2, 1, 3 };
            _shader = api.rendering->createShader(shaderSrc, _layout);
            _triangle = api.rendering->createData(_layout, triangle, 3);
            _quad = api.rendering->createData(_layout, quad, 4, indexes, 9);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                const math::vector4f red = { 1.0f, 0.0f, 0.0f, 1.0f };
                const math::vector4f green = { 0.0f, 1.0f, 0.0f, 1.0f };
                const math::vector4f blue = { 0.0f, 0.0f, 1.0f, 1.0f };
                const math::vector4f magenta = { 1.0f, 0.0f, 1.0f, 1.0f };
                const math::vector4f white = { 1.0f, 1.0f, 1.0f, 1.0f };
                const math::vector4f yellow = { 1.0f, 1.0f, 0.0f, 1.0f };
                const float quad[] = { 0.1f, 0.3f, 0.5f, 0.3f, 0.1f, -0.1f, 0.5f, -0.1f };
                const std::uint32_t indexes[6] = { 0, 1, 2, 2, 1, 3 };
                const float strip[] = { -0.9f, -0.3f, -0.3f, -0.3f, -0.3f, -0.9f };
                const float points[] = { 0.251953125f, -0.751953125f, 0.501953125f, -0.751953125f, 0.751953125f, -0.751953125f };
                const auto apply = [&](foundation::RenderTopology topology, const math::vector4f &color) {
                    rendering.applyShader(_shader, topology, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                    rendering.applyShaderConstants(&color);
                };

                rendering.setWireframeEnabled(true);
                apply(foundation::RenderTopology::TRIANGLES, green);
                rendering.draw(_triangle, 3);
                apply(foundation::RenderTopology::TRIANGLES, red);
                rendering.draw(_triangle);
                apply(foundation::RenderTopology::TRIANGLES, magenta);
                rendering.draw(_quad, 1, 3, 6);
                apply(foundation::RenderTopology::TRIANGLES, blue);
                rendering.draw(quad, 4, indexes, 6);
                apply(foundation::RenderTopology::LINESTRIP, white);
                rendering.draw(strip, 3);
                apply(foundation::RenderTopology::POINTS, yellow);
                rendering.draw(points, 3);
                rendering.setWireframeEnabled(false);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_triangle, nullptr);
            EXPECT_NOT_EQ(_quad, nullptr);

            auto isPixel = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };
            auto nearPixel = [&](std::size_t x, std::size_t y, int r, int g, int b) {
                for (std::size_t i = y - 1; i <= y + 1; i++) {
                    for (std::size_t c = x - 1; c <= x + 1; c++) {
                        if (isPixel(c, i, r, g, b)) return true;
                    }
                }
                return false;
            };

            EXPECT_TRUE(nearPixel(77, 26, 255, 0, 0));        // data triangle: top edge
            EXPECT_TRUE(isPixel(45, 45, 0, 0, 0));            // data triangle: interior
            EXPECT_TRUE(nearPixel(230, 26, 0, 255, 0));       // instance 1: top edge
            EXPECT_TRUE(isPixel(199, 45, 0, 0, 0));           // instance 1: interior
            EXPECT_TRUE(nearPixel(384, 26, 0, 255, 0));       // instance 2: top edge
            EXPECT_TRUE(isPixel(353, 45, 0, 0, 0));           // instance 2: interior
            EXPECT_TRUE(nearPixel(77, 179, 255, 0, 255));     // indexed range: top edge
            EXPECT_TRUE(nearPixel(102, 205, 255, 0, 255));    // indexed range: diagonal of drawn triangles
            EXPECT_TRUE(isPixel(51, 205, 0, 0, 0));           // indexed range: 1st triangle interior, skipped triangle diagonal
            EXPECT_TRUE(isPixel(102, 256, 0, 0, 0));          // indexed range: 2nd triangle interior
            EXPECT_TRUE(nearPixel(332, 179, 0, 0, 255));      // dynamic indexed: top edge
            EXPECT_TRUE(isPixel(300, 200, 0, 0, 0));          // dynamic indexed: 1st triangle interior
            EXPECT_TRUE(isPixel(365, 262, 0, 0, 0));          // dynamic indexed: 2nd triangle interior
            EXPECT_TRUE(nearPixel(100, 333, 255, 255, 255));  // line strip: 1st segment
            EXPECT_TRUE(nearPixel(179, 409, 255, 255, 255));  // line strip: 2nd segment
            EXPECT_TRUE(isPixel(102, 409, 0, 0, 0));          // line strip: no closing segment
            EXPECT_TRUE(isPixel(320, 448, 255, 255, 0));      // points: 1st
            EXPECT_TRUE(isPixel(384, 448, 255, 255, 0));      // points: 2nd
            EXPECT_TRUE(isPixel(321, 448, 0, 0, 0));          // points: right of 1st
            return true;
        }

    private:
        const foundation::InputLayout _layout = foundation::InputLayout {
            .attributes = {
                {"position", foundation::InputAttributeFormat::FLOAT2},
            }
        };

        foundation::RenderShaderPtr _shader;
        foundation::RenderDataPtr _triangle;
        foundation::RenderDataPtr _quad;
    };
}

namespace test {
    class rendering_draw_without_shader_state_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_draw_without_shader_state_test>();
        }
        void init(const API &api) override {
            // Quads in screen quarters: 'quad' is placed and colored by constants, 'plain' is a green quad in the bottom-right
            //
            const char *quadSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.6][0.6, 0.6][0.0, 0.0][0.6, 0.0]
                }
                const {
                    offset : float4
                    color : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = const_color;
                }
            )";
            const char *plainSrc = R"(
                fixed {
                    quad[4] : float2 = [0.2, -0.2][0.8, -0.2][0.2, -0.8][0.8, -0.8]
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(0.0, 1.0, 0.0, 1.0);
                }
            )";
            _quadShader = api.rendering->createShader(quadSrc, foundation::InputLayout { .repeat = 4 });
            _plainShader = api.rendering->createShader(plainSrc, foundation::InputLayout { .repeat = 4 });
        }
        void updateAndDraw(const API &api) override {
            const Constants red = { { -0.8f, 0.2f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f, 1.0f } };
            const Constants blue = { { 0.2f, 0.2f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 1.0f } };
            const Constants yellow = { { -0.8f, -0.8f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f, 1.0f } };

            api.rendering->applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
            api.rendering->applyShaderConstants(&yellow);
            api.rendering->draw(1000);

            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&red);
                rendering.draw(1);
                rendering.applyShader(nullptr, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&blue);
                rendering.draw(1);
            });
            api.rendering->forTarget(nullptr, nullptr, std::nullopt, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShaderConstants(&yellow);
                rendering.draw(1000);
                rendering.applyShader(_plainShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&yellow);
                rendering.draw(1);
            });

            api.rendering->draw(1000);
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_quadShader, nullptr);
            EXPECT_NOT_EQ(_plainShader, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(128, 128, 255, 0, 0));  // red quad drawn after 'applyShader'
            EXPECT_TRUE(pixelIs(384, 128, 0, 0, 255));  // blue quad drawn after 'applyShader(nullptr)'
            EXPECT_TRUE(pixelIs(384, 384, 0, 255, 0));  // green quad of the shader without constants
            EXPECT_TRUE(pixelIs(128, 384, 0, 0, 0));    // no yellow quad from draws without shader
            EXPECT_TRUE(pixelIs(256, 256, 0, 0, 0));    // background between quads
            EXPECT_LT(11, api.rendering->getStatistics().lastFrameVertices);
            EXPECT_LT(api.rendering->getStatistics().lastFrameVertices, 1000);
            return true;
        }

    private:
        struct Constants {
            math::vector4f offset;
            math::vector4f color;
        };

        foundation::RenderShaderPtr _quadShader;
        foundation::RenderShaderPtr _plainShader;
    };
}

namespace test {
    class rendering_texture_bindings_state_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_texture_bindings_state_test>();
        }
        void init(const API &api) override {
            // Quadrant quads sampling 2x1 textures at u = 0.375: NEAREST gives the left texel, LINEAR gives 3/4 left + 1/4 right
            // 'first' outputs (t0.r, t0.g, t1.b), 'second' outputs (t1.b, t0.r, t1.g)
            //
            const char *firstSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 1.0][1.0, 1.0][0.0, 0.0][1.0, 0.0]
                }
                const {
                    offset : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                }
                fssrc {
                    float2 uv = float2(0.375, 0.5);
                    output_color[0] = float4(_tex2d(0, uv).r, _tex2d(0, uv).g, _tex2d(1, uv).b, 1.0);
                }
            )";
            const char *secondSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 1.0][1.0, 1.0][0.0, 0.0][1.0, 0.0]
                }
                const {
                    offset : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                }
                fssrc {
                    float2 uv = float2(0.375, 0.5);
                    output_color[0] = float4(_tex2d(1, uv).b, _tex2d(0, uv).r, _tex2d(1, uv).g, 1.0);
                }
            )";
            const std::uint32_t red[] = { 0xff0000ff, 0xff000000 };
            const std::uint32_t green[] = { 0xff00ff00, 0xff000000 };
            const std::uint32_t blue[] = { 0xffff0000, 0xff000000 };
            _first = api.rendering->createShader(firstSrc, foundation::InputLayout { .repeat = 4 });
            _second = api.rendering->createShader(secondSrc, foundation::InputLayout { .repeat = 4 });
            _red = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 1, { red });
            _green = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 1, { green });
            _blue = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 1, { blue });
        }
        void updateAndDraw(const API &api) override {
            const math::vector4f topLeft = { -1.0f, 0.0f, 0.0f, 0.0f };
            const math::vector4f topRight = { 0.0f, 0.0f, 0.0f, 0.0f };
            const math::vector4f bottomLeft = { -1.0f, -1.0f, 0.0f, 0.0f };
            const math::vector4f bottomRight = { 0.0f, -1.0f, 0.0f, 0.0f };
            const std::vector<std::pair<foundation::RenderTexturePtr, foundation::SamplerType>> shortList = { { _green, foundation::SamplerType::NEAREST } };

            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyTextures({ { _green, foundation::SamplerType::NEAREST }, { _green, foundation::SamplerType::NEAREST } });
                rendering.applyShader(_second, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&topLeft);
                rendering.applyTextures({ { _red, foundation::SamplerType::NEAREST } });
                rendering.draw(1);

                rendering.applyShader(_first, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _red, foundation::SamplerType::NEAREST }, { _blue, foundation::SamplerType::NEAREST } });
                rendering.applyShader(_second, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&topRight);
                rendering.draw(1);

                rendering.applyShader(_first, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&bottomLeft);
                rendering.applyTextures({ { _red, foundation::SamplerType::NEAREST }, { _blue, foundation::SamplerType::LINEAR } });
                rendering.applyTextures({ { _green, foundation::SamplerType::NEAREST } });
                rendering.draw(1);

                rendering.applyShaderConstants(&bottomRight);
                rendering.applyTextures({ { _red, foundation::SamplerType::NEAREST }, { _blue, foundation::SamplerType::LINEAR } });
                rendering.applyTextures(shortList);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_first, nullptr);
            EXPECT_NOT_EQ(_second, nullptr);

            auto pixel = [frame](std::size_t x, std::size_t y) {
                return frame + (y * foundation::TESTING_RENDER_HEIGHT / 4 * foundation::TESTING_RENDER_WIDTH + x * foundation::TESTING_RENDER_WIDTH / 4) * 4;
            };
            auto isLinear = [](std::uint8_t v) { return std::abs(int(v) - 191) <= 3; };
            const std::uint8_t *tl = pixel(1, 1);
            const std::uint8_t *tr = pixel(3, 1);
            const std::uint8_t *bl = pixel(1, 3);
            const std::uint8_t *br = pixel(3, 3);

            EXPECT_EQ(tl[1], 255);          // slot 0 applied after 'applyShader'
            EXPECT_EQ(tl[2], 0);            // slot 1 not bound by 'applyTextures' before 'applyShader'
            EXPECT_EQ(tr[0], 255);          // slot 1 blue kept after shader switch
            EXPECT_EQ(tr[1], 255);          // slot 0 red kept after shader switch
            EXPECT_EQ(tr[2], 0);            // second shader is used
            EXPECT_EQ(bl[0], 0);            // initializer_list, slot 0 rebound to green
            EXPECT_EQ(bl[1], 255);          // initializer_list, slot 0 green
            EXPECT_TRUE(isLinear(bl[2]));   // initializer_list, slot 1 keeps blue LINEAR
            EXPECT_EQ(br[0], 0);            // vector, slot 0 rebound to green
            EXPECT_EQ(br[1], 255);          // vector, slot 0 green
            EXPECT_TRUE(isLinear(br[2]));   // vector, slot 1 keeps blue LINEAR
            return true;
        }

    private:
        foundation::RenderShaderPtr _first;
        foundation::RenderShaderPtr _second;
        foundation::RenderTexturePtr _red;
        foundation::RenderTexturePtr _green;
        foundation::RenderTexturePtr _blue;
    };
}

namespace test {
    class rendering_frame_vertex_statistics_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_frame_vertex_statistics_test>();
        }
        void init(const API &api) override {
            // All geometry is degenerate: only vertex accounting matters
            // Shaders are cached by source, so each layout gets its own source
            //
            const char *emptySrc = R"(
                vssrc {
                    output_position = float4(0.0, 0.0, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
                }
            )";
            const char *emptyRepeatSrc = R"(
                vssrc {
                    output_position = float4(0.0, 0.0, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(0.0, 1.0, 1.0, 1.0);
                }
            )";
            const char *dataSrc = R"(
                vssrc {
                    output_position = float4(vertex_position, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
                }
            )";
            const char *repeatSrc = R"(
                vssrc {
                    output_position = float4(vertex_position, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(0.0, 1.0, 1.0, 1.0);
                }
            )";
            const foundation::InputLayout plainLayout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT2},
                }
            };
            const foundation::InputLayout repeatLayout = foundation::InputLayout {
                .repeat = 4,
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT2},
                }
            };
            const std::uint32_t indexes[9] = { 0, 1, 2, 3, 4, 5, 0, 1, 2 };

            _emptyShader = api.rendering->createShader(emptySrc, foundation::InputLayout {});
            _emptyRepeatShader = api.rendering->createShader(emptyRepeatSrc, foundation::InputLayout { .repeat = 4 });
            _plainShader = api.rendering->createShader(dataSrc, plainLayout);
            _repeatShader = api.rendering->createShader(repeatSrc, repeatLayout);
            _data = api.rendering->createData(plainLayout, _vertexes, 6);
            _indexedData = api.rendering->createData(plainLayout, _vertexes, 6, indexes, 9);
            _repeatData = api.rendering->createData(repeatLayout, _vertexes, 2);
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 4, 4, false);
        }
        void updateAndDraw(const API &api) override {
            const std::uint32_t indexes[6] = { 0, 1, 2, 1, 2, 3 };
            const foundation::RenderTopology tris = foundation::RenderTopology::TRIANGLES;
            const foundation::BlendType blend = foundation::BlendType::DISABLED;
            const foundation::DepthBehavior depth = foundation::DepthBehavior::DISABLED;

            // Scene and stage draw every runner frame: present them to get a frame with test draws only
            //
            _initialFrameId = api.rendering->getStatistics().frameId;
            api.rendering->presentFrame();
            _frameId = api.rendering->getStatistics().frameId;
            api.rendering->draw(100);

            api.rendering->forTarget(_target, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_emptyShader, tris, blend, depth);
                rendering.draw(7);                                  // 7
            });
            api.rendering->draw(100);

            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.draw(100);
                rendering.applyShader(_emptyShader, tris, blend, depth);
                rendering.draw(5);                                  // 5
                rendering.applyShader(_emptyRepeatShader, tris, blend, depth);
                rendering.draw(3);                                  // 12
                rendering.applyShader(_plainShader, tris, blend, depth);
                rendering.draw(_data, 2);                           // 12
                rendering.draw(_data, 1, 4);                        // 2
                rendering.draw(_indexedData, 1, 6, 3);              // 3
                rendering.draw(_vertexes, 4);                       // 4
                rendering.draw(_vertexes, 4, indexes, 6);           // 6
                rendering.draw(_vertexes, 0);                       // 0
                rendering.applyShader(_repeatShader, tris, blend, depth);
                rendering.draw(_repeatData, 3);                     // 24
                rendering.draw(_vertexes, 2);                       // 8
            });
            api.rendering->draw(100);
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_emptyShader, nullptr);
            EXPECT_NOT_EQ(_emptyRepeatShader, nullptr);
            EXPECT_NOT_EQ(_plainShader, nullptr);
            EXPECT_NOT_EQ(_repeatShader, nullptr);
            EXPECT_EQ(_frameId, _initialFrameId + 1);
            EXPECT_EQ(api.rendering->getStatistics().frameId, _frameId + 1);
            EXPECT_EQ(api.rendering->getStatistics().lastFrameVertices, 83);
            return true;
        }

    private:
        const float _vertexes[12] = {};

        foundation::RenderShaderPtr _emptyShader;
        foundation::RenderShaderPtr _emptyRepeatShader;
        foundation::RenderShaderPtr _plainShader;
        foundation::RenderShaderPtr _repeatShader;
        foundation::RenderDataPtr _data;
        foundation::RenderDataPtr _indexedData;
        foundation::RenderDataPtr _repeatData;
        foundation::RenderTargetPtr _target;
        std::uint64_t _initialFrameId = 0;
        std::uint64_t _frameId = 0;
    };
}

namespace test {
    class rendering_odd_width_texture_rows_test : public PixelTestInterface {
    public:
        static constexpr const char *TEXEL_BLOCKS_SHADER = R"(
            fixed {
                quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
            }
            const {
                rect : float4
                uvScale : float4
            }
            inout {
                uv : float2
            }
            vssrc {
                float2 p = const_rect.xy + fixed_quad[repeat_ID] * const_rect.zw;
                output_position = float4(p.x / 256.0 - 1.0, 1.0 - p.y / 256.0, 0.5, 1.0);
                output_uv = fixed_quad[repeat_ID] * const_uvScale.x;
            }
            fssrc {
                output_color[0] = float4(_tex2d(0, input_uv).xyz, 1.0);
            }
        )";

        static void drawTexelBlocks(foundation::RenderingInterface &rendering, const foundation::RenderTexturePtr &texture, float x, float y, float w, float h, float uvScale) {
            const math::vector4f constants[2] = { { x, y, w, h }, { uvScale, 0.0f, 0.0f, 0.0f } };
            rendering.applyTextures({ { texture, foundation::SamplerType::NEAREST } });
            rendering.applyShaderConstants(constants);
            rendering.draw(1);
        }

        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_odd_width_texture_rows_test>();
        }
        void init(const API &api) override {
            // Each texel is drawn as 16x16 px block, rows of R8UN 3x3, RG8UN 5x2, R16F 3x2 aren't 4-byte aligned
            //
            std::uint8_t r8[9], rg8[20];
            std::uint32_t rgba8[9];
            const std::uint16_t r16[6] = { 0x3000, 0x3400, 0x3600, 0x3800, 0x3900, 0x3A00 };
            for (int i = 0; i < 10; i++) {
                rg8[i * 2 + 0] = std::uint8_t(20 * i + 20);
                rg8[i * 2 + 1] = std::uint8_t(220 - 20 * i);
            }
            for (int i = 0; i < 9; i++) {
                r8[i] = std::uint8_t(20 * i + 40);
                rgba8[i] = 0xff000000 | ((10 * i + 100) << 16) | ((200 - 20 * i) << 8) | (20 * i + 40);
            }
            _shader = api.rendering->createShader(TEXEL_BLOCKS_SHADER, foundation::InputLayout { .repeat = 4 });
            _r8 = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 3, 3, { r8 });
            _rg8 = api.rendering->createTexture(foundation::RenderTextureFormat::RG8UN, 5, 2, { rg8 });
            _r16 = api.rendering->createTexture(foundation::RenderTextureFormat::R16F, 3, 2, { r16 });
            _rgba8 = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 3, 3, { rgba8 });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                drawTexelBlocks(rendering, _r8, 32.0f, 32.0f, 48.0f, 48.0f, 1.0f);
                drawTexelBlocks(rendering, _rg8, 128.0f, 32.0f, 80.0f, 32.0f, 1.0f);
                drawTexelBlocks(rendering, _r16, 256.0f, 32.0f, 48.0f, 32.0f, 1.0f);
                drawTexelBlocks(rendering, _rgba8, 352.0f, 32.0f, 48.0f, 48.0f, 1.0f);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            auto blocksAre = [frame](int left, int w, int h, auto &&expected) {
                for (int i = 0; i < w * h; i++) {
                    const std::uint8_t *p = frame + ((32 + 16 * (i / w) + 8) * foundation::TESTING_RENDER_WIDTH + left + 16 * (i % w) + 8) * 4;
                    const math::vector3i rgb = expected(i);
                    if (std::abs(p[0] - rgb.x) > 1 || std::abs(p[1] - rgb.y) > 1 || std::abs(p[2] - rgb.z) > 1) return false;
                }
                return true;
            };

            EXPECT_TRUE(blocksAre(32, 3, 3, [](int i) { return math::vector3i(20 * i + 40, 0, 0); }));
            EXPECT_TRUE(blocksAre(128, 5, 2, [](int i) { return math::vector3i(20 * i + 20, 220 - 20 * i, 0); }));
            EXPECT_TRUE(blocksAre(256, 3, 2, [](int i) { return math::vector3i(((i + 1) * 255 + 4) / 8, 0, 0); }));
            EXPECT_TRUE(blocksAre(352, 3, 3, [](int i) { return math::vector3i(20 * i + 40, 200 - 20 * i, 10 * i + 100); }));
            EXPECT_TRUE(blocksAre(240, 1, 1, [](int i) { return math::vector3i(0); }));
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _r8, _rg8, _r16, _rgba8;
    };
}

namespace test {
    class rendering_odd_size_mip_chain_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_odd_size_mip_chain_test>();
        }
        void init(const API &api) override {
            // 5x3 texture with gray mip 0, red-green 2x1 mip 1 and blue 1x1 mip 2
            // 16x16 px quads with UV scale 8 (2.5 texels per pixel) and 16 (5 texels per pixel) sample mip 1 and mip 2
            // UV step 0.5 per pixel makes even pixel columns sample left mip 1 texel and odd ones the right texel
            //
            std::uint32_t mip0[15];
            for (std::uint32_t i = 0; i < 15; i++) {
                mip0[i] = 0xff000000 | (0x010101 * (10 * i + 50));
            }
            const std::uint32_t mip1[2] = { 0xff0000ff, 0xff00ff00 };
            const std::uint32_t mip2[1] = { 0xffff0000 };
            _shader = api.rendering->createShader(rendering_odd_width_texture_rows_test::TEXEL_BLOCKS_SHADER, foundation::InputLayout { .repeat = 4 });
            _texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 5, 3, { mip0, mip1, mip2 });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering_odd_width_texture_rows_test::drawTexelBlocks(rendering, _texture, 32.0f, 32.0f, 80.0f, 48.0f, 1.0f);
                rendering_odd_width_texture_rows_test::drawTexelBlocks(rendering, _texture, 160.0f, 32.0f, 16.0f, 16.0f, 8.0f);
                rendering_odd_width_texture_rows_test::drawTexelBlocks(rendering, _texture, 224.0f, 32.0f, 16.0f, 16.0f, 16.0f);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_texture->getMipCount(), 3);
            EXPECT_EQ(_texture->getWidth(), 5);
            EXPECT_EQ(_texture->getHeight(), 3);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(40, 40, 50, 50, 50));       // mip 0 first texel
            EXPECT_TRUE(pixelIs(104, 72, 190, 190, 190));   // mip 0 last texel
            EXPECT_TRUE(pixelIs(168, 40, 255, 0, 0));       // mip 1 left texel
            EXPECT_TRUE(pixelIs(169, 40, 0, 255, 0));       // mip 1 right texel
            EXPECT_TRUE(pixelIs(174, 46, 255, 0, 0));
            EXPECT_TRUE(pixelIs(175, 46, 0, 255, 0));
            EXPECT_TRUE(pixelIs(232, 40, 0, 0, 255));       // mip 2
            EXPECT_TRUE(pixelIs(200, 40, 0, 0, 0));         // background
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
    };
}

namespace test {
    class rendering_vertex_texture_fetch_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_vertex_texture_fetch_test>();
        }
        void init(const API &api) override {
            // Quads are placed by RGBA32F texels (x, y, w, h in pixels) of slot 0 and colored by slot 1 sampled in vssrc
            // Top row: slot 1 NEAREST at texel centers gives red/green. Bottom row: slot 1 LINEAR at u = 0.5 gives the average
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    params : float4
                }
                inout {
                    color : float4
                }
                vssrc {
                    float4 r = _tex2d(0, float2((float(vertex_ID) + 0.5) / 4.0, 0.5));
                    float2 p = r.xy + fixed_quad[repeat_ID] * r.zw + float2(0.0, const_params.x);
                    float u = const_params.y > 0.5 ? 0.5 : (float(vertex_ID % 2) + 0.5) / 2.0;
                    output_position = float4(p.x / 256.0 - 1.0, 1.0 - p.y / 256.0, 0.5, 1.0);
                    output_color = _tex2d(1, float2(u, 0.5));
                }
                fssrc {
                    output_color[0] = input_color;
                }
            )";
            const float rects[16] = { 32.0f, 32.0f, 64.0f, 64.0f, 128.0f, 32.0f, 64.0f, 64.0f, 224.0f, 32.0f, 64.0f, 64.0f, 320.0f, 32.0f, 64.0f, 64.0f };
            const std::uint32_t colors[2] = { 0xff0000ff, 0xff00ff00 };
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            _rects = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA32F, 4, 1, { rects });
            _colors = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 1, { colors });
        }
        void updateAndDraw(const API &api) override {
            const math::vector4f nearest = { 0.0f, 0.0f, 0.0f, 0.0f };
            const math::vector4f linear = { 128.0f, 1.0f, 0.0f, 0.0f };
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&nearest);
                rendering.applyTextures({ { _rects, foundation::SamplerType::NEAREST }, { _colors, foundation::SamplerType::NEAREST } });
                rendering.draw(4);
                rendering.applyShaderConstants(&linear);
                rendering.applyTextures({ { _rects, foundation::SamplerType::NEAREST }, { _colors, foundation::SamplerType::LINEAR } });
                rendering.draw(4);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_rects, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return std::abs(p[0] - r) <= 3 && std::abs(p[1] - g) <= 3 && p[2] == b;
            };

            EXPECT_TRUE(pixelIs(32, 32, 255, 0, 0));        // 1st quad top-left
            EXPECT_TRUE(pixelIs(95, 95, 255, 0, 0));        // 1st quad bottom-right
            EXPECT_TRUE(pixelIs(96, 64, 0, 0, 0));          // right of 1st quad
            EXPECT_TRUE(pixelIs(64, 96, 0, 0, 0));          // below 1st quad
            EXPECT_TRUE(pixelIs(31, 64, 0, 0, 0));          // left of 1st quad
            EXPECT_TRUE(pixelIs(160, 64, 0, 255, 0));       // 2nd quad
            EXPECT_TRUE(pixelIs(127, 64, 0, 0, 0));         // left of 2nd quad
            EXPECT_TRUE(pixelIs(256, 64, 255, 0, 0));       // 3rd quad
            EXPECT_TRUE(pixelIs(352, 64, 0, 255, 0));       // 4th quad
            EXPECT_TRUE(pixelIs(384, 64, 0, 0, 0));         // right of 4th quad
            EXPECT_TRUE(pixelIs(64, 192, 128, 128, 0));     // LINEAR 1st quad
            EXPECT_TRUE(pixelIs(352, 192, 128, 128, 0));    // LINEAR 4th quad
            EXPECT_TRUE(pixelIs(64, 159, 0, 0, 0));         // above LINEAR row
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _rects, _colors;
    };
}

namespace test {
    class rendering_triangle_winding_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_triangle_winding_test>();
        }
        void init(const API &api) override {
            // Repeat triangle is mirrored onto itself with opposite winding when const_offset.zw = (0, 1)
            //
            const char *repeatSrc = R"(
                fixed { triangle[3] : float2 = [0.0, 0.0][0.3, 0.0][0.0, -0.3] }
                const { offset : float4 }
                vssrc {
                    float2 p = fixed_triangle[repeat_ID];
                    output_position = float4(const_offset.xy + p * const_offset.z - p.yx * const_offset.w, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 0.0, 0.0, 1.0);
                }
            )";
            const char *dataSrc = R"(
                const { offset : float4 }
                vssrc {
                    output_position = float4(vertex_position + const_offset.xy, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 0.0, 0.0, 1.0);
                }
            )";
            const char *blitSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 0.0][1.0, 0.0][-1.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 0.5][1.0, 0.5]
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID];
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            _repeat = api.rendering->createShader(repeatSrc, foundation::InputLayout { .repeat = 3 });
            _data = api.rendering->createShader(dataSrc, _layout);
            _blit = api.rendering->createShader(blitSrc, foundation::InputLayout { .repeat = 4 });
            _static012 = api.rendering->createData(_layout, _cw, 3, _idx012, 3);
            _static021 = api.rendering->createData(_layout, _cw, 3, _idx021, 3);
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, foundation::TESTING_RENDER_WIDTH, foundation::TESTING_RENDER_HEIGHT, false);
        }
        void updateAndDraw(const API &api) override {
            const math::color black = { 0.0f, 0.0f, 0.0f, 1.0f };
            const auto drawCells = [&](foundation::RenderingInterface &rendering) {
                const auto apply = [&](const foundation::RenderShaderPtr &shader, int cell, float z, float w) {
                    const math::vector4f offset = { -0.9f + 0.5f * float(cell % 4), 0.9f - 0.5f * float(cell / 4), z, w };
                    rendering.applyShader(shader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                    rendering.applyShaderConstants(&offset);
                };
                apply(_repeat, 0, 1.0f, 0.0f);
                rendering.draw(1);
                apply(_repeat, 1, 0.0f, 1.0f);
                rendering.draw(1);
                apply(_data, 2, 0.0f, 0.0f);
                rendering.draw(_cw, 3);
                apply(_data, 3, 0.0f, 0.0f);
                rendering.draw(_ccw, 3);
                apply(_data, 4, 0.0f, 0.0f);
                rendering.draw(_static012);
                apply(_data, 5, 0.0f, 0.0f);
                rendering.draw(_static021);
            };

            api.rendering->forTarget(_target, nullptr, black, [&](foundation::RenderingInterface &rendering) {
                drawCells(rendering);
            });
            api.rendering->forTarget(nullptr, nullptr, black, [&](foundation::RenderingInterface &rendering) {
                drawCells(rendering);
                rendering.applyShader(_blit, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _target->getTexture(0), foundation::SamplerType::NEAREST } });
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_repeat, nullptr);
            EXPECT_NOT_EQ(_data, nullptr);
            EXPECT_NOT_EQ(_blit, nullptr);
            EXPECT_NOT_EQ(_static012, nullptr);
            EXPECT_NOT_EQ(_static021, nullptr);
            EXPECT_NOT_EQ(_target, nullptr);

            auto isPixel = [frame](std::size_t x, std::size_t y, int r) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == 0 && p[2] == 0 && p[3] == 255;
            };
            const std::size_t half = foundation::TESTING_RENDER_WIDTH * foundation::TESTING_RENDER_HEIGHT * 2;

            for (std::size_t cell = 0; cell < 6; cell++) {
                const std::size_t x = 128 * (cell % 4), y = 128 * (cell / 4);
                EXPECT_TRUE(isPixel(x + 51, y + 51, 255));   // triangle interior
                EXPECT_TRUE(isPixel(x + 90, y + 90, 0));     // beyond hypotenuse
                EXPECT_TRUE(isPixel(x + 10, y + 51, 0));     // left of triangle
            }
            EXPECT_TRUE(std::memcmp(frame, frame + half, half) == 0);   // target blit equals screen
            return true;
        }

    private:
        static constexpr float _cw[6] = { 0.0f, 0.0f, 0.3f, 0.0f, 0.0f, -0.3f };
        static constexpr float _ccw[6] = { 0.0f, 0.0f, 0.0f, -0.3f, 0.3f, 0.0f };
        static constexpr std::uint32_t _idx012[3] = { 0, 1, 2 };
        static constexpr std::uint32_t _idx021[3] = { 0, 2, 1 };
        const foundation::InputLayout _layout = { .attributes = { {"position", foundation::InputAttributeFormat::FLOAT2} } };

        foundation::RenderShaderPtr _repeat, _data, _blit;
        foundation::RenderDataPtr _static012, _static021;
        foundation::RenderTargetPtr _target;
    };
}

namespace test {
    class rendering_dynamic_data_copied_per_draw_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_dynamic_data_copied_per_draw_test>();
        }
        void init(const API &api) override {
            const char *shaderSrc = R"(
                inout {
                    color : float4
                }
                vssrc {
                    output_position = float4(vertex_position, 0.5, 1.0);
                    output_color = vertex_rgba;
                }
                fssrc {
                    output_color[0] = input_color;
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT2},
                    {"rgba", foundation::InputAttributeFormat::FLOAT4},
                }
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);

                for (std::uint32_t cell = 0; cell < 64; cell++) {
                    const bool indexed = cell % 2 != 0;
                    const float x = -0.95f + 0.25f * float(cell % 8), y = 0.95f - 0.25f * float(cell / 8);
                    const float corners[4][2] = { { x, y }, { x + 0.15f, y }, { x, y - 0.15f }, { x + 0.15f, y - 0.15f } };

                    for (std::uint32_t i = 0; i < 4; i++) {
                        const std::uint32_t v = indexed ? 3 - i : i;
                        const math::color c = math::color(cellColor(cell));
                        _indexes[v] = i;
                        _vertexes[v * 6 + 0] = corners[i][0];
                        _vertexes[v * 6 + 1] = corners[i][1];
                        _vertexes[v * 6 + 2] = c.r;
                        _vertexes[v * 6 + 3] = c.g;
                        _vertexes[v * 6 + 4] = c.b;
                        _vertexes[v * 6 + 5] = 1.0f;
                    }
                    rendering.draw(_vertexes.data(), 4, indexed ? _indexes : nullptr, indexed ? 4 : 0);
                }
            });
            std::fill(_vertexes.begin(), _vertexes.end(), 0.0f);
            std::fill(std::begin(_indexes), std::end(_indexes), 0);
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            auto isPixel = [frame](std::size_t x, std::size_t y, std::uint32_t rgba) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == (rgba & 255) && p[1] == ((rgba >> 8) & 255) && p[2] == ((rgba >> 16) & 255) && p[3] == 255;
            };

            for (std::uint32_t cell = 0; cell < 64; cell++) {
                const std::size_t x = 64 * (cell % 8), y = 64 * (cell / 8);
                EXPECT_TRUE(isPixel(x + 32, y + 32, cellColor(cell)));  // cell's own color
                EXPECT_TRUE(isPixel(x + 4, y + 4, 0));                  // clear between cells
            }
            return true;
        }

    private:
        static std::uint32_t cellColor(std::uint32_t cell) {
            return 0xff000000u | (cell % 2 ? 200u : 100u) << 16 | (28u * (cell / 8 + 1)) << 8 | 28u * (cell % 8 + 1);
        }

        std::vector<float> _vertexes = std::vector<float>(24);
        std::uint32_t _indexes[4] = {};
        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    void registerRenderingTests(TestRunner& runner) {
        REGISTER_UNIT_TEST(rendering_uniquty_test);
        REGISTER_UNIT_TEST(rendering_back_buffer_size_test);
        REGISTER_UNIT_TEST(rendering_statistics_test);
        REGISTER_UNIT_TEST(rendering_data_repeat_with_indexes_rejected_test);
        REGISTER_UNIT_TEST(rendering_shader_cache_by_source_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_fill_green_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_white_line_on_black_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_red_triangle_on_black_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_strip_quads_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_shader_constants_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_blend_types_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_blend_into_target_alpha_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_depth_behavior_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_target_no_clear_and_depth_override_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_target_chain_and_reuse_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_points_and_line_strip_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_multiple_texture_slots_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_frame_constants_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_frame_rt_bounds_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_culling_rect_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_culling_rect_pass_scope_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_draw_without_shader_state_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_texture_bindings_state_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_frame_vertex_statistics_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_odd_width_texture_rows_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_odd_size_mip_chain_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_wireframe_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_wireframe_state_scope_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_wireframe_draw_paths_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_vertex_texture_fetch_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_triangle_winding_test);
        REGISTER_PIXEL_TEST("rendering_tests", rendering_dynamic_data_copied_per_draw_test);
    }
}
