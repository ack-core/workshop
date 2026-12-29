
#include "editor_ground_context.h"
#include "utils.h"

namespace game {
    void EditorNodeGround::update(float dtSec) {
        updateWorldTransform();
        if (mesh) {
            mesh->setTransform(worldTransform);
        }
        for (const auto &vg : vegetation) {
            vg->setTransform(worldTransform);
        }
    }
    void EditorNodeGround::setResourcePath(const API &api, const std::string &path) {
        if (path.empty()) {
            resourcePath = EDITOR_EMPTY_RESOURCE_PATH;
            mesh = nullptr;
            vegetation.clear();
        }
        else {
            resourcePath = path;
            api.resources->getOrLoadGround(path.c_str(), [this, weak = weak_from_this(), &api](const foundation::RenderDataPtr &msh, const foundation::RenderTexturePtr &t, const resource::GroundMapDescription &desc) {
                if (auto self = weak.lock()) {
                    mesh = api.scene->addGroundMesh(msh, t);
                    vegetation.clear();

                    const math::vector2i msize = math::vector2i(t->getWidth() + 1, t->getHeight() + 1);
                    for (const auto &vg : desc.vegetation) {
                        const math::vector3i margs = math::vector3i(msize.x, msize.y, vg.mapIndex);
                        if (vg.texture) {
                            vegetation.emplace_back(api.scene->addVegetation(desc.map, margs, vg.description, vg.texture));
                        }
                        else if (vg.voxmesh.size()) {
                            vegetation.emplace_back(api.scene->addVegetation(desc.map, margs, vg.description, vg.voxmesh));
                        }
                    }
                    setEnabled(isEnabled());
                    api.platform->sendEditorMsg("engine.refresh", EDITOR_REFRESH_PARAM);
                }
            });
        }
    }
    void EditorNodeGround::setEnabled(bool value) {
        if (mesh) {
            mesh->setEnabled(value);
        }
        for (const auto &vg : vegetation) {
            vg->setEnabled(value);
        }
    }

    EditorGroundContext::EditorGroundContext(API &&api, NodeAccessInterface &nodeAccess) : _api(std::move(api)), _nodeAccess(nodeAccess) {
        EditorNode::makeByType[std::size_t(core::WorldInterface::NodeType::GROUND)] = [](std::size_t typeIndex) {
            return std::static_pointer_cast<EditorNode>(std::make_shared<EditorNodeGround>(typeIndex));
        };
        
        _handlers["editor.selectNode"] = &EditorGroundContext::_selectNode;
        _handlers["editor.setPath"] = &EditorGroundContext::_setResourcePath;
        _handlers["editor.startEditing"] = &EditorGroundContext::_startEditing;
        _handlers["editor.stopEditing"] = &EditorGroundContext::_stopEditing;
        _handlers["editor.reloadResources"] = &EditorGroundContext::_reload;
        _handlers["editor.resource.save"] = &EditorGroundContext::_save;
        
        _editorEventsToken = _api.platform->addEditorEventHandler([this](const std::string &msg, const std::string &data) {
            auto handler = _handlers[msg];
            if (handler) {
                _api.platform->logMsg("[GROUND] msg = '%s' arg = '%s'", msg.data(), data.c_str());
                if ((this->*handler)(data)) {
                    return true;
                }
                _api.platform->logMsg("[GROUND] msg passed on");
            }
            return false;
        });
    }
    
    EditorGroundContext::~EditorGroundContext() {
        _api.platform->removeEventHandler(_editorEventsToken);
    }
    
    void EditorGroundContext::update(float dtSec) {

    }
    
    bool EditorGroundContext::_selectNode(const std::string &data) {
        if (std::shared_ptr<EditorNodeGround> node = std::dynamic_pointer_cast<EditorNodeGround>(_nodeAccess.getSelectedNode().lock())) {
            _api.platform->sendEditorMsg("engine.nodeSelected", data + " inspect_ground " + node->resourcePath);
        }
        return false;
    }
    
    bool EditorGroundContext::_setResourcePath(const std::string &data) {
        if (std::shared_ptr<EditorNodeGround> node = std::dynamic_pointer_cast<EditorNodeGround>(_nodeAccess.getSelectedNode().lock())) {
            node->setResourcePath(_api, data);
            return true;
        }
        return false;
    }
        
    bool EditorGroundContext::_startEditing(const std::string &data) {
        std::shared_ptr<EditorNodeGround> node = std::dynamic_pointer_cast<EditorNodeGround>(_nodeAccess.getSelectedNode().lock());
        if (node && node->mesh) {
            _api.platform->sendEditorMsg("engine.ground.editing", "");

            
            return true;
        }
        
        return false;
    }
    
    bool EditorGroundContext::_stopEditing(const std::string &data) {
        std::shared_ptr<EditorNodeGround> node = std::dynamic_pointer_cast<EditorNodeGround>(_nodeAccess.getSelectedNode().lock());
        if (node && node->mesh) {

            return true;
        }
        return false;
    }
        
    bool EditorGroundContext::_reload(const std::string &data) {
        std::shared_ptr<EditorNodeGround> node = std::dynamic_pointer_cast<EditorNodeGround>(_nodeAccess.getSelectedNode().lock());
        if (node && node->mesh) {

            _api.platform->sendEditorMsg("engine.resourcesReloaded", "");
            return true;
        }
        return false;
    }

    bool EditorGroundContext::_save(const std::string &data) {
        std::shared_ptr<EditorNodeGround> node = std::dynamic_pointer_cast<EditorNodeGround>(_nodeAccess.getSelectedNode().lock());
        if (node && node->mesh) {

            return true;
        }
        return false;
    }


}

