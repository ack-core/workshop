#pragma once
#include <game/context.h>

namespace game {
    class CollisionCheckContext : public Context {
    public:
        CollisionCheckContext(API &&api);
        ~CollisionCheckContext() override;

        void init() override {}
        void update(float dtSec) override;

    private:
        const API _api;

        foundation::EventHandlerToken _keyboardToken = foundation::INVALID_EVENT_TOKEN;
        foundation::EventHandlerToken _pointerToken = foundation::INVALID_EVENT_TOKEN;
        math::vector3f _direction = {0, 0, 0};
        math::vector3f _wasdDirection = {0, 0, 0};
        core::SimulationInterface::BodyPtr _player;
        core::SimulationInterface::BodyPtr _wasdPlayer;
        core::SimulationInterface::BodyPtr _sword;
        core::SimulationInterface::ConstraintPtr _swordTie;
        core::SimulationInterface::BodyPtr _tied;
        core::SimulationInterface::ConstraintPtr _tie;
        core::SimulationInterface::BodyPtr _pentagon;
        std::vector<core::SimulationInterface::BodyPtr> _circles;
        std::vector<core::SimulationInterface::BodyPtr> _obstacles;
    };
}
