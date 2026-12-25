
#include "editor_prefab_context.h"
#include "utils.h"

namespace game {
    EditorNodePrefab::~EditorNodePrefab() {

    }
    
    void EditorNodePrefab::update(float dtSec) {
        updateWorldTransform();
        if (worldObject) {
            worldObject->setTransform(worldTransform);
        }
    }

    void EditorNodePrefab::setResourcePath(const API &api, const std::string &path) {
        if (path.empty()) {
            resourcePath = EDITOR_EMPTY_RESOURCE_PATH;
        }
        else {
            resourcePath = path;
            objectNodeNames.clear();
            if (const std::unique_ptr<util::Description> &prefabDesc = api.resources->getPrefab(resourcePath.c_str())) {
                for (const auto &index : prefabDesc->getDescriptions()) {
                    objectNodeNames.emplace_back(index.first);
                }
            }
            api.world->removeObject(name.data());
            worldObject = api.world->createObject(resourcePath.data(), core::RaycastInterface::MASK_ALL);
            worldObject->loadResources([this, weak = weak_from_this(), &api](core::WorldInterface::Object &obj) {
                if (auto self = weak.lock()) {
                    setEnabled(isEnabled());
                    api.platform->sendEditorMsg("engine.refresh", EDITOR_REFRESH_PARAM);
                }
            });
        }
    }
    void EditorNodePrefab::setEnabled(bool value) {
        if (worldObject) {
            for (const std::string &nodeName : objectNodeNames) {
                worldObject->setEnabled(nodeName.data(), value);
            }
        }
    }

    EditorPrefabContext::EditorPrefabContext(API &&api, NodeAccessInterface &nodeAccess) : _api(std::move(api)), _nodeAccess(nodeAccess) {
        EditorNode::makeByType[std::size_t(core::WorldInterface::NodeType::PREFAB)] = [](std::size_t typeIndex) {
            return std::static_pointer_cast<EditorNode>(std::make_shared<EditorNodePrefab>(typeIndex));
        };
        
        _handlers["editor.selectNode"] = &EditorPrefabContext::_selectNode;
        _handlers["editor.setPath"] = &EditorPrefabContext::_setResourcePath;
        _handlers["editor.startEditing"] = &EditorPrefabContext::_startEditing;
        _handlers["editor.savePrefab"] = &EditorPrefabContext::_savePrefab;
        _handlers["editor.reloadPrefabs"] = &EditorPrefabContext::_reloadPrefabs;

        _editorEventsToken = _api.platform->addEditorEventHandler([this](const std::string &msg, const std::string &data) {
            auto handler = _handlers[msg];
            if (handler) {
                _api.platform->logMsg("[PREFAB] msg = '%s' arg = '%s'", msg.data(), data.c_str());
                if ((this->*handler)(data)) {
                    return true;
                }
                _api.platform->logMsg("[PREFAB] msg passed on");
            }
            return false;
        });
    }
    
    EditorPrefabContext::~EditorPrefabContext() {
        _api.platform->removeEventHandler(_editorEventsToken);
    }
    
    void EditorPrefabContext::update(float dtSec) {

    }
    
    bool EditorPrefabContext::_selectNode(const std::string &data) {
        if (std::shared_ptr<EditorNodePrefab> node = std::dynamic_pointer_cast<EditorNodePrefab>(_nodeAccess.getSelectedNode().lock())) {
            _api.platform->sendEditorMsg("engine.nodeSelected", data + " inspect_prefab " + node->resourcePath);
        }
        return false;
    }
    
    bool EditorPrefabContext::_setResourcePath(const std::string &data) {
        if (std::shared_ptr<EditorNodePrefab> node = std::dynamic_pointer_cast<EditorNodePrefab>(_nodeAccess.getSelectedNode().lock())) {
            node->setResourcePath(_api, data);
            return true;
        }
        return false;
    }
    
    bool EditorPrefabContext::_startEditing(const std::string &data) {
        if (std::shared_ptr<EditorNodePrefab> node = std::dynamic_pointer_cast<EditorNodePrefab>(_nodeAccess.getSelectedNode().lock())) {
            const std::unique_ptr<util::Description> &prefabDesc = _api.resources->getPrefab(node->resourcePath.c_str());
            if (prefabDesc == nullptr) {
                return true;
            }
            const std::map<std::string, const util::Description *> descs = prefabDesc->getDescriptions();
            for (auto &index : descs) {
                const std::vector<math::vector4f> rows = index.second->getVector4fs("transform");
                math::transform3f transform = rows.size() == 4 ? math::transform3f(rows[0], rows[1], rows[2], rows[3]) : math::transform3f::identity();

                if (index.first.find('.') == std::string::npos) { // root node comes first
                    if (_nodeAccess.hasNodeWithName(index.first)) {
                        _api.platform->sendEditorMsg("engine.failmsg", "Attempt to edit a prefab with the root node '" + index.first + "'. But there is already a node with that name.");
                        break;
                    }
                    transform = node->localTransform; // place tree where the prefab is
                }

                const core::WorldInterface::NodeType type = static_cast<core::WorldInterface::NodeType>(index.second->getInteger("type", 0));
                const std::string resourcePath = index.second->getString("resourcePath", EDITOR_EMPTY_RESOURCE_PATH);
                const bool enabled = index.second->getBool("enabled", true);
                _nodeAccess.createNode(type, index.first, transform, resourcePath, enabled);
                _api.platform->sendEditorMsg("engine.insertNode", index.first);
                if (enabled == false) {
                    _api.platform->sendEditorMsg("engine.enableNode", index.first + " false");
                }
            }
            _api.platform->sendEditorMsg("engine.prefab.editing", "");
            return true;
        }
        return false;
    }

    // TODO: + max one collision node at the root, parentness
    bool EditorPrefabContext::_validatePrefab(const EditorNode &rootNode) {
        struct fn {
            static bool validateNode(const EditorNode &node) {
                bool error = false;
                
                error |= node.resourcePath == EDITOR_EMPTY_RESOURCE_PATH;
                
                for (auto &item : node.children) {
                    error |= validateNode(*item.second);
                }
                
                return error;
            }
        };
        return fn::validateNode(rootNode);
    }
    
    bool EditorPrefabContext::_savePrefab(const std::string &data) {
        struct fn {
            static void addNode(util::Description &out, EditorNode &node, bool isRoot) {
                util::Description *sub = out.setDescription(node.name.data());
                const math::transform3f transform = isRoot ? math::transform3f::identity() : node.localTransform;
                sub->setInteger("type", std::int64_t(node.type));
                sub->setVector4f("transform", transform.v0, false);
                sub->setVector4f("transform", transform.v1, false);
                sub->setVector4f("transform", transform.v2, false);
                sub->setVector4f("transform", transform.v3, false);
                sub->setString("resourcePath", node.resourcePath);
                sub->setBool("enabled", node.enabled);

                for (auto &item : node.children) {
                    addNode(out, *item.second, false);
                }
            }
        };
        if (std::shared_ptr<EditorNode> node = _nodeAccess.getSelectedNode().lock()) {
            if (node->type == core::WorldInterface::NodeType::PREFAB) {
                _api.platform->sendEditorMsg("engine.failmsg", "Cannot save prefab as prefab");
                return true;
            }
            if (node->parent != nullptr) {
                _api.platform->sendEditorMsg("engine.failmsg", "Only top-level nodes can be saved as prefab");
                return true;
            }

            if (_validatePrefab(*node) == false) { // no errors
                util::Description prefabDesc;
                fn::addNode(prefabDesc, *node, true);
                
                for (auto &item : prefabDesc) {
                    const std::string parentName = editor::getParentName(item.first);
                    const auto parentItem = prefabDesc.find(parentName);
                    if (parentItem != prefabDesc.end()) {
                        const int parentIndex = int(std::distance(prefabDesc.begin(), parentItem));
                        util::Description *nodeDesc = std::get_if<util::Description>(&item.second);
                        nodeDesc->setInteger("parentIndex", parentIndex);
                    }
                }
                
                _api.platform->sendEditorMsg("engine.savePrefab", util::Description::serialize(prefabDesc));
                return true;
            }
            else {
                _api.platform->sendEditorMsg("engine.failmsg", "Subtree is not valid for saving");
            }
        }
        
        return true;
    }

    bool EditorPrefabContext::_reloadPrefabs(const std::string &data) {
        _api.platform->loadFile(resource::PREFAB_BIN, [this](std::unique_ptr<std::uint8_t []> &&prefabsData, std::size_t prefabsSize) {
            if (_api.resources->setPrefabsData(prefabsData.get(), prefabsSize)) {
                _api.platform->sendEditorMsg("engine.resourcesReloaded", "");
            }
        });
        return true;
    }
}

