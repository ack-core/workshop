
#pragma once
#include <map>
#include <memory>
#include <game/context.h>

namespace game {
    static const char EDITOR_REFRESH_PARAM[] = "4";
    static const char EDITOR_EMPTY_RESOURCE_PATH[] = "<None>";
    
    struct EditorNode : public std::enable_shared_from_this<EditorNode> {
        static std::shared_ptr<EditorNode> (*makeByType[std::size_t(core::WorldInterface::NodeType::_count)])(std::size_t typeIndex);
        
        std::string name;
        std::string resourcePath = EDITOR_EMPTY_RESOURCE_PATH;
        core::WorldInterface::NodeType type;
        math::transform3f localTransform = math::transform3f::identity();
        math::transform3f worldTransform = math::transform3f::identity();
        bool enabled = true;

        std::shared_ptr<EditorNode> parent;
        std::map<std::string, std::shared_ptr<EditorNode>> children;

        EditorNode(std::size_t typeIndex) : type(core::WorldInterface::NodeType(typeIndex)) {}
        virtual ~EditorNode() {}

        void updateWorldTransform() {
            worldTransform = parent ? localTransform * parent->worldTransform : localTransform;
        }
        bool isEnabled() const {
            return enabled && (parent == nullptr || parent->isEnabled());
        }
        void applyEnabled() {
            setEnabled(isEnabled());
            for (auto &item : children) {
                item.second->applyEnabled();
            }
        }

        virtual void update(float dtSec) {}
        virtual void setResourcePath(const API &api, const std::string &path) {}
        virtual void setEnabled(bool value) {}
    };
    
    class NodeAccessInterface : public Interface {
    public:
        virtual const std::weak_ptr<EditorNode> &getSelectedNode() const = 0;
        virtual bool hasNodeWithName(const std::string &name) const = 0;
        virtual void forEachNode(util::callback<void(const std::shared_ptr<EditorNode> &)> &&handler) = 0;
        virtual void createNode(core::WorldInterface::NodeType type, const std::string &name, const math::transform3f &transform, const std::string &resourcePath, bool enabled) = 0;

    public:
        ~NodeAccessInterface() override {}
    };
}
