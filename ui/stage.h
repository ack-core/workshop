
// TODO:
// + ImageSector

#pragma once
#include "foundation/platform.h"
#include "foundation/rendering.h"
#include "foundation/math.h"
#include "foundation/util.h"

#include "providers/resource_provider.h"
#include "providers/fontatlas_provider.h"

#include <memory>
#include <functional>

namespace ui {
    enum class Action {
        PRESS,
        MOVE,
        RELEASE
    };
    enum class Anchor {
        TOPSIDE_LEFTSIDE, TOPSIDE_LEFT, TOPSIDE_CENTER, TOPSIDE_RIGHT, TOPSIDE_RIGHTSIDE,
        TOP_LEFTSIDE, TOP_LEFT, TOP_CENTER, TOP_RIGHT, TOP_RIGHTSIDE,
        MIDDLE_LEFTSIDE, MIDDLE_LEFT, MIDDLE_CENTER, MIDDLE_RIGHT, MIDDLE_RIGHTSIDE,
        BOTTOM_LEFTSIDE, BOTTOM_LEFT, BOTTOM_CENTER, BOTTOM_RIGHT, BOTTOM_RIGHTSIDE,
        BOTTOMSIDE_LEFTSIDE, BOTTOMSIDE_LEFT, BOTTOMSIDE_CENTER, BOTTOMSIDE_RIGHT, BOTTOMSIDE_RIGHTSIDE
    };
    enum class TextAlign {
        LEFT,
        CENTER,
        RIGHT,
    };
    enum class FillType {
        NONE,
        STRETCH,
        REPEAT
    };

    inline const char *ANCHOR_NAMES[] = {
        "TOPSIDE_LEFTSIDE", "TOPSIDE_LEFT", "TOPSIDE_CENTER", "TOPSIDE_RIGHT", "TOPSIDE_RIGHTSIDE",
        "TOP_LEFTSIDE", "TOP_LEFT", "TOP_CENTER", "TOP_RIGHT", "TOP_RIGHTSIDE",
        "MIDDLE_LEFTSIDE", "MIDDLE_LEFT", "MIDDLE_CENTER", "MIDDLE_RIGHT", "MIDDLE_RIGHTSIDE",
        "BOTTOM_LEFTSIDE", "BOTTOM_LEFT", "BOTTOM_CENTER", "BOTTOM_RIGHT", "BOTTOM_RIGHTSIDE",
        "BOTTOMSIDE_LEFTSIDE", "BOTTOMSIDE_LEFT", "BOTTOMSIDE_CENTER", "BOTTOMSIDE_RIGHT", "BOTTOMSIDE_RIGHTSIDE"
    };
    inline const char *TEXT_ALIGN_NAMES[] = { "LEFT", "CENTER", "RIGHT" };
    inline const char *FILL_TYPE_NAMES[] = { "NONE", "STRETCH", "REPEAT" };

    // Enum value from description string named as in @names
    //
    template<typename T, std::size_t N> auto getEnum(const util::Description &desc, const char *name, const char *(&names)[N], T def) -> T {
        if (const std::string *value = desc.getString(name)) {
            for (std::size_t i = 0; i < N; i++) {
                if (*value == names[i]) {
                    return T(i);
                }
            }
        }
        return def;
    }

    // Interface provides 2D-ui as a tree of elements. Coordinates are in points (pixels / screen scale)
    //
    class StageInterface {
    public:
        static std::shared_ptr<StageInterface> instance(
            const foundation::PlatformInterfacePtr &platform,
            const foundation::RenderingInterfacePtr &rendering,
            const resource::ResourceProviderPtr &resourceProvider,
            const resource::FontAtlasProviderPtr &fontAtlasProvider
        );

        struct StatInfo {
            std::size_t totalElementsCount = 0;
            std::size_t topLevelElementsCount = 0;
            std::size_t pivotsCount = 0;
            std::size_t cropsCount = 0;
            std::size_t imagesCount = 0;
            std::size_t imgCustomsCount = 0;
            std::size_t img9SlicesCount = 0;
            std::size_t textLinesCount = 0;
            std::size_t textBlocksCount = 0;
            std::size_t drawCallsCount = 0;
        };

    public:
        struct Element {
            virtual auto getPosition() const -> const math::vector2f & = 0;
            virtual auto getSize() const -> const math::vector2f & = 0;
            virtual void setAnchor(const std::shared_ptr<Element> &target, Anchor anchor) = 0;
            virtual void setAnchorOffset(const math::vector2f &offset) = 0;
            virtual void setRotation(float angleDegrees) = 0;
            virtual auto getRotation() const -> float = 0;
            virtual void setScale(float scale) = 0;
            virtual auto getScale() const -> float = 0;
            virtual auto getChildByName(const char *name) -> std::shared_ptr<Element> = 0;
            virtual void clear() = 0;
            virtual auto get() -> std::shared_ptr<Element> = 0;

            template<typename T> auto getChildByName(const char *name) -> std::shared_ptr<T> {
                return std::dynamic_pointer_cast<T>(getChildByName(name));
            }
            virtual ~Element() = default;
        };
        struct Interactor : public virtual Element {
            virtual void setActionHandler(util::callback<void(ui::Action action, float x, float y)> &&handler) = 0;
            virtual void setStateHandler(util::callback<void(bool locked)> &&handler) = 0;
            virtual void setLocked(bool locked) = 0;
            virtual ~Interactor() = default;
        };
        struct Pivot : public virtual Element {
            virtual void setScreenPosition(const math::vector2f &position) = 0;
            virtual void setWorldPosition(const math::vector3f &position) = 0;
        };
        struct Crop : public virtual Element {
            virtual ~Crop() = default;
            virtual void setSize(const math::vector2f &size) = 0;
        };
        struct Image : public virtual Interactor {
            virtual ~Image() = default;
            virtual void setTexture(const char *texturePath) = 0;
            virtual void setTexture(const foundation::RenderTexturePtr &texture) = 0;
            virtual void setSize(const math::vector2f &size) = 0;
        };
        struct ImgCustom : public virtual Element {
            virtual ~ImgCustom() = default;
            virtual void setTexture(const char *texturePath) = 0;
            virtual void setTexture(const foundation::RenderTexturePtr &texture) = 0;
            virtual void setGeometry(foundation::RenderTopology topology, const void *data, std::uint32_t vcnt, const std::uint32_t *indexes = nullptr, std::uint32_t icnt = 0) = 0;
            virtual void setSize(const math::vector2f &size) = 0;
            virtual void setDrawHandler(util::callback<void(StageInterface::ImgCustom &)> &&handler) = 0;
        };
        struct Img9Slice : public virtual Interactor {
            virtual ~Img9Slice() = default;
            virtual void setTexture(const char *texturePath, const math::vector3f &sliceArgs) = 0;
            virtual void setTexture(const foundation::RenderTexturePtr &texture, const math::vector3f &sliceArgs) = 0;
            virtual void setSize(const math::vector2f &size) = 0;
        };
        struct TextLine : public virtual Element {
            virtual ~TextLine() = default;
            virtual void setText(const char *utf8text) = 0;
            virtual foundation::RenderTexturePtr getTexture() = 0;
        };
        struct TextBlock : public virtual Element {
            virtual ~TextBlock() = default;
            virtual void setText(const char *utf8text) = 0;
        };
        
    public:
        // Anchors
        // Element is aligned to parent (screen for top level), or to a sibling via Element::setAnchor
        // @anchor is VERTICAL_HORIZONTAL. LEFT/CENTER/RIGHT, TOP/MIDDLE/BOTTOM - inside the target. *SIDE - outside, next to the target edge
        // @offsetAndSize .xy moves element away from the aligned edge, .zw is size (zero is default: texture size for images)
        //
        struct PivotParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
        };
        struct CropParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
        };
        struct ImageParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
            const char *texture = "";
            const math::vector2f activeAreaOffsetAndRadius = math::vector2f(0.0f);    // x: padding of touchable rect inside element bounds, y: extra touchable distance around touchable rect
        };
        struct ImgCustomParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
            const char* texture = "";
            const foundation::InputLayout &layout;  // vertex layout of custom geometry
            const char *shaderSource = "";          // see RenderingInterface::createShader
        };
        struct Img9SliceParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
            const char *texture = "";
            const math::vector2f activeAreaOffsetAndRadius = math::vector2f(0.0f);
            const math::vector3f sliceArgs = math::vector3f(0, 0, 0);
            const FillType fill = FillType::STRETCH; // how center part is drawn
        };
        struct TextLineParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
            const std::uint8_t fontSize = 10;
            const math::color fontColor = math::color(1.0f, 1.0f, 1.0f, 1.0f);
            const math::color shadowColor = math::color(0.0f, 0.0f, 0.0f, 0.0f);
            const math::vector3f shadowOffsetAndBlur = math::vector3f(0.0f);
        };
        struct TextBlockParams {
            const Anchor anchor = Anchor::TOP_LEFT;
            const math::vector4f offsetAndSize = math::vector4f(0.0f);
            const TextAlign textAlign = TextAlign::LEFT;
            const std::uint8_t fontSize = 10;
            const math::color fontColor = math::color(1.0f, 1.0f, 1.0f, 1.0f);
            const math::color shadowColor = math::color(0.0f, 0.0f, 0.0f, 0.0f);
            const math::vector3f shadowOffsetAndBlur = math::vector3f(0.0f);
        };

    public:
        // Element makers by description 'type' (pivot, crop, image, img9slice, textline, textblock). Can be extended by user
        //
        std::unordered_map<std::string, std::shared_ptr<Element>(*)(StageInterface &stage, const std::shared_ptr<Element> &parent, const util::Description &desc)> uiElementMakers;

    public:
        virtual auto getPlatform() const -> const foundation::PlatformInterfacePtr & = 0;
        virtual auto getResourceProvider() const -> const resource::ResourceProviderPtr & = 0;
        virtual auto getStatistics() const -> const StatInfo & = 0;

        // Invisible element to group others. Can be positioned by anchor, in screen or in world
        // @parent        - parent element or nullptr. Top level element exists while returned pointer is held, child exists while parent exists
        // @params        - parameters (individual for each type)
        //
        virtual auto addPivot(const std::shared_ptr<Element> &parent, ui::StageInterface::PivotParams &&params) -> std::shared_ptr<Pivot> = 0;

        // Invisible element of @size. Children are drawn and touched only inside its rectangle
        // Crop rectangle is axis-aligned, so own rotation is ignored
        //
        virtual auto addCrop(const std::shared_ptr<Element> &parent, ui::StageInterface::CropParams &&params) -> std::shared_ptr<Crop> = 0;

        // Image with texture size
        // @return        - element or nullptr if texture doesn't exist
        //
        virtual auto addImage(const std::shared_ptr<Element> &parent, ui::StageInterface::ImageParams &&params) -> std::shared_ptr<Image> = 0;

        // Image drawn with custom shader and geometry in element space
        // Shader must have constants { m2x2 : float4, positionAndArgs : float4 } with element-to-pixels transform at the beginning
        // @return        - element or nullptr if shader or texture is invalid
        //
        virtual auto addImgCustom(const std::shared_ptr<Element> &parent, ui::StageInterface::ImgCustomParams &&params) -> std::shared_ptr<ImgCustom> = 0;

        // Resizable image from 9-slice texture
        // @return        - element or nullptr if texture doesn't exist
        //
        virtual auto addImg9Slice(const std::shared_ptr<Element> &parent, ui::StageInterface::Img9SliceParams &&params) -> std::shared_ptr<Img9Slice> = 0;

        // Single line text sized by its content
        //
        virtual auto addTextLine(const std::shared_ptr<Element> &parent, ui::StageInterface::TextLineParams &&params) -> std::shared_ptr<TextLine> = 0;

        // Multiline text wrapped into @size and aligned by @textAlign
        //
        virtual auto addTextBlock(const std::shared_ptr<Element> &parent, ui::StageInterface::TextBlockParams &&params) -> std::shared_ptr<TextBlock> = 0;

        // Add user-defined element. T must provide static T::make(stage, parent, params)
        //
        template<typename T> auto addExtensionElement(const std::shared_ptr<Element> &parent, T &&params) {
            return T::make(*this, parent, std::move(params));
        }

        // Element tree from ui template.
        // @parent        - any element or nullptr for top level tree. Tree is accessible by getElementByName only if parent is nullptr or named
        // @path          - template path without extension
        // @overrideRootName - name to use instead of template root name (empty - keep template name)
        // @return        - root element or nullptr if template is invalid or element with root name exists
        //
        virtual auto addTemplate(const std::shared_ptr<Element> &parent, const char *path, const std::string &overrideRootName = {}) -> std::shared_ptr<Element> = 0;

        // Get element added from template by its full name 'root.child.subchild'
        // @return        - element or nullptr if there is no such element
        //
        virtual auto getElementByName(const char *name) -> std::shared_ptr<Element> = 0;

        // Remove element added from template (with its subtree) by its full name 'root.child.subchild'
        // @return        - false if there is no such element
        //
        virtual bool removeElementByName(const char *name) = 0;

        // Keep extension wrapper alive as long as parent of its inner element
        //
        virtual void registerWrapper(const std::shared_ptr<Element> &wrapper) = 0;

        // Remove all elements
        //
        virtual void clear() = 0;

        // Remove released elements, update positions and draw
        //
        virtual void updateAndDraw(float dtSec) = 0;
        
    public:
        virtual ~StageInterface() = default;
    };
    
    using StageInterfacePtr = std::shared_ptr<StageInterface>;
    using ElementPtr = std::shared_ptr<StageInterface::Element>;
    using InteractorPtr = std::shared_ptr<StageInterface::Interactor>;
    using PivotPtr = std::shared_ptr<StageInterface::Pivot>;
    using CropPtr = std::shared_ptr<StageInterface::Crop>;
    using ImagePtr = std::shared_ptr<StageInterface::Image>;
    using Img9SlicePtr = std::shared_ptr<StageInterface::Img9Slice>;
    using TextLinePtr = std::shared_ptr<StageInterface::TextLine>;
    using TextBlockPtr = std::shared_ptr<StageInterface::TextBlock>;
}

