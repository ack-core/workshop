
#include "stage.h"
#include "foundation/layouts.h"

#include <list>
#include <memory>

namespace ui {
    struct DrawingInstance {
        math::vector4f positionAndSize;
        math::vector4f uvCoords;
        math::color color;
        math::vector4f m2x2; //[m11, m12, m21, m22] in pixels
        math::vector4f positionAndArgs; //[m31, m32, is R component only, 0] in pixels
    };

    math::vector2f sizeOrDefault(const math::vector4f &offsetAndSize, const math::vector2f &defaultSize) {
        return math::vector2f(offsetAndSize.z > 0.0f ? offsetAndSize.z : defaultSize.x, offsetAndSize.w > 0.0f ? offsetAndSize.w : defaultSize.y);
    }

    class StageFacility {
    public:
        virtual const foundation::PlatformInterfacePtr &getPlatform() const = 0;
        virtual const foundation::RenderingInterfacePtr &getRendering() const = 0;
        virtual const resource::ResourceProviderPtr &getResourceProvider() const = 0;
        virtual const resource::FontAtlasProviderPtr &getFontAtlasProvider() const = 0;
        virtual const foundation::RenderShaderPtr &getDefaultShader() const = 0;
        virtual ~StageFacility() = default;

    public:
        void setCropRect(const math::vector2f &lt, const math::vector2f &rb) {
            const float scale = getPlatform()->getScreenScale();
            cropLT = lt;
            cropRB = rb;
            getRendering()->setCullingRect(lt * scale, rb * scale);
        }

    public:
        StageInterface::StatInfo statistics;
        math::vector2f cropLT = math::vector2f(0, 0);
        math::vector2f cropRB = math::vector2f(0, 0);
    };
}

//---

namespace ui {
    class ElementImpl : public virtual StageInterface::Element, public std::enable_shared_from_this<ElementImpl> {
    public:
        ElementImpl(StageFacility &facility, const std::shared_ptr<Element> &parent) : _facility(facility), _parent(impl(parent)) {
            _facility.statistics.totalElementsCount++;
        }
        ~ElementImpl() override {
            _facility.statistics.totalElementsCount--;
        }

        static auto impl(const std::shared_ptr<Element> &element) -> std::shared_ptr<ElementImpl> {
            return element ? std::dynamic_pointer_cast<ElementImpl>(element->get()) : nullptr;
        }
        auto get() -> std::shared_ptr<Element> override {
            return shared_from_this();
        }
        
        void setAnchor(const std::shared_ptr<Element> &target, Anchor anchor) override {
            std::shared_ptr<ElementImpl> targetImpl = impl(target);

            if (targetImpl && targetImpl->_parent.lock() != _parent.lock()) {
                _facility.getPlatform()->logError("[ElementImpl::setAnchor] Target must be in same hierarchy level\n");
            }
            else if (targetImpl && targetImpl->_anchorTarget.lock().get() == this) {
                _facility.getPlatform()->logError("[ElementImpl::setAnchor] Cyclic anchor is not allowed\n");
            }
            else {
                _anchorTarget = targetImpl;
            }

            _anchor = anchor;
            _positionChanged = true;
        }
        void attachElement(const std::shared_ptr<ElementImpl> &element) {
            _attachedElements.emplace_back(Attached{element, element});
        }
        void detachElement(const std::shared_ptr<ElementImpl> &element) {
            _attachedElements.remove_if([&](const Attached &item) { return item.impl == element; });
        }
        auto getParent() const -> std::shared_ptr<ElementImpl> {
            return _parent.lock();
        }
        void registerWrapper(const ElementPtr &wrapper) {
            if (auto parent = _parent.lock()) {
                for (auto &item : parent->_attachedElements) {
                    if (item.impl.get() == this) {
                        item.owner = wrapper;
                    }
                }
            }
        }
        const math::vector2f &getPosition() const override {
            return _globalPosition;
        }
        const math::vector2f &getSize() const override {
            return _size;
        }
        void setAnchorOffset(const math::vector2f &offset) override {
            _anchorOffsets = offset;
            _positionChanged = true;
        }
        void setRotation(float angleDegrees) override {
            _rotation = angleDegrees;
            _positionChanged = true;
        }
        float getRotation() const override {
            return _rotation;
        }
        void setScale(float scale) override {
            _scale = scale;
            _positionChanged = true;
        }
        float getScale() const override {
            return _scale;
        }
        virtual void updateCoordinates() {
            const foundation::PlatformInterfacePtr &platform = _facility.getPlatform();
            math::vector2f lt = math::vector2f(0.0f, 0.0f);
            math::vector2f rb = math::vector2f(platform->getScreenWidth(), platform->getScreenHeight()) / platform->getScreenScale();
            
            if (auto target = _anchorTarget.lock()) {
                lt = target->_globalPosition;
                rb = target->_globalPosition + target->_size;

                if (target->_positionChanged) {
                    _positionChanged = true;
                }
            }
            else if (auto parent = _parent.lock()) {
                lt = parent->_globalPosition;
                rb = parent->_globalPosition + parent->_size;

                if (parent->_positionChanged) {
                    _positionChanged = true;
                }
            }

            const int h = int(_anchor) % 5;
            const int v = int(_anchor) / 5;

            if (h == 0) {
                _globalPosition.x = lt.x - _anchorOffsets.x - _size.x;
            }
            else if (h == 1) {
                _globalPosition.x = lt.x + _anchorOffsets.x;
            }
            else if (h == 2) {
                _globalPosition.x = lt.x + std::floor(0.5f * (rb.x - lt.x - _size.x)) + _anchorOffsets.x;
            }
            else if (h == 3) {
                _globalPosition.x = rb.x - _size.x - _anchorOffsets.x;
            }
            else {
                _globalPosition.x = rb.x + _anchorOffsets.x;
            }

            if (v == 0) {
                _globalPosition.y = lt.y - _anchorOffsets.y - _size.y;
            }
            else if (v == 1) {
                _globalPosition.y = lt.y + _anchorOffsets.y;
            }
            else if (v == 2) {
                _globalPosition.y = lt.y + std::floor(0.5f * (rb.y - lt.y - _size.y)) + _anchorOffsets.y;
            }
            else if (v == 3) {
                _globalPosition.y = rb.y - _size.y - _anchorOffsets.y;
            }
            else {
                _globalPosition.y = rb.y + _anchorOffsets.y;
            }

            updateTransform();

            for (auto &item : _attachedElements) {
                item.impl->updateCoordinates();
            }
        }
        void updateTransform() {
            const std::shared_ptr<ElementImpl> parent = _parent.lock();
            const math::vector2f center = 0.5f * _size;
            const math::vector2f position = parent ? _globalPosition - parent->_globalPosition : _globalPosition;
            const math::transform2f local = math::transform2f(0.0f).translated(-1.0f * center).scaled(math::vector2f(_scale)).rotated(_rotation * MATH_PI / 180.0f).translated(center + position);
            _globalTransform = parent ? local * parent->_globalTransform : local;
            _inverseTransform = _globalTransform.inverted();
        }
        void setTransform(DrawingInstance &instance, float isROnly) const {
            const math::transform2f t = _globalTransform.scaled(math::vector2f(_facility.getPlatform()->getScreenScale()));
            instance.m2x2 = math::vector4f(t.m11, t.m12, t.m21, t.m22);
            instance.positionAndArgs = math::vector4f(t.m31, t.m32, isROnly, 0.0f);
        }
        math::vector2f toLocal(float x, float y) const {
            return math::vector2f(x, y).transformed(_inverseTransform, true);
        }
        virtual bool onInteraction(ui::Action action, std::size_t id, float x, float y) {
            for (auto item = _attachedElements.rbegin(); item != _attachedElements.rend(); ++item) {
                if (item->impl->onInteraction(action, id, x, y)) {
                    return true;
                }
            }
            
            return false;
        }
        virtual void invalidate() {
            _positionChanged = true;

            for (auto &item : _attachedElements) {
                item.impl->invalidate();
            }
        }
        virtual void draw() {
            for (auto &item : _attachedElements) {
                item.impl->draw();
            }
        }
        void setName(const std::string &name) {
            _name = name;
        }
        auto getName() const -> const std::string & {
            return _name;
        }
        auto getChildByName(const char *name) -> std::shared_ptr<Element> override {
            for (const auto &item : _attachedElements) {
                if (item.impl->_name == name) {
                    return item.owner;
                }
                if (ElementPtr result = item.impl->getChildByName(name)) {
                    return result;
                }
            }
            return nullptr;
        }
        void clear() override {
            _attachedElements.clear();
        }

    protected:
        StageFacility &_facility;
        const std::weak_ptr<ElementImpl> _parent;
        std::string _name;

        math::vector2f _size = math::vector2f(0, 0);
        math::vector2f _globalPosition = math::vector2f(0, 0);
        math::vector2f _anchorOffsets = math::vector2f(0, 0);
        math::transform2f _globalTransform = math::transform2f(0.0f);
        math::transform2f _inverseTransform = math::transform2f(0.0f);
        float _rotation = 0.0f;
        float _scale = 1.0f;

        struct Attached {
            ElementPtr owner;
            std::shared_ptr<ElementImpl> impl;
        };
        std::list<Attached> _attachedElements;
        bool _positionChanged = false;

    private:
        std::weak_ptr<ElementImpl> _anchorTarget;
        Anchor _anchor = Anchor::TOP_LEFT;
    };
}

//---

namespace ui {
    class InteractorImpl : public ElementImpl, public virtual StageInterface::Interactor {
    public:
        InteractorImpl(StageFacility &facility, const std::shared_ptr<Element> &parent) : ElementImpl(facility, parent) {}
        ~InteractorImpl() override {}
        
        void setActiveArea(float offset, float radius) {
            _activeAreaOffset = offset;
            _activeAreaRadius = radius;
        }
        void setActionHandler(util::callback<void(ui::Action action, float x, float y)> &&handler) override {
            _actionHandler = std::move(handler);
        }
        void setStateHandler(util::callback<void(bool locked)> &&handler) override {
            _stateHandler = std::move(handler);
            if (_locked) {
                _stateHandler(true);
            }
        }
        void setLocked(bool locked) override {
            if (_locked != locked) {
                _locked = locked;
                _stateHandler(locked);
            }
        }
        bool onInteraction(ui::Action action, std::size_t id, float x, float y) override {
            if (ElementImpl::onInteraction(action, id, x, y)) {
                return true;
            }
            
            const math::vector2f local = toLocal(x, y);
            bool isInArea = false;
            const math::vector2f lt = math::vector2f(_activeAreaOffset, _activeAreaOffset);
            const math::vector2f rb = math::vector2f(_size.x - _activeAreaOffset, _size.y - _activeAreaOffset);

            if (local.x < lt.x) {
                if (local.y < lt.y) {
                    isInArea = local.distanceTo(lt) < _activeAreaRadius;
                }
                else if (local.y > rb.y) {
                    isInArea = local.distanceTo(math::vector2f(lt.x, rb.y)) < _activeAreaRadius;
                }
                else {
                    isInArea = std::fabs(local.x - lt.x) < _activeAreaRadius;
                }
            }
            else if (local.x > rb.x) {
                if (local.y < lt.y) {
                    isInArea = local.distanceTo(math::vector2f(rb.x, lt.y)) < _activeAreaRadius;
                }
                else if (local.y > rb.y) {
                    isInArea = local.distanceTo(rb) < _activeAreaRadius;
                }
                else {
                    isInArea = std::fabs(local.x - rb.x) < _activeAreaRadius;
                }
            }
            else {
                if (local.y < lt.y) {
                    isInArea = std::fabs(local.y - lt.y) < _activeAreaRadius;
                }
                else if (local.y > rb.y) {
                    isInArea = std::fabs(local.y - rb.y) < _activeAreaRadius;
                }
                else {
                    isInArea = true;
                }
            }

            if (isInArea && action == ui::Action::PRESS && _pointerId == foundation::INVALID_POINTER_ID) {
                _pointerId = id;
                _currentAction = action;

                if (_actionHandler && _locked == false) {
                    _actionHandler(action, x, y);
                    return true;
                }
            }
            if (action == ui::Action::MOVE && _pointerId == id) {
                _currentAction = action;
                
                if (_actionHandler && _locked == false) {
                    _actionHandler(action, x, y);
                    return true;
                }
            }
            if (action == ui::Action::RELEASE && _pointerId == id) {
                _pointerId = foundation::INVALID_POINTER_ID;
                _currentAction = action;

                if (_actionHandler && _locked == false) {
                    _actionHandler(action, x, y);
                    return true;
                }
            }
            
            return false;
        }
        
    protected:
        bool _locked = false;
        std::size_t _pointerId = foundation::INVALID_POINTER_ID;
        ui::Action _currentAction = ui::Action::RELEASE;
        
    private:
        float _activeAreaOffset = 0.0f;
        float _activeAreaRadius = 0.0f;
        
        util::callback<void(bool locked)> _stateHandler;
        util::callback<void(ui::Action action, float x, float y)> _actionHandler;
    };
}

//---

namespace ui {
    class PivotImpl : public ElementImpl, public StageInterface::Pivot {
    public:
        PivotImpl(StageFacility &facility, const std::shared_ptr<Element> &parent) : ElementImpl(facility, parent) {
            _facility.statistics.pivotsCount++;
        }
        ~PivotImpl() override {
            _facility.statistics.pivotsCount--;
        }
        
    public:
        void updateCoordinates() override {
            if (_state == CoordinateState::ANCHOR) {
                ElementImpl::updateCoordinates();
            }
            else {
                if (_state == CoordinateState::SCREEN) {
                    _globalPosition = _screenPosition;
                }
                else if (_state == CoordinateState::WORLD) {
                    math::vector4f tpos = math::vector4f(_worldPosition, 1.0f);
                    
                    tpos = tpos.transformed(_facility.getRendering()->getStdVPMatrix());
                    tpos.x /= tpos.w;
                    tpos.y /= tpos.w;
                    tpos.z /= tpos.w;
                    
                    if (tpos.z > 0.0f) {
                        const foundation::PlatformInterfacePtr &platform = _facility.getPlatform();
                        _globalPosition.x = (tpos.x + 1.0f) * 0.5f * platform->getScreenWidth() / platform->getScreenScale();
                        _globalPosition.y = (1.0f - tpos.y) * 0.5f * platform->getScreenHeight() / platform->getScreenScale();
                    }
                }

                updateTransform();

                for (auto &item : _attachedElements) {
                    item.impl->updateCoordinates();
                }
            }
        }
        void setScreenPosition(const math::vector2f &position) override {
            _state = CoordinateState::SCREEN;
            _screenPosition = position;
        }
        void setWorldPosition(const math::vector3f &position) override {
            _state = CoordinateState::WORLD;
            _worldPosition = position;
        }
        bool onInteraction(ui::Action action, std::size_t id, float x, float y) override {
            return ElementImpl::onInteraction(action, id, x, y);
        }
        
    private:
        enum class CoordinateState {
            ANCHOR = 0,
            SCREEN,
            WORLD
        }
        _state = CoordinateState::ANCHOR;
        
        math::vector2f _screenPosition = {0, 0};
        math::vector3f _worldPosition = {0, 0, 0};
    };
}

//---

namespace ui {
    class CropImpl : public ElementImpl, public StageInterface::Crop {
    public:
        CropImpl(StageFacility &facility, const std::shared_ptr<Element> &parent, const math::vector2f &size) : ElementImpl(facility, parent) {
            _facility.statistics.cropsCount++;
            _size = size;
        }
        ~CropImpl() override {
            _facility.statistics.cropsCount--;
        }

    public:
        void setSize(const math::vector2f &size) override {
            _size = size;
        }
        void setRotation(float angleDegrees) override {}
        bool onInteraction(ui::Action action, std::size_t id, float x, float y) override {
            const math::vector2f local = toLocal(x, y);
            const bool isInside = local.x >= 0.0f && local.y >= 0.0f && local.x < _size.x && local.y < _size.y;
            return (isInside || action != ui::Action::PRESS) && ElementImpl::onInteraction(action, id, x, y);
        }
        void draw() override {
            const math::vector2f prevLT = _facility.cropLT;
            const math::vector2f prevRB = _facility.cropRB;
            const math::vector2f cropLT = math::vector2f(0.0f, 0.0f).transformed(_globalTransform, true);
            const math::vector2f cropRB = _size.transformed(_globalTransform, true);
            const math::vector2f lt = math::vector2f(std::max(prevLT.x, cropLT.x), std::max(prevLT.y, cropLT.y));
            const math::vector2f rb = math::vector2f(std::min(prevRB.x, cropRB.x), std::min(prevRB.y, cropRB.y));

            _facility.setCropRect(lt, math::vector2f(std::max(lt.x, rb.x), std::max(lt.y, rb.y)));
            ElementImpl::draw();
            _facility.setCropRect(prevLT, prevRB);
        }
    };
}

//---

namespace ui {
    class ImageImpl : public InteractorImpl, public StageInterface::Image {
    public:
        ImageImpl(StageFacility &facility, const std::shared_ptr<Element> &parent, const math::vector2f &size) : InteractorImpl(facility, parent) {
            _facility.statistics.imagesCount++;
            _size = size;
        }
        ~ImageImpl() override {
            _facility.statistics.imagesCount--;
        }
        
    public:
        void setTexture(const char *texturePath) override {
            loadTexture(texturePath, true);
        }
        void loadTexture(const char *texturePath, bool resize) {
            _facility.getResourceProvider()->getOrLoadTexture(texturePath, [weak = weak_from_this(), resize](const foundation::RenderTexturePtr &texture) {
                if (auto self = std::static_pointer_cast<ImageImpl>(weak.lock())) {
                    if (resize) {
                        self->_size.x = float(texture->getWidth());
                        self->_size.y = float(texture->getHeight());
                    }
                    self->_texture = texture;
                }
            });
        }
        void setTexture(const foundation::RenderTexturePtr &texture) override {
            _size.x = float(texture->getWidth());
            _size.y = float(texture->getHeight());
            _texture = texture;
        }
        void setSize(const math::vector2f &size) override {
            _size = size;
        }
        void draw() override {
            const foundation::RenderingInterfacePtr &rendering = _facility.getRendering();

            if (_texture) {
                DrawingInstance instance;
                instance.positionAndSize = math::vector4f(0.0f, 0.0f, _size);
                instance.uvCoords = math::vector4f(_texture->getUVStart(), _texture->getUVStart() + _texture->getUVSize() * _size / math::vector2f(float(_texture->getWidth()), float(_texture->getHeight())));
                instance.color = math::vector4f(1.0f, 1.0f, 1.0f, 1.0f);
                setTransform(instance, 0.0f);

                rendering->applyTextures({{_texture, foundation::SamplerType::LINEAR}});
                rendering->draw(&instance, 1);
                _facility.statistics.drawCallsCount++;
                
                for (auto &item : _attachedElements) {
                    item.impl->draw();
                }
            }
        }
        
    private:
        foundation::RenderTexturePtr _texture;
    };
}

//---

namespace ui {
    class ImgCustomImpl : public ElementImpl, public StageInterface::ImgCustom {
    public:
        ImgCustomImpl(StageFacility &facility, const std::shared_ptr<Element> &parent, const math::vector2f &size, const foundation::RenderShaderPtr &shader) : ElementImpl(facility, parent), _shader(shader) {
            _facility.statistics.imgCustomsCount++;
            _size = size;
        }
        ~ImgCustomImpl() override {
            _facility.statistics.imgCustomsCount--;
        }
        
    public:
        void setTexture(const char *texturePath) override {
            std::string path = texturePath;
            _facility.getResourceProvider()->getOrLoadTexture(texturePath, [weak = weak_from_this(), path](const foundation::RenderTexturePtr &texture) {
                if (auto self = std::static_pointer_cast<ImgCustomImpl>(weak.lock())) {
                    self->_size.x = float(texture->getWidth());
                    self->_size.y = float(texture->getHeight());
                    self->_texture = texture;
                }
            });
        }
        void setTexture(const foundation::RenderTexturePtr &texture) override {
            _size.x = float(texture->getWidth());
            _size.y = float(texture->getHeight());
            _texture = texture;
        }
        void setGeometry(foundation::RenderTopology topology, const void *data, std::uint32_t vcnt, const std::uint32_t *indexes, std::uint32_t icnt) override {
            if (_shader) {
                const std::size_t vlen = vcnt * _shader->getInputLayout().getStride();
                _topology = topology;
                _vertexCount = vcnt;
                _vertexData = std::make_unique<std::uint8_t[]>(vlen);
                _indexData.resize(icnt);
                std::memcpy(_vertexData.get(), data, vlen);
                std::memcpy(_indexData.data(), indexes, icnt * sizeof(std::uint32_t));
            }
        }
        void setSize(const math::vector2f &size) override {
            _size = size;
        }
        void setDrawHandler(util::callback<void(StageInterface::ImgCustom &)> &&handler) override {
            _drawHandler = std::move(handler);
        }
        void draw() override {
            const foundation::RenderingInterfacePtr &rendering = _facility.getRendering();
            
            _drawHandler(*this);
            if (_shader && _texture && _vertexData) {
                DrawingInstance instance;
                setTransform(instance, 0.0f);
                rendering->applyShader(_shader, _topology, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED);
                rendering->applyShaderConstants(&instance.m2x2);
                rendering->applyTextures({{_texture, foundation::SamplerType::LINEAR}});
                rendering->draw(_vertexData.get(), _vertexCount, _indexData.data(), std::uint32_t(_indexData.size()));
                _facility.statistics.drawCallsCount++;
                
                rendering->applyShader(_facility.getDefaultShader(), foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED);
                for (auto &item : _attachedElements) {
                    item.impl->draw();
                }
            }
        }
        
    private:
        util::callback<void(StageInterface::ImgCustom &)> _drawHandler;
        foundation::RenderTexturePtr _texture;
        foundation::RenderShaderPtr _shader;
        foundation::RenderTopology _topology = foundation::RenderTopology::TRIANGLES;
        std::unique_ptr<std::uint8_t[]> _vertexData;
        std::uint32_t _vertexCount = 0;
        std::vector<std::uint32_t> _indexData;
    };
}

//---

namespace ui {
    class Img9SliceImpl : public InteractorImpl, public StageInterface::Img9Slice {
    public:
        Img9SliceImpl(StageFacility &facility, const std::shared_ptr<Element> &parent, const math::vector2f &size, FillType fill) : InteractorImpl(facility, parent), _fill(fill) {
            _facility.statistics.img9SlicesCount++;
            _size = size;
        }
        ~Img9SliceImpl() override {
            _facility.statistics.img9SlicesCount--;
        }
        
    public:
        void setTexture(const char *texturePath, const math::vector3f &sliceArgs) override {
            std::string path = texturePath;
            _facility.getResourceProvider()->getOrLoadTexture(texturePath, [weak = weak_from_this(), path, sliceArgs](const foundation::RenderTexturePtr &texture) {
                if (auto self = std::static_pointer_cast<Img9SliceImpl>(weak.lock())) {
                    self->_texture = texture;
                    self->_sliceArgs = sliceArgs;
                }
            });
        }
        void setTexture(const foundation::RenderTexturePtr &texture, const math::vector3f &sliceArgs) override {
            _texture = texture;
            _sliceArgs = sliceArgs;
        }
        void setSize(const math::vector2f &size) override {
            _size = math::vector2f(std::max(size.x, 2.0f * _sliceArgs.z), std::max(size.y, 2.0f * _sliceArgs.z));
        }
        void draw() override {
            const foundation::RenderingInterfacePtr &rendering = _facility.getRendering();
            
            if (_texture) {
                const int EGDE_REPEAT_MAX = 32;
                const int INSTANCES_MAX = EGDE_REPEAT_MAX * 4 + 4 + EGDE_REPEAT_MAX * EGDE_REPEAT_MAX;
                static DrawingInstance instances[INSTANCES_MAX];
                
                const math::vector2f rbSliceStart = math::vector2f(_size.x - _sliceArgs.z, _size.y - _sliceArgs.z);
                const math::vector2f txSliceSize = _sliceArgs.z / math::vector2f(float(_texture->getWidth()), float(_texture->getHeight()));

                math::vector2f edgeLeft = math::vector2f(_size.x - 2.0f * _sliceArgs.z, _size.y - 2.0f * _sliceArgs.z);
                math::vector2f edgeOffset = math::vector2f(_sliceArgs.z, _sliceArgs.z);

                instances[0].positionAndSize = math::vector4f(0, 0, _sliceArgs.z, _sliceArgs.z);
                instances[0].uvCoords = math::vector4f(0, 0, txSliceSize.x, txSliceSize.y);
                instances[1].positionAndSize = math::vector4f(rbSliceStart.x, 0, _sliceArgs.z, _sliceArgs.z);
                instances[1].uvCoords = math::vector4f(txSliceSize.x, 0, txSliceSize.x + txSliceSize.x, txSliceSize.y);
                instances[2].positionAndSize = math::vector4f(0, rbSliceStart.y, _sliceArgs.z, _sliceArgs.z);
                instances[2].uvCoords = math::vector4f(0, txSliceSize.y, txSliceSize.x, txSliceSize.y + txSliceSize.y);
                instances[3].positionAndSize = math::vector4f(rbSliceStart.x, rbSliceStart.y, _sliceArgs.z, _sliceArgs.z);
                instances[3].uvCoords = math::vector4f(txSliceSize.x, txSliceSize.y, txSliceSize.x + txSliceSize.x, txSliceSize.y + txSliceSize.y);
                int index = 4;
                
                if (_fill == FillType::STRETCH) {
                    instances[index].positionAndSize = math::vector4f(edgeOffset, edgeLeft);
                    instances[index++].uvCoords = math::vector4f(2.0f * txSliceSize, 2.0f * txSliceSize + math::vector2f(_sliceArgs.x / _texture->getWidth(), _sliceArgs.y / _texture->getHeight()));
                }
                else if (_fill == FillType::REPEAT) {
                    for (int iy = 0; iy < EGDE_REPEAT_MAX && iy * _sliceArgs.y < edgeLeft.y; iy++) {
                        const float repHeight = std::min(edgeLeft.y - iy * _sliceArgs.y, _sliceArgs.y);
                        for (int ix = 0; ix < EGDE_REPEAT_MAX && ix * _sliceArgs.x < edgeLeft.x; ix++) {
                            const float repWidth = std::min(edgeLeft.x - ix * _sliceArgs.x, _sliceArgs.x);
                            instances[index].positionAndSize = math::vector4f(edgeOffset + math::vector2f(ix * _sliceArgs.x, iy * _sliceArgs.y), math::vector2f(repWidth, repHeight));
                            instances[index++].uvCoords = math::vector4f(2.0f * txSliceSize, 2.0f * txSliceSize + math::vector2f(repWidth / _texture->getWidth(), repHeight / _texture->getHeight()));
                        }
                    }
                }
                
                for (int i = 0; i < EGDE_REPEAT_MAX && edgeLeft.x > 0.0f; i++) {
                    const float repWidth = std::min(edgeLeft.x, _sliceArgs.x);
                    instances[index].positionAndSize = math::vector4f(edgeOffset.x, 0, repWidth, _sliceArgs.z);
                    instances[index++].uvCoords = math::vector4f(2.0f * txSliceSize.x, 0, 2.0f * txSliceSize.x + (repWidth / _texture->getWidth()), txSliceSize.y);
                    instances[index].positionAndSize = math::vector4f(edgeOffset.x, rbSliceStart.y, repWidth, _sliceArgs.z);
                    instances[index++].uvCoords = math::vector4f(2.0f * txSliceSize.x, txSliceSize.y, 2.0f * txSliceSize.x + (repWidth / _texture->getWidth()), 2.0f * txSliceSize.y);
                    edgeLeft.x -= _sliceArgs.x;
                    edgeOffset.x += _sliceArgs.x;
                }
                for (int i = 0; i < EGDE_REPEAT_MAX && edgeLeft.y > 0.0f; i++) {
                    const float repHeight = std::min(edgeLeft.y, _sliceArgs.y);
                    instances[index].positionAndSize = math::vector4f(0, edgeOffset.y, _sliceArgs.z, repHeight);
                    instances[index++].uvCoords = math::vector4f(0, 2.0f * txSliceSize.y, txSliceSize.x, 2.0f * txSliceSize.y + (repHeight / _texture->getHeight()));
                    instances[index].positionAndSize = math::vector4f(rbSliceStart.x, edgeOffset.y, _sliceArgs.z, repHeight);
                    instances[index++].uvCoords = math::vector4f(txSliceSize.x, 2.0f * txSliceSize.y, 2.0f * txSliceSize.x, 2.0f * txSliceSize.y + (repHeight / _texture->getHeight()));
                    edgeLeft.y -= _sliceArgs.y;
                    edgeOffset.y += _sliceArgs.y;
                }
                const math::vector4f uvStart = math::vector4f(_texture->getUVStart(), _texture->getUVStart());
                const math::vector4f uvSize = math::vector4f(_texture->getUVSize(), _texture->getUVSize());

                for (int i = 0; i < index; i++) {
                    instances[i].uvCoords = uvStart + instances[i].uvCoords * uvSize;
                    instances[i].color = math::color(1.0f, 1.0f, 1.0f, 1.0f);
                    setTransform(instances[i], 0.0f);
                }
                
                rendering->applyTextures({{_texture, foundation::SamplerType::LINEAR}});
                rendering->draw(instances, index);
                _facility.statistics.drawCallsCount++;
                
                for (auto &item : _attachedElements) {
                    item.impl->draw();
                }
            }
        }
        
    private:
        foundation::RenderTexturePtr _texture;
        math::vector3f _sliceArgs;
        FillType _fill;
    };
}

//---

namespace ui {
    class TextLineImpl : public InteractorImpl, public StageInterface::TextLine {
    public:
        TextLineImpl(StageFacility &facility, const std::shared_ptr<Element> &parent) : InteractorImpl(facility, parent) {
            _facility.statistics.textLinesCount++;
        }
        ~TextLineImpl() override {
            _facility.statistics.textLinesCount--;
        }
        
    public:
        void setText(const char *utf8text) override {
            _size = _facility.getFontAtlasProvider()->getTextWidth(utf8text, _fontSize);
            _text = utf8text;
            _makeText();
        }
        
        foundation::RenderTexturePtr getTexture() override {
            return _textureWeak.lock();
        }
        
        void draw() override {
            auto fillInstances = [this](const std::vector<resource::FontCharInfo> &src, const math::color &color, const math::vector2f &offset, std::uint32_t &instanceCount) {
                float offsetX = offset.x;
                
                for (const auto &ch : src) {
                    if (ch.pxSize.x > std::numeric_limits<float>::epsilon()) {
                        _instances[instanceCount].positionAndSize = math::vector4f(offsetX + ch.lsb, ch.voffset + offset.y, ch.pxSize.x, ch.pxSize.y);
                        _instances[instanceCount].uvCoords = math::vector4f(ch.txLT, ch.txRB);
                        _instances[instanceCount].color = color;
                        setTransform(_instances[instanceCount], 1.0f);
                        instanceCount++;
                    }
                    
                    offsetX += ch.advance;
                }
            };
            
            if (_instances.empty() && _chars.size()) {
                if (_shadowColor.a > 0.0f && _shadow.size()) {
                    _instances.resize(2 * _shadow.size());
                }
                else {
                    _instances.resize(_chars.size());
                }
            }
            if (_instances.size()) {
                if (auto texture = _textureWeak.lock()) {
                    const foundation::RenderingInterfacePtr &rendering = _facility.getRendering();
                    
                    if (_positionChanged) {
                        _positionChanged = false;
                        _instanceCount = 0;

                        fillInstances(_shadow, _shadowColor, _shadowOffset, _instanceCount);
                        fillInstances(_chars, _fontColor, {}, _instanceCount);
                    }
                    if (_instanceCount) {
                        rendering->applyTextures({{texture, foundation::SamplerType::LINEAR}});
                        rendering->draw(_instances.data(), _instanceCount);
                        _facility.statistics.drawCallsCount++;
                    }
                }
                else {
                    _makeText();
                }
            }
            
            for (auto &item : _attachedElements) {
                item.impl->draw();
            }
        }
        
        void setFontParameters(const math::color &fontColor, std::uint8_t fontSize, const math::vector2f &shadowOffset, const math::color &shadowColor, std::uint8_t shadowBlur) {
            _fontSize = fontSize;
            _fontColor = fontColor;
            _shadowColor = shadowColor;
            _shadowOffset = shadowOffset;
            _shadowBlur = shadowBlur;
        }
        
    protected:
        void _makeText() {
            _instances.clear();
            _positionChanged = true;
            _textureWeak = _facility.getFontAtlasProvider()->getTextFontAtlas(_text.data(), _fontSize, 0, _chars);
            if (_shadowColor.a > 0.0f) {
                _textureWeak = _facility.getFontAtlasProvider()->getTextFontAtlas(_text.data(), _fontSize, 0, _shadow);
            }
        }
        
    protected:
        math::color _fontColor;
        std::uint8_t _fontSize = 0;
        math::color _shadowColor;
        math::vector2f _shadowOffset;
        std::uint8_t _shadowBlur = 0;
        std::string _text;
        std::weak_ptr<foundation::RenderTexture> _textureWeak;
        std::vector<resource::FontCharInfo> _chars;
        std::vector<resource::FontCharInfo> _shadow;
        std::vector<DrawingInstance> _instances;
        std::uint32_t _instanceCount = 0;
    };
}

//---

namespace ui {
    class TextBlockImpl : public TextLineImpl, public StageInterface::TextBlock {
    public:
        TextBlockImpl(StageFacility &facility, const std::shared_ptr<Element> &parent) : TextLineImpl(facility, parent) {
            _facility.statistics.textLinesCount--;
            _facility.statistics.textBlocksCount++;
        }
        ~TextBlockImpl() override {
            _facility.statistics.textLinesCount++;
            _facility.statistics.textBlocksCount--;
        }
        
    public:
        void setText(const char *utf8text) override {
            _text = utf8text;
            _makeText();
        }
        
        void setRectParameters(const math::vector2f &size, TextAlign align) {
            _size = size;
            _align = align;
        }
        
        void draw() override {
            auto fillInstances = [this](const std::vector<resource::FontCharInfo> &src, const math::color &color, const math::vector2f &offset, std::uint32_t &instanceCount) {
                float offsetX = offset.x;
                float offsetY = offset.y;
                std::size_t lineBreak = 0;
                
                for (std::size_t index = 0; index < src.size(); ) {
                    float lineTotalWidth = 0.0f;
                    float lineBreakWidth = 0.0f;
                    std::size_t li = index, skip = 0;
                    
                    for (; li < src.size(); li++) {
                        const resource::FontCharInfo &ch = src[li];
                        if (ch.u16ch == ' ') {
                            lineBreakWidth = lineTotalWidth;
                            lineBreak = li;
                            skip = 1;
                        }
                        if (ch.u16ch == '\n') {
                            lineBreakWidth = lineTotalWidth;
                            lineBreak = li;
                            skip = 1;
                            break;
                        }
                        if (_size.x < lineTotalWidth + ch.advance) {
                            if (skip == 0) {
                                lineBreakWidth = lineTotalWidth;
                                lineBreak = li;
                            }
                            break;
                        }
                        lineTotalWidth += ch.advance;
                    }
                    if (li == src.size()) {
                        lineBreakWidth = lineTotalWidth;
                        lineBreak = src.size();
                    }
                    if (_align == TextAlign::CENTER) {
                        offsetX += 0.5f * (_size.x - lineBreakWidth);
                    }
                    if (_align == TextAlign::RIGHT) {
                        offsetX += _size.x - lineBreakWidth;
                    }
                    for (std::size_t li = index; li < lineBreak; li++) {
                        const resource::FontCharInfo &ch = src[li];
                        if (ch.pxSize.x > std::numeric_limits<float>::epsilon()) {
                            _instances[instanceCount].positionAndSize = math::vector4f(offsetX + ch.lsb, ch.voffset + offsetY, ch.pxSize.x, ch.pxSize.y);
                            _instances[instanceCount].uvCoords = math::vector4f(ch.txLT, ch.txRB);
                            _instances[instanceCount].color = color;
                            setTransform(_instances[instanceCount], 1.0f);
                            instanceCount++;
                        }
                        offsetX += ch.advance;
                    }
                    lineBreak += skip;
                    if (index == lineBreak) {
                        break;
                    }
                    index = lineBreak;
                    offsetX = offset.x;
                    offsetY += float(_fontSize);
                }
            };
            
            if (_instances.empty() && _chars.size()) {
                if (_shadowColor.a > 0.0f && _shadow.size()) {
                    _instances.resize(2 * _shadow.size());
                }
                else {
                    _instances.resize(_chars.size());
                }
            }
            if (_instances.size()) { // TODO: common code with TextLine
                if (auto texture = _textureWeak.lock()) {
                    const foundation::RenderingInterfacePtr &rendering = _facility.getRendering();
                    
                    if (_positionChanged) {
                        _positionChanged = false;
                        _instanceCount = 0;

                        fillInstances(_shadow, _shadowColor, _shadowOffset, _instanceCount);
                        fillInstances(_chars, _fontColor, {}, _instanceCount);
                    }
                    if (_instanceCount) {
                        rendering->applyTextures({{texture, foundation::SamplerType::LINEAR}});
                        rendering->draw(_instances.data(), _instanceCount);
                        _facility.statistics.drawCallsCount++;
                    }
                }
                else {
                    _makeText();
                }
            }
            
            for (auto &item : _attachedElements) {
                item.impl->draw();
            }
        }
        
    private:
        TextAlign _align = TextAlign::LEFT;
    };
}


//---

namespace ui {
    class StageInterfaceImpl : public StageInterface, public StageFacility {
    public:
        StageInterfaceImpl(
            const foundation::PlatformInterfacePtr &platform,
            const foundation::RenderingInterfacePtr &rendering,
            const resource::ResourceProviderPtr &resourceProvider,
            const resource::FontAtlasProviderPtr &fontAtlasProvider
        );
        ~StageInterfaceImpl() override;
        
    public:
        const foundation::PlatformInterfacePtr &getPlatform() const override { return _platform; }
        const foundation::RenderingInterfacePtr &getRendering() const override { return _rendering; }
        const resource::ResourceProviderPtr &getResourceProvider() const override { return _resourceProvider; }
        const resource::FontAtlasProviderPtr &getFontAtlasProvider() const override { return _fontAtlasProvider; }
        const foundation::RenderShaderPtr &getDefaultShader() const override { return _uiShader; }

    public:
        auto getStatistics() const -> const StatInfo & override { return _statistics; }
        auto addPivot(const std::shared_ptr<Element> &parent, PivotParams &&params) -> std::shared_ptr<Pivot> override;
        auto addCrop(const std::shared_ptr<Element> &parent, CropParams &&params) -> std::shared_ptr<Crop> override;
        auto addImage(const std::shared_ptr<Element> &parent, ImageParams &&params) -> std::shared_ptr<Image> override;
        auto addImgCustom(const std::shared_ptr<Element> &parent, ui::StageInterface::ImgCustomParams &&params) -> std::shared_ptr<ImgCustom> override;
        auto addImg9Slice(const std::shared_ptr<Element> &parent, ui::StageInterface::Img9SliceParams &&params) -> std::shared_ptr<Img9Slice> override;
        auto addTextLine(const std::shared_ptr<Element> &parent, ui::StageInterface::TextLineParams &&params) -> std::shared_ptr<TextLine> override;
        auto addTextBlock(const std::shared_ptr<Element> &parent, ui::StageInterface::TextBlockParams &&params) -> std::shared_ptr<TextBlock> override;
        auto addTemplate(const std::shared_ptr<Element> &parent, const char *path, const std::string &overrideRootName) -> std::shared_ptr<Element> override;
        auto getElementByName(const char *name) -> std::shared_ptr<Element> override;
        bool removeElementByName(const char *name) override;
        void registerWrapper(const std::shared_ptr<Element> &wrapper) override;

        void clear() override;
        void updateAndDraw(float dtSec) override;
        
    private:
        const foundation::PlatformInterfacePtr _platform;
        const foundation::RenderingInterfacePtr _rendering;
        const resource::ResourceProviderPtr _resourceProvider;
        const resource::FontAtlasProviderPtr _fontAtlasProvider;
        
        foundation::EventHandlerToken _touchEventsToken;
        foundation::EventHandlerToken _resizeToken;
        foundation::RenderShaderPtr _uiShader;
        std::vector<std::shared_ptr<ElementImpl>> _topLevelElements;
        std::unordered_map<std::string, std::weak_ptr<Element>> _namedElements;
        std::unordered_map<std::string, ElementPtr> _topLevelNamedElements;
        std::unordered_map<std::string, foundation::RenderShaderPtr> _customShaders;
        StatInfo _statistics;
    };
    
    std::shared_ptr<StageInterface> StageInterface::instance(
        const foundation::PlatformInterfacePtr &platform,
        const foundation::RenderingInterfacePtr &rendering,
        const resource::ResourceProviderPtr &resourceProvider,
        const resource::FontAtlasProviderPtr &fontAtlasProvider
    )
    {
        return std::make_shared<StageInterfaceImpl>(platform, rendering, resourceProvider, fontAtlasProvider);
    }
}

namespace {
    const char *g_uiShaderSrc = R"(
        inout {
            color : float4
            args : float2
            texcoord : float2
        }
        vssrc {
            float2 screenTransform = float2(2.0, -2.0) / frame_rtBounds.xy;
            float2 vertexCoord = float2(repeat_ID & 0x1, repeat_ID >> 0x1);
            output_texcoord = _lerp(vertex_uv.xy, vertex_uv.zw, vertexCoord);
            vertexCoord = vertexCoord * vertex_position_size.zw + vertex_position_size.xy;
            vertexCoord = vertexCoord.x * vertex_m2x2.xy + vertexCoord.y * vertex_m2x2.zw + vertex_position_args.xy;
            output_position = float4(vertexCoord.xy * screenTransform + float2(-1.0, 1.0), 0.1, 1); //
            output_color = vertex_color;
            output_args = vertex_position_args.zw;
        }
        fssrc {
            float4 texcolor = _tex2d(0, input_texcoord);
            output_color[0] = input_color * _lerp(texcolor, float4(1.0, 1.0, 1.0, texcolor.r), input_args.x);
        }
    )";
}

namespace ui {
    StageInterfaceImpl::StageInterfaceImpl(
        const foundation::PlatformInterfacePtr &platform,
        const foundation::RenderingInterfacePtr &rendering,
        const resource::ResourceProviderPtr &resourceProvider,
        const resource::FontAtlasProviderPtr &fontAtlasProvider
    )
    : _platform(platform)
    , _rendering(rendering)
    , _resourceProvider(resourceProvider)
    , _fontAtlasProvider(fontAtlasProvider)
    , _touchEventsToken(nullptr)
    , _resizeToken(nullptr)
    {
        _resizeToken = _platform->addResizeHandler([this]() {
            for (const auto &topLevelElement : _topLevelElements) {
                topLevelElement->invalidate();
            }
        });

        _touchEventsToken = _platform->addPointerEventHandler([this](const foundation::PlatformPointerEventArgs &args) {
            ui::Action action = ui::Action::RELEASE;
            
            if (args.type == foundation::PlatformPointerEventArgs::EventType::START) {
                action = ui::Action::PRESS;
            }
            if (args.type == foundation::PlatformPointerEventArgs::EventType::MOVE) {
                action = ui::Action::MOVE;
            }
            
            for (auto topLevelElement = _topLevelElements.rbegin(); topLevelElement != _topLevelElements.rend(); ++topLevelElement) {
                if ((*topLevelElement)->onInteraction(action, args.pointerID, args.coordinateX / _platform->getScreenScale(), args.coordinateY / _platform->getScreenScale())) {
                    return true;
                }
            }
            
            return false;
        });

        uiElementMakers["pivot"] = [](StageInterface &stage, const ElementPtr &parent, const util::Description &desc) -> ElementPtr {
            return stage.addPivot(parent, PivotParams {
                .anchor = getEnum(desc, "anchor", ANCHOR_NAMES, Anchor::TOP_LEFT),
                .offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f)),
            });
        };
        uiElementMakers["crop"] = [](StageInterface &stage, const ElementPtr &parent, const util::Description &desc) -> ElementPtr {
            return stage.addCrop(parent, CropParams {
                .anchor = getEnum(desc, "anchor", ANCHOR_NAMES, Anchor::TOP_LEFT),
                .offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f)),
            });
        };
        uiElementMakers["image"] = [](StageInterface &stage, const ElementPtr &parent, const util::Description &desc) -> ElementPtr {
            return stage.addImage(parent, ImageParams {
                .anchor = getEnum(desc, "anchor", ANCHOR_NAMES, Anchor::TOP_LEFT),
                .offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f)),
                .texture = desc.getString("texture", "").c_str(),
                .activeAreaOffsetAndRadius = desc.getVector2f("activeAreaOffsetAndRadius", math::vector2f(0.0f)),
            });
        };
        uiElementMakers["img9slice"] = [](StageInterface &stage, const ElementPtr &parent, const util::Description &desc) -> ElementPtr {
            return stage.addImg9Slice(parent, Img9SliceParams {
                .anchor = getEnum(desc, "anchor", ANCHOR_NAMES, Anchor::TOP_LEFT),
                .offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f)),
                .texture = desc.getString("texture", "").c_str(),
                .activeAreaOffsetAndRadius = desc.getVector2f("activeAreaOffsetAndRadius", math::vector2f(0.0f)),
                .sliceArgs = desc.getVector3f("sliceArgs", math::vector3f(0.0f)),
                .fill = getEnum(desc, "fill", FILL_TYPE_NAMES, FillType::STRETCH),
            });
        };
        uiElementMakers["textline"] = [](StageInterface &stage, const ElementPtr &parent, const util::Description &desc) -> ElementPtr {
            return stage.addTextLine(parent, TextLineParams {
                .anchor = getEnum(desc, "anchor", ANCHOR_NAMES, Anchor::TOP_LEFT),
                .offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f)),
                .fontSize = std::uint8_t(desc.getInteger("fontSize", 10)),
                .fontColor = desc.getVector4f("fontColor", math::vector4f(1.0f)),
                .shadowColor = desc.getVector4f("shadowColor", math::vector4f(0.0f)),
                .shadowOffsetAndBlur = desc.getVector3f("shadowOffsetAndBlur", math::vector3f(0.0f)),
            });
        };
        uiElementMakers["textblock"] = [](StageInterface &stage, const ElementPtr &parent, const util::Description &desc) -> ElementPtr {
            return stage.addTextBlock(parent, TextBlockParams {
                .anchor = getEnum(desc, "anchor", ANCHOR_NAMES, Anchor::TOP_LEFT),
                .offsetAndSize = desc.getVector4f("offsetAndSize", math::vector4f(0.0f)),
                .textAlign = getEnum(desc, "textAlign", TEXT_ALIGN_NAMES, TextAlign::LEFT),
                .fontSize = std::uint8_t(desc.getInteger("fontSize", 10)),
                .fontColor = desc.getVector4f("fontColor", math::vector4f(1.0f)),
                .shadowColor = desc.getVector4f("shadowColor", math::vector4f(0.0f)),
                .shadowOffsetAndBlur = desc.getVector3f("shadowOffsetAndBlur", math::vector3f(0.0f)),
            });
        };
    }

    StageInterfaceImpl::~StageInterfaceImpl() {
        _platform->removeEventHandler(_touchEventsToken);
        _platform->removeEventHandler(_resizeToken);
    }
    
    std::shared_ptr<StageInterface::Pivot> StageInterfaceImpl::addPivot(const std::shared_ptr<Element> &parent, PivotParams &&params) {
        std::shared_ptr<PivotImpl> result = std::make_shared<PivotImpl>(*this, parent);
        result->setAnchor(nullptr, params.anchor);
        result->setAnchorOffset(params.offsetAndSize.xy);
        
        if (parent == nullptr) {
            _topLevelElements.emplace_back(result);
        }
        else {
            ElementImpl::impl(parent)->attachElement(result);
        }
        
        return result;
    }

    std::shared_ptr<StageInterface::Crop> StageInterfaceImpl::addCrop(const std::shared_ptr<Element> &parent, CropParams &&params) {
        std::shared_ptr<CropImpl> result = std::make_shared<CropImpl>(*this, parent, sizeOrDefault(params.offsetAndSize, math::vector2f(100.0f, 100.0f)));
        result->setAnchor(nullptr, params.anchor);
        result->setAnchorOffset(params.offsetAndSize.xy);

        if (parent == nullptr) {
            _topLevelElements.emplace_back(result);
        }
        else {
            ElementImpl::impl(parent)->attachElement(result);
        }

        return result;
    }

    std::shared_ptr<StageInterface::Image> StageInterfaceImpl::addImage(const std::shared_ptr<Element> &parent, ImageParams &&params) {
        std::shared_ptr<ImageImpl> result;
        
        if (const resource::TextureInfo *info = _resourceProvider->getTextureInfo(params.texture)) {
            result = std::make_shared<ImageImpl>(*this, parent, sizeOrDefault(params.offsetAndSize, math::vector2f(float(info->width), float(info->height))));
            result->setAnchor(nullptr, params.anchor);
            result->setAnchorOffset(params.offsetAndSize.xy);
            result->setActiveArea(params.activeAreaOffsetAndRadius.x, params.activeAreaOffsetAndRadius.y);
            result->loadTexture(params.texture, false);
            
            if (parent == nullptr) {
                _topLevelElements.emplace_back(result);
            }
            else {
                ElementImpl::impl(parent)->attachElement(result);
            }
        }
        else {
            _platform->logError("[StageInterfaceImpl::addImage] '%s' is not existing texture\n", params.texture);
        }
        
        return result;
    }
    
    std::shared_ptr<StageInterface::ImgCustom> StageInterfaceImpl::addImgCustom(const std::shared_ptr<Element> &parent, ui::StageInterface::ImgCustomParams &&params) {
        std::shared_ptr<ImgCustomImpl> result;
        
        const foundation::RenderShaderPtr shader = _rendering->createShader(params.shaderSource, params.layout);

        if (shader && shader->getConstBufferLength() < 2 * sizeof(math::vector4f)) {
            _platform->logError("[StageInterfaceImpl::addImgCustom] Shader must have m2x2 and positionAndArgs constants\n");
        }
        else if (shader) {
            if (const resource::TextureInfo *info = _resourceProvider->getTextureInfo(params.texture)) {
                result = std::make_shared<ImgCustomImpl>(*this, parent, sizeOrDefault(params.offsetAndSize, math::vector2f(float(info->width), float(info->height))), shader);
                result->setAnchor(nullptr, params.anchor);
                result->setAnchorOffset(params.offsetAndSize.xy);
                result->setTexture(params.texture);
                
                if (parent == nullptr) {
                    _topLevelElements.emplace_back(result);
                }
                else {
                    ElementImpl::impl(parent)->attachElement(result);
                }
            }
            else {
                _platform->logError("[StageInterfaceImpl::addImgCustom] '%s' is not existing texture\n", params.texture);
            }
        }
        
        return result;

    }
    
    std::shared_ptr<StageInterface::Img9Slice> StageInterfaceImpl::addImg9Slice(const std::shared_ptr<Element> &parent, ui::StageInterface::Img9SliceParams &&params) {
        std::shared_ptr<Img9SliceImpl> result;
        
        if (const resource::TextureInfo *info = _resourceProvider->getTextureInfo(params.texture)) {
            result = std::make_shared<Img9SliceImpl>(*this, parent, sizeOrDefault(params.offsetAndSize, math::vector2f(float(info->width), float(info->height))), params.fill);
            result->setAnchor(nullptr, params.anchor);
            result->setAnchorOffset(params.offsetAndSize.xy);
            result->setActiveArea(params.activeAreaOffsetAndRadius.x, params.activeAreaOffsetAndRadius.y);
            result->setTexture(params.texture, params.sliceArgs);
            
            if (parent == nullptr) {
                _topLevelElements.emplace_back(result);
            }
            else {
                ElementImpl::impl(parent)->attachElement(result);
            }
        }
        else {
            _platform->logError("[StageInterfaceImpl::addImg9Slice] '%s' is not existing texture\n", params.texture);
        }
        
        return result;
    }

    std::shared_ptr<StageInterface::TextLine> StageInterfaceImpl::addTextLine(const std::shared_ptr<Element> &parent, ui::StageInterface::TextLineParams &&params) {
        std::shared_ptr<TextLineImpl> result = std::make_shared<TextLineImpl>(*this, parent);
        result->setAnchor(nullptr, params.anchor);
        result->setAnchorOffset(params.offsetAndSize.xy);
        result->setFontParameters(params.fontColor, params.fontSize, params.shadowOffsetAndBlur.xy, params.shadowColor, std::uint8_t(params.shadowOffsetAndBlur.z));

        if (parent == nullptr) {
            _topLevelElements.emplace_back(result);
        }
        else {
            ElementImpl::impl(parent)->attachElement(result);
        }

        return result;
    }
    
    std::shared_ptr<StageInterface::TextBlock> StageInterfaceImpl::addTextBlock(const std::shared_ptr<Element> &parent, ui::StageInterface::TextBlockParams &&params) {
        std::shared_ptr<TextBlockImpl> result = std::make_shared<TextBlockImpl>(*this, parent);
        result->setAnchor(nullptr, params.anchor);
        result->setAnchorOffset(params.offsetAndSize.xy);
        result->setFontParameters(params.fontColor, params.fontSize, params.shadowOffsetAndBlur.xy, params.shadowColor, std::uint8_t(params.shadowOffsetAndBlur.z));
        result->setRectParameters(sizeOrDefault(params.offsetAndSize, math::vector2f(100.0f, 100.0f)), params.textAlign);

        if (parent == nullptr) {
            _topLevelElements.emplace_back(result);
        }
        else {
            ElementImpl::impl(parent)->attachElement(result);
        }

        return result;
    }
    
    std::shared_ptr<StageInterface::Element> StageInterfaceImpl::getElementByName(const char *name) {
        auto index = _namedElements.find(name);
        return index != _namedElements.end() ? index->second.lock() : nullptr;
    }

    bool StageInterfaceImpl::removeElementByName(const char *name) {
        const std::shared_ptr<ElementImpl> impl = ElementImpl::impl(getElementByName(name));
        if (impl == nullptr) {
            return false;
        }

        if (const std::shared_ptr<ElementImpl> parent = impl->getParent()) {
            parent->detachElement(impl);
        }
        else {
            _topLevelNamedElements.erase(name);
        }

        const std::string prefix = std::string(name) + ".";
        std::erase_if(_namedElements, [&](const auto &item) { return item.first == name || item.first.starts_with(prefix); });
        return true;
    }

    void StageInterfaceImpl::registerWrapper(const std::shared_ptr<Element> &wrapper) {
        if (std::shared_ptr<ElementImpl> impl = ElementImpl::impl(wrapper)) {
            impl->registerWrapper(wrapper);
        }
    }

    std::shared_ptr<StageInterface::Element> StageInterfaceImpl::addTemplate(const std::shared_ptr<Element> &parent, const char *path, const std::string &overrideRootName) {
        const std::unique_ptr<util::Description> &desc = _resourceProvider->getPrefab(path);
        if (desc == nullptr) {
            return nullptr;
        }

        const std::shared_ptr<ElementImpl> parentImpl = ElementImpl::impl(parent);
        const bool global = parentImpl == nullptr || !parentImpl->getName().empty();
        const std::string prefix = parentImpl && global ? parentImpl->getName() + "." : "";
        const std::map<std::string, const util::Description *> descs = desc->getDescriptions();
        std::unordered_map<std::string, ElementPtr> made;
        ElementPtr root;

        for (const auto &elementDesc : descs) {
            if (const std::string *type = elementDesc.second->getString("type")) {
                const std::string localName = overrideRootName.empty() ? elementDesc.first : overrideRootName + elementDesc.first.substr(std::min(elementDesc.first.find('.'), elementDesc.first.size()));
                const std::string name = prefix + localName;
                const std::size_t dot = localName.rfind('.');
                const bool isRoot = dot == std::string::npos;

                if (isRoot && global && getElementByName(name.data())) {
                    _platform->logError("[StageInterfaceImpl::addTemplate] Element '%s' already exists", name.data());
                    return nullptr;
                }

                const ElementPtr elementParent = isRoot ? parent : made[localName.substr(0, dot)];
                const auto maker = uiElementMakers.find(*type);
                ElementPtr element;

                if (maker != uiElementMakers.end()) {
                    element = maker->second(*this, elementParent, *elementDesc.second);
                }
                if (std::shared_ptr<ElementImpl> impl = ElementImpl::impl(element)) {
                    impl->setName(name);
                    made[localName] = element;
                    if (global) {
                        _namedElements[name] = element;
                    }
                    if (isRoot) {
                        if (parent == nullptr) {
                            _topLevelNamedElements[name] = element;
                        }
                        root = element;
                    }
                }
                else {
                    _platform->logError("[StageInterfaceImpl::addTemplate] Unable to make '%s' of type = %s", elementDesc.first.data(), type->data());
                    break;
                }
            }
        }

        return root;
    }

    void StageInterfaceImpl::clear() {
        _topLevelElements.clear();
        _namedElements.clear();
        _topLevelNamedElements.clear();
    }

    void StageInterfaceImpl::updateAndDraw(float dtSec) {
        util::cleanupUnused(_topLevelElements);
        statistics.drawCallsCount = 0;

        if (_uiShader == nullptr) {
            _uiShader = _rendering->createShader(g_uiShaderSrc, layouts::VTXUIUV);
        }
        
        _rendering->forTarget(nullptr, nullptr, std::nullopt, [&](foundation::RenderingInterface &rendering) {
            rendering.applyShader(_uiShader, foundation::RenderTopology::TRIANGLESTRIP, foundation::BlendType::MIXING, foundation::DepthBehavior::DISABLED);
            for (const auto &topLevelElement : _topLevelElements) {
                topLevelElement->updateCoordinates();
            }
            cropLT = math::vector2f(0.0f, 0.0f);
            cropRB = math::vector2f(_platform->getScreenWidth(), _platform->getScreenHeight()) / _platform->getScreenScale();
            for (const auto &topLevelElement : _topLevelElements) {
                topLevelElement->draw();
            }
        });

        statistics.topLevelElementsCount = _topLevelElements.size();
        _statistics = statistics;
    }
    
}
