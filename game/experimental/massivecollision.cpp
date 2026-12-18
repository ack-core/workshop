#include "massivecollision.h"

namespace game {
    MassiveCollisionContext::MassiveCollisionContext(API &&api) : _api(std::move(api)) {
        util::Description playerDesc;
        playerDesc.setInteger("type", int(core::SimulationInterface::ShapeType::CircleXZ));
        playerDesc.setNumber("mass", 100.0);
        playerDesc.setNumber("radius", 0.5);
        _player = _api.simulation->addBody(playerDesc);

        _pointerToken = _api.platform->addPointerEventHandler([this](const foundation::PlatformPointerEventArgs &args) -> bool {
            using EventType = foundation::PlatformPointerEventArgs::EventType;
            if (args.type == EventType::START || args.type == EventType::MOVE) {
                _pressed = true;
                _pointer = {args.coordinateX, args.coordinateY};
                return true;
            }
            if (args.type == EventType::FINISH || args.type == EventType::CANCEL) {
                _pressed = false;
                _spawnTimer = 0.0f;
                return true;
            }
            return false;
        });
        _keyboardToken = _api.platform->addKeyboardEventHandler([this](const foundation::PlatformKeyboardEventArgs &args) -> bool {
            const float sign = args.type == foundation::PlatformKeyboardEventArgs::EventType::PRESS ? 1.0f : -1.0f;
            switch (args.key) {
                case foundation::Key::W: _direction.z -= sign; break;
                case foundation::Key::S: _direction.z += sign; break;
                case foundation::Key::A: _direction.x -= sign; break;
                case foundation::Key::D: _direction.x += sign; break;
                default: return false;
            }
            return true;
        });

        _player->setDamping(50);
        _api.simulation->setGravity({0, 0, 0});
    }

    MassiveCollisionContext::~MassiveCollisionContext() {
        _api.platform->removeEventHandler(_keyboardToken);
        _api.platform->removeEventHandler(_pointerToken);
    }

    void MassiveCollisionContext::update(float dtSec) {
        _api.scene->setCameraLookAt({0, 80, 0.01f}, {0, 0, 0});

        if (_pressed && (_spawnTimer -= dtSec) <= 0.0f) {
            _spawnTimer += 0.01f;

            math::vector3f camPosition;
            const math::vector3f dir = _api.scene->getWorldDirection(_pointer, &camPosition);
            if (dir.y < -std::numeric_limits<float>::epsilon()) {
                util::Description desc;
                desc.setInteger("type", int(core::SimulationInterface::ShapeType::CircleXZ));
                desc.setNumber("mass", 10.0);
                desc.setNumber("radius", 0.2 + 3.5 * (_random.getNextRandomF() + 1.0));
                _circles.emplace_back(_api.simulation->addBody(desc));
                _circles.back()->setDamping(50);
                _circles.back()->setTransform(math::transform3f::identity().translated(camPosition + dir * (-camPosition.y / dir.y)));
            }
        }

        _player->setVelocity(_direction.normalized(10.0f));
        for (auto &circle : _circles) {
            circle->setVelocity({0, 0, 0});
        }
    }
}
