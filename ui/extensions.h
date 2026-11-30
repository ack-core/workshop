
#pragma once
#include "ui/stage.h"
#include "foundation/util.h"
#include "foundation/math.h"

#include <memory>
#include <functional>

namespace ui {
    namespace extensions {
        struct JoystickParams {
            const std::shared_ptr<StageInterface::Element> anchorTarget;
            const HorizontalAnchor anchorH = HorizontalAnchor::LEFT;
            const VerticalAnchor anchorV = VerticalAnchor::TOP;
            const math::vector2f anchorOffset = math::vector2f(0, 0);
            const char *textureBackground = "";
            const char *textureThumb = "";
            const float maxThumbOffset = 50.0f;
            util::callback<void(const math::vector2f &direction)> onChange;

            static auto make(StageInterface &stage, const std::optional<std::string> &name, const std::shared_ptr<StageInterface::Element> &parent, JoystickParams &&params) -> InteractorPtr {
                std::shared_ptr<StageInterface::Image> bg = nullptr;
                const resource::ResourceProviderPtr res = stage.getResourceProvider();
                float maxOffset = params.maxThumbOffset;
                
                if (const resource::TextureInfo *info = res->getTextureInfo(params.textureBackground)) {
                    bg = stage.addImage(name, parent, StageInterface::ImageParams {
                        .anchorTarget = params.anchorTarget,
                        .anchorH = params.anchorH,
                        .anchorV = params.anchorV,
                        .anchorOffset = params.anchorOffset,
                        .texture = params.textureBackground,
                        .activeAreaOffset = 0.5f * info->width,
                        .activeAreaRadius = 0.75f * info->width
                    });
                    auto pivot = stage.addPivot(std::nullopt, bg, StageInterface::PivotParams {
                        .anchorH = HorizontalAnchor::CENTER,
                        .anchorV = VerticalAnchor::MIDDLE,
                    });
                    auto thumb = stage.addImage(std::nullopt, pivot, StageInterface::ImageParams {
                        .anchorH = HorizontalAnchor::CENTER,
                        .anchorV = VerticalAnchor::MIDDLE,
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
        
        struct ImgButtonParams {
            const std::shared_ptr<StageInterface::Element> anchorTarget;
            const HorizontalAnchor anchorH = HorizontalAnchor::LEFT;
            const VerticalAnchor anchorV = VerticalAnchor::TOP;
            const math::vector2f anchorOffset = math::vector2f(0, 0);
            const math::vector2f size = math::vector2f(100.0f, 100.0f);
            const char *textureBase = "";
            const char *textureOver = "";
            const char *texturePress = "";
            const char *textureDisabled = "";
            const float activeAreaOffset = 0.0f;
            const float activeAreaRadius = 0.0f;
            util::callback<void()> onPress;
            
            static auto make(StageInterface &stage, const std::optional<std::string> &name, const std::shared_ptr<StageInterface::Element> &parent, ImgButtonParams &&params) -> InteractorPtr {
                const resource::ResourceProviderPtr res = stage.getResourceProvider();
                std::shared_ptr<StageInterface::Image> base = stage.addImage(name, parent, ui::StageInterface::ImageParams {
                    .anchorH = params.anchorH,
                    .anchorV = params.anchorV,
                    .anchorOffset = params.anchorOffset,
                    .texture = params.textureBase,
                });
                
                bool texturesFound = false;
                if (const resource::TextureInfo *baseInfo = res->getTextureInfo(params.textureBase)) {
                    if (const resource::TextureInfo *overInfo = res->getTextureInfo(params.textureOver)) {
                        if (const resource::TextureInfo *pressInfo = res->getTextureInfo(params.texturePress)) {
                            if (const resource::TextureInfo *disabledInfo = res->getTextureInfo(params.textureDisabled)) {
                                texturesFound = true;
                            }
                        }
                    }
                }

                if (texturesFound) {
                    std::weak_ptr<StageInterface::Image> weakBase = base;
                    std::string overPath = std::string(params.textureOver);
                    std::string pressPath = std::string(params.texturePress);
                    std::string disPath = std::string(params.textureDisabled);

                    auto baseLoaded = [weakBase, res, overPath, pressPath, disPath, onPress = std::move(params.onPress)](const foundation::RenderTexturePtr &txBase) mutable {
                        auto overLoaded = [weakBase, res, overPath, pressPath, disPath, txBase, onPress = std::move(onPress)](const foundation::RenderTexturePtr &txOver) mutable {
                            auto pressLoaded = [weakBase, res, overPath, pressPath, disPath, txBase, txOver, onPress = std::move(onPress)](const foundation::RenderTexturePtr &txPress) mutable {
                                auto disabledLoaded = [weakBase, txBase, txOver, txPress, onPress = std::move(onPress)](const foundation::RenderTexturePtr &txDisabled) mutable {
                                    if (auto base = weakBase.lock()) {
                                        base->setStateHandler([weakBase, txBase, txDisabled](bool locked) {
                                            if (auto base = weakBase.lock()) {
                                                base->setTexture(locked ? txDisabled : txBase);
                                            }
                                        });
                                        base->setActionHandler([onPress = std::move(onPress), weakBase, txBase, txOver, txPress, txDisabled](Action action, float x, float y) {
                                            if (auto base = weakBase.lock()) {
                                                if (action == Action::PRESS) {
                                                    base->setTexture(txPress);
                                                }
                                                if (action == Action::RELEASE) {
                                                    base->setTexture(txBase);
                                                    if (onPress) {
                                                        onPress();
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
                
                return base;
            }
        };
        
        //---

        struct Button9SliceParams {
            const std::shared_ptr<StageInterface::Element> anchorTarget;
            const HorizontalAnchor anchorH = HorizontalAnchor::LEFT;
            const VerticalAnchor anchorV = VerticalAnchor::TOP;
            const math::vector2f anchorOffset = math::vector2f(0, 0);
            const math::vector2f size = math::vector2f(100.0f, 100.0f);
            const char *textureBase = "";
            const char *textureOver = "";
            const char *texturePress = "";
            const math::vector3f sliceArgs = 0.0f;
            const float activeAreaOffset = 0.0f;
            const float activeAreaRadius = 0.0f;
            util::callback<void()> onPress;
            
            static auto make(StageInterface &stage, const std::optional<std::string> &name, const std::shared_ptr<StageInterface::Element> &parent, Button9SliceParams &&params) -> InteractorPtr {
                const resource::ResourceProviderPtr res = stage.getResourceProvider();
                std::shared_ptr<StageInterface::Img9Slice> base = stage.addImg9Slice(name, parent, ui::StageInterface::Img9SliceParams {
                    .anchorH = params.anchorH,
                    .anchorV = params.anchorV,
                    .anchorOffset = params.anchorOffset,
                    .size = params.size,
                    .texture = params.textureBase,
                    .sliceArgs = params.sliceArgs,
                    .fill = ui::FillType::STRETCH
                });
                
                bool texturesFound = false;
                if (const resource::TextureInfo *baseInfo = res->getTextureInfo(params.textureBase)) {
                    if (const resource::TextureInfo *overInfo = res->getTextureInfo(params.textureOver)) {
                        if (const resource::TextureInfo *pressInfo = res->getTextureInfo(params.texturePress)) {
                            texturesFound = true;
                        }
                    }
                }

                if (texturesFound) {
                    std::weak_ptr<StageInterface::Img9Slice> weakBase = base;
                    std::string overPath = std::string(params.textureOver);
                    std::string pressPath = std::string(params.texturePress);

                    auto baseLoaded = [weakBase, res, overPath, pressPath, onPress = std::move(params.onPress), sliceArgs = params.sliceArgs](const foundation::RenderTexturePtr &txBase) mutable {
                        auto overLoaded = [weakBase, res, overPath, pressPath, onPress = std::move(onPress), txBase, sliceArgs](const foundation::RenderTexturePtr &txOver) mutable {
                            auto pressLoaded = [weakBase, txBase, txOver, onPress = std::move(onPress), sliceArgs](const foundation::RenderTexturePtr &txPress) mutable {
                                if (auto base = weakBase.lock()) {
                                    base->setActionHandler([onPress = std::move(onPress), weakBase, txBase, txOver, txPress, sliceArgs](Action action, float x, float y) {
                                        if (auto base = weakBase.lock()) {
                                            if (action == Action::PRESS) {
                                                base->setTexture(txPress, sliceArgs);
                                            }
                                            if (action == Action::RELEASE) {
                                                base->setTexture(txBase, sliceArgs);
                                                if (onPress) {
                                                    onPress();
                                                }
                                            }
                                        }
                                    });
                                }
                            };

                            res->getOrLoadTexture(pressPath.data(), std::move(pressLoaded));
                        };
                        res->getOrLoadTexture(overPath.data(), std::move(overLoaded));
                    };
                    res->getOrLoadTexture(params.textureBase, std::move(baseLoaded));
                }
                
                return base;
            }
        };
    
        //---
    
        struct ImgSector {
            friend struct ImgSectorParams;
            
        public:
            std::shared_ptr<StageInterface::ImgCustom> img;
            ImgSector(const std::shared_ptr<StageInterface::ImgCustom> &m) : img(m) {}
            
            void setSector(float sectorStartDeg, float sectorEndDeg) {
                _sectorStartDeg = sectorStartDeg;
                _sectorEndDeg = sectorEndDeg;
                _dirty = true;
            }
            
        private:
            float _sectorStartDeg = 0;
            float _sectorEndDeg = 360;
            bool _dirty = true;
        };
        struct ImgSectorParams {
            const std::shared_ptr<StageInterface::Element> anchorTarget;
            const HorizontalAnchor anchorH = HorizontalAnchor::LEFT;
            const VerticalAnchor anchorV = VerticalAnchor::TOP;
            const math::vector2f anchorOffset = math::vector2f(0, 0);
            const char *texture = "";

            static auto make(StageInterface &stage, const std::optional<std::string> &name, const std::shared_ptr<StageInterface::Element> &parent, ImgSectorParams &&params) -> std::shared_ptr<ImgSector> {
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
                    std::shared_ptr<StageInterface::ImgCustom> img = stage.addImgCustom(std::nullopt, parent, ui::StageInterface::ImgCustomParams {
                        .anchorH = params.anchorH,
                        .anchorV = params.anchorV,
                        .anchorOffset = params.anchorOffset,
                        .texture = params.texture,
                        .layout = layout,
                        .shaderSource = shaderSrc
                    });
                    std::shared_ptr<ImgSector> result = std::make_shared<ImgSector>(img);
                    img->setSize(math::vector2f(math::scalar(info->width), math::scalar(info->height)));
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

        
    }
}

