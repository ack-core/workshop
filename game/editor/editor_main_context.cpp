
#include "editor_main_context.h"
#include "utils.h"
#include <list>

namespace game {
    std::shared_ptr<EditorNode> (*EditorNode::makeByType[std::size_t(core::WorldInterface::NodeType::_count)])(std::size_t typeIndex) = {nullptr};
    
    namespace {
        std::size_t g_unknownPrefabIndex = 0;
        std::size_t g_unknownNodeIndex = 0;
    
        std::string getNextUnknownName(core::WorldInterface::NodeType type) {
            if (type == core::WorldInterface::NodeType::PREFAB) {
                return "p" + std::to_string(g_unknownPrefabIndex++);
            }
            else {
                return "new" + std::to_string(g_unknownNodeIndex++);
            }
        }
    }
    
    EditorMainContext::EditorMainContext(API &&api, CameraAccessInterface &cameraAccess) : _api(std::move(api)), _cameraAccess(cameraAccess) {
        _handlers["editor.createNode"] = &EditorMainContext::_createNode;
        _handlers["editor.deleteNode"] = &EditorMainContext::_deleteNode;
        _handlers["editor.selectNode"] = &EditorMainContext::_selectNode;
        _handlers["editor.renameNode"] = &EditorMainContext::_renameNode;
        _handlers["editor.moveNode"] = &EditorMainContext::_moveNode;
        _handlers["editor.enableNode"] = &EditorMainContext::_enableNode;
        _handlers["editor.clearNodeSelection"] = &EditorMainContext::_clearNodeSelection;
        _handlers["editor.startEditing"] = &EditorMainContext::_startEditing;
        _handlers["editor.stopEditing"] = &EditorMainContext::_stopEditing;
        _handlers["editor.resource.save"] = &EditorMainContext::_stopEditing;
        _handlers["editor.centerOnObject"] = &EditorMainContext::_centerOnObject;
        _handlers["editor.axisSwitch"] = &EditorMainContext::_axisSwitch;
        _handlers["editor.wireframeSwitch"] = &EditorMainContext::_wireframeSwitch;
        _handlers["editor.updateSwitch"] = &EditorMainContext::_updateSwitch;
        
        _editorEventsToken = _api.platform->addEditorEventHandler([this](const std::string &msg, const std::string &data) {
            auto handler = _handlers[msg];
            if (handler) {
                _api.platform->logMsg("[Editor] msg = '%s' arg = '%s'", msg.data(), data.c_str());
                const bool result = (this->*handler)(data);
                if (!result) {
                    _api.platform->logMsg("[Editor] msg passed on");
                }
                _api.platform->sendEditorMsg("engine.refresh", EDITOR_REFRESH_PARAM);
                return result;
            }
            return false;
        });
        
        _axis = _api.scene->addLineSet();
        // Long axis is split because SwiftShader drops lines having an end behind the camera
        for (std::uint32_t i = 0; i < 20; i++) {
            const float start = 50.0f * float(i), end = start + 50.0f;
            _axis->setLine(3 * i + 0, {start, 0, 0}, {end, 0, 0}, {1, 0, 0, 0.6});
            _axis->setLine(3 * i + 1, {0, start, 0}, {0, end, 0}, {0, 1, 0, 0.6});
            _axis->setLine(3 * i + 2, {0, 0, start}, {0, 0, end}, {0, 0, 1, 0.6});
        }
        _axis->setLine(60, {-10, 0, -10}, {10, 0, -10}, {0.3, 0.3, 0.3, 0.6});
        _axis->setLine(61, {10, 0, -10}, {10, 0, 10}, {0.3, 0.3, 0.3, 0.6});
        _axis->setLine(62, {10, 0, 10}, {-10, 0, 10}, {0.3, 0.3, 0.3, 0.6});
        _axis->setLine(63, {-10, 0, 10}, {-10, 0, -10}, {0.3, 0.3, 0.3, 0.6});
        
//        _point = _api.scene->addOctahedron({10, 0, 0, 5}, {1, 1, 0, 1});
//        _bsphere = _api.scene->addBoundingSphere({-10, 0, 0, 10}, {1, 0, 1, 1});

    }
    
    EditorMainContext::~EditorMainContext() {
        _api.platform->removeEventHandler(_editorEventsToken);
    }
    
    const std::weak_ptr<EditorNode> &EditorMainContext::getSelectedNode() const {
        return _currentNode;
    }

    bool EditorMainContext::hasNodeWithName(const std::string &name) const {
        return _nodes.find(name) != _nodes.end();
    }
    
    void EditorMainContext::forEachNode(util::callback<void(const std::shared_ptr<EditorNode> &)> &&handler) {
        for (auto &item : _nodes) {
            handler(item.second);
        }
    }
    
    void EditorMainContext::createNode(core::WorldInterface::NodeType type, const std::string &name, const math::transform3f &transform, const std::string &resourcePath, bool enabled) {
        const std::size_t typeIndex = std::size_t(type);
        const auto &value = _nodes.emplace(name, EditorNode::makeByType[typeIndex](typeIndex)).first;
        const std::string parentName = editor::getParentName(name);
        if (parentName.length()) {
            auto parentIndex = _nodes.find(parentName);
            if (parentIndex != _nodes.end()) {
                value->second->parent = parentIndex->second;
                parentIndex->second->children.emplace(name, value->second);
            }
            else {
                _api.platform->logError("[EditorMainContext::createNode] Missing parent for '%s'", name.data());
            }
        }
        value->second->name = name;
        value->second->localTransform = transform;
        value->second->enabled = enabled;
        value->second->setResourcePath(_api, resourcePath);
    }
    
    void EditorMainContext::update(float dtSec) {
        struct fn {
            static void updateNode(EditorNode *node, float dtSec) {
                if (node->isEnabled()) {
                    node->update(dtSec);
                    for (auto &item : node->children) {
                        updateNode(item.second.get(), dtSec);
                    }
                }
            }
        };

        if (_doUpdateEveryFrame || _isEditing) {
            _api.platform->sendEditorMsg("engine.refresh", EDITOR_REFRESH_PARAM);
        }
        else {
            dtSec = 0.0f;
        }
        for (auto &item : _nodes) {
            if (auto selected = _currentNode.lock()) {
                if (item.second.get() == selected.get() || _isEditing) {
                    fn::updateNode(item.second.get(), dtSec);
                }
            }
            else {
                if (_doUpdateEveryFrame) {
                    if (item.second->parent == nullptr) {
                        fn::updateNode(item.second.get(), dtSec);
                    }
                }
            }
        }

        const core::SceneInterface::StatInfo info = _api.scene->getStatistics();
        std::string stat = "{";
        stat += "\"arrowsCount\":" + std::to_string(info.arrowsCount);
        stat += ",\"lineSetsCount\":" + std::to_string(info.lineSetsCount);
        stat += ",\"boundingSpheresCount\":" + std::to_string(info.boundingSpheresCount);
        stat += ",\"boundingBoxesCount\":" + std::to_string(info.boundingBoxesCount);
        stat += ",\"voxelMeshesCount\":" + std::to_string(info.voxelMeshesCount);
        stat += ",\"groundMeshesCount\":" + std::to_string(info.groundMeshesCount);
        stat += ",\"vegetationsCount\":" + std::to_string(info.vegetationsCount);
        stat += ",\"particleEmittersCount\":" + std::to_string(info.particleEmittersCount);
        stat += ",\"enabledVoxelMeshesCount\":" + std::to_string(info.enabledVoxelMeshesCount);
        stat += "}";
        _api.platform->sendEditorMsg("engine.sceneStat", stat);

        if (_movingTool) {
            const math::vector3f &position = _movingTool->getPosition();
            _api.platform->sendEditorMsg("engine.mtoolPosition", util::strstream::ftos(position.x) + " " + util::strstream::ftos(position.y) + " " + util::strstream::ftos(position.z));
        }
        else {
            _api.platform->sendEditorMsg("engine.mtoolPosition", "");
        }
    }
    
    std::unique_ptr<MovingTool> EditorMainContext::_makeMovingTool(math::transform3f &target) {
        auto result = std::make_unique<MovingTool>(_api, _cameraAccess, reinterpret_cast<math::vector3f &>(target.v3), 1.0f);
        result->setEditorMsg("engine.nodeCoordinates");
        result->setUseGrid(true);
        return result;
    }
    
    bool EditorMainContext::_createNode(const std::string &data) {
        util::strstream args(data.c_str(), data.length());
        std::size_t typeIndex;
        if (args >> typeIndex) {
            if (typeIndex < std::size_t(core::WorldInterface::NodeType::_count) && EditorNode::makeByType[typeIndex]) {
                std::string name = getNextUnknownName(core::WorldInterface::NodeType(typeIndex));
                while (_nodes.find(name) != _nodes.end()) {
                    name = getNextUnknownName(core::WorldInterface::NodeType(typeIndex));
                }
                
                const auto &value = _nodes.emplace(name, EditorNode::makeByType[typeIndex](typeIndex)).first;
                value->second->name = name;
                value->second->localTransform = math::transform3f::identity().translated(_cameraAccess.getTarget());
                _movingTool = _makeMovingTool(value->second->localTransform);
                const char *isPrefab = value->second->type == core::WorldInterface::NodeType::PREFAB ? " 1" : " 0";
                _api.platform->sendEditorMsg("engine.nodeCreated", value->first + isPrefab);
            }
            else {
                _api.platform->logError("[EditorMainContext::_createNode] Unknown node type");
            }
        }
        else {
            _api.platform->logError("[EditorMainContext::_createNode] Invalid arguments");
        }
        return true;
    }
    
    bool EditorMainContext::_deleteNode(const std::string &data) {
        if (_currentNode.lock()) {
            std::list<std::string> toDeleteList;
            toDeleteList.emplace_back(data);
            
            while (toDeleteList.empty() == false) {
                auto index = _nodes.find(toDeleteList.front());
                if (index != _nodes.end()) {
                    if (index->second->parent) {
                        index->second->parent->children.erase(index->second->name);
                        index->second->parent = nullptr;
                    }

                    for (auto &item : index->second->children) {
                        toDeleteList.emplace_back(item.first);
                    }

                    _nodes.erase(index->first);
                }
                toDeleteList.pop_front();
            }
            
            _api.platform->sendEditorMsg("engine.nodeDeleted", data);
        }
        return true;
    }
    
    bool EditorMainContext::_selectNode(const std::string &data) {
        const auto &index = _nodes.find(data);
        if (index != _nodes.end()) {
            _currentNode = index->second;
            _movingTool = _makeMovingTool(index->second->localTransform);
            _movingTool->setBase(index->second->parent ? math::vector3f(index->second->parent->worldTransform.v3.xyz) : math::vector3f(0, 0, 0));
            return false; // A typed context must handle this
        }
        else {
            _currentNode.reset();
            _api.platform->logError("[EditorMainContext::_selectNode] Node '%s' not found", data.data());
        }
        return true;
    }
    
    bool EditorMainContext::_renameNode(const std::string &data) {
        util::strstream args(data.c_str(), data.length());
        std::string old, nv;
        if (args >> old >> nv) {
            const std::string decline = "declined " + old + " " + nv;
            if (_nodes.find(nv) == _nodes.end()) {
                const auto &nodeIndex = _nodes.find(old);
                if (nodeIndex != _nodes.end()) {
                    std::shared_ptr<EditorNode> tmp = nodeIndex->second;
                    const std::string newParentName = editor::getParentName(nv);
                    if (newParentName.length()) {
                        auto newParentIndex = _nodes.find(newParentName);
                        if (newParentIndex == _nodes.end()) {
                            _api.platform->sendEditorMsg("engine.nodeRenamed", decline);
                            _api.platform->sendEditorMsg("engine.failmsg", "Cannot find a parent with name " + newParentName);
                            return true;
                        }
                        else if (newParentName == old || newParentName.rfind(old + ".", 0) == 0) {
                            _api.platform->sendEditorMsg("engine.nodeRenamed", decline);
                            _api.platform->sendEditorMsg("engine.failmsg", "Cannot be a child of itself");
                            return true;
                        }
                        else if (tmp->type == core::WorldInterface::NodeType::PREFAB || newParentIndex->second->type == core::WorldInterface::NodeType::PREFAB) {
                            _api.platform->sendEditorMsg("engine.nodeRenamed", decline);
                            _api.platform->sendEditorMsg("engine.failmsg", "Prefab cannot has/be a child");
                            return true;
                        }
                        else { // ok
                            newParentIndex->second->children.emplace(nv, tmp);
                            if (tmp->parent) {
                                tmp->parent->children.erase(tmp->name);
                            }
                            tmp->parent = newParentIndex->second;
                            tmp->localTransform = math::transform3f::identity();
                            tmp->applyEnabled();
                        }
                    }

                    tmp->name = nv;
                    _nodes.erase(nodeIndex);
                    _nodes.emplace(nv, tmp);

                    std::list<std::shared_ptr<EditorNode>> toRenameList = {tmp};
                    while (toRenameList.empty() == false) {
                        std::map<std::string, std::shared_ptr<EditorNode>> children;
                        for (auto &item : toRenameList.front()->children) {
                            item.second->name = nv + item.first.substr(old.length());
                            _nodes.erase(item.first);
                            _nodes.emplace(item.second->name, item.second);
                            children.emplace(item.second->name, item.second);
                            toRenameList.emplace_back(item.second);
                        }
                        toRenameList.front()->children = std::move(children);
                        toRenameList.pop_front();
                    }

                    _api.platform->sendEditorMsg("engine.nodeRenamed", "ok " + data);
                }
                else {
                    _api.platform->logError("[EditorMainContext::_renameNode] Node '%s' not found", old.data());
                }
            }
            else {
                _api.platform->sendEditorMsg("engine.nodeRenamed", decline);
                _api.platform->sendEditorMsg("engine.failmsg", "Node with that name already exists");
            }
        }
        else {
            _api.platform->logError("[EditorMainContext::_renameNode] Invalid arguments");
        }
        return true;
    }

    bool EditorMainContext::_moveNode(const std::string &data) {
        util::strstream input(data.c_str(), data.length());
        math::vector3f newPos;
        
        if (input >> newPos.x >> newPos.y >> newPos.z) {
            _movingTool->setPosition(newPos);
        }

        return true;
    }

    bool EditorMainContext::_enableNode(const std::string &data) {
        util::strstream args(data.c_str(), data.length());
        std::string name, value;
        if (args >> name >> value) {
            const auto &index = _nodes.find(name);
            if (index != _nodes.end()) {
                index->second->enabled = value == "true";
                index->second->applyEnabled();
            }
            else {
                _api.platform->logError("[EditorMainContext::_enableNode] Node '%s' not found", name.data());
            }
        }
        else {
            _api.platform->logError("[EditorMainContext::_enableNode] Invalid arguments");
        }
        return true;
    }

    bool EditorMainContext::_clearNodeSelection(const std::string &data) {
        _movingTool = nullptr;
        _currentNode.reset();
        return false;
    }
    
    bool EditorMainContext::_startEditing(const std::string &data) {
        _isEditing = true;
        return false;
    }
    
    bool EditorMainContext::_stopEditing(const std::string &data) {
        _isEditing = false;
        return false;
    }
    
    bool EditorMainContext::_centerOnObject(const std::string &data) {
        if (std::shared_ptr<EditorNode> node = _currentNode.lock()) {
            _cameraAccess.setTarget(node->worldTransform.v3.xyz);
        }
        return true;
    }
    
    bool EditorMainContext::_axisSwitch(const std::string &data) {
        _api.scene->setLinesDrawingEnabled(data == "true");
        return true;
    }

    bool EditorMainContext::_wireframeSwitch(const std::string &data) {
        _api.scene->setWireframeEnabled(data == "true");
        return true;
    }
    
    bool EditorMainContext::_updateSwitch(const std::string &data) {
        _doUpdateEveryFrame = (data == "true");
        return true;
    }
}

