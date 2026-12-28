
#include "runner.h"
#include <set>
#include <cstring>

namespace test {
    bool fontatlas_provider_non_uniquity_test(const API &api) {
        const resource::FontAtlasProviderPtr first = resource::FontAtlasProvider::instance(api.platform, api.rendering);
        const resource::FontAtlasProviderPtr second = resource::FontAtlasProvider::instance(api.platform, api.rendering);
        EXPECT_NOT_EQ(first, nullptr);
        EXPECT_NOT_EQ(second, nullptr);
        EXPECT_NOT_EQ(first, second);
        return true;
    }
}

namespace test {
    class fontatlas_provider_blur_precache_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_blur_precache_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            api.fontAtlasProvider->prepareFontAtlas(TEXT, FONT_SIZE, 2, [this, provider = api.fontAtlasProvider]() {
                _blurredTexture = provider->getTextFontAtlas(TEXT, FONT_SIZE, 2, _blurred);
                _unblurredTexture = provider->getTextFontAtlas(TEXT, FONT_SIZE, 0, _unblurred);
            });
        }
        bool testResult(const API &api) override {
            EXPECT_NOT_EQ(_blurredTexture, nullptr);
            EXPECT_NOT_EQ(_unblurredTexture, nullptr);
            EXPECT_EQ(_blurred.size(), 4);
            EXPECT_EQ(_unblurred.size(), 4);
            EXPECT_LT(_unblurred[0].pxSize.x, _blurred[0].pxSize.x);
            return true;
        }

    private:
        static constexpr const char *TEXT = "Blur";
        static constexpr std::uint8_t FONT_SIZE = 24;

        foundation::RenderTexturePtr _blurredTexture, _unblurredTexture;
        std::vector<resource::FontCharInfo> _blurred, _unblurred;
    };
}

namespace test {
    template<std::uint8_t... BLURS> class fontatlas_provider_atlas_test_base : public ScreenshotTestInterface {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<fontatlas_provider_atlas_test_base<BLURS...>>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            // Fullscreen quad sampling the font atlas texture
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
                    float r = _tex2d(0, input_uv).r;
                    output_color[0] = float4(r, r, r, 1.0);
                }
            )";
            const foundation::InputLayout layout = foundation::InputLayout {
                .repeat = 4
            };
            _shader = api.rendering->createShader(shaderSrc, layout);
            (api.fontAtlasProvider->prepareFontAtlas(TEXT, FONT_SIZE, BLURS, {}), ...);
        }
        void updateAndDraw(const API &api) override {
            std::vector<resource::FontCharInfo> chars;
            const foundation::RenderTexturePtr &texture = api.fontAtlasProvider->getTextFontAtlas(TEXT, FONT_SIZE, 0, chars);
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { texture, foundation::SamplerType::NEAREST } });
                rendering.draw(1);
            });
        }
        std::uint8_t getThreshold() const override {
            return 4;
        }

        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            return outOfThresholdPixelCount <= 0;
        }

    protected:
        static constexpr const char *TEXT = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
        static constexpr std::uint8_t FONT_SIZE = 32;

        foundation::RenderShaderPtr _shader;
    };

    using fontatlas_provider_atlas_test = fontatlas_provider_atlas_test_base<0>;
    using fontatlas_provider_blur_atlas_test = fontatlas_provider_atlas_test_base<2>;
}

namespace test {
    class fontatlas_provider_blur_levels_atlas_test : public fontatlas_provider_atlas_test_base<1, 3> {
    public:
        static auto make() -> std::unique_ptr<ScreenshotTestInterface> {
            return std::make_unique<fontatlas_provider_blur_levels_atlas_test>();
        }
        bool testResult(const API &api, std::size_t outOfThresholdPixelCount) override {
            const auto overlaps = [](const resource::FontCharInfo &a, const resource::FontCharInfo &b) {
                return a.txLT.x < b.txRB.x && b.txLT.x < a.txRB.x && a.txLT.y < b.txRB.y && b.txLT.y < a.txRB.y;
            };
            const std::size_t length = std::strlen(TEXT);
            foundation::RenderTexturePtr textures[5];
            std::vector<resource::FontCharInfo> chars[5];
            std::vector<resource::FontCharInfo> all;

            api.platform->setSuppressOutput(true, true);
            for (std::uint8_t b = 0; b < 5; b++) {
                textures[b] = api.fontAtlasProvider->getTextFontAtlas(TEXT, FONT_SIZE, b, chars[b]);
            }
            api.platform->setSuppressOutput(false, false);

            EXPECT_NOT_EQ(textures[0], nullptr);
            EXPECT_EQ(textures[1], textures[0]);
            EXPECT_EQ(textures[3], textures[0]);
            EXPECT_EQ(textures[4], nullptr);
            EXPECT_EQ(chars[0].size(), length);
            EXPECT_EQ(chars[1].size(), length);
            EXPECT_EQ(chars[3].size(), length);

            for (std::uint8_t b : { 0, 1, 3 }) {
                for (std::size_t i = 0; i < length; i++) {
                    const resource::FontCharInfo &base = chars[0][i];
                    const resource::FontCharInfo &ch = chars[b][i];
                    EXPECT_EQ_F(ch.pxSize.x, base.pxSize.x + 2.0f * b);
                    EXPECT_EQ_F(ch.pxSize.y, base.pxSize.y + 2.0f * b);
                    EXPECT_EQ_F(ch.voffset, base.voffset - b);
                    EXPECT_EQ_F(ch.advance, base.advance);
                    EXPECT_EQ_F(ch.lsb, base.lsb);
                    EXPECT_EQ_F(ch.txRB.x - ch.txLT.x, ch.pxSize.x / 512.0f);
                    EXPECT_EQ_F(ch.txRB.y - ch.txLT.y, ch.pxSize.y / 512.0f);
                    for (const resource::FontCharInfo &other : all) {
                        EXPECT_FALSE(overlaps(ch, other));
                    }
                    all.push_back(ch);
                }
            }

            api.platform->setSuppressOutput(true, true);
            const resource::FontAtlasProviderPtr fresh = resource::FontAtlasProvider::instance(api.platform, api.rendering);
            std::vector<resource::FontCharInfo> out;
            const math::vector2f freshWidth = fresh->getTextWidth(TEXT, FONT_SIZE);
            const foundation::RenderTexturePtr freshTexture = fresh->getTextFontAtlas(TEXT, FONT_SIZE, 0, out);
            api.platform->setSuppressOutput(false, false);
            EXPECT_TRUE(freshWidth == math::vector2f(0.0f, 0.0f));
            EXPECT_EQ(freshTexture, nullptr);
            return fontatlas_provider_atlas_test_base::testResult(api, outOfThresholdPixelCount);
        }
    };
}

namespace test {
    class fontatlas_provider_sizes_and_glyphs_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_sizes_and_glyphs_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            const resource::FontAtlasProviderPtr &fonts = api.fontAtlasProvider;

            fonts->prepareFontAtlas("AB", SMALL, 0, [this, fonts, platform = api.platform]() {
                _order.push_back(0);
                platform->setSuppressOutput(true, true);
                _abSmallTexture = fonts->getTextFontAtlas("AB", SMALL, 0, _abSmall);
                _cdNotPrepared = fonts->getTextFontAtlas("CD", SMALL, 0, _unused);
            });
            fonts->prepareFontAtlas("AB", LARGE, 0, [this, fonts]() {
                _order.push_back(1);
                _abLargeTexture = fonts->getTextFontAtlas("AB", LARGE, 0, _abLarge);
            });
            fonts->prepareFontAtlas(CYRILLIC, SMALL, 0, [this, fonts]() {
                _order.push_back(2);
                fonts->getTextFontAtlas(CYRILLIC, SMALL, 0, _cyrillic);
            });
            fonts->prepareFontAtlas(" ", SMALL, 0, [this, fonts]() {
                _order.push_back(3);
                fonts->getTextFontAtlas(" ", SMALL, 0, _space);
                fonts->prepareFontAtlas("CD", SMALL, 0, [this, fonts]() {
                    _order.push_back(4);
                    _cdTexture = fonts->getTextFontAtlas("CD", SMALL, 0, _cd);
                    _abAfterCdTexture = fonts->getTextFontAtlas("AB", SMALL, 0, _abAfterCd);
                });
            });
        }
        bool testResult(const API &api) override {
            const auto overlaps = [](const resource::FontCharInfo &a, const resource::FontCharInfo &b) {
                return a.txLT.x < b.txRB.x && b.txLT.x < a.txRB.x && a.txLT.y < b.txRB.y && b.txLT.y < a.txRB.y;
            };
            std::vector<resource::FontCharInfo> out;

            EXPECT_TRUE(_order == std::vector<int>({ 0, 1, 2, 3, 4 }));
            EXPECT_EQ(_cdNotPrepared, nullptr);
            EXPECT_EQ(_abSmall.size(), 2);
            EXPECT_EQ(_abLarge.size(), 2);
            EXPECT_NOT_EQ(_abSmallTexture, nullptr);
            EXPECT_NOT_EQ(_abLargeTexture, nullptr);
            EXPECT_NOT_EQ(_abSmallTexture, _abLargeTexture);
            EXPECT_LT(_abSmall[0].pxSize.y, _abLarge[0].pxSize.y);
            EXPECT_LT(_abSmall[0].advance, _abLarge[0].advance);
            EXPECT_LT(_abSmall[1].advance, _abLarge[1].advance);

            EXPECT_NOT_EQ(_cdTexture, nullptr);
            EXPECT_EQ(_cdTexture, _abAfterCdTexture);
            EXPECT_EQ(_cd.size(), 2);
            EXPECT_EQ(_abAfterCd.size(), 2);
            EXPECT_TRUE(_abAfterCd[0].txLT == _abSmall[0].txLT);
            EXPECT_TRUE(_abAfterCd[0].txRB == _abSmall[0].txRB);
            EXPECT_TRUE(_abAfterCd[1].txLT == _abSmall[1].txLT);
            EXPECT_TRUE(_abAfterCd[1].txRB == _abSmall[1].txRB);
            EXPECT_FALSE(overlaps(_cd[0], _abSmall[0]));
            EXPECT_FALSE(overlaps(_cd[0], _abSmall[1]));
            EXPECT_FALSE(overlaps(_cd[1], _abSmall[0]));
            EXPECT_FALSE(overlaps(_cd[1], _abSmall[1]));

            EXPECT_EQ(_cyrillic.size(), 2);
            EXPECT_EQ(_cyrillic[0].u16ch, 0x416);
            EXPECT_EQ(_cyrillic[1].u16ch, 0x44F);

            EXPECT_EQ(_space.size(), 1);
            EXPECT_TRUE(_space[0].pxSize == math::vector2f(0.0f, 0.0f));
            EXPECT_LT(0.0f, _space[0].advance);

            api.platform->setSuppressOutput(true, true);
            EXPECT_EQ(api.fontAtlasProvider->getTextFontAtlas("Z", SMALL, 0, out), nullptr);
            EXPECT_EQ(api.fontAtlasProvider->getTextFontAtlas("AB", SMALL - 1, 0, out), nullptr);

            const math::vector2f width = api.fontAtlasProvider->getTextWidth("AB", SMALL);
            EXPECT_EQ_F(width.x, _abSmall[0].advance + _abSmall[1].advance);
            EXPECT_EQ_F(width.y, SMALL);
            return true;
        }

    private:
        static constexpr const char *CYRILLIC = "\xD0\x96\xD1\x8F";
        static constexpr std::uint8_t SMALL = 14;
        static constexpr std::uint8_t LARGE = 28;

        std::vector<int> _order;
        foundation::RenderTexturePtr _abSmallTexture, _abLargeTexture, _cdNotPrepared, _cdTexture, _abAfterCdTexture;
        std::vector<resource::FontCharInfo> _abSmall, _abLarge, _cyrillic, _space, _cd, _abAfterCd, _unused;
    };
}

namespace test {
    class fontatlas_provider_atlas_rows_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_atlas_rows_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            api.fontAtlasProvider->prepareFontAtlas(TEXT, FONT_SIZE, 0, [this, fonts = api.fontAtlasProvider]() {
                _texture = fonts->getTextFontAtlas(TEXT, FONT_SIZE, 0, _chars);
                for (char ch : std::string(TEXT)) {
                    std::vector<resource::FontCharInfo> single;
                    _sameTexture = _sameTexture && fonts->getTextFontAtlas(std::string(1, ch).c_str(), FONT_SIZE, 0, single) == _texture;
                }
            });
        }
        bool testResult(const API &api) override {
            const auto overlaps = [](const resource::FontCharInfo &a, const resource::FontCharInfo &b) {
                return a.txLT.x < b.txRB.x && b.txLT.x < a.txRB.x && a.txLT.y < b.txRB.y && b.txLT.y < a.txRB.y;
            };
            std::set<float> rows;

            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_TRUE(_sameTexture);
            EXPECT_EQ(_chars.size(), 62);

            for (std::size_t i = 0; i < _chars.size(); i++) {
                const resource::FontCharInfo &ch = _chars[i];
                EXPECT_LT(0.0f, ch.pxSize.x);
                EXPECT_LT(0.0f, ch.pxSize.y);
                EXPECT_FALSE(ch.txLT.x < 0.0f || ch.txLT.y < 0.0f);
                EXPECT_FALSE(ch.txRB.x > 1.0f || ch.txRB.y > 1.0f);
                EXPECT_EQ_F(ch.txRB.x - ch.txLT.x, ch.pxSize.x / 512.0f);
                EXPECT_EQ_F(ch.txRB.y - ch.txLT.y, ch.pxSize.y / 512.0f);
                for (std::size_t c = i + 1; c < _chars.size(); c++) {
                    EXPECT_FALSE(overlaps(ch, _chars[c]));
                }
                rows.emplace(ch.txLT.y * 512.0f - ch.voffset);
            }

            const std::vector<float> rowY(rows.begin(), rows.end());
            EXPECT_LT(2u, rowY.size());
            EXPECT_LT(float(FONT_SIZE) * 0.5f, rowY[1] - rowY[0]);
            EXPECT_LT(rowY[1] - rowY[0], float(FONT_SIZE) * 2.0f);
            for (std::size_t i = 2; i < rowY.size(); i++) {
                EXPECT_EQ_F(rowY[i] - rowY[i - 1], rowY[1] - rowY[0]);
            }
            return true;
        }

    private:
        static constexpr const char *TEXT = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
        static constexpr std::uint8_t FONT_SIZE = 64;

        foundation::RenderTexturePtr _texture;
        std::vector<resource::FontCharInfo> _chars;
        bool _sameTexture = true;
    };
}

namespace test {
    class fontatlas_provider_atlas_overflow_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_atlas_overflow_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, true);
            api.fontAtlasProvider->prepareFontAtlas(TEXT, FONT_SIZE, 0, [this, fonts = api.fontAtlasProvider, platform = api.platform]() {
                platform->setSuppressOutput(true, true);
                _completed = true;
                _fullTexture = fonts->getTextFontAtlas(TEXT, FONT_SIZE, 0, _unused);
                for (char ch : std::string(TEXT)) {
                    std::vector<resource::FontCharInfo> single;
                    if (fonts->getTextFontAtlas(std::string(1, ch).c_str(), FONT_SIZE, 0, single) != nullptr) {
                        _placed.push_back(single[0]);
                    }
                }
            });
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_completed);
            EXPECT_EQ(_fullTexture, nullptr);
            EXPECT_LT(0u, _placed.size());
            EXPECT_LT(_placed.size(), std::string(TEXT).size());
            EXPECT_EQ(_placed[0].u16ch, std::uint32_t('A'));
            for (const resource::FontCharInfo &ch : _placed) {
                EXPECT_FALSE(ch.txRB.x > 1.0f);
                EXPECT_FALSE(ch.txRB.y > 1.0f);
            }
            return true;
        }

    private:
        static constexpr const char *TEXT = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        static constexpr std::uint8_t FONT_SIZE = 250;

        bool _completed = false;
        foundation::RenderTexturePtr _fullTexture;
        std::vector<resource::FontCharInfo> _placed, _unused;
    };
}

namespace test {
    class fontatlas_provider_utf8_multibyte_and_repeats_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_utf8_multibyte_and_repeats_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            const resource::FontAtlasProviderPtr &fonts = api.fontAtlasProvider;

            fonts->prepareFontAtlas(TEXT, FONT_SIZE, 0, [this, fonts]() {
                _texture = fonts->getTextFontAtlas(TEXT, FONT_SIZE, 0, _chars);
                bool completed = false;
                fonts->prepareFontAtlas(TEXT, FONT_SIZE, 0, [&completed]() {
                    completed = true;
                });
                _syncCompleted = completed;
                _secondTexture = fonts->getTextFontAtlas(TEXT, FONT_SIZE, 0, _unused);
                fonts->prepareFontAtlas(MISSING, FONT_SIZE, 0, [this, fonts]() {
                    fonts->getTextFontAtlas(MISSING, FONT_SIZE, 0, _missing);
                });
            });
        }
        bool testResult(const API &api) override {
            const auto same = [](const resource::FontCharInfo &a, const resource::FontCharInfo &b) {
                return a.txLT == b.txLT && a.txRB == b.txRB && a.pxSize == b.pxSize && a.advance == b.advance;
            };

            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_chars.size(), 6);
            EXPECT_EQ(_chars[0].u16ch, std::uint32_t('A'));
            EXPECT_EQ(_chars[1].u16ch, 0x20AC);
            EXPECT_EQ(_chars[2].u16ch, std::uint32_t('B'));
            EXPECT_EQ(_chars[3].u16ch, 0x25A1);
            EXPECT_EQ(_chars[4].u16ch, std::uint32_t('A'));
            EXPECT_EQ(_chars[5].u16ch, std::uint32_t('A'));
            EXPECT_TRUE(same(_chars[0], _chars[4]));
            EXPECT_TRUE(same(_chars[0], _chars[5]));

            float advances = 0.0f;
            for (const resource::FontCharInfo &ch : _chars) {
                advances += ch.advance;
            }
            EXPECT_EQ_F(api.fontAtlasProvider->getTextWidth(TEXT, FONT_SIZE).x, advances);

            EXPECT_EQ(_missing.size(), 1);
            EXPECT_EQ(_missing[0].u16ch, 0xE000);
            EXPECT_TRUE(_missing[0].pxSize == math::vector2f(0.0f, 0.0f));
            EXPECT_EQ_F(_missing[0].advance, 0.0f);
            EXPECT_EQ_F(api.fontAtlasProvider->getTextWidth(MISSING, FONT_SIZE).x, 0.0f);

            EXPECT_TRUE(_syncCompleted);
            EXPECT_EQ(_secondTexture, _texture);
            return true;
        }

    private:
        static constexpr const char *TEXT = "A\xE2\x82\xAC" "B\xF0\x9F\x98\x80" "AA";
        static constexpr const char *MISSING = "\xEE\x80\x80";
        static constexpr std::uint8_t FONT_SIZE = 20;

        bool _syncCompleted = false;
        foundation::RenderTexturePtr _texture, _secondTexture;
        std::vector<resource::FontCharInfo> _chars, _missing, _unused;
    };
}

namespace test {
    class fontatlas_provider_glyph_vertical_metrics_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_glyph_vertical_metrics_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            api.fontAtlasProvider->prepareFontAtlas(TEXT, FONT_SIZE, 0, [this, fonts = api.fontAtlasProvider]() {
                fonts->getTextFontAtlas(TEXT, FONT_SIZE, 0, _chars);
            });
        }
        bool testResult(const API &api) override {
            EXPECT_EQ(_chars.size(), 9);
            const resource::FontCharInfo &H = _chars[0], &x = _chars[1], &A = _chars[2], &n = _chars[3];
            const resource::FontCharInfo &g = _chars[4], &p = _chars[5], &y = _chars[6], &dash = _chars[7], &dot = _chars[8];
            const auto bottom = [](const resource::FontCharInfo &ch) {
                return ch.voffset + ch.pxSize.y;
            };

            EXPECT_LT(std::abs(bottom(x) - bottom(H)), 1.01f);
            EXPECT_LT(std::abs(bottom(A) - bottom(H)), 1.01f);
            EXPECT_LT(std::abs(bottom(n) - bottom(H)), 1.01f);
            EXPECT_LT(std::abs(bottom(dot) - bottom(H)), 1.01f);
            EXPECT_LT(bottom(H) + 1.0f, bottom(g));
            EXPECT_LT(bottom(H) + 1.0f, bottom(p));
            EXPECT_LT(bottom(H) + 1.0f, bottom(y));

            EXPECT_LT(H.voffset, x.voffset);
            EXPECT_LT(H.voffset, n.voffset);
            EXPECT_LT(x.voffset, dash.voffset);
            EXPECT_LT(bottom(dash), bottom(H));
            EXPECT_LT(dash.pxSize.y, H.pxSize.y * 0.25f);
            EXPECT_LT(dash.pxSize.y, dash.pxSize.x);
            EXPECT_LT(dot.pxSize.x, x.pxSize.x);
            EXPECT_LT(dot.pxSize.y, x.pxSize.y);
            EXPECT_LT(dot.advance, H.advance);

            for (const resource::FontCharInfo &ch : _chars) {
                EXPECT_FALSE(ch.lsb + ch.pxSize.x > ch.advance + 1.0f);
            }
            return true;
        }

    private:
        static constexpr const char *TEXT = "HxAngpy-.";
        static constexpr std::uint8_t FONT_SIZE = 40;

        std::vector<resource::FontCharInfo> _chars;
    };
}

namespace test {
    class fontatlas_provider_atlas_texture_content_test : public PixelTestInterface {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<fontatlas_provider_atlas_texture_content_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            // Top-left REGION x REGION texels of a texture drawn 1:1 into the frame's top row of regions
            //
            const char *shaderSrc = R"(
                fixed {
                    quad[4] : float2 = [0.0, 0.0][1.0, 0.0][0.0, 1.0][1.0, 1.0]
                }
                const {
                    offset : float4
                }
                inout {
                    uv : float2
                }
                vssrc {
                    output_position = float4(0.5 * fixed_quad[repeat_ID].x + const_offset.x - 1.0, 1.0 - 0.5 * fixed_quad[repeat_ID].y, 0.5, 1.0);
                    output_uv = 0.25 * fixed_quad[repeat_ID];
                }
                fssrc {
                    float r = _tex2d(0, input_uv).r;
                    output_color[0] = float4(r, r, r, 1.0);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });

            const resource::FontAtlasProviderPtr &fonts = api.fontAtlasProvider;
            fonts->prepareFontAtlas("AB", SMALL, 0, [this, fonts]() {
                _textures[0] = fonts->getTextFontAtlas("AB", SMALL, 0, _unused);
                fonts->prepareFontAtlas("CD", SMALL, 0, [this, fonts]() {
                    _textures[1] = fonts->getTextFontAtlas("ABCD", SMALL, 0, _small);
                    fonts->prepareFontAtlas("A", LARGE, 0, [this, fonts]() {
                        _textures[2] = fonts->getTextFontAtlas("A", LARGE, 0, _large);
                    });
                });
            });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                for (int i = 0; i < 3; i++) {
                    const math::vector4f offset = { 0.5f * float(i), 0.0f, 0.0f, 0.0f };
                    rendering.applyShaderConstants(&offset);
                    rendering.applyTextures({ { _textures[i], foundation::SamplerType::NEAREST } });
                    rendering.draw(1);
                }
            });
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const auto inside = [](const resource::FontCharInfo &ch, int x, int y) {
                return x >= int(ch.txLT.x * 512.0f) && x < int(ch.txRB.x * 512.0f) && y >= int(ch.txLT.y * 512.0f) && y < int(ch.txRB.y * 512.0f);
            };
            const auto insideSmall = [&](int x, int y) {
                return inside(_small[0], x, y) || inside(_small[1], x, y) || inside(_small[2], x, y) || inside(_small[3], x, y);
            };
            const auto maxTexel = [frame](int region, auto &&where) {
                std::uint8_t result = 0;
                for (int y = 0; y < REGION; y++) {
                    for (int x = 0; x < REGION; x++) {
                        if (where(x, y)) {
                            result = std::max(result, frame[(y * foundation::TESTING_RENDER_WIDTH + region * REGION + x) * 4]);
                        }
                    }
                }
                return result;
            };
            const auto glyph = [&](const resource::FontCharInfo &ch) {
                return [&inside, &ch](int x, int y) { return inside(ch, x, y); };
            };
            const auto margin = [](int x, int y) { return x < 10 || y < 10; };

            EXPECT_NOT_EQ(_shader, nullptr);
            EXPECT_NOT_EQ(_textures[0], nullptr);
            EXPECT_NOT_EQ(_textures[1], nullptr);
            EXPECT_NOT_EQ(_textures[2], nullptr);
            EXPECT_NOT_EQ(_textures[0], _textures[1]);
            EXPECT_NOT_EQ(_textures[1], _textures[2]);
            EXPECT_EQ(_small.size(), 4);
            EXPECT_EQ(_large.size(), 1);
            EXPECT_LT(_small[0].pxSize.x, _large[0].pxSize.x);
            EXPECT_LT(_small[0].pxSize.y, _large[0].pxSize.y);
            EXPECT_FALSE(_large[0].txRB.x * 512.0f > REGION || _large[0].txRB.y * 512.0f > REGION);

            for (const resource::FontCharInfo &ch : _small) {
                EXPECT_LT(0, maxTexel(1, glyph(ch)));
            }
            EXPECT_LT(0, maxTexel(0, glyph(_small[0])));
            EXPECT_LT(0, maxTexel(0, glyph(_small[1])));
            EXPECT_EQ(maxTexel(0, glyph(_small[2])), 0);
            EXPECT_EQ(maxTexel(0, glyph(_small[3])), 0);

            EXPECT_EQ(maxTexel(0, margin), 0);
            EXPECT_EQ(maxTexel(1, margin), 0);
            for (std::size_t i = 0; i < 3; i++) {
                const int gapX = int(_small[i].txRB.x * 512.0f);
                EXPECT_EQ(gapX + 1, int(_small[i + 1].txLT.x * 512.0f));
                EXPECT_EQ(maxTexel(0, [gapX](int x, int y) { return x == gapX; }), 0);
                EXPECT_EQ(maxTexel(1, [gapX](int x, int y) { return x == gapX; }), 0);
            }

            EXPECT_LT(0, maxTexel(2, glyph(_large[0])));
            EXPECT_EQ(maxTexel(1, [&](int x, int y) { return inside(_large[0], x, y) && !insideSmall(x, y); }), 0);
            return true;
        }

    private:
        static constexpr int REGION = 128;
        static constexpr std::uint8_t SMALL = 21;
        static constexpr std::uint8_t LARGE = 43;

        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _textures[3];
        std::vector<resource::FontCharInfo> _small, _large, _unused;
    };
}

namespace test {
    class fontatlas_provider_multiple_size_atlases_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_multiple_size_atlases_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _prepareHello(api.fontAtlasProvider, 0);
        }
        bool testResult(const API &api) override {
            const auto overlaps = [](const resource::FontCharInfo &a, const resource::FontCharInfo &b) {
                return a.txLT.x < b.txRB.x && b.txLT.x < a.txRB.x && a.txLT.y < b.txRB.y && b.txLT.y < a.txRB.y;
            };

            for (std::size_t i = 0; i < COUNT; i++) {
                const math::vector2f width = api.fontAtlasProvider->getTextWidth("Hello", SIZES[i]);
                float advances = 0.0f;
                for (const resource::FontCharInfo &ch : _hello[i]) {
                    advances += ch.advance;
                }
                EXPECT_NOT_EQ(_textures[i], nullptr);
                EXPECT_EQ(_hello[i].size(), 5);
                EXPECT_EQ_F(width.x, advances);
                EXPECT_EQ_F(width.y, float(SIZES[i]));
                for (std::size_t c = 0; c < i; c++) {
                    EXPECT_NOT_EQ(_textures[i], _textures[c]);
                    EXPECT_LT(api.fontAtlasProvider->getTextWidth("Hello", SIZES[c]).x, width.x);
                }
                if (i != 1) {
                    EXPECT_EQ(_afterWorld[i], _textures[i]);
                }
            }

            EXPECT_NOT_EQ(_afterWorld[1], nullptr);
            EXPECT_NOT_EQ(_afterWorld[1], _textures[1]);
            EXPECT_EQ(_worldTexture, _afterWorld[1]);
            EXPECT_EQ(_world.size(), 5);
            EXPECT_EQ(_helloAfterWorld.size(), 5);
            for (std::size_t i = 0; i < 5; i++) {
                EXPECT_TRUE(_helloAfterWorld[i].txLT == _hello[1][i].txLT);
                EXPECT_TRUE(_helloAfterWorld[i].txRB == _hello[1][i].txRB);
            }
            for (std::size_t w : { 0, 2, 4 }) {
                for (const resource::FontCharInfo &ch : _hello[1]) {
                    EXPECT_FALSE(overlaps(_world[w], ch));
                }
            }

            EXPECT_NOT_EQ(_blurTexture, nullptr);
            EXPECT_EQ(_blurTexture, _size36Texture);
            return true;
        }

    private:
        static constexpr std::size_t COUNT = 5;
        static constexpr std::uint8_t SIZES[COUNT] = { 12, 18, 26, 36, 48 };

        void _prepareHello(const resource::FontAtlasProviderPtr &fonts, std::size_t index) {
            if (index == COUNT) {
                return _prepareWorld(fonts);
            }
            fonts->prepareFontAtlas("Hello", SIZES[index], 0, [this, fonts, index]() {
                _textures[index] = fonts->getTextFontAtlas("Hello", SIZES[index], 0, _hello[index]);
                _prepareHello(fonts, index + 1);
            });
        }
        void _prepareWorld(const resource::FontAtlasProviderPtr &fonts) {
            fonts->prepareFontAtlas("World", SIZES[1], 0, [this, fonts]() {
                std::vector<resource::FontCharInfo> out;
                _worldTexture = fonts->getTextFontAtlas("World", SIZES[1], 0, _world);
                fonts->getTextFontAtlas("Hello", SIZES[1], 0, _helloAfterWorld);
                for (std::size_t i = 0; i < COUNT; i++) {
                    _afterWorld[i] = fonts->getTextFontAtlas("Hello", SIZES[i], 0, out);
                }
                fonts->prepareFontAtlas("Hello", SIZES[3], 2, [this, fonts]() {
                    std::vector<resource::FontCharInfo> out;
                    _blurTexture = fonts->getTextFontAtlas("Hello", SIZES[3], 2, out);
                    _size36Texture = fonts->getTextFontAtlas("Hello", SIZES[3], 0, out);
                });
            });
        }

        foundation::RenderTexturePtr _textures[COUNT], _afterWorld[COUNT];
        foundation::RenderTexturePtr _worldTexture, _blurTexture, _size36Texture;
        std::vector<resource::FontCharInfo> _hello[COUNT], _world, _helloAfterWorld;
    };
}

namespace test {
    class fontatlas_provider_instances_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_instances_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _platform = api.platform;
            _second = resource::FontAtlasProvider::instance(api.platform, api.rendering);
            _second->prepareFontAtlas("Hello", FONT_SIZE, 0, [this]() {
                _secondCompleted = true;
                _secondTexture = _second->getTextFontAtlas("Hello", FONT_SIZE, 0, _secondChars);
            });

            resource::FontAtlasProviderPtr third = resource::FontAtlasProvider::instance(api.platform, api.rendering);
            third->prepareFontAtlas("Hello", FONT_SIZE, 0, [this]() {
                _thirdCompleted = true;
            });
            api.fontAtlasProvider->prepareFontAtlas("Hello", FONT_SIZE, 0, [this, fonts = api.fontAtlasProvider]() {
                _firstTexture = fonts->getTextFontAtlas("Hello", FONT_SIZE, 0, _firstChars);
            });
            _pump();
        }
        bool testResult(const API &api) override {
            EXPECT_FALSE(_thirdCompleted);
            EXPECT_NOT_EQ(_secondTexture, nullptr);
            EXPECT_NOT_EQ(_firstTexture, nullptr);
            EXPECT_NOT_EQ(_secondTexture, _firstTexture);
            EXPECT_EQ(_secondChars.size(), 5);
            EXPECT_EQ(_firstChars.size(), 5);
            for (std::size_t i = 0; i < _firstChars.size(); i++) {
                EXPECT_TRUE(_secondChars[i].pxSize == _firstChars[i].pxSize);
                EXPECT_EQ_F(_secondChars[i].advance, _firstChars[i].advance);
                EXPECT_EQ_F(_secondChars[i].voffset, _firstChars[i].voffset);
            }
            return true;
        }

    private:
        static constexpr std::uint8_t FONT_SIZE = 18;
        struct Empty {};

        void _pump() {
            _second->update(0.0f);
            if (_secondCompleted == false) {
                _platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<Empty>>([](Empty &) {}, [this](Empty &) {
                    _pump();
                }));
            }
        }

        foundation::PlatformInterfacePtr _platform;
        resource::FontAtlasProviderPtr _second;
        foundation::RenderTexturePtr _firstTexture, _secondTexture;
        std::vector<resource::FontCharInfo> _firstChars, _secondChars;
        bool _secondCompleted = false;
        bool _thirdCompleted = false;
    };
}

namespace test {
    class fontatlas_provider_empty_and_blank_text_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_empty_and_blank_text_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _platform = api.platform;
            _fonts = resource::FontAtlasProvider::instance(api.platform, api.rendering);
            _fonts->prepareFontAtlas("", SIZE, 0, [this]() {
                _emptyWidth = _fonts->getTextWidth("", SIZE);
                bool completed = false;
                _fonts->prepareFontAtlas("", NO_ATLAS_SIZE, 0, [&completed]() {
                    completed = true;
                });
                _noAtlasSyncCompleted = completed;
                _fonts->prepareFontAtlas(TEXT, SIZE, 2, [this]() {
                    _platform->setSuppressOutput(true, true);
                    _noAtlasTexture = _fonts->getTextFontAtlas("", NO_ATLAS_SIZE, 0, _unused);
                    _emptyInfo.resize(1);
                    _emptyTexture = _fonts->getTextFontAtlas("", SIZE, 0, _emptyInfo);
                    _aTexture = _fonts->getTextFontAtlas("A", SIZE, 0, _a);
                    _fonts->getTextFontAtlas("A", SIZE, 2, _aBlurred);
                    _fonts->getTextFontAtlas(" ", SIZE, 0, _space);
                    _fonts->getTextFontAtlas(" ", SIZE, 2, _spaceBlurred);
                    _fonts->getTextFontAtlas(PRIVATE, SIZE, 2, _private);
                    _replaced = { _space[0], _space[0] };
                    _replacedTexture = _fonts->getTextFontAtlas("A", SIZE, 0, _replaced);
                    _untouched = _space;
                    _untouchedTexture = _fonts->getTextFontAtlas("Z", SIZE, 0, _untouched);
                    _done = true;
                });
            });
            _pump();
        }
        bool testResult(const API &api) override {
            const auto overlaps = [](const resource::FontCharInfo &a, const resource::FontCharInfo &b) {
                return a.txLT.x < b.txRB.x && b.txLT.x < a.txRB.x && a.txLT.y < b.txRB.y && b.txLT.y < a.txRB.y;
            };

            EXPECT_TRUE(_done);
            EXPECT_TRUE(_emptyWidth == math::vector2f(0.0f, float(SIZE)));
            EXPECT_TRUE(_noAtlasSyncCompleted);
            EXPECT_EQ(_noAtlasTexture, nullptr);
            EXPECT_NOT_EQ(_aTexture, nullptr);
            EXPECT_EQ(_emptyTexture, _aTexture);
            EXPECT_TRUE(_emptyInfo.empty());

            EXPECT_EQ(_a.size(), 1);
            EXPECT_EQ(_aBlurred.size(), 1);
            EXPECT_EQ(_space.size(), 1);
            EXPECT_EQ(_spaceBlurred.size(), 1);
            EXPECT_TRUE(_space[0].pxSize == math::vector2f(0.0f, 0.0f));
            EXPECT_TRUE(_spaceBlurred[0].pxSize == math::vector2f(4.0f, 4.0f));
            EXPECT_EQ_F(_spaceBlurred[0].voffset, _space[0].voffset - 2.0f);
            EXPECT_EQ_F(_spaceBlurred[0].advance, _space[0].advance);
            EXPECT_FALSE(overlaps(_spaceBlurred[0], _a[0]));
            EXPECT_FALSE(overlaps(_spaceBlurred[0], _aBlurred[0]));

            EXPECT_EQ(_private.size(), 1);
            EXPECT_TRUE(_private[0].pxSize == math::vector2f(0.0f, 0.0f));
            EXPECT_EQ_F(_private[0].advance, 0.0f);

            EXPECT_EQ(_replacedTexture, _aTexture);
            EXPECT_EQ(_replaced.size(), 1);
            EXPECT_EQ(_replaced[0].u16ch, std::uint32_t('A'));
            EXPECT_EQ(_untouchedTexture, nullptr);
            EXPECT_EQ(_untouched.size(), 1);
            EXPECT_EQ(_untouched[0].u16ch, std::uint32_t(' '));
            return true;
        }

    private:
        static constexpr const char *TEXT = " A\xEE\x80\x80";
        static constexpr const char *PRIVATE = "\xEE\x80\x80";
        static constexpr std::uint8_t SIZE = 16;
        static constexpr std::uint8_t NO_ATLAS_SIZE = 30;
        struct Empty {};

        void _pump() {
            _fonts->update(0.0f);
            if (_done == false) {
                _platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<Empty>>([](Empty &) {}, [this](Empty &) {
                    _pump();
                }));
            }
        }

        foundation::PlatformInterfacePtr _platform;
        resource::FontAtlasProviderPtr _fonts;
        foundation::RenderTexturePtr _noAtlasTexture, _emptyTexture, _aTexture, _replacedTexture, _untouchedTexture;
        std::vector<resource::FontCharInfo> _emptyInfo, _a, _aBlurred, _space, _spaceBlurred, _private, _replaced, _untouched, _unused;
        math::vector2f _emptyWidth;
        bool _noAtlasSyncCompleted = false;
        bool _done = false;
    };
}

namespace test {
    class fontatlas_provider_queued_requests_while_rasterizing_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_queued_requests_while_rasterizing_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            const resource::FontAtlasProviderPtr &fonts = api.fontAtlasProvider;
            fonts->prepareFontAtlas("AB", SIZE, 0, [this, fonts]() {
                _prepare(fonts, 0, "CD", SIZE, 0);
                _prepare(fonts, 1, "EF", SIZE, 0);
                _prepare(fonts, 2, "CD", SIZE, 0);
                _prepare(fonts, 3, "GH", LARGE, 0);
                _prepare(fonts, 4, "EF", SIZE, 2);
            });
        }
        bool testResult(const API &api) override {
            const auto overlaps = [](const resource::FontCharInfo &a, const resource::FontCharInfo &b) {
                return a.txLT.x < b.txRB.x && b.txLT.x < a.txRB.x && a.txLT.y < b.txRB.y && b.txLT.y < a.txRB.y;
            };
            const resource::FontAtlasProviderPtr &fonts = api.fontAtlasProvider;
            std::vector<resource::FontCharInfo> cdef, gh, efBlurred, xy;

            EXPECT_TRUE(_order == std::vector<int>({ 0, 1, 2, 3, 4 }));
            EXPECT_NOT_EQ(_textures[1], _textures[0]);
            EXPECT_EQ(_textures[2], _textures[1]);

            const foundation::RenderTexturePtr cdefTexture = fonts->getTextFontAtlas("CDEF", SIZE, 0, cdef);
            EXPECT_NOT_EQ(cdefTexture, nullptr);
            EXPECT_EQ(_textures[4], cdefTexture);
            EXPECT_EQ(cdef.size(), 4);
            for (std::size_t i = 0; i < 4; i++) {
                EXPECT_EQ(cdef[i].u16ch, std::uint32_t("CDEF"[i]));
                for (std::size_t c = i + 1; c < 4; c++) {
                    EXPECT_FALSE(overlaps(cdef[i], cdef[c]));
                }
            }

            const foundation::RenderTexturePtr ghTexture = fonts->getTextFontAtlas("GH", LARGE, 0, gh);
            EXPECT_NOT_EQ(ghTexture, nullptr);
            EXPECT_NOT_EQ(ghTexture, cdefTexture);
            EXPECT_EQ(gh.size(), 2);

            EXPECT_EQ(fonts->getTextFontAtlas("EF", SIZE, 2, efBlurred), cdefTexture);
            EXPECT_EQ(efBlurred.size(), 2);
            for (std::size_t i = 0; i < 2; i++) {
                EXPECT_TRUE(efBlurred[i].pxSize == cdef[i + 2].pxSize + math::vector2f(4.0f, 4.0f));
            }

            api.platform->setSuppressOutput(true, true);
            EXPECT_EQ(fonts->getTextFontAtlas("XY", SIZE, 0, xy), nullptr);
            return true;
        }

    private:
        static constexpr std::uint8_t SIZE = 16;
        static constexpr std::uint8_t LARGE = 30;

        void _prepare(const resource::FontAtlasProviderPtr &fonts, int index, const char *text, std::uint8_t size, std::uint8_t blur) {
            std::memcpy(_buffer, text, 3);
            fonts->prepareFontAtlas(_buffer, size, blur, [this, fonts, index, text, size, blur]() {
                std::vector<resource::FontCharInfo> out;
                _order.push_back(index);
                _textures[index] = fonts->getTextFontAtlas(text, size, blur, out);
            });
            std::memcpy(_buffer, "XY", 3);
        }

        char _buffer[3] = {};
        std::vector<int> _order;
        foundation::RenderTexturePtr _textures[5];
    };
}

namespace test {
    class fontatlas_provider_released_during_rasterization_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_released_during_rasterization_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _platform = api.platform;
            _second = resource::FontAtlasProvider::instance(api.platform, api.rendering);
            _second->prepareFontAtlas("AB", FONT_SIZE, 0, [this, fonts = api.fontAtlasProvider, rendering = api.rendering]() {
                _second->prepareFontAtlas(TEXT, FONT_SIZE, BLUR, [this]() {
                    _releasedCompleted = true;
                });
                _second->prepareFontAtlas("GH", FONT_SIZE, 0, [this]() {
                    _queuedCompleted = true;
                });
                _second = nullptr;
                fonts->prepareFontAtlas(TEXT, FONT_SIZE, BLUR, [this, fonts, rendering]() {
                    _texture = fonts->getTextFontAtlas(TEXT, FONT_SIZE, BLUR, _chars);
                    _fresh = resource::FontAtlasProvider::instance(_platform, rendering);
                    _fresh->prepareFontAtlas(TEXT, FONT_SIZE, BLUR, [this]() {
                        _freshTexture = _fresh->getTextFontAtlas(TEXT, FONT_SIZE, BLUR, _freshChars);
                        _done = true;
                    });
                });
            });
            _pump();
        }
        bool testResult(const API &api) override {
            const auto overlaps = [](const resource::FontCharInfo &a, const resource::FontCharInfo &b) {
                return a.txLT.x < b.txRB.x && b.txLT.x < a.txRB.x && a.txLT.y < b.txRB.y && b.txLT.y < a.txRB.y;
            };

            EXPECT_TRUE(_done);
            EXPECT_FALSE(_releasedCompleted);
            EXPECT_FALSE(_queuedCompleted);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_NOT_EQ(_freshTexture, nullptr);
            EXPECT_EQ(_chars.size(), 4);
            EXPECT_EQ(_freshChars.size(), 4);
            for (std::size_t i = 0; i < _chars.size(); i++) {
                for (std::size_t c = i + 1; c < _chars.size(); c++) {
                    EXPECT_FALSE(overlaps(_chars[i], _chars[c]));
                }
                EXPECT_TRUE(_freshChars[i].pxSize == _chars[i].pxSize);
                EXPECT_EQ_F(_freshChars[i].advance, _chars[i].advance);
                EXPECT_EQ_F(_freshChars[i].voffset, _chars[i].voffset);
            }
            return true;
        }

    private:
        static constexpr const char *TEXT = "CDEF";
        static constexpr std::uint8_t FONT_SIZE = 22;
        static constexpr std::uint8_t BLUR = 2;
        struct Empty {};

        void _pump() {
            if (_second) {
                _second->update(0.0f);
            }
            if (_fresh) {
                _fresh->update(0.0f);
            }
            if (_done == false) {
                _platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<Empty>>([](Empty &) {}, [this](Empty &) {
                    _pump();
                }));
            }
        }

        foundation::PlatformInterfacePtr _platform;
        resource::FontAtlasProviderPtr _second, _fresh;
        foundation::RenderTexturePtr _texture, _freshTexture;
        std::vector<resource::FontCharInfo> _chars, _freshChars;
        bool _releasedCompleted = false;
        bool _queuedCompleted = false;
        bool _done = false;
    };
}

namespace test {
    class fontatlas_provider_large_blur_rows_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_large_blur_rows_test>();
        }
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
            _platform = api.platform;
            _fonts = resource::FontAtlasProvider::instance(api.platform, api.rendering);
            _fonts->prepareFontAtlas(TEXT, FONT_SIZE, BLUR, [this]() {
                _completions++;
                _blurredTexture = _fonts->getTextFontAtlas(TEXT, FONT_SIZE, BLUR, _blurred);
                _texture = _fonts->getTextFontAtlas(TEXT, FONT_SIZE, 0, _chars);
                _fonts->prepareFontAtlas("0123", FONT_SIZE, 0, [this]() {
                    _syncCompleted = true;
                });
                _digitsTexture = _fonts->getTextFontAtlas("0123", FONT_SIZE, 0, _digits);
            });
            _pump();
        }
        bool testResult(const API &api) override {
            const auto overlaps = [](const resource::FontCharInfo &a, const resource::FontCharInfo &b) {
                return a.txLT.x < b.txRB.x && b.txLT.x < a.txRB.x && a.txLT.y < b.txRB.y && b.txLT.y < a.txRB.y;
            };
            std::vector<resource::FontCharInfo> all = _chars;
            std::set<float> rows;

            EXPECT_EQ(_completions, 1);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_blurredTexture, _texture);
            EXPECT_EQ(_chars.size(), 62);
            EXPECT_EQ(_blurred.size(), 62);
            all.insert(all.end(), _blurred.begin(), _blurred.end());

            for (std::size_t i = 0; i < _blurred.size(); i++) {
                const resource::FontCharInfo &ch = _blurred[i];
                EXPECT_EQ_F(ch.pxSize.x, _chars[i].pxSize.x + 2.0f * BLUR);
                EXPECT_EQ_F(ch.pxSize.y, _chars[i].pxSize.y + 2.0f * BLUR);
                EXPECT_EQ_F(ch.voffset, _chars[i].voffset - BLUR);
                EXPECT_EQ_F(ch.advance, _chars[i].advance);
                EXPECT_EQ_F(ch.lsb, _chars[i].lsb);
                EXPECT_FALSE(ch.txLT.x < 0.0f);
                EXPECT_FALSE(ch.txLT.y < 0.0f);
                EXPECT_FALSE(ch.txRB.x > 1.0f);
                EXPECT_FALSE(ch.txRB.y > 1.0f);
                rows.emplace(ch.txLT.y * 512.0f - ch.voffset);
            }
            EXPECT_LT(1u, rows.size());

            for (std::size_t i = 0; i < all.size(); i++) {
                for (std::size_t c = i + 1; c < all.size(); c++) {
                    EXPECT_FALSE(overlaps(all[i], all[c]));
                }
            }

            EXPECT_TRUE(_syncCompleted);
            EXPECT_EQ(_digitsTexture, _texture);
            EXPECT_EQ(_digits.size(), 4);
            for (std::size_t i = 0; i < 4; i++) {
                EXPECT_TRUE(_digits[i].txLT == _chars[52 + i].txLT);
                EXPECT_TRUE(_digits[i].txRB == _chars[52 + i].txRB);
            }
            return true;
        }

    private:
        static constexpr const char *TEXT = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
        static constexpr std::uint8_t FONT_SIZE = 32;
        static constexpr std::uint8_t BLUR = 12;
        struct Empty {};

        void _pump() {
            _fonts->update(0.0f);
            if (_completions == 0) {
                _platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<Empty>>([](Empty &) {}, [this](Empty &) {
                    _pump();
                }));
            }
        }

        foundation::PlatformInterfacePtr _platform;
        resource::FontAtlasProviderPtr _fonts;
        int _completions = 0;
        bool _syncCompleted = false;
        foundation::RenderTexturePtr _texture, _blurredTexture, _digitsTexture;
        std::vector<resource::FontCharInfo> _chars, _blurred, _digits;
    };
}

namespace test {
    class fontatlas_provider_glyph_texels_test_base : public PixelTestInterface {
    public:
        void init(const API &api) override {
            api.platform->setSuppressOutput(true, false);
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
                    float r = _tex2d(0, input_uv).r;
                    output_color[0] = float4(r, r, r, 1.0);
                }
            )";
            _shader = api.rendering->createShader(shaderSrc, foundation::InputLayout { .repeat = 4 });

            const resource::FontAtlasProviderPtr &fonts = api.fontAtlasProvider;
            fonts->prepareFontAtlas(_text, FONT_SIZE, 0, [this, fonts]() {
                fonts->prepareFontAtlas("O", FONT_SIZE, BLUR, [this, fonts]() {
                    fonts->getTextFontAtlas(_text, FONT_SIZE, 0, _chars);
                    _texture = fonts->getTextFontAtlas("O", FONT_SIZE, BLUR, _blurred);
                });
            });
        }
        void updateAndDraw(const API &api) override {
            api.rendering->forTarget(nullptr, nullptr, math::color{ 0.0f, 0.0f, 0.0f, 1.0f }, [&](foundation::RenderingInterface &rendering) {
                rendering.applyShader(_shader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::DISABLED, foundation::DepthBehavior::DISABLED);
                rendering.applyTextures({ { _texture, foundation::SamplerType::NEAREST } });
                rendering.draw(1);
            });
        }

    protected:
        static constexpr std::uint8_t FONT_SIZE = 48;
        static constexpr int BLUR = 3;

        struct Rect {
            int l, t, r, b;
            Rect(const resource::FontCharInfo &ch) : l(int(ch.txLT.x * 512.0f)), t(int(ch.txLT.y * 512.0f)), r(int(ch.txRB.x * 512.0f)), b(int(ch.txRB.y * 512.0f)) {}
        };

        static std::uint8_t texel(const std::uint8_t *frame, int x, int y) {
            return frame[(y * foundation::TESTING_RENDER_WIDTH + x) * 4];
        }
        static std::uint8_t maxIn(const std::uint8_t *frame, int l, int t, int r, int b) {
            std::uint8_t result = 0;
            for (int y = t; y < b; y++) {
                for (int x = l; x < r; x++) {
                    result = std::max(result, texel(frame, x, y));
                }
            }
            return result;
        }

        const char *_text = "OIl-";
        foundation::RenderShaderPtr _shader;
        foundation::RenderTexturePtr _texture;
        std::vector<resource::FontCharInfo> _chars, _blurred;
    };

    class fontatlas_provider_glyph_shapes_texels_test : public fontatlas_provider_glyph_texels_test_base {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<fontatlas_provider_glyph_shapes_texels_test>();
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            const auto litCount = [frame](int l, int t, int dx, int dy, int count) {
                int result = 0;
                for (int i = 0; i < count; i++) {
                    result += texel(frame, l + i * dx, t + i * dy) > 0 ? 1 : 0;
                }
                return result;
            };

            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_chars.size(), 4);
            for (const resource::FontCharInfo &ch : _chars) {
                const Rect rc(ch);
                EXPECT_EQ(maxIn(frame, rc.l - 1, rc.t - 1, rc.r + 1, rc.t), 0);
                EXPECT_EQ(maxIn(frame, rc.l - 1, rc.b, rc.r + 1, rc.b + 1), 0);
                EXPECT_EQ(maxIn(frame, rc.l - 1, rc.t, rc.l, rc.b), 0);
                EXPECT_EQ(maxIn(frame, rc.r, rc.t, rc.r + 1, rc.b), 0);
            }

            const Rect o(_chars[0]);
            const int ocx = (o.l + o.r) / 2, ocy = (o.t + o.b) / 2;
            EXPECT_EQ(maxIn(frame, ocx - 2, ocy - 2, ocx + 3, ocy + 3), 0);
            EXPECT_EQ(maxIn(frame, o.l, ocy, ocx - 2, ocy + 1), 255);
            EXPECT_EQ(maxIn(frame, ocx + 3, ocy, o.r, ocy + 1), 255);
            EXPECT_EQ(maxIn(frame, ocx, o.t, ocx + 1, ocy - 2), 255);
            EXPECT_EQ(maxIn(frame, ocx, ocy + 3, ocx + 1, o.b), 255);

            for (std::size_t i : { 1, 2 }) {
                const Rect stem(_chars[i]);
                const int height = stem.b - stem.t;
                EXPECT_LT(stem.r - stem.l, height / 4);
                EXPECT_LT(height * 9 / 10, litCount((stem.l + stem.r) / 2, stem.t, 0, 1, height));
            }

            const Rect dash(_chars[3]);
            const int width = dash.r - dash.l;
            EXPECT_LT(dash.b - dash.t, width / 2);
            EXPECT_LT(width * 9 / 10, litCount(dash.l, (dash.t + dash.b) / 2, 1, 0, width));
            EXPECT_LT(dash.b, o.b - (o.b - o.t) / 4);
            EXPECT_LT(o.t + (o.b - o.t) / 4, dash.t);
            return true;
        }
    };

    class fontatlas_provider_blur_glyph_texels_test : public fontatlas_provider_glyph_texels_test_base {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<fontatlas_provider_blur_glyph_texels_test>();
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_chars.size(), 4);
            EXPECT_EQ(_blurred.size(), 1);

            const Rect o(_chars[0]);
            const Rect bo(_blurred[0]);
            const int dx = bo.l + BLUR - o.l, dy = bo.t + BLUR - o.t;
            EXPECT_EQ(bo.r - bo.l, o.r - o.l + 2 * BLUR);
            EXPECT_EQ(bo.b - bo.t, o.b - o.t + 2 * BLUR);

            for (int y = o.t; y < o.b; y++) {
                for (int x = o.l; x < o.r; x++) {
                    const std::uint8_t sharp = texel(frame, x, y);
                    const std::uint8_t blurred = texel(frame, x + dx, y + dy);
                    EXPECT_FALSE(blurred < sharp);
                    EXPECT_FALSE(sharp == 255 && blurred != 255);
                }
            }

            const int cx = (bo.l + bo.r) / 2, cy = (bo.t + bo.b) / 2;
            const std::uint8_t halo[4] = {
                texel(frame, bo.l + BLUR - 1, cy),
                texel(frame, bo.r - BLUR, cy),
                texel(frame, cx, bo.t + BLUR - 1),
                texel(frame, cx, bo.b - BLUR),
            };
            for (std::uint8_t h : halo) {
                EXPECT_LT(0, h);
                EXPECT_LT(h, maxIn(frame, bo.l, cy, cx, cy + 1));
            }
            EXPECT_LT(texel(frame, cx, cy), maxIn(frame, bo.l, cy, cx, cy + 1));
            return true;
        }
    };

    class fontatlas_provider_non_ascii_glyph_texels_test : public fontatlas_provider_glyph_texels_test_base {
    public:
        static auto make() -> std::unique_ptr<PixelTestInterface> {
            return std::make_unique<fontatlas_provider_non_ascii_glyph_texels_test>();
        }
        fontatlas_provider_non_ascii_glyph_texels_test() {
            _text = "\xD0\x96\xD1\x8F\xE2\x82\xAC" "Co";
        }
        bool testResult(const API &api, const std::uint8_t *ref, const std::uint8_t *frame) override {
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_chars.size(), 5);
            for (const resource::FontCharInfo &ch : _chars) {
                const Rect rc(ch);
                EXPECT_LT(0.0f, ch.pxSize.x);
                EXPECT_LT(0.0f, ch.pxSize.y);
                EXPECT_EQ(maxIn(frame, rc.l, rc.t, rc.r, rc.b), 255);
                EXPECT_EQ(maxIn(frame, rc.l - 1, rc.t - 1, rc.r + 1, rc.t), 0);
                EXPECT_EQ(maxIn(frame, rc.l - 1, rc.b, rc.r + 1, rc.b + 1), 0);
                EXPECT_EQ(maxIn(frame, rc.l - 1, rc.t, rc.l, rc.b), 0);
                EXPECT_EQ(maxIn(frame, rc.r, rc.t, rc.r + 1, rc.b), 0);
            }

            const resource::FontCharInfo &zhe = _chars[0], &ya = _chars[1], &euro = _chars[2], &C = _chars[3], &o = _chars[4];
            EXPECT_LT(ya.pxSize.x, zhe.pxSize.x);
            EXPECT_LT(o.pxSize.y, zhe.pxSize.y);
            EXPECT_LT(zhe.voffset, ya.voffset);
            EXPECT_LT(std::abs(zhe.voffset + zhe.pxSize.y - ya.voffset - ya.pxSize.y), 1.01f);
            EXPECT_LT(std::abs(euro.pxSize.y - C.pxSize.y), 2.01f);

            const Rect e(euro), c(C);
            int differentTexels = 0;
            for (int y = 0; y < std::min(e.b - e.t, c.b - c.t); y++) {
                for (int x = 0; x < std::min(e.r - e.l, c.r - c.l); x++) {
                    differentTexels += texel(frame, e.l + x, e.t + y) != texel(frame, c.l + x, c.t + y) ? 1 : 0;
                }
            }
            EXPECT_LT(20, differentTexels);
            return true;
        }
    };
}

namespace test {
    class InvalidTTFPlatform : public foundation::PlatformInterface {
    public:
        InvalidTTFPlatform(const foundation::PlatformInterfacePtr &target) : _target(target) {}
        void executeAsync(std::unique_ptr<foundation::AsyncTask> &&task) override { _target->executeAsync(std::move(task)); }
        bool isAsyncWorkInProgress() const override { return _target->isAsyncWorkInProgress(); }
        void loadFile(const char *filePath, util::callback<void(ByteDataPtr &&data, std::size_t size)> &&completion) override {
            const bool corrupt = std::strcmp(filePath, resource::FONT_TTF) == 0 && ttfLoadCount++ == 0;
            _target->loadFile(filePath, [corrupt, completion = std::move(completion)](ByteDataPtr &&data, std::size_t size) mutable {
                completion(corrupt ? std::make_unique<std::uint8_t[]>(64) : std::move(data), corrupt ? 64 : size);
            });
        }
        void saveFile(const char *filePath, const std::uint8_t *data, std::size_t size, util::callback<void(bool)> &&completion) override { _target->saveFile(filePath, data, size, std::move(completion)); }
        float getScreenWidth() const override { return _target->getScreenWidth(); }
        float getScreenHeight() const override { return _target->getScreenHeight(); }
        float getScreenScale() const override { return _target->getScreenScale(); }
        void *attachNativeRenderingContext(void *context) override { return _target->attachNativeRenderingContext(context); }
        void showCursor() override { _target->showCursor(); }
        void hideCursor() override { _target->hideCursor(); }
        void showKeyboard() override { _target->showKeyboard(); }
        void hideKeyboard() override { _target->hideKeyboard(); }
        void sendEditorMsg(const std::string &msg, const std::string &data) override { _target->sendEditorMsg(msg, data); }
        void editorLoopbackMsg(const std::string &msg, const std::string &data) override { _target->editorLoopbackMsg(msg, data); }
        foundation::EventHandlerToken addEditorEventHandler(util::callback<bool(const std::string &, const std::string &)> &&handler, bool setTop) override { return _target->addEditorEventHandler(std::move(handler), setTop); }
        foundation::EventHandlerToken addKeyboardEventHandler(util::callback<bool(const foundation::PlatformKeyboardEventArgs &)> &&handler, bool setTop) override { return _target->addKeyboardEventHandler(std::move(handler), setTop); }
        foundation::EventHandlerToken addInputEventHandler(util::callback<bool(const char(&)[4])> &&input, bool setTop) override { return _target->addInputEventHandler(std::move(input), setTop); }
        foundation::EventHandlerToken addPointerEventHandler(util::callback<bool(const foundation::PlatformPointerEventArgs &)> &&handler, bool setTop) override { return _target->addPointerEventHandler(std::move(handler), setTop); }
        foundation::EventHandlerToken addGamepadEventHandler(util::callback<bool(const foundation::PlatformGamepadEventArgs &)> &&handler, bool setTop) override { return _target->addGamepadEventHandler(std::move(handler), setTop); }
        foundation::EventHandlerToken addResizeHandler(util::callback<void()> &&handler) override { return _target->addResizeHandler(std::move(handler)); }
        void removeEventHandler(foundation::EventHandlerToken token) override { _target->removeEventHandler(token); }
        void sendPointerEvent(const foundation::PlatformPointerEventArgs &args) override { _target->sendPointerEvent(args); }
        void sendKeyboardEvent(const foundation::PlatformKeyboardEventArgs &args) override { _target->sendKeyboardEvent(args); }
        void setLoop(util::callback<void(float)> &&updateAndDraw) override { _target->setLoop(std::move(updateAndDraw)); }
        void exit(int returnCode) override { _target->exit(returnCode); }
        void setSuppressOutput(bool info, bool errors) override { _target->setSuppressOutput(info, errors); }
        void logMsg(const char *fmt, ...) override {}
        void logError(const char *fmt, ...) override {}
        const StatInfo &getStatistics() const override { return _target->getStatistics(); }

        int ttfLoadCount = 0;

    private:
        const foundation::PlatformInterfacePtr _target;
    };

    class fontatlas_provider_invalid_ttf_test : public StepTestInterface {
    public:
        static auto make() -> std::unique_ptr<StepTestInterface> {
            return std::make_unique<fontatlas_provider_invalid_ttf_test>();
        }
        void init(const API &api) override {
            _platform = std::make_shared<InvalidTTFPlatform>(api.platform);
            _fonts = resource::FontAtlasProvider::instance(_platform, api.rendering);
            _fonts->prepareFontAtlas("AB", FONT_SIZE, 0, [this]() {
                _order.push_back(0);
                _failedTexture = _fonts->getTextFontAtlas("AB", FONT_SIZE, 0, _untouched);
                _failedWidth = _fonts->getTextWidth("AB", FONT_SIZE);
            });
            _fonts->prepareFontAtlas("CD", 30, 2, [this]() {
                _order.push_back(1);
                _fonts->prepareFontAtlas("AB", FONT_SIZE, 0, [this]() {
                    _texture = _fonts->getTextFontAtlas("AB", FONT_SIZE, 0, _chars);
                    _width = _fonts->getTextWidth("AB", FONT_SIZE);
                    _done = true;
                });
            });
            _pump();
        }
        bool testResult(const API &api) override {
            EXPECT_TRUE(_done);
            EXPECT_TRUE(_order == std::vector<int>({ 0, 1 }));
            EXPECT_EQ(_failedTexture, nullptr);
            EXPECT_EQ(_untouched.size(), 1);
            EXPECT_EQ(_untouched[0].u16ch, std::uint32_t('Z'));
            EXPECT_TRUE(_failedWidth == math::vector2f(0.0f, 0.0f));
            EXPECT_EQ(_platform->ttfLoadCount, 2);
            EXPECT_NOT_EQ(_texture, nullptr);
            EXPECT_EQ(_chars.size(), 2);
            EXPECT_LT(0.0f, _width.x);
            return true;
        }

    private:
        static constexpr std::uint8_t FONT_SIZE = 20;
        struct Empty {};

        void _pump() {
            _fonts->update(0.0f);
            if (_done == false) {
                _platform->executeAsync(std::make_unique<foundation::CommonAsyncTask<Empty>>([](Empty &) {}, [this](Empty &) {
                    _pump();
                }));
            }
        }

        std::shared_ptr<InvalidTTFPlatform> _platform;
        resource::FontAtlasProviderPtr _fonts;
        foundation::RenderTexturePtr _failedTexture, _texture;
        std::vector<resource::FontCharInfo> _untouched = { resource::FontCharInfo{ .u16ch = 'Z' } }, _chars;
        math::vector2f _failedWidth = { 1.0f, 1.0f }, _width;
        std::vector<int> _order;
        bool _done = false;
    };
}

namespace test {
    void registerFontAtlasProviderTests(TestRunner& runner) {
        REGISTER_UNIT_TEST(fontatlas_provider_non_uniquity_test);
        REGISTER_STEP_TEST(fontatlas_provider_blur_precache_test);
        REGISTER_STEP_TEST(fontatlas_provider_sizes_and_glyphs_test);
        REGISTER_STEP_TEST(fontatlas_provider_atlas_rows_test);
        REGISTER_STEP_TEST(fontatlas_provider_atlas_overflow_test);
        REGISTER_STEP_TEST(fontatlas_provider_utf8_multibyte_and_repeats_test);
        REGISTER_STEP_TEST(fontatlas_provider_glyph_vertical_metrics_test);
        REGISTER_STEP_TEST(fontatlas_provider_multiple_size_atlases_test);
        REGISTER_STEP_TEST(fontatlas_provider_instances_test);
        REGISTER_STEP_TEST(fontatlas_provider_empty_and_blank_text_test);
        REGISTER_STEP_TEST(fontatlas_provider_queued_requests_while_rasterizing_test);
        REGISTER_STEP_TEST(fontatlas_provider_released_during_rasterization_test);
        REGISTER_STEP_TEST(fontatlas_provider_large_blur_rows_test);
        REGISTER_STEP_TEST(fontatlas_provider_invalid_ttf_test);
        REGISTER_PIXEL_TEST("fontatlas_provider_tests", fontatlas_provider_atlas_texture_content_test);
        REGISTER_PIXEL_TEST("fontatlas_provider_tests", fontatlas_provider_glyph_shapes_texels_test);
        REGISTER_PIXEL_TEST("fontatlas_provider_tests", fontatlas_provider_blur_glyph_texels_test);
        REGISTER_PIXEL_TEST("fontatlas_provider_tests", fontatlas_provider_non_ascii_glyph_texels_test);
        REGISTER_SCREENSHOT_TEST("fontatlas_provider_tests", fontatlas_provider_atlas_test);
        REGISTER_SCREENSHOT_TEST("fontatlas_provider_tests", fontatlas_provider_blur_atlas_test);
        REGISTER_SCREENSHOT_TEST("fontatlas_provider_tests", fontatlas_provider_blur_levels_atlas_test);
    }
}
