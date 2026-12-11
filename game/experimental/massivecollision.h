#pragma once
#include <game/context.h>

namespace game {
    class MassiveCollisionContext : public Context {
    public:
        MassiveCollisionContext(API &&api);
        ~MassiveCollisionContext() override;

        void init() override {}
        void update(float dtSec) override;

    private:
        const API _api;

        foundation::EventHandlerToken _keyboardToken = foundation::INVALID_EVENT_TOKEN;
        foundation::EventHandlerToken _pointerToken = foundation::INVALID_EVENT_TOKEN;
        math::vector3f _direction = {0, 0, 0};
        math::vector2f _pointer = {0, 0};
        bool _pressed = false;
        float _spawnTimer = 0.0f;
        util::RandomSource _random = util::RandomSource(1, 1);
        core::SimulationInterface::BodyPtr _player;
        std::vector<core::SimulationInterface::BodyPtr> _circles;
    };
}
