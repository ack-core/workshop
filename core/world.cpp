
#include "world.h"
#include <unordered_map>
#include <optional>

namespace core {
    class ObjectImpl;
    class CollisionNode;
}

namespace core {
    class WorldImpl : public WorldInterface, public std::enable_shared_from_this<WorldImpl> {
    public:
        WorldImpl(
            const foundation::PlatformInterfacePtr &platform,
            const resource::ResourceProviderPtr &resources,
            const core::SceneInterfacePtr &scene,
            const core::RaycastInterfacePtr &raycast,
            const core::SimulationInterfacePtr &simulation
        );
        ~WorldImpl() override;
        
    public:
        auto getObject(const char *name) -> ObjectPtr override;
        auto createObject(const char *prefabPath, std::uint64_t typeMask, const char *name) -> ObjectPtr override;
        void removeObject(const char *name) override;
        void update(float dtSec) override;
        auto getStatistics() const -> const StatInfo & override { return _statistics; }

        foundation::PlatformInterface &getPlatform() const { return *_platform; }
        resource::ResourceProvider &getResources() const { return *_resourceProvider; }
        core::SceneInterface &getScene() const { return *_scene; }
        core::RaycastInterface &getRaycast() const { return *_raycast; }
        core::SimulationInterface &getSimulation() const { return *_simulation; }
        
    public:
        const foundation::PlatformInterfacePtr _platform;
        const resource::ResourceProviderPtr _resourceProvider;
        const core::SceneInterfacePtr _scene;
        const core::RaycastInterfacePtr _raycast;
        const core::SimulationInterfacePtr _simulation;
        
        std::unordered_map<std::string, std::shared_ptr<ObjectImpl>> _namedObjects;
        std::unordered_map<std::uint64_t, std::shared_ptr<ObjectImpl>> _unnamedObjects;
        StatInfo _statistics;
    };
}

namespace core {
    static math::transform3f g_identity;
    static core::SimulationInterface::BodyPtr g_emptyBody;

    class ObjectNode {
    public:
        const WorldInterface::NodeType type;
        const ObjectNode *parent = nullptr;
        math::transform3f localTransform;
        math::transform3f worldTransform;
        std::string resourcePath;
        bool enabled = true;

        ObjectNode(WorldInterface::NodeType type) : type(type) {}
        virtual ~ObjectNode() = default;
        bool isEnabled() const { return enabled && (parent == nullptr || parent->isEnabled()); }
        virtual void loadResources(const std::shared_ptr<WorldImpl> &world, const std::weak_ptr<ObjectImpl> &objweak) = 0;
        virtual void unloadResources() = 0;
        virtual void setEnabled(bool enabled) = 0;
        virtual void setRaycastMask(std::uint64_t mask) {}
        virtual void setMeshEffect(const std::optional<std::uint8_t> &id, const math::vector3f &args) {}
        virtual void play(const char *animName, bool looped, ObjectImpl &obj, util::callback<void(WorldInterface::Object &)> &&completion);
        virtual void update(ObjectImpl &obj, float dtSec) = 0;

    protected:
        bool _enabled = true;
    };

    std::unique_ptr<ObjectNode> (*g_nodeConstructors[int(WorldInterface::NodeType::_count)])() = {};
    std::size_t getNextUniqueId() {
        static std::size_t nextId = 1000000000;
        return nextId++;
    }
}

namespace core {
    class ObjectImpl : public WorldInterface::Object, public std::enable_shared_from_this<ObjectImpl> {
    public:
        ObjectImpl(std::shared_ptr<WorldImpl> &&owner,  std::uint64_t id, const util::Description &objDesc, std::size_t mask);
        ~ObjectImpl() override {
            unloadResources();
        }
        
        std::uint64_t getId() const override {
            return _id;
        }
        std::uint64_t getTypeMask() const override {
            return _typeMask;
        }
        bool isLoaded() const override {
            return _loading == 0;
        }
        float getAnimScale() const {
            return _animScale;
        }
        
        void loadResources(util::callback<void(WorldInterface::Object &)> &&completion) override {
            _loadingCompletion = std::move(completion);
            _loading = int(_nodes.size());
            _resourcesRequested = true;
            const std::weak_ptr<ObjectImpl> weakself = weak_from_this();
            for (std::unique_ptr<ObjectNode> &node : _nodes) {
                node->loadResources(_owner, weakself);
            }
        }
        void unloadResources() override {
            _resourcesRequested = false;
            for (std::unique_ptr<ObjectNode> &node : _nodes) {
                node->unloadResources();
            }
        }
        void nodeLoadingComplete() {
            if (--_loading == 0) {
                _loadingCompletion.callAndReset(*this);
            }
        }
        void setCollisionNode(CollisionNode *ptr) {
            _collisionNode = ptr;
        }
        
        bool isNodeExist(const char *nodeName) const override;
        void setEnabled(bool enabled) override;
        void setEnabled(const char *nodeName, bool enabled) override;
        void setResourcePath(const char *nodeName, const char *path) override;
        void setRaycastMask(const char *nodeName, std::uint64_t mask) override;
        void setMeshEffect(const std::optional<std::uint8_t> &id, const math::vector3f &args) override;
        void setPosition(const math::vector3f &pos) override;
        void setTransform(const math::transform3f &trfm) override;
        void setPositionAndDirectionXZ(const math::vector3f &position, const math::vector3f &direction) override;
        void setLocalTransform(const char *nodeName, const math::transform3f &trfm) override;
        auto getLocalTransform(const char *nodeName) const -> const math::transform3f & override;
        auto getWorldTransform(const char *nodeName) const -> const math::transform3f & override;
        auto getWorldTransform() const -> const math::transform3f & override;
        auto getWorldPosition() const -> const math::vector3f override;
        void setVelocity(const math::vector3f &v) override;
        auto getVelocity() const -> const math::vector3f override;
        void setAnimationScale(float scale) override;
        void setImmovable(bool immovable) override;
        auto getCollisionBody() const -> const core::SimulationInterface::BodyPtr & override;
        
        void play(const char *name, bool looped, util::callback<void(WorldInterface::Object &)> &&completion) override;
        void update(float dtSec);
        
    private:
        std::size_t _id;
        std::size_t _typeMask;
        std::shared_ptr<WorldImpl> _owner;
        std::vector<std::unique_ptr<ObjectNode>> _nodes;
        std::unordered_map<std::string, std::size_t> _nameToNodeIndex;
        util::callback<void(WorldInterface::Object &)> _loadingCompletion;
        int _loading = 0;
        bool _resourcesRequested = false;
        float _animScale = 1.0f;
        CollisionNode *_collisionNode = nullptr;
    };
}

namespace core {
    void ObjectNode::play(const char *animName, bool looped, ObjectImpl &obj, util::callback<void(WorldInterface::Object &)> &&completion) {
        completion(obj);
    }
}

namespace core {
    class GroundMeshNode : public ObjectNode {
    public:
        GroundMeshNode(WorldInterface::NodeType type) : ObjectNode(type) {}
        
        void loadResources(const std::shared_ptr<WorldImpl> &world, const std::weak_ptr<ObjectImpl> &objweak) override {
            resource::ResourceProvider &res = world->getResources();
            res.getOrLoadGround(resourcePath.c_str(), [world, this, objweak, path = resourcePath](const foundation::RenderDataPtr &msh, const foundation::RenderTexturePtr &t, const resource::GroundMapDescription &desc) {
                if (auto object = objweak.lock()) {
                    if (msh && path == resourcePath) {
                        _objweak = objweak;
                        _mesh = world->getScene().addGroundMesh(msh, t);
                        _mesh->setEnabled(_enabled);
                        _vegetation.clear();

                        if (desc.vegetation.size()) {
                            const math::vector2i msize = math::vector2i(t->getWidth() + 1, t->getHeight() + 1);
                            for (const auto &vg : desc.vegetation) {
                                const math::vector3i margs = math::vector3i(msize.x, msize.y, vg.mapIndex);
                                if (vg.texture) {
                                    _vegetation.emplace_back(world->getScene().addVegetation(desc.map, margs, vg.description, vg.texture));
                                }
                                else if (vg.voxmesh.size()) {
                                    _vegetation.emplace_back(world->getScene().addVegetation(desc.map, margs, vg.description, vg.voxmesh));
                                }
                            }

                        }
                    }
                    object->nodeLoadingComplete();
                }
            });
        }
        void unloadResources() override {
            _mesh = nullptr;
            _vegetation.clear();
        }
        void setEnabled(bool enabled) override {
            _enabled = enabled;
            if (_mesh) {
                _mesh->setEnabled(enabled);
            }
        }
        void update(ObjectImpl &obj, float dtSec) override {
            if (_enabled && _mesh) {
                _mesh->setTransform(worldTransform);
                for (std::size_t i = 0; i < _vegetation.size(); i++) {
                    _vegetation[i]->setTransform(worldTransform);
                }
            }
        }
        
    private:
        std::weak_ptr<ObjectImpl> _objweak;
        std::vector<core::SceneInterface::VegetationPtr> _vegetation;
        core::SceneInterface::GroundMeshPtr _mesh;
    };
}


namespace core {
    class VoxelMeshNode : public ObjectNode {
    public:
        VoxelMeshNode(WorldInterface::NodeType type) : ObjectNode(type) {}
        
        void loadResources(const std::shared_ptr<WorldImpl> &world, const std::weak_ptr<ObjectImpl> &objweak) override {
            resource::ResourceProvider &res = world->getResources();
            res.getOrLoadVoxelMesh(resourcePath.c_str(), [world, this, objweak, path = resourcePath](const foundation::RenderDataPtr &data, const std::vector<std::uint32_t> &frameOffsets, const util::Description& desc) {
                if (auto object = objweak.lock()) {
                    if (data && path == resourcePath) {
                        _objweak = objweak;
                        _mesh = world->getScene().addVoxelMesh(data, frameOffsets, desc);
                        _mesh->setTransform(worldTransform);
                        _mesh->setEffect(_effectId, _effectArgs);
                        _mesh->setEnabled(_enabled);
                        _animations.clear();
                        _currentAnimation = nullptr;
                        _animComplete = {};
                        _animTimeSec = 0.0f;

                        if (const util::Description *anims = desc.getDescription("animations")) {
                            for (const auto &anim : anims->getVector3is()) {
                                _animations.emplace(anim.first, Animation { anim.second.x, float(anim.second.y - anim.second.x + 1), anim.second.z / 1000.0f });
                            }
                        }
                    }
                    object->nodeLoadingComplete();
                }
            });
        }
        void unloadResources() override {
            _mesh = nullptr;
            _animations.clear();
            _currentAnimation = nullptr;
            _animComplete = {};
            _animTimeSec = 0.0f;
        }
        void setEnabled(bool enabled) override {
            _enabled = enabled;
            if (_mesh) {
                _mesh->setEnabled(enabled);
            }
        }
        void setMeshEffect(const std::optional<std::uint8_t> &id, const math::vector3f &args) override {
            _effectId = id;
            _effectArgs = args;
            if (_mesh) {
                _mesh->setEffect(id, args);
            }
        }
        void play(const char *animName, bool looped, ObjectImpl &obj, util::callback<void(WorldInterface::Object &)> &&completion) override {
            _animTimeSec = 0.0f;
            const auto index = _animations.find(animName);
            if (index != _animations.end()) {
                _currentAnimation = &index->second;
                _animComplete = std::move(completion);
                _isLooped = looped;
            }
            else {
                _currentAnimation = nullptr;
                completion(obj);
            }
        }
        void update(ObjectImpl &obj, float dtSec) override {
            if (_enabled && _mesh) {
                _mesh->setTransform(worldTransform);

                if (_currentAnimation) {
                    float frameOffset = std::max(0.0f, _currentAnimation->frameCount * (_animTimeSec / _currentAnimation->timeLenSec));
                    if (frameOffset < _currentAnimation->frameCount) {
                        _mesh->setFrame(_currentAnimation->startFrame + int(frameOffset));
                    }
                    else if (_isLooped) {
                        _animComplete(*_objweak.lock());
                        _animTimeSec -= _currentAnimation->timeLenSec;
                    }
                    else {
                        _animComplete.callAndReset(*_objweak.lock());
                    }
                    _animTimeSec += dtSec * obj.getAnimScale();
                }
            }
        }
        
    private:
        struct Animation {
            int startFrame;
            float frameCount;
            float timeLenSec;
        };
        std::weak_ptr<ObjectImpl> _objweak;
        std::unordered_map<std::string, Animation> _animations;
        core::SceneInterface::VoxelMeshPtr _mesh;
        std::optional<std::uint8_t> _effectId;
        math::vector3f _effectArgs = {0.0f, 0.0f, 0.0f};
        const Animation *_currentAnimation = nullptr;
        float _animTimeSec = 0.0f;
        util::callback<void(WorldInterface::Object &)> _animComplete;
        bool _isLooped = false;
    };
}

namespace core {
    class ParticlesNode : public ObjectNode {
    public:
        ParticlesNode(WorldInterface::NodeType type) : ObjectNode(type) {}
        
        void loadResources(const std::shared_ptr<WorldImpl> &world, const std::weak_ptr<ObjectImpl> &objweak) override {
            resource::ResourceProvider &res = world->getResources();
            res.getOrLoadEmitter(resourcePath.c_str(), [world, this, objweak, path = resourcePath](const util::Description &desc, const foundation::RenderTexturePtr &m, const foundation::RenderTexturePtr &t) {
                if (auto object = objweak.lock()) {
                    if (m && desc.empty() == false && path == resourcePath) {
                        _particles = world->getScene().addParticles(t, m, desc);
                        _particles->setTransform(worldTransform);
                        _particles->setEnabled(_enabled);
                    }
                    object->nodeLoadingComplete();
                }
            });

        }
        void unloadResources() override {
            _particles = nullptr;
        }
        void setEnabled(bool enabled) override {
            _enabled = enabled;
            if (_particles) {
                _particles->setEnabled(enabled);
            }
        }
        void update(ObjectImpl &obj, float dtSec) override {
            if (_enabled && _particles) {
                _particles->setTransform(worldTransform);
                _particles->setTimings(_t, 0.0f, {});
                _t += dtSec;
            }
        }
        
    private:
        float _t = 0;
        core::SceneInterface::ParticlesPtr _particles;
    };
}
 
namespace core {
    class RaycastNode : public ObjectNode {
    public:
        RaycastNode(WorldInterface::NodeType type) : ObjectNode(type) {}

        void loadResources(const std::shared_ptr<WorldImpl> &world, const std::weak_ptr<ObjectImpl> &objweak) override {
            resource::ResourceProvider &res = world->getResources();
            res.getOrLoadDescription(resourcePath.c_str(), [world, this, objweak, path = resourcePath](const util::Description &desc) {
                if (auto object = objweak.lock()) {
                    if (desc.empty() == false && path == resourcePath) {
                        _shape =world->getRaycast().addShape(desc, object->getId(), _mask.value_or(object->getTypeMask()));
                        _shape->setTransform(worldTransform);
                        _shape->setEnabled(_enabled);
                    }
                    object->nodeLoadingComplete();
                }
            });
        }
        void unloadResources() override {
            _shape = nullptr;
        }
        void setEnabled(bool enabled) override {
            _enabled = enabled;
            if (_shape) {
                _shape->setEnabled(enabled);
            }
        }
        void setRaycastMask(std::uint64_t mask) override {
            _mask = mask;
            if (_shape) {
                _shape->setMask(mask);
            }
        }
        void update(ObjectImpl &obj, float dtSec) override {
            if (_enabled && _shape) {
                _shape->setTransform(worldTransform);
            }
        }
        
    private:
        core::RaycastInterface::ShapePtr _shape;
        std::optional<std::uint64_t> _mask;
    };
}

namespace core {
    class CollisionNode : public ObjectNode {
    public:
        core::SimulationInterface::BodyPtr body;
        
    public:
        CollisionNode(WorldInterface::NodeType type) : ObjectNode(type) {}

        void loadResources(const std::shared_ptr<WorldImpl> &world, const std::weak_ptr<ObjectImpl> &objweak) override {
            resource::ResourceProvider &res = world->getResources();
            res.getOrLoadDescription(resourcePath.c_str(), [world, this, objweak, path = resourcePath](const util::Description &desc) {
                if (auto object = objweak.lock()) {
                    if (desc.empty() == false && path == resourcePath) {
                        core::SimulationInterface::BodyPtr old = std::move(body);
                        body = world->getSimulation().addBody(desc);
                        body->setTransform(old ? old->getTransform() : worldTransform);
                        if (old) {
                            body->setVelocity(old->getVelocity());
                        }
                        body->setEnabled(_enabled);
                    }
                    object->setCollisionNode(this);
                    object->nodeLoadingComplete();
                }
            });
        }
        void unloadResources() override {
            body = nullptr;
        }
        void setEnabled(bool enabled) override {
            _enabled = enabled;
            if (body) {
                body->setEnabled(enabled);
            }
        }
        void update(ObjectImpl &obj, float dtSec) override {
            if (_enabled && body) {
                worldTransform = body->getTransform();
            }
        }
    };

}

namespace core {
    ObjectImpl::ObjectImpl(std::shared_ptr<WorldImpl> &&owner,  std::uint64_t id, const util::Description &objDesc, std::size_t mask) : _id(id), _typeMask(mask), _owner(std::move(owner)) {
        const std::map<std::string, const util::Description *> descs = objDesc.getDescriptions();
        CollisionNode *collision = nullptr;
        
        for (const auto &nodeDesc : descs) {
            if (const std::int64_t *type = nodeDesc.second->getInteger("type")) {
                if (g_nodeConstructors[*type]) {
                    _nameToNodeIndex.emplace(nodeDesc.first, _nodes.size());
                    _nodes.emplace_back(g_nodeConstructors[*type]());
                    const std::vector<math::vector4f> rows = nodeDesc.second->getVector4fs("transform");
                    _nodes.back()->localTransform = rows.size() == 4 ? math::transform3f(rows[0], rows[1], rows[2], rows[3]) : math::transform3f::identity();
                    if (const std::string *resourcePath = nodeDesc.second->getString("resourcePath")) {
                        _nodes.back()->resourcePath = *resourcePath;
                    }
                    else {
                        owner->getPlatform().logError("[ObjectImpl::ObjectImpl] Invalid resource path for = %s", nodeDesc.first.data());
                    }
                    if (const std::int64_t *parentIndex = nodeDesc.second->getInteger("parentIndex")) {
                        _nodes.back()->parent = _nodes[*parentIndex].get();
                        _nodes.back()->worldTransform = _nodes.back()->localTransform * _nodes[*parentIndex]->worldTransform;
                    }
                    else {
                        _nodes.back()->worldTransform = _nodes.back()->localTransform;
                    }
                    if (*type == std::int64_t(WorldInterface::NodeType::COLLISION)) {
                        if (collision == nullptr) {
                            collision = static_cast<CollisionNode *>(_nodes.back().get());
                        }
                        else {
                            owner->getPlatform().logError("[ObjectImpl::ObjectImpl] There can be only one collision node at the root");
                        }
                    }
                }
                else {
                    owner->getPlatform().logError("[ObjectImpl::ObjectImpl] Unknown object type = %d", int(*type));
                    break;
                }
            }
        }
    }
    bool ObjectImpl::isNodeExist(const char *nodeName) const {
        return _nameToNodeIndex.find(nodeName) != _nameToNodeIndex.end();
    }
    void ObjectImpl::setEnabled(bool enabled) {
        _nodes[0]->enabled = enabled;
        for (std::unique_ptr<ObjectNode> &node : _nodes) {
            node->setEnabled(node->isEnabled());
        }
    }
    void ObjectImpl::setEnabled(const char *nodeName, bool enabled) {
        const auto index = _nameToNodeIndex.find(nodeName);
        if (index != _nameToNodeIndex.end()) {
            _nodes[index->second]->enabled = enabled;
            for (std::unique_ptr<ObjectNode> &node : _nodes) {
                node->setEnabled(node->isEnabled());
            }
        }
    }
    void ObjectImpl::setResourcePath(const char *nodeName, const char *path) {
        const auto index = _nameToNodeIndex.find(nodeName);
        if (index != _nameToNodeIndex.end()) {
            _nodes[index->second]->resourcePath = path;
            if (_resourcesRequested) {
                _loading++;
                _nodes[index->second]->loadResources(_owner, weak_from_this());
            }
        }
    }
    void ObjectImpl::setRaycastMask(const char *nodeName, std::uint64_t mask) {
        const auto index = _nameToNodeIndex.find(nodeName);
        if (index != _nameToNodeIndex.end()) {
            _nodes[index->second]->setRaycastMask(mask);
        }
    }
    void ObjectImpl::setMeshEffect(const std::optional<std::uint8_t> &id, const math::vector3f &args) {
        for (std::unique_ptr<ObjectNode> &node : _nodes) {
            node->setMeshEffect(id, args);
        }
    }
    void ObjectImpl::setPosition(const math::vector3f &pos) {
        _nodes[0]->worldTransform.rv3 = pos.atv4start(1.0f).block;
        if (_collisionNode) {
            _collisionNode->body->setTransform(_nodes[0]->worldTransform);
            _collisionNode->body->setVelocity({0, 0, 0});
        }
    }
    void ObjectImpl::setTransform(const math::transform3f &trfm) {
        _nodes[0]->worldTransform = trfm;
        if (_collisionNode) {
            _collisionNode->body->setTransform(_nodes[0]->worldTransform);
            _collisionNode->body->setVelocity({0, 0, 0});
        }
    }
    void ObjectImpl::setPositionAndDirectionXZ(const math::vector3f &position, const math::vector3f &direction) {
        if (direction.xz.lengthSq() > std::numeric_limits<float>::epsilon()) {
            setTransform(math::transform3f::directionXZ({direction.x, 0.0f, direction.z}).translated(position));
        }
        else {
            setPosition(position);
        }
    }
    void ObjectImpl::setLocalTransform(const char *nodeName, const math::transform3f &trfm) {
        const auto index = _nameToNodeIndex.find(nodeName);
        if (index != _nameToNodeIndex.end()) {
            _nodes[index->second]->localTransform = trfm;
        }
    }
    const math::transform3f &ObjectImpl::getLocalTransform(const char *nodeName) const {
        const auto index = _nameToNodeIndex.find(nodeName);
        return index != _nameToNodeIndex.end() ? _nodes[index->second]->localTransform : g_identity;
    }
    const math::transform3f &ObjectImpl::getWorldTransform(const char *nodeName) const {
        const auto index = _nameToNodeIndex.find(nodeName);
        return index != _nameToNodeIndex.end() ? _nodes[index->second]->worldTransform : g_identity;
    }
    const math::transform3f &ObjectImpl::getWorldTransform() const {
        return _nodes[0]->worldTransform;
    }
    const math::vector3f ObjectImpl::getWorldPosition() const {
        return math::vector3f(_nodes[0]->worldTransform.m41, _nodes[0]->worldTransform.m42, _nodes[0]->worldTransform.m43);
    }
    void ObjectImpl::setVelocity(const math::vector3f &v) {
        if (_collisionNode) {
            _collisionNode->body->setVelocity(v);
        }
    }
    const math::vector3f ObjectImpl::getVelocity() const {
        if (_collisionNode) {
            return _collisionNode->body->getVelocity();
        }

        return {};
    }
    void ObjectImpl::setAnimationScale(float scale) {
        _animScale = scale;
    }
    void ObjectImpl::setImmovable(bool immovable) {
        if (_collisionNode) {
            _collisionNode->body->setMovable(!immovable);
        }
    }
    const core::SimulationInterface::BodyPtr &ObjectImpl::getCollisionBody() const {
        return _collisionNode ? _collisionNode->body : g_emptyBody;
    }
    void ObjectImpl::play(const char *name, bool looped, util::callback<void(WorldInterface::Object &)> &&completion) {
        const std::string src = name;
        const auto colonPos = src.find(':');
        const std::string nodeName = src.substr(0, colonPos);
        const std::string animName = colonPos != std::string::npos ? src.substr(colonPos + 1, std::string::npos) : std::string();
        const auto index = _nameToNodeIndex.find(nodeName);
        if (index != _nameToNodeIndex.end()) {
            _nodes[index->second]->play(animName.data(), looped, *this, std::move(completion));
        }
    }
    void ObjectImpl::update(float dtSec) {
        for (std::unique_ptr<ObjectNode> &node : _nodes) {
            node->worldTransform = node->parent ? node->localTransform * node->parent->worldTransform : node->worldTransform;
            node->update(*this, dtSec);
        }
    }
}

namespace core {
    WorldImpl::WorldImpl(
        const foundation::PlatformInterfacePtr &platform,
        const resource::ResourceProviderPtr &resources,
        const core::SceneInterfacePtr &scene,
        const core::RaycastInterfacePtr &raycast,
        const core::SimulationInterfacePtr &simulation
    )
    : _platform(platform)
    , _resourceProvider(resources)
    , _scene(scene)
    , _raycast(raycast)
    , _simulation(simulation)
    {
        g_nodeConstructors[int(WorldInterface::NodeType::GROUND)] = []() -> std::unique_ptr<ObjectNode> {
            return std::make_unique<GroundMeshNode>(WorldInterface::NodeType::GROUND);
        };
        g_nodeConstructors[int(WorldInterface::NodeType::VOXEL)] = []() -> std::unique_ptr<ObjectNode> {
            return std::make_unique<VoxelMeshNode>(WorldInterface::NodeType::VOXEL);
        };
        g_nodeConstructors[int(WorldInterface::NodeType::PARTICLES)] = []() -> std::unique_ptr<ObjectNode> {
            return std::make_unique<ParticlesNode>(WorldInterface::NodeType::PARTICLES);
        };
        g_nodeConstructors[int(WorldInterface::NodeType::RAYCAST)] = []() -> std::unique_ptr<ObjectNode> {
            return std::make_unique<RaycastNode>(WorldInterface::NodeType::RAYCAST);
        };
        g_nodeConstructors[int(WorldInterface::NodeType::COLLISION)] = []() -> std::unique_ptr<ObjectNode> {
            return std::make_unique<CollisionNode>(WorldInterface::NodeType::COLLISION);
        };
    }
    WorldImpl::~WorldImpl() {
    
    }
    WorldInterface::ObjectPtr WorldImpl::getObject(const char *name) {
        auto index = _namedObjects.find(name);
        if (index != _namedObjects.end()) {
            return index->second;
        }
        return nullptr;
    }
    WorldInterface::ObjectPtr WorldImpl::createObject(const char *prefabPath, std::uint64_t typeMask, const char *name) {
        const std::uint64_t newId = getNextUniqueId();
        const std::unique_ptr<util::Description> &desc =_resourceProvider->getPrefab(prefabPath);
        if (desc && desc->empty() == false) {
            if (name) {
                if (_namedObjects.find(name) == _namedObjects.end()) {
                    return _namedObjects.emplace(std::string(name), std::make_shared<ObjectImpl>(shared_from_this(), newId, *desc, typeMask)).first->second;
                }
                else {
                    _platform->logError("[WorldImpl::createObject] Object with name '%s' already exists in the world", name);
                }
            }
            else {
                return _unnamedObjects.emplace(newId, std::make_shared<ObjectImpl>(shared_from_this(), newId, *desc, typeMask)).first->second;
            }
        }
        else {
            _platform->logError("[WorldImpl::createObject] Prefab '%s' has no valid nodes", prefabPath);
        }
        return nullptr;
    }
    void WorldImpl::removeObject(const char *name) {
        _namedObjects.erase(name);
    }
    void WorldImpl::update(float dtSec) {
        _statistics = StatInfo {_namedObjects.size()};
        for (auto &item : _namedObjects) {
            item.second->update(dtSec);
            _statistics.loadedObjectsCount += item.second->isLoaded();
        }
        for (auto index = _unnamedObjects.begin(); index != _unnamedObjects.end(); ) {
            if (index->second.use_count() > 1) {
                index->second->update(dtSec);
                _statistics.unnamedObjectsCount++;
                _statistics.loadedObjectsCount += index->second->isLoaded();
                ++index;
            }
            else {
                index = _unnamedObjects.erase(index);
            }
        }
    }
}

namespace core {
    std::shared_ptr<WorldInterface> WorldInterface::instance(
        const foundation::PlatformInterfacePtr &platform,
        const resource::ResourceProviderPtr &resources,
        const core::SceneInterfacePtr &scene,
        const core::RaycastInterfacePtr &raycast,
        const core::SimulationInterfacePtr &simulation
    )
    {
        return std::make_shared<WorldImpl>(platform, resources, scene, raycast, simulation);
    }
}

