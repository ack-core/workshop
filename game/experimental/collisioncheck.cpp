#include "collisioncheck.h"

namespace game {
    CollisionCheckContext::CollisionCheckContext(API &&api) : _api(std::move(api)) {
        util::Description playerDesc;
        playerDesc.setInteger("type", int(core::SimulationInterface::ShapeType::CircleXZ));
        playerDesc.setNumber("mass", 50.0);
        playerDesc.setNumber("radius", 0.5);
        _player = _api.simulation->addBody(playerDesc);

        util::Description smallDesc = playerDesc;
        smallDesc.setNumber("mass", 1.0);
        smallDesc.setNumber("radius", 0.2);
        _tied = _api.simulation->addBody(smallDesc);
        _tied->setTransform(math::transform3f::identity().translated({1, 0, 0}));
        _tie = _api.simulation->addCircleCircleConstraintXZ(_player, _tied, 1.0f);

        _wasdPlayer = _api.simulation->addBody(playerDesc);
        _wasdPlayer->setTransform(math::transform3f::identity().translated({0, 0, 2.5f}));

        util::Description swordDesc;
        swordDesc.setInteger("type", int(core::SimulationInterface::ShapeType::ConvexXZ));
        swordDesc.setNumber("mass", 1.0);
        swordDesc.setVector3f("points", math::vector3f(-0.8f, 0.0f, 0.0f), false);
        swordDesc.setVector3f("points", math::vector3f(-0.2f, 0.0f, -0.3f), false);
        swordDesc.setVector3f("points", math::vector3f(1.1f, 0.0f, -0.3f), false);
        swordDesc.setVector3f("points", math::vector3f(1.8f, 0.0f, 0.0f), false);
        swordDesc.setVector3f("points", math::vector3f(1.1f, 0.0f, 0.3f), false);
        swordDesc.setVector3f("points", math::vector3f(-0.2f, 0.0f, 0.3f), false);
        _sword = _api.simulation->addBody(swordDesc);
        _sword->setTransform(math::transform3f::identity().translated({0.8f, 0, 2.5f}));
        _swordTie = _api.simulation->addCircleConvexConstraintXZ(_wasdPlayer, _sword, 0, 0.0f);

        _circles.emplace_back(_api.simulation->addBody(playerDesc));
        _circles.back()->setTransform(math::transform3f::identity().translated({-3, 0, -5}));

        util::Description bigDesc = playerDesc;
        bigDesc.setNumber("mass", 120.0);
        bigDesc.setNumber("radius", 1.0);
        _circles.emplace_back(_api.simulation->addBody(bigDesc));
        _circles.back()->setTransform(math::transform3f::identity().translated({1, 0, -3}));

        util::Description pentagonDesc;
        pentagonDesc.setInteger("type", int(core::SimulationInterface::ShapeType::ConvexXZ));
        pentagonDesc.setNumber("mass", 4.0);
        for (int i = 0; i < 5; i++) {
            const float angle = float(i) * 2.0f * MATH_PI / 5.0f;
            pentagonDesc.setVector3f("points", math::vector3f(0.8f * std::cos(angle), 0.0f, 0.8f * std::sin(angle)), false);
        }
        _pentagon = _api.simulation->addBody(pentagonDesc);
        _pentagon->setTransform(math::transform3f::identity().translated({-2, 0, 1}));

        const std::vector<std::vector<math::vector3f>> obstacles = {
            {{3, 0, -2}, {3, 0, 2}, {4, 0, 2}, {4, 0, -2}},
            {{-5, 0, -4}, {-4, 0, -2}, {-2, 0, -4}},
            {{-2, 0, 4}, {-2, 0, 5}, {2, 0, 5}, {2, 0, 4}},
        };
        for (const auto &points : obstacles) {
            util::Description desc;
            desc.setInteger("type", int(core::SimulationInterface::ShapeType::ObstaclePolygonXZ));
            for (const auto &point : points) {
                desc.setVector3f("points", point, false);
            }
            _obstacles.emplace_back(_api.simulation->addBody(desc));
        }

        _pointerToken = _api.platform->addPointerEventHandler([this](const foundation::PlatformPointerEventArgs &args) -> bool {
            if (args.type != foundation::PlatformPointerEventArgs::EventType::START) {
                return false;
            }
            math::vector3f camPosition;
            const math::vector3f dir = _api.scene->getWorldDirection({args.coordinateX, args.coordinateY}, &camPosition);
            if (dir.y > -std::numeric_limits<float>::epsilon()) {
                return false;
            }
            const math::vector3f click = camPosition + dir * (-camPosition.y / dir.y);
            const math::vector3f offset = _player->getTransform().v3.xyz - click;
            const float strength = 10.0f * std::max(0.0f, 1.0f - offset.length() / 10.0f);
            _player->addImpulse(offset.normalized(strength), 0.5f);
            return true;
        });
        _keyboardToken = _api.platform->addKeyboardEventHandler([this](const foundation::PlatformKeyboardEventArgs &args) -> bool {
            const float sign = args.type == foundation::PlatformKeyboardEventArgs::EventType::PRESS ? 1.0f : -1.0f;
            switch (args.key) {
                case foundation::Key::UP: _direction.z -= sign; break;
                case foundation::Key::DOWN: _direction.z += sign; break;
                case foundation::Key::LEFT: _direction.x -= sign; break;
                case foundation::Key::RIGHT: _direction.x += sign; break;
                case foundation::Key::W: _wasdDirection.z -= sign; break;
                case foundation::Key::S: _wasdDirection.z += sign; break;
                case foundation::Key::A: _wasdDirection.x -= sign; break;
                case foundation::Key::D: _wasdDirection.x += sign; break;
                default: return false;
            }
            return true;
        });

        for (const core::SimulationInterface::BodyPtr &body : {_player, _tied, _wasdPlayer, _sword, _pentagon, _circles[0], _circles[1]}) {
            body->setDamping(50);
        }
        //_api.simulation->setGravity({ 0, 0, 5 });
    }

    CollisionCheckContext::~CollisionCheckContext() {
        _api.platform->removeEventHandler(_keyboardToken);
        _api.platform->removeEventHandler(_pointerToken);
    }

    void CollisionCheckContext::update(float dtSec) {
        _player->setVelocity(_direction.normalized(4.0f));
        _wasdPlayer->setVelocity(_wasdDirection.normalized(4.0f));
        for (auto &circle : _circles) {
            circle->setVelocity({0, 0, 0});
        }
        _api.scene->setCameraLookAt({0, 20, 0.01f}, {0, 0, 0});
    }
}
