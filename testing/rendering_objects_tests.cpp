
#include "runner.h"

namespace test {
    bool rendering_shader_getters_test(const API &api) {
        const char *plainSrc = R"(
            vssrc {
                output_position = float4(vertex_position, 0.5, 1.0);
            }
            fssrc {
                output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
            }
        )";
        const char *constSrc = R"(
            fixed {
                quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
            }
            const {
                offset : float4
                colors[2] : float4
            }
            vssrc {
                output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0) + const_offset;
            }
            fssrc {
                output_color[0] = const_colors[0] + const_colors[1];
            }
        )";
        const foundation::InputLayout plainLayout = foundation::InputLayout {
            .attributes = {
                {"position", foundation::InputAttributeFormat::FLOAT2},
                {"color", foundation::InputAttributeFormat::BYTE4_NRM},
            }
        };
        foundation::RenderShaderPtr plain = api.rendering->createShader(plainSrc, plainLayout);
        foundation::RenderShaderPtr withConst = api.rendering->createShader(constSrc, foundation::InputLayout { .repeat = 4 });
        EXPECT_NOT_EQ(plain, nullptr);
        EXPECT_NOT_EQ(withConst, nullptr);

        const foundation::InputLayout &layout = plain->getInputLayout();
        EXPECT_EQ(layout.repeat, 1);
        EXPECT_EQ(layout.attributes.size(), 2);
        EXPECT_EQ(std::string(layout.attributes[0].name), "position");
        EXPECT_EQ(layout.attributes[0].format, foundation::InputAttributeFormat::FLOAT2);
        EXPECT_EQ(std::string(layout.attributes[1].name), "color");
        EXPECT_EQ(layout.attributes[1].format, foundation::InputAttributeFormat::BYTE4_NRM);
        EXPECT_EQ(plain->getConstBufferLength(), 0);

        EXPECT_EQ(withConst->getInputLayout().repeat, 4);
        EXPECT_TRUE(withConst->getInputLayout().attributes.empty());
        EXPECT_EQ(withConst->getConstBufferLength(), 48);
        return true;
    }
}

namespace test {
    class rendering_static_data_triangle_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_static_data_triangle_test>();
        }
        void init(const API &api) override {
            const char *shaderSrc = R"(
                inout {
                    color : float4
                }
                vssrc {
                    output_position = float4(vertex_position, 0.5, 1.0);
                    output_color = vertex_color;
                }
                fssrc {
                    output_color[0] = input_color;
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT2},
                    {"color", foundation::InputAttributeFormat::FLOAT4},
                }
            };
            // Triangle in the bottom-right corner, 0.1 margin from screen edges in NDC
            //
            const float vertexes[] = {
                0.9f, -0.9f, 1.0f, 0.0f, 0.0f, 1.0f,
                0.4f, -0.9f, 0.0f, 1.0f, 0.0f, 1.0f,
                0.9f, -0.4f, 0.0f, 0.0f, 1.0f, 1.0f,
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
            _data = api.rendering->createData(layout, vertexes, 3);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(_data);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_data, nullptr);

            struct Pixel {
                std::size_t x, y;
                int r, g, b;
            };
            const Pixel pixels[] = {
                { 484, 484, 255, 0, 0 }, { 361, 484, 0, 255, 0 }, { 484, 361, 0, 0, 255 },  // near corners
                { 420, 491, 0, 0, 0 }, { 491, 420, 0, 0, 0 }, { 417, 417, 0, 0, 0 },        // outside edges
            };
            const int tolerance = 16;

            for (const Pixel &pixel : pixels) {
                const std::size_t offset = (pixel.y * foundation::TESTING_RENDER_WIDTH + pixel.x) * 4;
                EXPECT_LT(std::abs(frame[offset + 0] - pixel.r), tolerance);
                EXPECT_LT(std::abs(frame[offset + 1] - pixel.g), tolerance);
                EXPECT_LT(std::abs(frame[offset + 2] - pixel.b), tolerance);
                EXPECT_EQ(frame[offset + 3], 255);
            }
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderDataPtr _data;
    };
}

namespace test {
    class rendering_textured_quad_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_textured_quad_test>();
        }
        void init(const API &api) override {
            // Fullscreen quad sampling 2x2 texture: red, green in the top row, blue, white in the bottom row
            //
            const char *shaderSrc = R"(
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
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 4
            };
            const std::uint32_t pixels[] = { 0xff0000ff, 0xff00ff00, 0xffff0000, 0xffffffff };
            _shader = api.rendering->createShader(shaderSrc, layout);
            _texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 2, { pixels });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::NEAREST } });
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ_F(_texture->getUVStart().x, 0.0f);
            EXPECT_EQ_F(_texture->getUVStart().y, 0.0f);
            EXPECT_EQ_F(_texture->getUVSize().x, 1.0f);
            EXPECT_EQ_F(_texture->getUVSize().y, 1.0f);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            const std::size_t w = foundation::TESTING_RENDER_WIDTH;
            const std::size_t h = foundation::TESTING_RENDER_HEIGHT;

            EXPECT_TRUE(pixelIs(w / 4, h / 4, 255, 0, 0));              // top-left texel: red
            EXPECT_TRUE(pixelIs(w * 3 / 4, h / 4, 0, 255, 0));          // top-right texel: green
            EXPECT_TRUE(pixelIs(w / 4, h * 3 / 4, 0, 0, 255));          // bottom-left texel: blue
            EXPECT_TRUE(pixelIs(w * 3 / 4, h * 3 / 4, 255, 255, 255));  // bottom-right texel: white
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
    };
}

namespace test {
    class rendering_atlas_texture_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_atlas_texture_test>();
        }
        void init(const API &api) override {
            // 4x2 texture: red, green, blue, white in the top row, yellow, cyan, magenta, gray in the bottom row
            // Atlas is the 'green, blue' top part, nested atlas is its right half (blue)
            // Left quad shows the whole texture, right quad shows the atlas
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 1.0][1.0, 1.0][-1.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    centerHalfSize : float4
                    uvStartSize : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(const_centerHalfSize.xy + fixed_quad[repeat_ID] * const_centerHalfSize.zw, 0.5, 1.0);
                    output_uv = const_uvStartSize.xy + fixed_uv[repeat_ID] * const_uvStartSize.zw;
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            const std::uint32_t pixels[] = { 0xff0000ff, 0xff00ff00, 0xffff0000, 0xffffffff, 0xff00ffff, 0xffffff00, 0xffff00ff, 0xff808080 };
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            _texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 4, 2, { pixels });
            _atlas = api.rendering->createAtlasTexture(_texture, math::vector2i(1, 0), math::vector2i(2, 1));
            _nested = api.rendering->createAtlasTexture(_atlas, math::vector2i(1, 0), math::vector2i(1, 1));
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                const Constants left = { { -0.5f, 0.0f, 0.45f, 0.225f }, math::vector4f(_texture->getUVStart(), _texture->getUVSize()) };
                const Constants right = { { 0.5f, 0.0f, 0.45f, 0.225f }, math::vector4f(_atlas->getUVStart(), _atlas->getUVSize()) };

                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::NEAREST } });
                rendering.applyShaderConstants(&left);
                rendering.draw(1);
                rendering.applyTextures({ { _atlas, foundation::SamplerType::NEAREST } });
                rendering.applyShaderConstants(&right);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_atlas, nullptr);
            EXPECT_NOT_EQ(_nested, nullptr);
            EXPECT_EQ(_atlas->getWidth(), 2);
            EXPECT_EQ(_atlas->getHeight(), 1);
            EXPECT_EQ(_atlas->getFormat(), foundation::RenderTextureFormat::RGBA8UN);
            EXPECT_EQ(_atlas->getMipCount(), 1);
            EXPECT_EQ_F(_atlas->getUVStart().x, 0.25f);
            EXPECT_EQ_F(_atlas->getUVStart().y, 0.0f);
            EXPECT_EQ_F(_atlas->getUVSize().x, 0.5f);
            EXPECT_EQ_F(_atlas->getUVSize().y, 0.5f);
            EXPECT_EQ(_nested->getWidth(), 1);
            EXPECT_EQ(_nested->getHeight(), 1);
            EXPECT_EQ_F(_nested->getUVStart().x, 0.5f);
            EXPECT_EQ_F(_nested->getUVStart().y, 0.0f);
            EXPECT_EQ_F(_nested->getUVSize().x, 0.25f);
            EXPECT_EQ_F(_nested->getUVSize().y, 0.5f);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(41, 227, 255, 0, 0));       // texture top row: red, green, blue, white
            EXPECT_TRUE(pixelIs(99, 227, 0, 255, 0));
            EXPECT_TRUE(pixelIs(156, 227, 0, 0, 255));
            EXPECT_TRUE(pixelIs(214, 227, 255, 255, 255));
            EXPECT_TRUE(pixelIs(41, 284, 255, 255, 0));     // texture bottom row: yellow, cyan, magenta, gray
            EXPECT_TRUE(pixelIs(99, 284, 0, 255, 255));
            EXPECT_TRUE(pixelIs(156, 284, 255, 0, 255));
            EXPECT_TRUE(pixelIs(214, 284, 128, 128, 128));
            EXPECT_TRUE(pixelIs(326, 227, 0, 255, 0));      // atlas: green, blue
            EXPECT_TRUE(pixelIs(326, 284, 0, 255, 0));
            EXPECT_TRUE(pixelIs(441, 227, 0, 0, 255));
            EXPECT_TRUE(pixelIs(441, 284, 0, 0, 255));
            EXPECT_TRUE(pixelIs(256, 256, 0, 0, 0));        // background: black
            EXPECT_TRUE(pixelIs(128, 128, 0, 0, 0));
            EXPECT_TRUE(pixelIs(384, 384, 0, 0, 0));
            return true;
        }

    private:
        struct Constants {
            math::vector4f centerHalfSize;
            math::vector4f uvStartSize;
        };

        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
        foundation::RenderTexturePtr _atlas;
        foundation::RenderTexturePtr _nested;
    };
}

namespace test {
    class rendering_atlas_render_target_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_atlas_render_target_test>();
        }
        void init(const API &api) override {
            // 16x16 render target filled with texture: red horizontal gradient with checker, green vertical gradient
            // Left quad: whole target, middle quad: 4x4 atlas at (8, 4), right quad: 2x2 nested atlas at (1, 1) of the atlas
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 1.0][1.0, 1.0][-1.0, -1.0][1.0, -1.0]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    centerHalfSize : float4
                    uvStartSize : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(const_centerHalfSize.xy + fixed_quad[repeat_ID] * const_centerHalfSize.zw, 0.5, 1.0);
                    output_uv = const_uvStartSize.xy + fixed_uv[repeat_ID] * const_uvStartSize.zw;
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            std::uint32_t pixels[256];
            for (int i = 0; i < 256; i++) {
                pixels[i] = sourceColor(i % 16, i / 16);
            }
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            _texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 16, 16, { pixels });
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 16, 16, false);
            _textures[0] = _target->getTexture(0);
            _textures[1] = api.rendering->createAtlasTexture(_textures[0], math::vector2i(8, 4), math::vector2i(4, 4));
            _textures[2] = api.rendering->createAtlasTexture(_textures[1], math::vector2i(1, 1), math::vector2i(2, 2));
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(_target, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                const Constants full = { { 0.0f, 0.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 1.0f, 1.0f } };
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::NEAREST } });
                rendering.applyShaderConstants(&full);
                rendering.draw(1);
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                for (int i = 0; i < 3; i++) {
                    const Constants quad = { _quads[i], math::vector4f(_textures[i]->getUVStart(), _textures[i]->getUVSize()) };
                    rendering.applyTextures({ { _textures[i], foundation::SamplerType::NEAREST } });
                    rendering.applyShaderConstants(&quad);
                    rendering.draw(1);
                }
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_textures[1], nullptr);
            EXPECT_NOT_EQ(_textures[2], nullptr);
            EXPECT_EQ(_textures[1]->getWidth(), 4);
            EXPECT_EQ(_textures[1]->getHeight(), 4);
            EXPECT_EQ(_textures[1]->getFormat(), foundation::RenderTextureFormat::RGBA8UN);
            EXPECT_EQ_F(_textures[1]->getUVStart().x, 0.5f);
            EXPECT_EQ_F(_textures[1]->getUVStart().y, 0.25f);
            EXPECT_EQ_F(_textures[1]->getUVSize().x, 0.25f);
            EXPECT_EQ_F(_textures[1]->getUVSize().y, 0.25f);
            EXPECT_EQ(_textures[2]->getWidth(), 2);
            EXPECT_EQ(_textures[2]->getHeight(), 2);
            EXPECT_EQ_F(_textures[2]->getUVStart().x, 0.5625f);
            EXPECT_EQ_F(_textures[2]->getUVStart().y, 0.3125f);
            EXPECT_EQ_F(_textures[2]->getUVSize().x, 0.125f);
            EXPECT_EQ_F(_textures[2]->getUVSize().y, 0.125f);

            EXPECT_TRUE(quadShows(frame, 0, 0, 0, 16, false));
            EXPECT_TRUE(quadShows(frame, 1, 8, 4, 4, false));
            EXPECT_TRUE(quadShows(frame, 2, 9, 5, 2, false));
            return true;
        }

    protected:
        struct Constants {
            math::vector4f centerHalfSize;
            math::vector4f uvStartSize;
        };

        static auto sourceColor(int x, int y) -> std::uint32_t {
            return 0xff000000 | (y * 17 << 8) | (x * 12 + (x + y) % 2 * 60);
        }

        bool quadShows(const std::uint8_t *frame, int index, int ox, int oy, int size, bool r8) const {
            for (int j = 0; j < size; j++) {
                for (int i = 0; i < size; i++) {
                    const int x = int((1.0f + _quads[index].x + _quads[index].z * ((2.0f * i + 1.0f) / size - 1.0f)) * 0.5f * foundation::TESTING_RENDER_WIDTH);
                    const int y = int((1.0f - _quads[index].y + _quads[index].w * ((2.0f * j + 1.0f) / size - 1.0f)) * 0.5f * foundation::TESTING_RENDER_HEIGHT);
                    const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                    const std::uint32_t c = sourceColor(ox + i, oy + j) & (r8 ? 0xff0000ff : 0xffffffff);

                    if (p[0] != (c & 0xff) || p[1] != (c >> 8 & 0xff) || p[2] != (c >> 16 & 0xff) || p[3] != 255) {
                        return false;
                    }
                }
            }
            return true;
        }

        const math::vector4f _quads[3] = { { -0.66f, 0.0f, 0.3f, 0.3f }, { 0.0f, 0.0f, 0.3f, 0.3f }, { 0.66f, 0.0f, 0.3f, 0.3f } };
        foundation::RenderTexturePtr _textures[3];

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
        foundation::RenderTargetPtr _target;
    };
}

namespace test {
    class rendering_atlas_r8_and_lifetime_test : public rendering_atlas_render_target_test {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_atlas_r8_and_lifetime_test>();
        }
        void init(const API &api) override {
            // 16x16 R8UN texture: red horizontal gradient with checker
            // Left quad: whole texture, middle quad: its 3x3 atlas at (2, 10)
            // Right quad: 2x2 nested atlas at (1, 2) of 4x4 atlas at (8, 8) of the same texture copy, the copy and the 4x4 atlas are released
            //
            rendering_atlas_render_target_test::init(api);

            std::uint8_t r8[256];
            for (int i = 0; i < 256; i++) {
                r8[i] = std::uint8_t(sourceColor(i % 16, i / 16));
            }
            foundation::RenderTexturePtr source = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 16, 16, { r8 });
            foundation::RenderTexturePtr parent = api.rendering->createAtlasTexture(source, math::vector2i(8, 8), math::vector2i(4, 4));
            _textures[0] = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 16, 16, { r8 });
            _textures[1] = api.rendering->createAtlasTexture(_textures[0], math::vector2i(2, 10), math::vector2i(3, 3));
            _textures[2] = api.rendering->createAtlasTexture(parent, math::vector2i(1, 2), math::vector2i(2, 2));
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_textures[1], nullptr);
            EXPECT_NOT_EQ(_textures[2], nullptr);
            EXPECT_EQ(_textures[1]->getFormat(), foundation::RenderTextureFormat::R8UN);
            EXPECT_EQ(_textures[1]->getWidth(), 3);
            EXPECT_EQ(_textures[1]->getHeight(), 3);
            EXPECT_EQ(_textures[2]->getFormat(), foundation::RenderTextureFormat::R8UN);

            EXPECT_TRUE(quadShows(frame, 0, 0, 0, 16, true));
            EXPECT_TRUE(quadShows(frame, 1, 2, 10, 3, true));
            EXPECT_TRUE(quadShows(frame, 2, 9, 10, 2, true));
            return true;
        }
    };
}

namespace test {
    class rendering_render_target_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_render_target_test>();
        }
        void init(const API &api) override {
            // Red triangle in the top-left quadrant of the blue target, then target texture drawn as fullscreen quad
            //
            const char *triangleSrc = R"(
                fixed {
                    triangle[3] : float2 = [-1.0, 1.0][0.0, 1.0][-1.0, 0.0]
                }
                vssrc {
                    output_position = float4(fixed_triangle[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 0.0, 0.0, 1.0);
                }
            )";
            const char *quadSrc = R"(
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
            _triangleShader = api.rendering->createShader(triangleSrc, foundation::InputLayout { .repeat = 3 });
            _quadShader = api.rendering->createShader(quadSrc, foundation::InputLayout { .repeat = 4 });
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 64, 64, false);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(_target, nullptr, math::color{ 0.0f, 0.0f, 1.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_triangleShader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(1);
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _target->getTexture(0), foundation::SamplerType::NEAREST } });
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_triangleShader, nullptr);
            EXPECT_NOT_EQ(_quadShader, nullptr);
            EXPECT_NOT_EQ(_target, nullptr);
            EXPECT_EQ(_target->getWidth(), 64);
            EXPECT_EQ(_target->getHeight(), 64);
            EXPECT_EQ(_target->getTextureCount(), 1);
            EXPECT_EQ_F(_target->getTexture(0)->getUVStart().x, 0.0f);
            EXPECT_EQ_F(_target->getTexture(0)->getUVStart().y, 0.0f);
            EXPECT_EQ_F(_target->getTexture(0)->getUVSize().x, 1.0f);
            EXPECT_EQ_F(_target->getTexture(0)->getUVSize().y, 1.0f);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == 0 && p[2] == b && p[3] == 255;
            };

            const std::size_t w = foundation::TESTING_RENDER_WIDTH;
            const std::size_t h = foundation::TESTING_RENDER_HEIGHT;

            EXPECT_TRUE(pixelIs(w / 8, h / 8, 255, 0));           // triangle: top-left
            EXPECT_TRUE(pixelIs(w * 3 / 8, h / 16, 255, 0));      // triangle: top-right corner
            EXPECT_TRUE(pixelIs(w / 16, h * 3 / 8, 255, 0));      // triangle: bottom-left corner
            EXPECT_TRUE(pixelIs(w * 3 / 8, h * 3 / 8, 0, 255));   // cleared: outside triangle hypotenuse
            EXPECT_TRUE(pixelIs(w * 7 / 8, h / 8, 0, 255));       // cleared: top-right
            EXPECT_TRUE(pixelIs(w / 8, h * 7 / 8, 0, 255));       // cleared: bottom-left
            EXPECT_TRUE(pixelIs(w * 7 / 8, h * 7 / 8, 0, 255));   // cleared: bottom-right
            return true;
        }

    private:
        foundation::RenderShaderPtr _triangleShader;
        foundation::RenderShaderPtr _quadShader;
        foundation::RenderTargetPtr _target;
    };
}

namespace test {
    class rendering_instanced_data_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_instanced_data_test>();
        }
        void init(const API &api) override {
            // Three instances shifted right by instance_ID with red, green, blue colors:
            // top row - triangle from data, bottom rows - repeated quads at two data origins
            //
            const char *triangleSrc = R"(
                fixed {
                    color[3] : float4 = [1.0, 0.0, 0.0, 1.0][0.0, 1.0, 0.0, 1.0][0.0, 0.0, 1.0, 1.0]
                }
                inout {
                    color : float4
                }
                vssrc {
                    output_position = float4(vertex_position + float2(0.6 * float(instance_ID), 0.0), 0.5, 1.0);
                    output_color = fixed_color[instance_ID];
                }
                fssrc {
                    output_color[0] = input_color;
                }
            )";
            const char *quadSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][0.4, 0.0][0.0, -0.3][0.4, -0.3]
                    color[3] : float4 = [1.0, 0.0, 0.0, 1.0][0.0, 1.0, 0.0, 1.0][0.0, 0.0, 1.0, 1.0]
                }
                inout {
                    color : float4
                }
                vssrc {
                    output_position = float4(vertex_position + fixed_quad[repeat_ID] + float2(0.6 * float(instance_ID), 0.0), 0.5, 1.0);
                    output_color = fixed_color[instance_ID];
                }
                fssrc {
                    output_color[0] = input_color;
                }
            )";
            const foundation::InputLayout triangleLayout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT2},
                }
            };
            const foundation::InputLayout quadLayout = foundation::InputLayout {
                .repeat = 4,
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT2},
                }
            };
            const float triangle[] = { -0.9f, 0.9f, -0.5f, 0.9f, -0.9f, 0.5f };
            const float origins[] = { -0.9f, -0.1f, -0.9f, -0.6f };
            _triangleShader = api.rendering->createShader(triangleSrc, triangleLayout);
            _quadShader = api.rendering->createShader(quadSrc, quadLayout);
            _triangleData = api.rendering->createData(triangleLayout, triangle, 3);
            _quadData = api.rendering->createData(quadLayout, origins, 2);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_triangleShader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(_triangleData, 3);
                rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(_quadData, 3);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_triangleShader, nullptr);
            EXPECT_NOT_EQ(_quadShader, nullptr);
            EXPECT_NOT_EQ(_triangleData, nullptr);
            EXPECT_NOT_EQ(_quadData, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(38, 38, 255, 0, 0));     // triangle instance 0: red
            EXPECT_TRUE(pixelIs(192, 38, 0, 255, 0));    // triangle instance 1: green
            EXPECT_TRUE(pixelIs(346, 38, 0, 0, 255));    // triangle instance 2: blue
            EXPECT_TRUE(pixelIs(115, 115, 0, 0, 0));     // outside triangle instance 0 hypotenuse
            EXPECT_TRUE(pixelIs(423, 115, 0, 0, 0));     // outside triangle instance 2 hypotenuse
            EXPECT_TRUE(pixelIs(480, 38, 0, 0, 0));      // no triangle instance 3
            EXPECT_TRUE(pixelIs(77, 320, 255, 0, 0));    // quad origin 0, instance 0: red
            EXPECT_TRUE(pixelIs(230, 320, 0, 255, 0));   // quad origin 0, instance 1: green
            EXPECT_TRUE(pixelIs(384, 320, 0, 0, 255));   // quad origin 0, instance 2: blue
            EXPECT_TRUE(pixelIs(77, 448, 255, 0, 0));    // quad origin 1, instance 0: red
            EXPECT_TRUE(pixelIs(230, 448, 0, 255, 0));   // quad origin 1, instance 1: green
            EXPECT_TRUE(pixelIs(384, 448, 0, 0, 255));   // quad origin 1, instance 2: blue
            EXPECT_TRUE(pixelIs(154, 320, 0, 0, 0));     // between quad instances 0 and 1
            EXPECT_TRUE(pixelIs(230, 384, 0, 0, 0));     // between quad origins
            EXPECT_TRUE(pixelIs(480, 320, 0, 0, 0));     // no quad instance 3
            return true;
        }

    private:
        foundation::RenderShaderPtr _triangleShader;
        foundation::RenderShaderPtr _quadShader;
        foundation::RenderDataPtr _triangleData;
        foundation::RenderDataPtr _quadData;
    };
}

namespace test {
    class rendering_triple_instancing_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_triple_instancing_test>();
        }
        void init(const API &api) override {
            // Triangle from fixed block by repeat_ID, two triangles in group from vertex data,
            // three groups at positions from constants by instance_ID with red, green, blue colors
            //
            const char *shaderSrc = R"(
                fixed {
                    triangle[3] : float2 = [0.0, 0.0][0.3, 0.0][0.0, -0.3]
                    color[3] : float4 = [1.0, 0.0, 0.0, 1.0][0.0, 1.0, 0.0, 1.0][0.0, 0.0, 1.0, 1.0]
                }
                const {
                    positions[3] : float4
                }
                inout {
                    color : float4
                }
                vssrc {
                    output_position = float4(fixed_triangle[repeat_ID] + vertex_position + const_positions[instance_ID].xy, 0.5, 1.0);
                    output_color = fixed_color[instance_ID];
                }
                fssrc {
                    output_color[0] = input_color;
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 3,
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT2},
                }
            };
            const float group[] = { 0.0f, 0.0f, 0.4f, 0.0f };
            _shader = api.rendering->createShader(shaderSrc, layout);
            _data = api.rendering->createData(layout, group, 2);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                const Constants constants = {{
                    { -0.9f, 0.9f, 0.0f, 0.0f },
                    { -0.9f, 0.3f, 0.0f, 0.0f },
                    { -0.9f, -0.3f, 0.0f, 0.0f },
                }};
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&constants);
                rendering.draw(_data, 3);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_data, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(38, 38, 255, 0, 0));     // group 0, triangle 0: red
            EXPECT_TRUE(pixelIs(141, 38, 255, 0, 0));    // group 0, triangle 1: red
            EXPECT_TRUE(pixelIs(38, 192, 0, 255, 0));    // group 1, triangle 0: green
            EXPECT_TRUE(pixelIs(141, 192, 0, 255, 0));   // group 1, triangle 1: green
            EXPECT_TRUE(pixelIs(38, 346, 0, 0, 255));    // group 2, triangle 0: blue
            EXPECT_TRUE(pixelIs(141, 346, 0, 0, 255));   // group 2, triangle 1: blue
            EXPECT_TRUE(pixelIs(115, 38, 0, 0, 0));      // between triangles
            EXPECT_TRUE(pixelIs(77, 77, 0, 0, 0));       // outside triangle hypotenuse
            EXPECT_TRUE(pixelIs(243, 38, 0, 0, 0));      // no triangle 2
            EXPECT_TRUE(pixelIs(38, 499, 0, 0, 0));      // no group 3
            return true;
        }

    private:
        struct Constants {
            math::vector4f positions[3];
        };

        foundation::RenderShaderPtr _shader;
        foundation::RenderDataPtr _data;
    };
}

namespace test {
    class rendering_4x4_linear_texture_test : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<rendering_4x4_linear_texture_test>();
        }
        void init(const API &api) override {
            // Fullscreen quad sampling 4x4 multicolor texture with linear filtering
            //
            const char *shaderSrc = R"(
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
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 4
            };
            const std::uint32_t pixels[] = {
                0xff0000ff, 0xff00ff00, 0xffff0000, 0xffffffff,
                0xff00ffff, 0xffffff00, 0xffff00ff, 0xff000000,
                0xff0080ff, 0xff800080, 0xff808080, 0xff808000,
                0xffcbc0ff, 0xff00ff80, 0xff800000, 0xff008080,
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
            _texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 4, 4, { pixels });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::LINEAR } });
                rendering.draw(1);
            });
        }
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 0;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
    };
}

namespace test {
    class rendering_cube_texture_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_cube_texture_test>();
        }
        void init(const API &api) override {
            // Sphere sampling 1x1 cube texture by normal: red +x, green -x, blue +y, yellow -y, magenta +z, cyan -z. Back half is discarded
            //
            const char *shaderSrc = R"(
                inout {
                    normal : float3
                }
                vssrc {
                    output_position = float4(vertex_position.xy * 0.8, 0.5, 1.0);
                    output_normal = vertex_position;
                }
                fssrc [cube] {
                    if (input_normal.z < 0.0) {
                        _discard();
                    }
                    output_color[0] = _texcube(0, input_normal);
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT3},
                }
            };
            const std::uint32_t faces[] = { 0xff0000ff, 0xff00ff00, 0xffff0000, 0xff00ffff, 0xffff00ff, 0xffffff00 };
            const std::uint32_t rings = 16;
            const std::uint32_t segments = 32;

            std::vector<math::vector3f> vertexes;
            std::vector<std::uint32_t> indexes;

            for (std::uint32_t r = 0; r <= rings; r++) {
                const float theta = MATH_PI * float(r) / float(rings);
                for (std::uint32_t s = 0; s <= segments; s++) {
                    const float phi = 2.0f * MATH_PI * float(s) / float(segments);
                    vertexes.emplace_back(std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi));
                }
            }
            for (std::uint32_t r = 0; r < rings; r++) {
                for (std::uint32_t s = 0; s < segments; s++) {
                    const std::uint32_t i = r * (segments + 1) + s;
                    indexes.insert(indexes.end(), { i, i + segments + 1, i + 1, i + 1, i + segments + 1, i + segments + 2 });
                }
            }

            _shader = api.rendering->createShader(shaderSrc, layout);
            const void *faceData[] = { &faces[0], &faces[1], &faces[2], &faces[3], &faces[4], &faces[5] };
            _texture = api.rendering->createCubeTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, faceData);
            _data = api.rendering->createData(layout, vertexes.data(), std::uint32_t(vertexes.size()), indexes.data(), std::uint32_t(indexes.size()));
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::NEAREST } });
                rendering.draw(_data);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_NOT_EQ(_data, nullptr);
            EXPECT_EQ(_texture->getMipCount(), 1);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(256, 256, 255, 0, 255));    // center: +z
            EXPECT_TRUE(pixelIs(436, 256, 255, 0, 0));      // right: +x
            EXPECT_TRUE(pixelIs(76, 256, 0, 255, 0));       // left: -x
            EXPECT_TRUE(pixelIs(256, 76, 0, 0, 255));       // top: +y
            EXPECT_TRUE(pixelIs(256, 436, 255, 255, 0));    // bottom: -y
            EXPECT_TRUE(pixelIs(20, 20, 0, 0, 0));          // outside
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
        foundation::RenderDataPtr _data;
    };
}

namespace test {
    class rendering_cube_texture_face_texels_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_cube_texture_face_texels_test>();
        }
        void init(const API &api) override {
            // 2x2 cube in slot 1 between red tex2d in slot 0 and blue tex2d in slot 2
            // Columns are faces (+x, -x, +y, -y, +z, -z), rows are face texels (top-left, top-right, bottom-left, bottom-right)
            // Texel color: red = 40 * (face + 1), green = 60 * (texel + 1). Last column: slot 0 and slot 2 samples
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-0.1, 0.1][0.1, 0.1][-0.1, -0.1][0.1, -0.1]
                }
                const {
                    position : float4
                    direction : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_position.xy, 0.5, 1.0);
                }
                fssrc [tex2d cube tex2d] {
                    float4 color = _texcube(1, const_direction.xyz);
                    if (const_direction.w > 0.5) { color = _tex2d(0, float2(0.5, 0.5)); }
                    if (const_direction.w > 1.5) { color = _tex2d(2, float2(0.5, 0.5)); }
                    output_color[0] = color;
                }
            )";
            std::uint32_t texels[6][4];
            for (std::uint32_t f = 0; f < 6; f++) {
                for (std::uint32_t t = 0; t < 4; t++) {
                    texels[f][t] = 0xff000000 | (60 * (t + 1)) << 8 | (40 * (f + 1));
                }
            }
            const void *faceData[] = { texels[0], texels[1], texels[2], texels[3], texels[4], texels[5] };
            const std::uint32_t red = 0xff0000ff;
            const std::uint32_t blue = 0xffff0000;
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            _cube = api.rendering->createCubeTexture(foundation::RenderTextureFormat::RGBA8UN, 2, 2, faceData);
            _red = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { &red });
            _blue = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 1, 1, { &blue });
        }
        void updateAndDraw(const API &api) override {
            const math::vector3f axes[6][3] = { // face axis, u axis, v axis
                { { 1, 0, 0 }, { 0, 0, -1 }, { 0, -1, 0 } },
                { { -1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 } },
                { { 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, 1 } },
                { { 0, -1, 0 }, { 1, 0, 0 }, { 0, 0, -1 } },
                { { 0, 0, 1 }, { 1, 0, 0 }, { 0, -1, 0 } },
                { { 0, 0, -1 }, { -1, 0, 0 }, { 0, -1, 0 } },
            };
            auto drawCell = [](foundation::RenderingInterface &rendering, int col, int row, const math::vector3f &direction, float mode) {
                const math::vector4f constants[2] = { { float(2 * col - 6) / 7.0f, float(3 - 2 * row) / 4.0f, 0.0f, 0.0f }, { direction, mode } };
                rendering.applyShaderConstants(constants);
                rendering.draw(1);
            };
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _red, foundation::SamplerType::NEAREST }, { _cube, foundation::SamplerType::NEAREST }, { _blue, foundation::SamplerType::NEAREST } });
                for (int f = 0; f < 6; f++) {
                    for (int t = 0; t < 4; t++) {
                        drawCell(rendering, f, t, axes[f][0] + axes[f][1] * (float(t % 2) - 0.5f) + axes[f][2] * (float(t / 2) - 0.5f), 0.0f);
                    }
                }
                drawCell(rendering, 6, 0, math::vector3f(0, 0, 1), 1.0f);
                drawCell(rendering, 6, 1, math::vector3f(0, 0, 1), 2.0f);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_cube, nullptr);
            EXPECT_EQ(_cube->getWidth(), 2);
            EXPECT_EQ(_cube->getHeight(), 2);
            EXPECT_EQ(_cube->getMipCount(), 1);
            EXPECT_TRUE(_cube->getFormat() == foundation::RenderTextureFormat::RGBA8UN);

            auto pixelIs = [frame](int col, int row, int r, int g, int b) {
                const std::uint8_t *p = frame + ((2 * row + 1) * 64 * foundation::TESTING_RENDER_WIDTH + (2 * col + 1) * 512 / 14) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(0, 0, 40, 60, 0));      // +x top-left
            EXPECT_TRUE(pixelIs(0, 1, 40, 120, 0));     // +x top-right
            EXPECT_TRUE(pixelIs(0, 2, 40, 180, 0));     // +x bottom-left
            EXPECT_TRUE(pixelIs(0, 3, 40, 240, 0));     // +x bottom-right
            EXPECT_TRUE(pixelIs(1, 0, 80, 60, 0));      // -x top-left
            EXPECT_TRUE(pixelIs(1, 1, 80, 120, 0));     // -x top-right
            EXPECT_TRUE(pixelIs(1, 2, 80, 180, 0));     // -x bottom-left
            EXPECT_TRUE(pixelIs(1, 3, 80, 240, 0));     // -x bottom-right
            EXPECT_TRUE(pixelIs(2, 0, 120, 60, 0));     // +y top-left
            EXPECT_TRUE(pixelIs(2, 1, 120, 120, 0));    // +y top-right
            EXPECT_TRUE(pixelIs(2, 2, 120, 180, 0));    // +y bottom-left
            EXPECT_TRUE(pixelIs(2, 3, 120, 240, 0));    // +y bottom-right
            EXPECT_TRUE(pixelIs(3, 0, 160, 60, 0));     // -y top-left
            EXPECT_TRUE(pixelIs(3, 1, 160, 120, 0));    // -y top-right
            EXPECT_TRUE(pixelIs(3, 2, 160, 180, 0));    // -y bottom-left
            EXPECT_TRUE(pixelIs(3, 3, 160, 240, 0));    // -y bottom-right
            EXPECT_TRUE(pixelIs(4, 0, 200, 60, 0));     // +z top-left
            EXPECT_TRUE(pixelIs(4, 1, 200, 120, 0));    // +z top-right
            EXPECT_TRUE(pixelIs(4, 2, 200, 180, 0));    // +z bottom-left
            EXPECT_TRUE(pixelIs(4, 3, 200, 240, 0));    // +z bottom-right
            EXPECT_TRUE(pixelIs(5, 0, 240, 60, 0));     // -z top-left
            EXPECT_TRUE(pixelIs(5, 1, 240, 120, 0));    // -z top-right
            EXPECT_TRUE(pixelIs(5, 2, 240, 180, 0));    // -z bottom-left
            EXPECT_TRUE(pixelIs(5, 3, 240, 240, 0));    // -z bottom-right
            EXPECT_TRUE(pixelIs(6, 0, 255, 0, 0));      // slot 0: red
            EXPECT_TRUE(pixelIs(6, 1, 0, 0, 255));      // slot 2: blue
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _cube;
        foundation::RenderTexturePtr _red;
        foundation::RenderTexturePtr _blue;
    };
}

namespace test {
    class rendering_target_depth_sampling_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_target_depth_sampling_test>();
        }
        void init(const API &api) override {
            // Left half: depth of three overlapping quads at z 0.25, 0.5, 0.75 drawn far to near
            // Right half: red channel of target without z-buffer, far quad overwrites near one
            //
            const char *quadSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, -1.0][1.0, -1.0]
                }
                const {
                    offset : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, const_offset.z, 1.0);
                }
                fssrc {
                    output_color[0] = float4(const_offset.w, 0.0, 0.0, 1.0);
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
                    float v = _tex2d(0, input_uv).r;
                    output_color[0] = float4(v, v, v, 1.0);
                }
            )";
            _quadShader = api.rendering->createShader(quadSrc, foundation::InputLayout { .repeat = 4 });
            _screenShader = api.rendering->createShader(screenSrc, foundation::InputLayout { .repeat = 4 });
            _depthTarget = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 64, 32, true);
            _plainTarget = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, 64, 32, false);
        }
        void updateAndDraw(const API &api) override {
            using foundation::DepthBehavior;

            api.rendering->forTarget(_depthTarget, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawQuad(rendering, { 0.0f, 0.0f, 0.75f, 1.0f });
                drawQuad(rendering, { -0.5f, 0.5f, 0.5f, 1.0f });
                drawQuad(rendering, { -1.0f, 1.0f, 0.25f, 1.0f });
            });
            api.rendering->forTarget(_plainTarget, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawQuad(rendering, { -1.0f, 1.0f, 0.8f, 1.0f });
                drawQuad(rendering, { -0.5f, 0.5f, 0.2f, 0.5f });
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawScreen(rendering, _depthTarget->getDepth(), -1.0f);
                drawScreen(rendering, _plainTarget->getTexture(0), 0.0f);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_quadShader, nullptr);
            EXPECT_NOT_EQ(_screenShader, nullptr);
            EXPECT_NOT_EQ(_depthTarget, nullptr);
            EXPECT_NOT_EQ(_plainTarget, nullptr);
            EXPECT_EQ(_plainTarget->getDepth(), nullptr);

            const foundation::RenderTexturePtr &depth = _depthTarget->getDepth();
            EXPECT_NOT_EQ(depth, nullptr);
            EXPECT_EQ(depth->getWidth(), 64);
            EXPECT_EQ(depth->getHeight(), 32);
            EXPECT_EQ(depth->getMipCount(), 1);
            EXPECT_EQ(depth->getUVStart().x, 0.0f);
            EXPECT_EQ(depth->getUVStart().y, 0.0f);
            EXPECT_EQ(depth->getUVSize().x, 1.0f);
            EXPECT_EQ(depth->getUVSize().y, 1.0f);

            const float w = float(foundation::TESTING_RENDER_WIDTH);
            const float h = float(foundation::TESTING_RENDER_HEIGHT);

            auto grayIs = [&](float screenX, float u, float v, int value) {
                const std::size_t x = std::size_t(w * (screenX + u) * 0.5f);
                const std::size_t y = std::size_t(h * v);
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return std::abs(p[0] - value) <= 2 && p[0] == p[1] && p[1] == p[2] && p[3] == 255;
            };

            EXPECT_TRUE(grayIs(0.0f, 0.125f, 0.125f, 64));      // z 0.25 only
            EXPECT_TRUE(grayIs(0.0f, 0.375f, 0.375f, 128));     // z 0.5 over z 0.25
            EXPECT_TRUE(grayIs(0.0f, 0.625f, 0.375f, 128));     // z 0.5 only
            EXPECT_TRUE(grayIs(0.0f, 0.625f, 0.625f, 191));     // z 0.75 over z 0.5
            EXPECT_TRUE(grayIs(0.0f, 0.875f, 0.875f, 191));     // z 0.75 only
            EXPECT_TRUE(grayIs(0.0f, 0.875f, 0.125f, 0));       // cleared depth
            EXPECT_TRUE(grayIs(1.0f, 0.125f, 0.125f, 255));     // no z-buffer: near quad
            EXPECT_TRUE(grayIs(1.0f, 0.375f, 0.375f, 128));     // no z-buffer: far quad drawn last
            EXPECT_TRUE(grayIs(1.0f, 0.875f, 0.875f, 0));       // no z-buffer: cleared color
            return true;
        }

    private:
#ifdef PLATFORM_WASM
        static constexpr float CLIP_Z_MIN = -1.0f;
#else
        static constexpr float CLIP_Z_MIN = 0.0f;
#endif

        // offset.z is the depth to write, mapped to platform clip space z
        //
        void drawQuad(foundation::RenderingInterface &rendering, math::vector4f offset) {
            offset.z = CLIP_Z_MIN + offset.z * (1.0f - CLIP_Z_MIN);
            rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::TEST_AND_WRITE);
            rendering.applyShaderConstants(&offset);
            rendering.draw(1);
        }
        void drawScreen(foundation::RenderingInterface &rendering, const foundation::RenderTexturePtr &texture, float x) {
            const math::vector4f offset = { x, 0.0f, 0.0f, 0.0f };
            rendering.applyShader(_screenShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
            rendering.applyShaderConstants(&offset);
            rendering.applyTextures({ { texture, foundation::SamplerType::NEAREST } });
            rendering.draw(1);
        }

        foundation::RenderShaderPtr _quadShader;
        foundation::RenderShaderPtr _screenShader;
        foundation::RenderTargetPtr _depthTarget;
        foundation::RenderTargetPtr _plainTarget;
    };
}

namespace test {
    class rendering_target_msaa_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_target_msaa_test>();
        }
        void init(const API &api) override {
            // Near white triangle with oblique edge over far red quad, both depth tested
            // Left half: MSAA target (depth override is ignored), right half: target without MSAA
            //
            const char *sceneSrc = R"(
                const {
                    params : float4
                    points[4] : float4
                }
                vssrc {
                    output_position = float4(const_points[repeat_ID].xy, const_params.z, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, const_params.x, const_params.x, 1.0);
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
            _sceneShader = api.rendering->createShader(sceneSrc, foundation::InputLayout { .repeat = 4 });
            _screenShader = api.rendering->createShader(screenSrc, foundation::InputLayout { .repeat = 4 });
            _msaaTarget = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, SIZE, SIZE, true, 4);
            _plainTarget = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, SIZE, SIZE, true, 1);
            _clampedTarget = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 1, SIZE, SIZE, false, 64);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(_plainTarget, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawScene(rendering);
            });
            api.rendering->forTarget(_msaaTarget, _plainTarget->getDepth(), math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawScene(rendering);
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                drawScreen(rendering, _msaaTarget->getTexture(0), -1.0f);
                drawScreen(rendering, _plainTarget->getTexture(0), 0.0f);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_sceneShader, nullptr);
            EXPECT_NOT_EQ(_screenShader, nullptr);
            EXPECT_NOT_EQ(_msaaTarget, nullptr);
            EXPECT_NOT_EQ(_plainTarget, nullptr);
            EXPECT_NOT_EQ(_clampedTarget, nullptr);
            EXPECT_EQ(_msaaTarget->getSampleCount(), 4);
            EXPECT_EQ(_plainTarget->getSampleCount(), 1);
            EXPECT_EQ(_clampedTarget->getSampleCount(), 4);
            EXPECT_EQ(_msaaTarget->getDepth(), nullptr);
            EXPECT_NOT_EQ(_plainTarget->getDepth(), nullptr);
            EXPECT_NOT_EQ(_msaaTarget->getTexture(0), nullptr);

            auto texel = [frame](float screenX, std::uint32_t i, std::uint32_t j) {
                const std::size_t x = std::size_t(foundation::TESTING_RENDER_WIDTH * (screenX + (float(i) + 0.5f) / float(SIZE)) * 0.5f);
                const std::size_t y = std::size_t(foundation::TESTING_RENDER_HEIGHT * (float(j) + 0.5f) / float(SIZE));
                return frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
            };
            auto countBlended = [&](float screenX) {
                std::uint32_t result = 0;
                for (std::uint32_t j = 0; j < SIZE; j++) {
                    for (std::uint32_t i = 0; i < SIZE; i++) {
                        const std::uint8_t *p = texel(screenX, i, j);
                        if (p[0] != 255 || p[1] != p[2] || p[3] != 255) return std::uint32_t(-1);
                        result += p[1] > 0 && p[1] < 255 ? 1 : 0;
                    }
                }
                return result;
            };

            for (float screenX : { 0.0f, 1.0f }) {
                EXPECT_EQ(texel(screenX, 1, 8)[1], 255);            // near triangle covers far quad
                EXPECT_EQ(texel(screenX, 14, 1)[1], 0);             // far quad outside triangle
                EXPECT_EQ(texel(screenX, 14, 14)[1], 0);
            }

            const std::uint32_t msaaBlended = countBlended(0.0f);
            EXPECT_TRUE(msaaBlended >= SIZE / 2 &&msaaBlended != std::uint32_t(-1));
            EXPECT_EQ(countBlended(1.0f), 0);
            return true;
        }

    private:
#ifdef PLATFORM_WASM
        static constexpr float CLIP_Z_MIN = -1.0f;
#else
        static constexpr float CLIP_Z_MIN = 0.0f;
#endif
        static constexpr std::uint32_t SIZE = 16;

        struct Constants {
            math::vector4f params;
            math::vector4f points[4];
        };

        // second strip triangle of the near triangle is degenerate
        //
        void drawScene(foundation::RenderingInterface &rendering) {
            const Constants near = { { 1.0f, 0.0f, CLIP_Z_MIN + 0.75f * (1.0f - CLIP_Z_MIN), 0.0f }, { { -1.0f, -1.0f, 0, 0 }, { 1.0f, 0.5f, 0, 0 }, { -1.0f, 1.0f, 0, 0 }, { -1.0f, 1.0f, 0, 0 } } };
            const Constants far = { { 0.0f, 0.0f, CLIP_Z_MIN + 0.25f * (1.0f - CLIP_Z_MIN), 0.0f }, { { -1.0f, 1.0f, 0, 0 }, { 1.0f, 1.0f, 0, 0 }, { -1.0f, -1.0f, 0, 0 }, { 1.0f, -1.0f, 0, 0 } } };
            rendering.applyShader(_sceneShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::TEST_AND_WRITE);
            rendering.applyShaderConstants(&near);
            rendering.draw(1);
            rendering.applyShaderConstants(&far);
            rendering.draw(1);
        }
        void drawScreen(foundation::RenderingInterface &rendering, const foundation::RenderTexturePtr &texture, float x) {
            const math::vector4f offset = { x, 0.0f, 0.0f, 0.0f };
            rendering.applyShader(_screenShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
            rendering.applyShaderConstants(&offset);
            rendering.applyTextures({ { texture, foundation::SamplerType::NEAREST } });
            rendering.draw(1);
        }

        foundation::RenderShaderPtr _sceneShader;
        foundation::RenderShaderPtr _screenShader;
        foundation::RenderTargetPtr _msaaTarget;
        foundation::RenderTargetPtr _plainTarget;
        foundation::RenderTargetPtr _clampedTarget;
    };
}

namespace test {
    class rendering_partial_data_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_partial_data_test>();
        }
        void init(const API &api) override {
            // Four white triangles in a row drawn partially: top row by vertexes 3..8, middle row by reversed indexes from 6 to the end,
            // four quads with repeat layout in the bottom row drawn partially from instance 1 to 2
            //
            const char *triangleSrc = R"(
                vssrc {
                    output_position = float4(vertex_position, 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
                }
            )";
            const char *quadSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][0.3, 0.0][0.0, -0.3][0.3, -0.3]
                }
                vssrc {
                    output_position = float4(vertex_position + fixed_quad[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 1.0, 1.0, 1.0);
                }
            )";
            const foundation::InputLayout triangleLayout = foundation::InputLayout {
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT2},
                }
            };
            const foundation::InputLayout quadLayout = foundation::InputLayout {
                .repeat = 4,
                .attributes = {
                    {"position", foundation::InputAttributeFormat::FLOAT2},
                }
            };
            const std::uint32_t indexes[] = { 9, 10, 11, 6, 7, 8, 3, 4, 5, 0, 1, 2 };
            std::vector<math::vector2f> top, middle, origins;

            for (std::uint32_t i = 0; i < 4; i++) {
                const float x = -0.9f + 0.45f * float(i);
                top.insert(top.end(), { {x, 0.9f}, {x + 0.3f, 0.9f}, {x, 0.6f} });
                middle.insert(middle.end(), { {x, 0.3f}, {x + 0.3f, 0.3f}, {x, 0.0f} });
                origins.emplace_back(x, -0.3f);
            }

            _triangleShader = api.rendering->createShader(triangleSrc, triangleLayout);
            _quadShader = api.rendering->createShader(quadSrc, quadLayout);
            _topData = api.rendering->createData(triangleLayout, top.data(), std::uint32_t(top.size()));
            _middleData = api.rendering->createData(triangleLayout, middle.data(), std::uint32_t(middle.size()), indexes, 12);
            _quadData = api.rendering->createData(quadLayout, origins.data(), std::uint32_t(origins.size()));
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_triangleShader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(_topData, 1, 3, 6);
                rendering.draw(_middleData, 1, 6);
                rendering.applyShader(_quadShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(_quadData, 1, 1, 2);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_triangleShader, nullptr);
            EXPECT_NOT_EQ(_quadShader, nullptr);
            EXPECT_NOT_EQ(_topData, nullptr);
            EXPECT_NOT_EQ(_middleData, nullptr);
            EXPECT_NOT_EQ(_quadData, nullptr);

            auto isWhite = [frame](std::size_t x, std::size_t y) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == 255 && p[1] == 255 && p[2] == 255;
            };

            EXPECT_FALSE(isWhite(46, 46));      // top triangle 0: before start
            EXPECT_TRUE(isWhite(161, 46));      // top triangle 1
            EXPECT_TRUE(isWhite(276, 46));      // top triangle 2
            EXPECT_FALSE(isWhite(391, 46));     // top triangle 3: after count
            EXPECT_TRUE(isWhite(46, 200));      // middle triangle 0: last indexes
            EXPECT_TRUE(isWhite(161, 200));     // middle triangle 1
            EXPECT_FALSE(isWhite(276, 200));    // middle triangle 2: before start
            EXPECT_FALSE(isWhite(391, 200));    // middle triangle 3: before start
            EXPECT_FALSE(isWhite(64, 371));     // quad 0: before start
            EXPECT_TRUE(isWhite(179, 371));     // quad 1
            EXPECT_TRUE(isWhite(294, 371));     // quad 2
            EXPECT_FALSE(isWhite(410, 371));    // quad 3: after count
            return true;
        }

    private:
        foundation::RenderShaderPtr _triangleShader;
        foundation::RenderShaderPtr _quadShader;
        foundation::RenderDataPtr _topData;
        foundation::RenderDataPtr _middleData;
        foundation::RenderDataPtr _quadData;
    };
}

namespace test {
    class rendering_indexed_data_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_indexed_data_test>();
        }
        void init(const API &api) override {
            // Two indexed quads from 4 vertexes and 6 indexes: red in the top-left from data, green in the bottom-right from dynamic draw
            //
            const char *shaderSrc = R"(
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
            const float red[] = { -0.9f, 0.9f, -0.1f, 0.9f, -0.9f, 0.1f, -0.1f, 0.1f };
            _shader = api.rendering->createShader(shaderSrc, _layout);
            _data = api.rendering->createData(_layout, red, 4, _indexes, 6);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                const math::vector4f redColor = { 1.0f, 0.0f, 0.0f, 1.0f };
                const math::vector4f greenColor = { 0.0f, 1.0f, 0.0f, 1.0f };
                const float green[] = { 0.1f, -0.1f, 0.9f, -0.1f, 0.1f, -0.9f, 0.9f, -0.9f };

                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLES, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&redColor);
                rendering.draw(_data);
                rendering.applyShaderConstants(&greenColor);
                rendering.draw(green, 4, _indexes, 6);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_data, nullptr);
            EXPECT_EQ(_data->getVertexCount(), 4);
            EXPECT_EQ(_data->getIndexCount(), 6);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == 0 && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(35, 35, 255, 0));    // red quad: top-left (1st triangle)
            EXPECT_TRUE(pixelIs(220, 35, 255, 0));   // red quad: top-right
            EXPECT_TRUE(pixelIs(35, 220, 255, 0));   // red quad: bottom-left
            EXPECT_TRUE(pixelIs(220, 220, 255, 0));  // red quad: bottom-right (2nd triangle)
            EXPECT_TRUE(pixelIs(291, 291, 0, 255));  // green quad: top-left (1st triangle)
            EXPECT_TRUE(pixelIs(476, 291, 0, 255));  // green quad: top-right
            EXPECT_TRUE(pixelIs(291, 476, 0, 255));  // green quad: bottom-left
            EXPECT_TRUE(pixelIs(476, 476, 0, 255));  // green quad: bottom-right (2nd triangle)
            EXPECT_TRUE(pixelIs(240, 128, 0, 0));    // outside red quad: right
            EXPECT_TRUE(pixelIs(384, 496, 0, 0));    // outside green quad: bottom
            EXPECT_TRUE(pixelIs(384, 128, 0, 0));    // empty top-right corner
            EXPECT_TRUE(pixelIs(128, 384, 0, 0));    // empty bottom-left corner
            return true;
        }

    private:
        const foundation::InputLayout _layout = foundation::InputLayout {
            .attributes = {
                {"position", foundation::InputAttributeFormat::FLOAT2},
            }
        };
        const std::uint32_t _indexes[6] = { 0, 1, 2, 2, 1, 3 };

        foundation::RenderShaderPtr _shader;
        foundation::RenderDataPtr _data;
    };
}

namespace test {
    bool rendering_vertex_attribute_stride_test(const API &api) {
        using F = foundation::InputAttributeFormat;
        auto stride = [](std::initializer_list<F> formats) {
            foundation::InputLayout layout;
            for (F format : formats) {
                layout.attributes.push_back({"attribute", format});
            }
            return layout.getStride();
        };

        EXPECT_EQ(stride({}), 0);
        EXPECT_EQ(stride({F::HALF2, F::HALF4}), 12);
        EXPECT_EQ(stride({F::FLOAT1, F::FLOAT2, F::FLOAT3, F::FLOAT4}), 40);
        EXPECT_EQ(stride({F::SHORT2, F::SHORT4, F::USHORT2, F::USHORT4}), 24);
        EXPECT_EQ(stride({F::SHORT2_NRM, F::SHORT4_NRM, F::USHORT2_NRM, F::USHORT4_NRM}), 24);
        EXPECT_EQ(stride({F::BYTE4, F::BYTE4_NRM}), 8);
        EXPECT_EQ(stride({F::INT1, F::INT2, F::INT3, F::INT4}), 40);
        EXPECT_EQ(stride({F::UINT1, F::UINT2, F::UINT3, F::UINT4}), 40);
        return true;
    }
}

namespace test {
    class rendering_vertex_attribute_formats_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_vertex_attribute_formats_test>();
        }
        void init(const API &api) override {
            // 4x4 grid of quads, each instance checks one non-float attribute of a single vertex: green if decoded value is expected, red otherwise
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][0.4, 0.0][0.0, -0.4][0.4, -0.4]
                    offset[14] : float2 = [-0.9, 0.9][-0.45, 0.9][0.0, 0.9][0.45, 0.9][-0.9, 0.45][-0.45, 0.45][0.0, 0.45][0.45, 0.45][-0.9, 0.0][-0.45, 0.0][0.0, 0.0][0.45, 0.0][-0.9, -0.45][-0.45, -0.45]
                }
                inout {
                    color : float4
                }
                vssrc {
                    int index = int(instance_ID);
                    float4 diff = float4(0.0, 0.0, 0.0, 0.0);
                    if (index == 0) { diff = vertex_h4 - float4(0.5, -0.25, 2.0, -8.0); }
                    if (index == 1) { diff = float4(float2(vertex_s2) - float2(-300.0, 200.0), 0.0, 0.0); }
                    if (index == 2) { diff = float4(vertex_us4) - float4(1.0, 1000.0, 40000.0, 65535.0); }
                    if (index == 3) { diff = vertex_s4n - float4(1.0, -1.0, 0.0, 0.5); }
                    if (index == 4) { diff = float4(vertex_us2n - float2(1.0, 0.2), 0.0, 0.0); }
                    if (index == 5) { diff = float4(vertex_b4) - float4(1.0, 2.0, 128.0, 255.0); }
                    if (index == 6) { diff = vertex_b4n - float4(1.0, 0.0, 0.2, 0.8); }
                    if (index == 7) { diff = float4(float(vertex_i1) + 100000.0, 0.0, 0.0, 0.0); }
                    if (index == 8) { diff = float4(float2(vertex_u2) - float2(3000000000.0, 7.0), 0.0, 0.0); }
                    if (index == 9) { diff = float4(vertex_h2 - float2(1.0, -2.0), 0.0, 0.0); }
                    if (index == 10) { diff = float4(vertex_s4) - float4(-1.0, 32767.0, -32768.0, 5.0); }
                    if (index == 11) { diff = float4(float2(vertex_us2) - float2(65535.0, 2.0), 0.0, 0.0); }
                    if (index == 12) { diff = float4(vertex_s2n - float2(-1.0, 0.5), 0.0, 0.0); }
                    if (index == 13) { diff = vertex_us4n - float4(0.0, 1.0, 0.5, 0.2); }
                    float err = _dot(_abs(diff), float4(1.0, 1.0, 1.0, 1.0));
                    output_position = float4(fixed_quad[repeat_ID] + fixed_offset[instance_ID], 0.5, 1.0);
                    output_color = _select(float4(1.0, 0.0, 0.0, 1.0), float4(0.0, 1.0, 0.0, 1.0), err < 0.01);
                }
                fssrc {
                    output_color[0] = input_color;
                }
            )";
            const Vertex vertex = {
                { 0x3800, 0xB400, 0x4000, 0xC800 },
                { -300, 200 },
                { 1, 1000, 40000, 65535 },
                { 32767, -32767, 0, 16384 },
                { 65535, 13107 },
                { 1, 2, 128, 255 },
                { 255, 0, 51, 204 },
                -100000,
                { 3000000000u, 7 },
                { 0x3C00, 0xC000 },
                { -1, 32767, -32768, 5 },
                { 65535, 2 },
                { -32768, 16384 },
                { 0, 65535, 32768, 13107 },
            };
            _shader = api.rendering->createShader(shaderSrc, _layout);
            _data = api.rendering->createData(_layout, &vertex, 1);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(_data, 14);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_data, nullptr);
            EXPECT_EQ(_layout.getStride(), sizeof(Vertex));
            EXPECT_EQ(_data->getStride(), sizeof(Vertex));

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == 0 && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(77, 77, 0, 255));     // HALF4
            EXPECT_TRUE(pixelIs(192, 77, 0, 255));    // SHORT2
            EXPECT_TRUE(pixelIs(307, 77, 0, 255));    // USHORT4
            EXPECT_TRUE(pixelIs(422, 77, 0, 255));    // SHORT4_NRM
            EXPECT_TRUE(pixelIs(77, 192, 0, 255));    // USHORT2_NRM
            EXPECT_TRUE(pixelIs(192, 192, 0, 255));   // BYTE4
            EXPECT_TRUE(pixelIs(307, 192, 0, 255));   // BYTE4_NRM
            EXPECT_TRUE(pixelIs(422, 192, 0, 255));   // INT1
            EXPECT_TRUE(pixelIs(77, 307, 0, 255));    // UINT2
            EXPECT_TRUE(pixelIs(192, 307, 0, 255));   // HALF2
            EXPECT_TRUE(pixelIs(307, 307, 0, 255));   // SHORT4
            EXPECT_TRUE(pixelIs(422, 307, 0, 255));   // USHORT2
            EXPECT_TRUE(pixelIs(77, 422, 0, 255));    // SHORT2_NRM
            EXPECT_TRUE(pixelIs(192, 422, 0, 255));   // USHORT4_NRM
            EXPECT_TRUE(pixelIs(307, 422, 0, 0));     // empty
            return true;
        }

    private:
        struct Vertex {
            std::uint16_t h4[4];
            std::int16_t s2[2];
            std::uint16_t us4[4];
            std::int16_t s4n[4];
            std::uint16_t us2n[2];
            std::uint8_t b4[4];
            std::uint8_t b4n[4];
            std::int32_t i1;
            std::uint32_t u2[2];
            std::uint16_t h2[2];
            std::int16_t s4[4];
            std::uint16_t us2[2];
            std::int16_t s2n[2];
            std::uint16_t us4n[4];
        };

        const foundation::InputLayout _layout = foundation::InputLayout {
            .repeat = 4,
            .attributes = {
                {"h4", foundation::InputAttributeFormat::HALF4},
                {"s2", foundation::InputAttributeFormat::SHORT2},
                {"us4", foundation::InputAttributeFormat::USHORT4},
                {"s4n", foundation::InputAttributeFormat::SHORT4_NRM},
                {"us2n", foundation::InputAttributeFormat::USHORT2_NRM},
                {"b4", foundation::InputAttributeFormat::BYTE4},
                {"b4n", foundation::InputAttributeFormat::BYTE4_NRM},
                {"i1", foundation::InputAttributeFormat::INT1},
                {"u2", foundation::InputAttributeFormat::UINT2},
                {"h2", foundation::InputAttributeFormat::HALF2},
                {"s4", foundation::InputAttributeFormat::SHORT4},
                {"us2", foundation::InputAttributeFormat::USHORT2},
                {"s2n", foundation::InputAttributeFormat::SHORT2_NRM},
                {"us4n", foundation::InputAttributeFormat::USHORT4_NRM},
            }
        };

        foundation::RenderShaderPtr _shader;
        foundation::RenderDataPtr _data;
    };
}

namespace test {
    class rendering_multiple_render_targets_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_multiple_render_targets_test>();
        }
        void init(const API &api) override {
            // Fullscreen quad writes red, green, blue, white into four target textures, then each texture drawn into its own screen quarter
            //
            const char *fillSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 1.0][1.0, 1.0][-1.0, -1.0][1.0, -1.0]
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.0, 0.0, 0.0, 1.0);
                    output_color[1] = float4(0.0, 1.0, 0.0, 1.0);
                    output_color[2] = float4(0.0, 0.0, 1.0, 1.0);
                    output_color[3] = float4(1.0, 1.0, 1.0, 1.0);
                }
            )";
            const char *quarterSrc = R"(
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
                    output_color[0] = _tex2d(0, _fragcoord().xy);
                }
            )";
            _fillShader = api.rendering->createShader(fillSrc, foundation::InputLayout { .repeat = 4 });
            _quarterShader = api.rendering->createShader(quarterSrc, foundation::InputLayout { .repeat = 4 });
            _target = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RGBA8UN, 4, 64, 64, false);
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(_target, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_fillShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(1);
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                const math::vector4f offsets[4] = { { -1.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } };
                rendering.applyShader(_quarterShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);

                for (std::uint32_t i = 0; i < 4; i++) {
                    rendering.applyShaderConstants(&offsets[i]);
                    rendering.applyTextures({ { _target->getTexture(i), foundation::SamplerType::NEAREST } });
                    rendering.draw(1);
                }
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_fillShader, nullptr);
            EXPECT_NOT_EQ(_quarterShader, nullptr);
            EXPECT_NOT_EQ(_target, nullptr);
            EXPECT_EQ(_target->getTextureCount(), 4);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };

            const std::size_t w = foundation::TESTING_RENDER_WIDTH;
            const std::size_t h = foundation::TESTING_RENDER_HEIGHT;

            EXPECT_TRUE(pixelIs(w / 4, h / 4, 255, 0, 0));              // texture 0: red
            EXPECT_TRUE(pixelIs(w * 3 / 4, h / 4, 0, 255, 0));          // texture 1: green
            EXPECT_TRUE(pixelIs(w / 4, h * 3 / 4, 0, 0, 255));          // texture 2: blue
            EXPECT_TRUE(pixelIs(w * 3 / 4, h * 3 / 4, 255, 255, 255));  // texture 3: white
            return true;
        }

    private:
        foundation::RenderShaderPtr _fillShader;
        foundation::RenderShaderPtr _quarterShader;
        foundation::RenderTargetPtr _target;
    };
}

namespace test {
    class rendering_texture_formats_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_texture_formats_test>();
        }
        void init(const API &api) override {
            // 3x3 grid of quads, each samples 1x1 texture of one format: green if sampled components match uploaded data, red otherwise
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][0.5, 0.0][0.0, -0.5][0.5, -0.5]
                }
                const {
                    offset : float4
                    expected : float4
                    mask : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                }
                fssrc {
                    float err = _dot(_abs(_tex2d(0, float2(0.5, 0.5)) - const_expected), const_mask);
                    output_color[0] = _select(float4(1.0, 0.0, 0.0, 1.0), float4(0.0, 1.0, 0.0, 1.0), err < 0.01);
                }
            )";
            const std::uint8_t r8[] = { 51 };
            const std::uint16_t r16[] = { 0xC000 };
            const float r32[] = { 3.5f };
            const std::uint8_t rg8[] = { 255, 102 };
            const std::uint16_t rg16[] = { 0x3800, 0x4400 };
            const float rg32[] = { -1.5f, 100.0f };
            const std::uint16_t rgba16[] = { 0x3C00, 0xBC00, 0x4900, 0x3400 };
            const float rgba32[] = { 0.125f, 2.0f, -3.0f, 1000.0f };

            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
            _textures[0] = api.rendering->createTexture(foundation::RenderTextureFormat::R8UN, 1, 1, { r8 });
            _textures[1] = api.rendering->createTexture(foundation::RenderTextureFormat::R16F, 1, 1, { r16 });
            _textures[2] = api.rendering->createTexture(foundation::RenderTextureFormat::R32F, 1, 1, { r32 });
            _textures[3] = api.rendering->createTexture(foundation::RenderTextureFormat::RG8UN, 1, 1, { rg8 });
            _textures[4] = api.rendering->createTexture(foundation::RenderTextureFormat::RG16F, 1, 1, { rg16 });
            _textures[5] = api.rendering->createTexture(foundation::RenderTextureFormat::RG32F, 1, 1, { rg32 });
            _textures[6] = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA16F, 1, 1, { rgba16 });
            _textures[7] = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA32F, 1, 1, { rgba32 });
        }
        void updateAndDraw(const API &api) override {
            const math::vector4f r = { 1.0f, 0.0f, 0.0f, 0.0f };
            const math::vector4f rg = { 1.0f, 1.0f, 0.0f, 0.0f };
            const math::vector4f rgba = { 1.0f, 1.0f, 1.0f, 1.0f };
            const Constants constants[8] = {
                { { -0.9f, 0.9f, 0.0f, 0.0f }, { 0.2f, 0.0f, 0.0f, 0.0f }, r },
                { { -0.3f, 0.9f, 0.0f, 0.0f }, { -2.0f, 0.0f, 0.0f, 0.0f }, r },
                { { 0.3f, 0.9f, 0.0f, 0.0f }, { 3.5f, 0.0f, 0.0f, 0.0f }, r },
                { { -0.9f, 0.3f, 0.0f, 0.0f }, { 1.0f, 0.4f, 0.0f, 0.0f }, rg },
                { { -0.3f, 0.3f, 0.0f, 0.0f }, { 0.5f, 4.0f, 0.0f, 0.0f }, rg },
                { { 0.3f, 0.3f, 0.0f, 0.0f }, { -1.5f, 100.0f, 0.0f, 0.0f }, rg },
                { { -0.9f, -0.3f, 0.0f, 0.0f }, { 1.0f, -1.0f, 10.0f, 0.25f }, rgba },
                { { -0.3f, -0.3f, 0.0f, 0.0f }, { 0.125f, 2.0f, -3.0f, 1000.0f }, rgba },
            };
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);

                for (std::uint32_t i = 0; i < 8; i++) {
                    rendering.applyShaderConstants(&constants[i]);
                    rendering.applyTextures({ { _textures[i], foundation::SamplerType::NEAREST } });
                    rendering.draw(1);
                }
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_EQ(_textures[0]->getFormat(), foundation::RenderTextureFormat::R8UN);
            EXPECT_EQ(_textures[1]->getFormat(), foundation::RenderTextureFormat::R16F);
            EXPECT_EQ(_textures[2]->getFormat(), foundation::RenderTextureFormat::R32F);
            EXPECT_EQ(_textures[3]->getFormat(), foundation::RenderTextureFormat::RG8UN);
            EXPECT_EQ(_textures[4]->getFormat(), foundation::RenderTextureFormat::RG16F);
            EXPECT_EQ(_textures[5]->getFormat(), foundation::RenderTextureFormat::RG32F);
            EXPECT_EQ(_textures[6]->getFormat(), foundation::RenderTextureFormat::RGBA16F);
            EXPECT_EQ(_textures[7]->getFormat(), foundation::RenderTextureFormat::RGBA32F);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == 0 && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(90, 90, 0, 255));     // R8UN
            EXPECT_TRUE(pixelIs(243, 90, 0, 255));    // R16F
            EXPECT_TRUE(pixelIs(397, 90, 0, 255));    // R32F
            EXPECT_TRUE(pixelIs(90, 243, 0, 255));    // RG8UN
            EXPECT_TRUE(pixelIs(243, 243, 0, 255));   // RG16F
            EXPECT_TRUE(pixelIs(397, 243, 0, 255));   // RG32F
            EXPECT_TRUE(pixelIs(90, 397, 0, 255));    // RGBA16F
            EXPECT_TRUE(pixelIs(243, 397, 0, 255));   // RGBA32F
            EXPECT_TRUE(pixelIs(397, 397, 0, 0));     // empty
            return true;
        }

    private:
        struct Constants {
            math::vector4f offset;
            math::vector4f expected;
            math::vector4f mask;
        };

        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _textures[8];
    };
}

namespace test {
    class rendering_mipmapped_texture_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_mipmapped_texture_test>();
        }
        void init(const API &api) override {
            // 64x64 px quads sampling 4x4 texture with mips: red 4x4, green 2x2, blue 1x1
            // UV scale defines texels per pixel: 1 -> magnified (mip 0), 32 -> mip 1, 64 -> mip 2
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][0.25, 0.0][0.0, -0.25][0.25, -0.25]
                    uv[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    offset : float4
                    uvScale : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                    output_uv = fixed_uv[repeat_ID] * const_uvScale.x;
                }
                fssrc {
                    output_color[0] = _tex2d(0, input_uv);
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 4
            };
            const std::vector<std::uint32_t> mip0(16, 0xff0000ff);
            const std::vector<std::uint32_t> mip1(4, 0xff00ff00);
            const std::vector<std::uint32_t> mip2(1, 0xffff0000);
            _shader = api.rendering->createShader(shaderSrc, layout);
            _texture = api.rendering->createTexture(foundation::RenderTextureFormat::RGBA8UN, 4, 4, { mip0.data(), mip1.data(), mip2.data() });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                drawRow(rendering, foundation::SamplerType::NEAREST, 0.75f, { 1.0f, 32.0f, 64.0f });
                drawRow(rendering, foundation::SamplerType::LINEAR, -0.25f, { 1.0f, 45.2548f, 128.0f });
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_texture->getMipCount(), 3);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
            };
            auto pixelIsHalfGreenBlue = [frame](std::size_t x, std::size_t y) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == 0 && p[1] > 96 && p[1] < 160 && p[2] > 96 && p[2] < 160;
            };

            EXPECT_TRUE(pixelIs(96, 96, 255, 0, 0));        // NEAREST, magnified: mip 0
            EXPECT_TRUE(pixelIs(224, 96, 0, 255, 0));       // NEAREST, 2 texels per pixel: mip 1
            EXPECT_TRUE(pixelIs(352, 96, 0, 0, 255));       // NEAREST, 4 texels per pixel: mip 2
            EXPECT_TRUE(pixelIs(96, 352, 255, 0, 0));       // LINEAR, magnified: mip 0
            EXPECT_TRUE(pixelIsHalfGreenBlue(224, 352));    // LINEAR, lod 1.5: mip 1 and mip 2 blended
            EXPECT_TRUE(pixelIs(352, 352, 0, 0, 255));      // LINEAR, lod above mip count: mip 2
            EXPECT_TRUE(pixelIs(480, 96, 0, 0, 0));         // outside quads
            return true;
        }

    private:
        struct Constants {
            math::vector4f offset;
            math::vector4f uvScale;
        };

        void drawRow(foundation::RenderingInterface &rendering, foundation::SamplerType sampler, float y, const std::initializer_list<float> &uvScales) {
            rendering.applyTextures({ { _texture, sampler } });
            float x = -0.75f;
            for (float uvScale : uvScales) {
                const Constants constants = { { x, y, 0.0f, 0.0f }, { uvScale, 0.0f, 0.0f, 0.0f } };
                rendering.applyShaderConstants(&constants);
                rendering.draw(1);
                x += 0.5f;
            }
        }

        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
    };
}

namespace test {
    class rendering_shader_builtin_results_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_shader_builtin_results_test>();
        }
        void init(const API &api) override {
            // Fullscreen quad split into 16 vertical cells: each cell compares one builtin result, green on match, red otherwise
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-1.0, 1.0][1.0, 1.0][-1.0, -1.0][1.0, -1.0]
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    int cell = int(_fragcoord().x * 16.0);
                    float d = 1.0;
                    if (cell == 0) d = _frac(-1.25) - 0.75;
                    if (cell == 1) d = _len(_step(0.5, float2(0.3, 0.7)) - float2(0.0, 1.0));
                    if (cell == 2) d = _smooth(0.0, 2.0, 0.5) - 0.15625;
                    if (cell == 3) d = _lerp(2.0, 6.0, 0.25) - 3.0;
                    if (cell == 4) d = _len(_sat(float3(-0.5, 0.25, 1.5)) - float3(0.0, 0.25, 1.0));
                    if (cell == 5) d = _len(_clamp(float3(-0.5, 0.25, 1.5)) - float3(0.0, 0.25, 1.0));
                    if (cell == 6) d = _len(_sign(float2(-3.0, 2.0)) - float2(-1.0, 1.0));
                    if (cell == 7) d = _floor(-1.25) + 2.0;
                    if (cell == 8) d = _pow(2.0, 3.0) - 8.0;
                    if (cell == 9) d = _len(float3(2.0, 3.0, 6.0)) - 7.0;
                    if (cell == 10) d = _len(_norm(float3(0.0, 3.0, 4.0)) - float3(0.0, 0.6, 0.8));
                    if (cell == 11) d = _dot(float3(1.0, 2.0, 3.0), float3(4.0, -5.0, 6.0)) - 12.0;
                    if (cell == 12) d = _len(_cross(float3(1.0, 2.0, 3.0), float3(4.0, 5.0, 6.0)) - float3(-3.0, 6.0, -3.0));
                    if (cell == 13) d = _len(_min(float2(1.0, 5.0), float2(3.0, 2.0)) - float2(1.0, 2.0));
                    if (cell == 14) d = _len(_max(float2(1.0, 5.0), float2(3.0, 2.0)) - float2(3.0, 5.0));
                    output_color[0] = _select(float4(1.0, 0.0, 0.0, 1.0), float4(0.0, 1.0, 0.0, 1.0), _abs(d) < 0.05);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            auto cellIs = [frame](std::size_t cell, int r, int g) {
                const std::size_t x = (cell * 2 + 1) * foundation::TESTING_RENDER_WIDTH / 32;
                const std::uint8_t *p = frame + (foundation::TESTING_RENDER_HEIGHT / 2 * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == 0 && p[3] == 255;
            };

            EXPECT_TRUE(cellIs(0, 0, 255));     // _frac of negative
            EXPECT_TRUE(cellIs(1, 0, 255));     // _step
            EXPECT_TRUE(cellIs(2, 0, 255));     // _smooth
            EXPECT_TRUE(cellIs(3, 0, 255));     // _lerp
            EXPECT_TRUE(cellIs(4, 0, 255));     // _sat
            EXPECT_TRUE(cellIs(5, 0, 255));     // _clamp
            EXPECT_TRUE(cellIs(6, 0, 255));     // _sign
            EXPECT_TRUE(cellIs(7, 0, 255));     // _floor of negative
            EXPECT_TRUE(cellIs(8, 0, 255));     // _pow
            EXPECT_TRUE(cellIs(9, 0, 255));     // _len
            EXPECT_TRUE(cellIs(10, 0, 255));    // _norm
            EXPECT_TRUE(cellIs(11, 0, 255));    // _dot
            EXPECT_TRUE(cellIs(12, 0, 255));    // _cross
            EXPECT_TRUE(cellIs(13, 0, 255));    // _min
            EXPECT_TRUE(cellIs(14, 0, 255));    // _max
            EXPECT_TRUE(cellIs(15, 255, 0));    // no comparison: mismatch
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_shader_fndef_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_shader_fndef_test>();
        }
        void init(const API &api) override {
            // Centered quad placed by 'place', left half red and right half green by 'shade' calling 'mask'
            //
            const char *shaderSrc = R"(
                fixed {
                    corner[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                    origin : float2 = [-0.5, 0.5]
                    tint : float4 = [1.0, 1.0, 0.0, 1.0]
                }
                inout {
                    uv : float2
                }
                fndef place(float2 corner, float2 origin, float1 size) -> float2 {
                    return origin + corner * float2(size, -size);
                }
                fndef mask(float1 r, float1 g, float1 b) -> float4 {
                    return float4(r, g, b, 1.0) * fixed_tint;
                }
                fndef shade(float2 uv) -> float4 {
                    return _select(mask(1.0, 0.0, 1.0), mask(0.0, 1.0, 1.0), uv.x > 0.5);
                }
                vssrc {
                    output_position = float4(place(fixed_corner[repeat_ID], fixed_origin, 1.0), 0.5, 1.0);
                    output_uv = fixed_corner[repeat_ID];
                }
                fssrc {
                    output_color[0] = shade(input_uv);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int r, int g) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == r && p[1] == g && p[2] == 0 && p[3] == 255;
            };

            EXPECT_TRUE(pixelIs(160, 256, 255, 0));     // left half: red
            EXPECT_TRUE(pixelIs(160, 136, 255, 0));     // left half: top edge
            EXPECT_TRUE(pixelIs(160, 376, 255, 0));     // left half: bottom edge
            EXPECT_TRUE(pixelIs(352, 256, 0, 255));     // right half: green
            EXPECT_TRUE(pixelIs(64, 256, 0, 0));        // background: left of quad
            EXPECT_TRUE(pixelIs(448, 256, 0, 0));       // background: right of quad
            EXPECT_TRUE(pixelIs(256, 64, 0, 0));        // background: above quad
            EXPECT_TRUE(pixelIs(256, 448, 0, 0));       // background: below quad
            return true;
        }

    private:
        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_shader_fragcoord_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_shader_fragcoord_test>();
        }
        void init(const API &api) override {
            // Fullscreen quad with clip w = 2 and depth 0.5 read by 'coord': rg is _fragcoord().xy, blue is depth on the left half and w on the right half
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [-2.0, 2.0][2.0, 2.0][-2.0, -2.0][2.0, -2.0]
                }
                const {
                    depth : float4
                }
                fndef coord() -> float4 {
                    return _fragcoord();
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], const_depth.x, 2.0);
                }
                fssrc {
                    float4 c = coord();
                    output_color[0] = float4(c.xy, _select(c.z, c.w * 0.5, c.x > 0.5), 1.0);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                const math::vector4f depth = { 2.0f * (CLIP_Z_MIN + 0.5f * (1.0f - CLIP_Z_MIN)), 0.0f, 0.0f, 0.0f };
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&depth);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            auto pixelIs = [frame](std::size_t x, std::size_t y, int b) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                const int r = int(255.0f * (float(x) + 0.5f) / float(foundation::TESTING_RENDER_WIDTH) + 0.5f);
                const int g = int(255.0f * (float(y) + 0.5f) / float(foundation::TESTING_RENDER_HEIGHT) + 0.5f);
                return std::abs(p[0] - r) <= 2 && std::abs(p[1] - g) <= 2 && std::abs(p[2] - b) <= 2 && p[3] == 255;
            };

            const std::size_t w = foundation::TESTING_RENDER_WIDTH;
            const std::size_t h = foundation::TESTING_RENDER_HEIGHT;

            EXPECT_TRUE(pixelIs(w / 4, h / 4, 128));            // left top: depth 0.5
            EXPECT_TRUE(pixelIs(w / 4, h * 3 / 4, 128));        // left bottom: depth 0.5
            EXPECT_TRUE(pixelIs(w * 3 / 4, h / 4, 64));         // right top: 1 / clip w = 0.5
            EXPECT_TRUE(pixelIs(w * 3 / 4, h * 3 / 4, 64));     // right bottom: 1 / clip w = 0.5
            return true;
        }

    private:
#ifdef PLATFORM_WASM
        static constexpr float CLIP_Z_MIN = -1.0f;
#else
        static constexpr float CLIP_Z_MIN = 0.0f;
#endif

        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_const_block_typed_values_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_const_block_typed_values_test>();
        }
        void init(const API &api) override {
            // Unit quad is moved by 'positions[index.x] * index.y' to the center, then transformed
            // 'mask' bits 0x1/0x2/0x4 select red/green/blue channels of 'color'
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 1.0][1.0, 1.0][0.0, 0.0][1.0, 0.0]
                }
                const {
                    transform : matrix4
                    color : float4
                    index : int4
                    mask : uint4
                    positions[4] : float4
                }
                vssrc {
                    float2 position = fixed_quad[repeat_ID] + const_positions[const_index.x].xy * float1(const_index.y);
                    output_position = _transform(float4(position, 0.5, 1.0), const_transform);
                }
                fssrc {
                    float1 r = float1(const_mask.x & uint1(0x1));
                    float1 g = float1((const_mask.x >> uint1(1)) & uint1(0x1));
                    float1 b = float1((const_mask.x >> uint1(2)) & uint1(0x1));
                    output_color[0] = float4(const_color.r * r, const_color.g * g, const_color.b * b, 1.0);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });
        }
        void updateAndDraw(const API &api) override {
            const math::vector4f positions[4] = { { 9.0f, 9.0f, 0.0f, 0.0f }, { 9.0f, 9.0f, 0.0f, 0.0f }, { 0.5f, 0.5f, 0.0f, 0.0f }, { 9.0f, 9.0f, 0.0f, 0.0f } };
            Constants first = {
                .transform = math::transform3f::identity().translated({ -0.5f, 0.5f, 0.0f }),
                .color = { 1.0f, 1.0f, 1.0f, 1.0f },
                .index = { 2, -1, 0, 0 },
                .mask = { 5, 0, 0, 0 },
            };
            Constants second = {
                .transform = math::transform3f::identity().scaled({ 0.5f, 0.5f, 1.0f }).translated({ 0.5f, -0.5f, 0.0f }),
                .color = { 1.0f, 1.0f, 0.0f, 1.0f },
                .index = { 2, -1, 0, 0 },
                .mask = { 7, 0, 0, 0 },
            };
            std::copy(std::begin(positions), std::end(positions), first.positions);
            std::copy(std::begin(positions), std::end(positions), second.positions);

            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyShaderConstants(&first);
                rendering.draw(1);
                rendering.applyShaderConstants(&second);
                rendering.draw(1);
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_shader, nullptr);

            auto pixel = [frame](std::size_t x, std::size_t y) {
                return frame + (y * foundation::TESTING_RENDER_HEIGHT / 16 * foundation::TESTING_RENDER_WIDTH + x * foundation::TESTING_RENDER_WIDTH / 16) * 4;
            };
            const std::uint8_t *translated = pixel(4, 4);
            const std::uint8_t *untranslated = pixel(10, 6);
            const std::uint8_t *scaled = pixel(12, 12);
            const std::uint8_t *unscaledLeft = pixel(9, 12);
            const std::uint8_t *unscaledTop = pixel(12, 9);

            EXPECT_EQ(translated[0], 255);      // translation in 4th row moves first quad to top-left
            EXPECT_EQ(translated[1], 0);        // mask 0x2 bit off
            EXPECT_EQ(translated[2], 255);      // mask 0x4 bit on
            EXPECT_EQ(untranslated[0], 0);      // first quad not left at the center
            EXPECT_EQ(scaled[0], 255);          // second quad scaled and moved to bottom-right
            EXPECT_EQ(scaled[1], 255);          // mask 0x2 bit on
            EXPECT_EQ(scaled[2], 0);            // color.b is exactly 0
            EXPECT_EQ(unscaledLeft[0], 0);      // second quad is halved horizontally
            EXPECT_EQ(unscaledTop[0], 0);       // second quad is halved vertically
            return true;
        }

    private:
        struct Constants {
            math::transform3f transform;
            math::vector4f color;
            std::int32_t index[4];
            std::uint32_t mask[4];
            math::vector4f positions[4];
        };

        foundation::RenderShaderPtr _shader;
    };
}

namespace test {
    class rendering_target_formats_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<rendering_target_formats_test>();
        }
        void init(const API &api) override {
            // 8x8 targets are cleared, then their right half is overwritten by a quad
            // 4x3 grid of cells checks cleared (left) and written (right) texels of each target texture: green if both match, red otherwise
            //
            const char *fillSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 1.0][1.0, 1.0][0.0, -1.0][1.0, -1.0]
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(2.5, -1.0, 0.125, 0.5);
                }
            )";
            const char *fillMrtSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 1.0][1.0, 1.0][0.0, -1.0][1.0, -1.0]
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID], 0.5, 1.0);
                }
                fssrc {
                    output_color[0] = float4(1.5, -0.5, 0.0, 1.0);
                    output_color[1] = float4(-2.0, 3.0, 0.0, 1.0);
                    output_color[2] = float4(0.25, 8.0, 0.0, 1.0);
                    output_color[3] = float4(-0.75, -4.0, 0.0, 1.0);
                }
            )";
            const char *checkSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][0.4, 0.0][0.0, -0.4][0.4, -0.4]
                }
                const {
                    offset : float4
                    cleared : float4
                    written : float4
                }
                vssrc {
                    output_position = float4(fixed_quad[repeat_ID] + const_offset.xy, 0.5, 1.0);
                }
                fssrc {
                    float4 one = float4(1.0, 1.0, 1.0, 1.0);
                    float err = _dot(_abs(_tex2d(0, float2(0.25, 0.5)) - const_cleared), one) + _dot(_abs(_tex2d(0, float2(0.75, 0.5)) - const_written), one);
                    output_color[0] = _select(float4(1.0, 0.0, 0.0, 1.0), float4(0.0, 1.0, 0.0, 1.0), err < 0.01);
                }
            )";
            _fillShader = api.rendering->createShader(fillSrc, foundation::InputLayout { .repeat = 4 });
            _fillMrtShader = api.rendering->createShader(fillMrtSrc, foundation::InputLayout { .repeat = 4 });
            _checkShader = api.rendering->createShader(checkSrc, foundation::InputLayout { .repeat = 4 });

            for (std::uint32_t i = 0; i < 8; i++) {
                _targets[i] = api.rendering->createRenderTarget(FORMATS[i], 1, 8, 8, false);
            }
            _mrtTarget = api.rendering->createRenderTarget(foundation::RenderTextureFormat::RG16F, 4, 8, 8, false);
        }
        void updateAndDraw(const API &api) override {
            const math::color clearColor = { 0.25f, 0.5f, 0.75f, 1.0f };
            const math::vector4f r = { 0.25f, 0.0f, 0.0f, 1.0f };
            const math::vector4f rg = { 0.25f, 0.5f, 0.0f, 1.0f };
            const math::vector4f rgba = { 0.25f, 0.5f, 0.75f, 1.0f };
            const Constants constants[12] = {
                { { -0.95f, 0.95f, 0.0f, 0.0f }, r, { 1.0f, 0.0f, 0.0f, 1.0f } },
                { { -0.45f, 0.95f, 0.0f, 0.0f }, r, { 2.5f, 0.0f, 0.0f, 1.0f } },
                { { 0.05f, 0.95f, 0.0f, 0.0f }, r, { 2.5f, 0.0f, 0.0f, 1.0f } },
                { { 0.55f, 0.95f, 0.0f, 0.0f }, rg, { 1.0f, 0.0f, 0.0f, 1.0f } },
                { { -0.95f, 0.45f, 0.0f, 0.0f }, rg, { 2.5f, -1.0f, 0.0f, 1.0f } },
                { { -0.45f, 0.45f, 0.0f, 0.0f }, rg, { 2.5f, -1.0f, 0.0f, 1.0f } },
                { { 0.05f, 0.45f, 0.0f, 0.0f }, rgba, { 2.5f, -1.0f, 0.125f, 0.5f } },
                { { 0.55f, 0.45f, 0.0f, 0.0f }, rgba, { 2.5f, -1.0f, 0.125f, 0.5f } },
                { { -0.95f, -0.05f, 0.0f, 0.0f }, rg, { 1.5f, -0.5f, 0.0f, 1.0f } },
                { { -0.45f, -0.05f, 0.0f, 0.0f }, rg, { -2.0f, 3.0f, 0.0f, 1.0f } },
                { { 0.05f, -0.05f, 0.0f, 0.0f }, rg, { 0.25f, 8.0f, 0.0f, 1.0f } },
                { { 0.55f, -0.05f, 0.0f, 0.0f }, rg, { -0.75f, -4.0f, 0.0f, 1.0f } },
            };
            for (std::uint32_t i = 0; i < 8; i++) {
                api.rendering->forTarget(_targets[i], nullptr, clearColor, [&](foundation::RenderingInterface &rendering) {
                    rendering.applyShader(_fillShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                    rendering.draw(1);
                });
            }
            api.rendering->forTarget(_mrtTarget, nullptr, clearColor, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_fillMrtShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.draw(1);
            });
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_checkShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);

                for (std::uint32_t i = 0; i < 12; i++) {
                    rendering.applyShaderConstants(&constants[i]);
                    rendering.applyTextures({ { i < 8 ? _targets[i]->getTexture(0) : _mrtTarget->getTexture(i - 8), foundation::SamplerType::NEAREST } });
                    rendering.draw(1);
                }
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_fillShader, nullptr);
            EXPECT_NOT_EQ(_fillMrtShader, nullptr);
            EXPECT_NOT_EQ(_checkShader, nullptr);
            EXPECT_EQ(_mrtTarget->getTextureCount(), 4);

            auto targetIs = [this](std::uint32_t i) {
                const foundation::RenderTargetPtr &t = _targets[i];
                const foundation::RenderTexturePtr &tex = t->getTexture(0);
                return t->getFormat() == FORMATS[i] && tex->getFormat() == FORMATS[i] && t->getWidth() == 8 && t->getHeight() == 8 && tex->getWidth() == 8 && tex->getHeight() == 8;
            };
            auto pixelIs = [frame](std::size_t x, std::size_t y, int g) {
                const std::uint8_t *p = frame + (y * foundation::TESTING_RENDER_WIDTH + x) * 4;
                return p[0] == 0 && p[1] == g && p[2] == 0 && p[3] == 255;
            };

            EXPECT_TRUE(targetIs(0));
            EXPECT_TRUE(targetIs(1));
            EXPECT_TRUE(targetIs(2));
            EXPECT_TRUE(targetIs(3));
            EXPECT_TRUE(targetIs(4));
            EXPECT_TRUE(targetIs(5));
            EXPECT_TRUE(targetIs(6));
            EXPECT_TRUE(targetIs(7));
            EXPECT_TRUE(pixelIs(64, 64, 255));     // R8UN
            EXPECT_TRUE(pixelIs(192, 64, 255));    // R16F
            EXPECT_TRUE(pixelIs(320, 64, 255));    // R32F
            EXPECT_TRUE(pixelIs(448, 64, 255));    // RG8UN
            EXPECT_TRUE(pixelIs(64, 192, 255));    // RG16F
            EXPECT_TRUE(pixelIs(192, 192, 255));   // RG32F
            EXPECT_TRUE(pixelIs(320, 192, 255));   // RGBA16F
            EXPECT_TRUE(pixelIs(448, 192, 255));   // RGBA32F
            EXPECT_TRUE(pixelIs(64, 320, 255));    // RG16F x4, texture 0
            EXPECT_TRUE(pixelIs(192, 320, 255));   // RG16F x4, texture 1
            EXPECT_TRUE(pixelIs(320, 320, 255));   // RG16F x4, texture 2
            EXPECT_TRUE(pixelIs(448, 320, 255));   // RG16F x4, texture 3
            EXPECT_TRUE(pixelIs(256, 448, 0));     // empty
            return true;
        }

    private:
        using F = foundation::RenderTextureFormat;
        static constexpr F FORMATS[8] = { F::R8UN, F::R16F, F::R32F, F::RG8UN, F::RG16F, F::RG32F, F::RGBA16F, F::RGBA32F };
        struct Constants {
            math::vector4f offset;
            math::vector4f cleared;
            math::vector4f written;
        };

        foundation::RenderShaderPtr _fillShader;
        foundation::RenderShaderPtr _fillMrtShader;
        foundation::RenderShaderPtr _checkShader;
        foundation::RenderTargetPtr _targets[8];
        foundation::RenderTargetPtr _mrtTarget;
    };
}

namespace test {
    void registerRenderingObjectsTests(TestRunner& runner) {
        REGISTER_UNIT_TEST(rendering_shader_getters_test);
        REGISTER_UNIT_TEST(rendering_vertex_attribute_stride_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_static_data_triangle_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_textured_quad_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_atlas_texture_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_atlas_render_target_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_atlas_r8_and_lifetime_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_render_target_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_instanced_data_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_triple_instancing_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_cube_texture_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_cube_texture_face_texels_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_target_depth_sampling_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_target_msaa_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_partial_data_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_indexed_data_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_vertex_attribute_formats_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_multiple_render_targets_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_texture_formats_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_mipmapped_texture_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_shader_builtin_results_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_shader_fndef_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_shader_fragcoord_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_const_block_typed_values_test);
        REGISTER_PIXEL_TEST("rendering_objects_tests", rendering_target_formats_test);
        REGISTER_SCREENSHOT_TEST("rendering_objects_tests", rendering_4x4_linear_texture_test);
    }
}

