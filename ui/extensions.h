
#pragma once
#include "ui/stage.h"
#include "foundation/util.h"
#include "foundation/math.h"

#include <memory>
#include <functional>

namespace ui {
    namespace extensions {
        struct JoystickParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
            const char *textureBackground = "";
            const char *textureThumb = "";
            const float maxThumbOffset = 50.0f;
            util::callback<void(const math::vector2f &direction)> onChange;

            static auto make(StageInterface &stage, const std::shared_ptr<StageInterface::Element> &parent, JoystickParams &&params) -> InteractorPtr {
                std::shared_ptr<StageInterface::Image> bg = nullptr;
                const resource::ResourceProviderPtr res = stage.getResourceProvider();
                float maxOffset = params.maxThumbOffset;
                
                if (const resource::TextureInfo *info = res->getTextureInfo(params.textureBackground)) {
                    bg = stage.addImage(parent, StageInterface::ImageParams {
                        .anchor = params.anchor,
                        .offsetAndSize = params.offsetAndSize,
                        .texture = params.textureBackground,
                        .activeAreaOffsetAndRadius = math::vector2f(0.5f, 0.75f) * float(info->width)
                    });
                    auto pivot = stage.addPivot(bg, StageInterface::PivotParams {
                        .anchor = Anchor::MIDDLE_CENTER,
                    });
                    auto thumb = stage.addImage(pivot, StageInterface::ImageParams {
                        .anchor = Anchor::MIDDLE_CENTER,
                        .texture = params.textureThumb,
                    });
                    
                    std::weak_ptr<StageInterface::Image> weakBg = bg;
                    std::weak_ptr<StageInterface::Pivot> weakPivot = pivot;
                    
                    bg->setActionHandler([onChange = std::move(params.onChange), maxOffset, weakBg, weakPivot](Action action, float x, float y) {
                        if (auto bg = weakBg.lock()) {
                            if (auto pivot = weakPivot.lock()) {
                                if (action == Action::RELEASE) {
                                    pivot->setScreenPosition(bg->getPosition() + 0.5f * bg->getSize());
                                    if (onChange) {
                                        onChange(math::vector2f(0, 0));
                                    }
                                }
                                else {
                                    const math::vector2f center = bg->getPosition() + 0.5f * bg->getSize();
                                    math::vector2f dir = (math::vector2f(x, y) - center);
                                    
                                    if (dir.length() > maxOffset) {
                                        dir = dir.normalized(maxOffset);
                                    }
                                    
                                    pivot->setScreenPosition(center + dir);
                                    if (onChange) {
                                        onChange(math::vector2f(dir.x, -dir.y) / maxOffset);
                                    }
                                }
                            }
                        }
                    });
                }
                
                return bg;
            }
        };
        
        //---

        struct Button : public virtual StageInterface::Interactor {
            friend struct ImgButtonParams;
            friend struct Button9SliceParams;

        public:
            Button(const InteractorPtr &base) : _base(base) {}
            using Element::getChildByName;

            auto get() -> std::shared_ptr<Element> override { return _base->get(); }
            auto getPosition() const -> const math::vector2f & override { return _base->getPosition(); }
            auto getSize() const -> const math::vector2f & override { return _base->getSize(); }
            void setAnchor(const std::shared_ptr<Element> &target, Anchor anchor) override { _base->setAnchor(target, anchor); }
            void setAnchorOffset(const math::vector2f &offset) override { _base->setAnchorOffset(offset); }
            void setRotation(float angleDegrees) override { _base->setRotation(angleDegrees); }
            auto getRotation() const -> float override { return _base->getRotation(); }
            void setScale(float scale) override { _base->setScale(scale); }
            auto getScale() const -> float override { return _base->getScale(); }
            auto getChildByName(const char *name) -> std::shared_ptr<Element> override { return _base->getChildByName(name); }
            void clear() override { _base->clear(); }
            void setActionHandler(util::callback<void(ui::Action action, float x, float y)> &&handler) override { _base->setActionHandler(std::move(handler)); }
            void setStateHandler(util::callback<void(bool locked)> &&handler) override { _base->setStateHandler(std::move(handler)); }
            void setLocked(bool locked) override { _base->setLocked(locked); }

            void setPressHandler(util::callback<void()> &&handler) {
                *_onPress = std::move(handler);
            }

        private:
            InteractorPtr _base;
            std::shared_ptr<util::callback<void()>> _onPress = std::make_shared<util::callback<void()>>();
        };
        using ButtonPtr = std::shared_ptr<Button>;

        //---

        struct ImgButtonParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
            const char *textureBase = "";
            const char *textureOver = "";
            const char *texturePress = "";
            const char *textureDisabled = "";
            const math::vector2f activeAreaOffsetAndRadius = math::vector2f(0.0f);
            util::callback<void()> onPress;
            
            static auto make(StageInterface &stage, const std::shared_ptr<StageInterface::Element> &parent, ImgButtonParams &&params) -> ButtonPtr {
                const resource::ResourceProviderPtr res = stage.getResourceProvider();
                std::shared_ptr<StageInterface::Image> base = stage.addImage(parent, ui::StageInterface::ImageParams {
                    .anchor = params.anchor,
                    .offsetAndSize = params.offsetAndSize,
                    .texture = params.textureBase,
                });
                if (base == nullptr) {
                    return nullptr;
                }

                ButtonPtr result = std::make_shared<Button>(base);
                result->setPressHandler(std::move(params.onPress));
                stage.registerWrapper(result);

                if (res->getTextureInfo(params.textureBase) && res->getTextureInfo(params.texturePress)) {
                    std::weak_ptr<StageInterface::Image> weakBase = base;
                    std::string overPath = res->getTextureInfo(params.textureOver) ? params.textureOver : params.textureBase;
                    std::string pressPath = std::string(params.texturePress);
                    std::string disPath = res->getTextureInfo(params.textureDisabled) ? params.textureDisabled : params.textureBase;

                    auto baseLoaded = [weakBase, res, overPath, pressPath, disPath, onPress = result->_onPress](const foundation::RenderTexturePtr &txBase) mutable {
                        auto overLoaded = [weakBase, res, overPath, pressPath, disPath, txBase, onPress](const foundation::RenderTexturePtr &txOver) mutable {
                            auto pressLoaded = [weakBase, res, overPath, pressPath, disPath, txBase, txOver, onPress](const foundation::RenderTexturePtr &txPress) mutable {
                                auto disabledLoaded = [weakBase, txBase, txOver, txPress, onPress](const foundation::RenderTexturePtr &txDisabled) mutable {
                                    if (auto base = weakBase.lock()) {
                                        base->setStateHandler([weakBase, txBase, txDisabled](bool locked) {
                                            if (auto base = weakBase.lock()) {
                                                base->setTexture(locked ? txDisabled : txBase);
                                            }
                                        });
                                        base->setActionHandler([onPress, weakBase, txBase, txOver, txPress, txDisabled](Action action, float x, float y) {
                                            if (auto base = weakBase.lock()) {
                                                if (action == Action::PRESS) {
                                                    base->setTexture(txPress);
                                                }
                                                if (action == Action::RELEASE) {
                                                    base->setTexture(txBase);
                                                    if (*onPress) {
                                                        (*onPress)();
                                                    }
                                                }
                                            }
                                        });
                                    }
                                };
                                res->getOrLoadTexture(disPath.data(), std::move(disabledLoaded));
                            };
                            res->getOrLoadTexture(pressPath.data(), std::move(pressLoaded));
                        };
                        res->getOrLoadTexture(overPath.data(), std::move(overLoaded));
                    };
                    res->getOrLoadTexture(params.textureBase, std::move(baseLoaded));
                }

                return result;
            }
        };

        //---

        struct Button9SliceParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
            const char *textureBase = "";
            const char *textureOver = "";
            const char *texturePress = "";
            const char *textureDisabled = "";
            const math::vector2f activeAreaOffsetAndRadius = math::vector2f(0.0f);
            const math::vector3f sliceArgs = 0.0f;
            util::callback<void()> onPress;
            
            static auto make(StageInterface &stage, const std::shared_ptr<StageInterface::Element> &parent, Button9SliceParams &&params) -> ButtonPtr {
                const resource::ResourceProviderPtr res = stage.getResourceProvider();
                std::shared_ptr<StageInterface::Img9Slice> base = stage.addImg9Slice(parent, ui::StageInterface::Img9SliceParams {
                    .anchor = params.anchor,
                    .offsetAndSize = params.offsetAndSize,
                    .texture = params.textureBase,
                    .activeAreaOffsetAndRadius = params.activeAreaOffsetAndRadius,
                    .sliceArgs = params.sliceArgs,
                    .fill = ui::FillType::REPEAT
                });
                if (base == nullptr) {
                    return nullptr;
                }

                ButtonPtr result = std::make_shared<Button>(base);
                result->setPressHandler(std::move(params.onPress));
                stage.registerWrapper(result);

                if (res->getTextureInfo(params.textureBase) && res->getTextureInfo(params.texturePress)) {
                    std::weak_ptr<StageInterface::Img9Slice> weakBase = base;
                    std::string overPath = res->getTextureInfo(params.textureOver) ? params.textureOver : params.textureBase;
                    std::string pressPath = std::string(params.texturePress);
                    std::string disPath = res->getTextureInfo(params.textureDisabled) ? params.textureDisabled : params.textureBase;

                    auto baseLoaded = [weakBase, res, overPath, pressPath, disPath, onPress = result->_onPress, sliceArgs = params.sliceArgs](const foundation::RenderTexturePtr &txBase) mutable {
                        auto overLoaded = [weakBase, res, overPath, pressPath, disPath, onPress, txBase, sliceArgs](const foundation::RenderTexturePtr &txOver) mutable {
                            auto pressLoaded = [weakBase, res, disPath, txBase, txOver, onPress, sliceArgs](const foundation::RenderTexturePtr &txPress) mutable {
                                auto disabledLoaded = [weakBase, txBase, txOver, txPress, onPress, sliceArgs](const foundation::RenderTexturePtr &txDisabled) mutable {
                                    if (auto base = weakBase.lock()) {
                                        base->setStateHandler([weakBase, txBase, txDisabled, sliceArgs](bool locked) {
                                            if (auto base = weakBase.lock()) {
                                                base->setTexture(locked ? txDisabled : txBase, sliceArgs);
                                            }
                                        });
                                        base->setActionHandler([onPress, weakBase, txBase, txOver, txPress, sliceArgs](Action action, float x, float y) {
                                            if (auto base = weakBase.lock()) {
                                                if (action == Action::PRESS) {
                                                    base->setTexture(txPress, sliceArgs);
                                                }
                                                if (action == Action::RELEASE) {
                                                    base->setTexture(txBase, sliceArgs);
                                                    if (*onPress) {
                                                        (*onPress)();
                                                    }
                                                }
                                            }
                                        });
                                    }
                                };
                                res->getOrLoadTexture(disPath.data(), std::move(disabledLoaded));
                            };
                            res->getOrLoadTexture(pressPath.data(), std::move(pressLoaded));
                        };
                        res->getOrLoadTexture(overPath.data(), std::move(overLoaded));
                    };
                    res->getOrLoadTexture(params.textureBase, std::move(baseLoaded));
                }

                return result;
            }
        };

        //---
    
        struct ImgSector : public virtual StageInterface::Element {
            friend struct ImgSectorParams;

        public:
            ImgSector(const std::shared_ptr<StageInterface::ImgCustom> &img) : _img(img) {}
            using Element::getChildByName;

            auto get() -> std::shared_ptr<Element> override { return _img; }
            auto getPosition() const -> const math::vector2f & override { return _img->getPosition(); }
            auto getSize() const -> const math::vector2f & override { return _img->getSize(); }
            void setAnchor(const std::shared_ptr<Element> &target, Anchor anchor) override { _img->setAnchor(target, anchor); }
            void setAnchorOffset(const math::vector2f &offset) override { _img->setAnchorOffset(offset); }
            void setRotation(float angleDegrees) override { _img->setRotation(angleDegrees); }
            auto getRotation() const -> float override { return _img->getRotation(); }
            void setScale(float scale) override { _img->setScale(scale); }
            auto getScale() const -> float override { return _img->getScale(); }
            auto getChildByName(const char *name) -> std::shared_ptr<Element> override { return _img->getChildByName(name); }
            void clear() override { _img->clear(); }

            void setSector(float sectorStartDeg, float sectorEndDeg) {
                _sectorStartDeg = sectorStartDeg;
                _sectorEndDeg = sectorEndDeg;
                _dirty = true;
            }

        private:
            std::shared_ptr<StageInterface::ImgCustom> _img;
            float _sectorStartDeg = 0;
            float _sectorEndDeg = 360;
            bool _dirty = true;
        };
        struct ImgSectorParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
            const char *texture = "";

            static auto make(StageInterface &stage, const std::shared_ptr<StageInterface::Element> &parent, ImgSectorParams &&params) -> std::shared_ptr<ImgSector> {
                const resource::ResourceProviderPtr res = stage.getResourceProvider();
                const char *shaderSrc = R"(
                    inout {
                        texcoord : float2
                    }
                    vssrc {
                        float2 screenTransform = float2(2.0, -2.0) / frame_rtBounds.xy;
                        output_texcoord = vertex_position_tx.zw;
                        output_position = float4(vertex_position_tx.xy * screenTransform + float2(-1.0, 1.0), 0.1, 1); //
                    }
                    fssrc {
                        float4 texcolor = _tex2d(0, input_texcoord);
                        output_color[0] = texcolor;
                    }
                )";
                const foundation::InputLayout layout = foundation::InputLayout {
                    .attributes = {
                        {"position_tx", foundation::InputAttributeFormat::FLOAT4},
                    }
                };
                if (const resource::TextureInfo *info = res->getTextureInfo(params.texture)) {
                    std::shared_ptr<StageInterface::ImgCustom> img = stage.addImgCustom(parent, ui::StageInterface::ImgCustomParams {
                        .anchor = params.anchor,
                        .offsetAndSize = params.offsetAndSize,
                        .texture = params.texture,
                        .layout = layout,
                        .shaderSource = shaderSrc
                    });
                    std::shared_ptr<ImgSector> result = std::make_shared<ImgSector>(img);
                    stage.registerWrapper(result);
                    img->setDrawHandler([weak = std::weak_ptr<ImgSector>(result), platform = stage.getPlatform()](StageInterface::ImgCustom &img) {
                        if (auto owner = weak.lock()) {
                            if (owner->_dirty) {
                                struct Vtx {
                                    float x, y, tx, ty;
                                };
                                const float screenScale = platform->getScreenScale();
                                const float posx = img.getPosition().x * screenScale;
                                const float posy = img.getPosition().y * screenScale;
                                const float width = img.getSize().x * screenScale;
                                const float height = img.getSize().y * screenScale;
                                const Vtx corners[] = {
                                    Vtx{ posx + width, posy + 0.0f, 1, 0 },
                                    Vtx{ posx + width, posy + height, 1, 1 },
                                    Vtx{ posx + 0.0f, posy + height, 0, 1 },
                                    Vtx{ posx + 0.0f, posy + 0.0f, 0, 0 },
                                };
                                auto boundaryVertex = [&](float angleDeg) {
                                    const float rad = angleDeg * (3.14159265358979323846f / 180.0f);
                                    const float dx = std::sin(rad);
                                    const float dy = -std::cos(rad);
                                    const float scale = 1.0f / std::max(std::abs(dx), std::abs(dy));
                                    const float halfW = width * 0.5f;
                                    const float halfH = height * 0.5f;
                                    const float rx = halfW + dx * scale * halfW;
                                    const float ry = halfH + dy * scale * halfH;
                                    return Vtx{ posx + rx, posy + ry, rx / width, ry / height };
                                };
                                
                                float sectorStartDeg = owner->_sectorStartDeg;
                                float sectorEndDeg = owner->_sectorEndDeg;
                                const float sweep = std::min(sectorEndDeg - sectorStartDeg, 360.0f);
                                if (!(sweep > 0.0f)) {
                                    return;
                                }
                                sectorEndDeg = sectorStartDeg + sweep;
                                Vtx vertices[7] = {};
                                std::uint32_t indeces[3 * 7] = {};
                                std::uint32_t vcnt = 0, icnt = 0;
                                
                                vertices[0] = Vtx{ posx + width * 0.5f, posy + height * 0.5f, 0.5f, 0.5f };
                                vertices[1] = boundaryVertex(sectorStartDeg);
                                vcnt = 2;
                                for (int k = static_cast<int>(std::floor((sectorStartDeg - 45.0f) / 90.0f)) + 1; 45.0f + 90.0f * static_cast<float>(k) < sectorEndDeg; k++) {
                                    vertices[vcnt++] = corners[((k % 4) + 4) % 4];
                                }
                                vertices[vcnt++] = boundaryVertex(sectorEndDeg);

                                const std::uint32_t last = vcnt - 1;
                                for (std::uint32_t i = 1; i < last; i++) {
                                    indeces[icnt++] = 0;
                                    indeces[icnt++] = i;
                                    indeces[icnt++] = i + 1;
                                }
                                img.setGeometry(foundation::RenderTopology::TRIANGLES, vertices, vcnt, indeces, icnt);
                            }
                        }
                    });
                    return result;
                }

                return nullptr;
            }
        };
        using ImgSectorPtr = std::shared_ptr<ImgSector>;

        //---

        // Add extension makers to stage.uiElementMakers
        //
        inline void registerExtensions(StageInterface &stage) {
            stage.uiElementMakers["imgbutton"] = [](StageInterface &stage, const ElementPtr &parent, const util::Description &desc) -> ElementPtr {
                return ImgButtonParams::make(stage, parent, ImgButtonParams {
                    .anchor = getEnum(desc, "anchor", ANCHOR_NAMES, Anchor::TOP_LEFT),
                    .offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f)),
                    .textureBase = desc.getString("textureBase", "").c_str(),
                    .textureOver = desc.getString("textureOver", "").c_str(),
                    .texturePress = desc.getString("texturePress", "").c_str(),
                    .textureDisabled = desc.getString("textureDisabled", "").c_str(),
                    .activeAreaOffsetAndRadius = desc.getVector2f("activeAreaOffsetAndRadius", math::vector2f(0.0f)),
                });
            };
            stage.uiElementMakers["button9slice"] = [](StageInterface &stage, const ElementPtr &parent, const util::Description &desc) -> ElementPtr {
                return Button9SliceParams::make(stage, parent, Button9SliceParams {
                    .anchor = getEnum(desc, "anchor", ANCHOR_NAMES, Anchor::TOP_LEFT),
                    .offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f)),
                    .textureBase = desc.getString("textureBase", "").c_str(),
                    .textureOver = desc.getString("textureOver", "").c_str(),
                    .texturePress = desc.getString("texturePress", "").c_str(),
                    .textureDisabled = desc.getString("textureDisabled", "").c_str(),
                    .activeAreaOffsetAndRadius = desc.getVector2f("activeAreaOffsetAndRadius", math::vector2f(0.0f)),
                    .sliceArgs = desc.getVector3f("sliceArgs", math::vector3f(0.0f)),
                });
            };
            stage.uiElementMakers["imgsector"] = [](StageInterface &stage, const ElementPtr &parent, const util::Description &desc) -> ElementPtr {
                return ImgSectorParams::make(stage, parent, ImgSectorParams {
                    .anchor = getEnum(desc, "anchor", ANCHOR_NAMES, Anchor::TOP_LEFT),
                    .offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f)),
                    .texture = desc.getString("texture", "").c_str(),
                });
            };
        }
    }
}

