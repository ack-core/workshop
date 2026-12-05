
#include "util.h"
#include <algorithm>
#include <cmath>

namespace core {
    Easing::Easing(Formula f, float lengthSec) : _length(lengthSec) {
        if (f == Formula::INOUT1) {
            _func = [](float x) {
                return x * x * (3.0f - 2.0f * x);
            };
        }
        if (f == Formula::INOUT2) {
            _func = [](float x) {
                const float x2 = x * x;
                const float m1x = 1 - x;
                return x2 / (x2 + m1x * m1x);
            };
        }
        if (f == Formula::INCUBIC) {
            _func = [](float x) {
                return x * x * x;
            };
        }
        if (f == Formula::OUTCUBIC) {
            _func = [](float x) {
                const float m1x = 1 - x;
                return 1.0f - m1x * m1x * m1x;
            };
        }
    }

    float Easing::getKoeff() const {
        return _func(_koeff);
    }

    void Easing::goTo_0() {
        _direction = false;
    }

    void Easing::goTo_1() {
        _direction = true;
    }

    bool Easing::update(float dtSec) {
        _reached = false;
        if (_direction) {
            if (_koeff < 1.0f) {
                _koeff += dtSec / _length;
                if (_koeff >= 1.0f) {
                    _koeff = 1.0f;
                    _reached = true;
                }
                return true;
            }
        }
        else {
            if (_koeff > 0.0f) {
                _koeff -= dtSec / _length;
                if (_koeff <= 0.0f) {
                    _koeff = 0.0f;
                    _reached = true;
                }
                return true;
            }
        }
        return false;
    }

    bool Easing::hasReached_0() {
        if (_direction == false && _reached) {
            _reached = false;
            return true;
        }
        return false;
    }

    bool Easing::hasReached_1() {
        if (_direction == true && _reached) {
            _reached = false;
            return true;
        }
        return false;
    }

    bool Easing::inProgress() const {
        return _direction ? _koeff < 1.0f : _koeff > 0.0f;
    }
}

namespace core {
    SpaceMapXZ::CellKey::CellKey(std::int16_t level, const math::vector3f& position, float cellSize) : level(level) {
        const float levelSize = cellSize * float(1 << level);
        x = std::int16_t(std::floor(position.x / levelSize + 0.5f));
        y = std::int16_t(std::floor(position.y / cellSize + 0.5f));
        z = std::int16_t(std::floor(position.z / levelSize + 0.5f));
    }

    SpaceMapXZ::SpaceMapXZ(float cellSize) : _cellSize(cellSize) {}

    SpaceMapXZ::ObjectId SpaceMapXZ::addObject(const math::vector3f &position, float radius) {
        ObjectId id = ObjectId(_objects.size());
        if (_freeIds.empty()) {
            _objects.emplace_back();
        }
        else {
            id = _freeIds.back();
            _freeIds.pop_back();
        }

        Object &object = _objects[id];
        object.position = position;
        object.radius = radius;
        object.cellKey = CellKey(_getLevel(radius), position, _cellSize);
        _levelCounts[object.cellKey.level]++;
        _insert(id);
        return id;
    }

    void SpaceMapXZ::removeObject(ObjectId id) {
        _levelCounts[_objects[id].cellKey.level]--;
        _erase(id);
        _freeIds.push_back(id);
    }

    void SpaceMapXZ::moveObject(ObjectId id, const math::vector3f &position) {
        Object &object = _objects[id];
        const CellKey key = CellKey(object.cellKey.level, position, _cellSize);
        object.position = position;

        if (key != object.cellKey) {
            _erase(id);
            object.cellKey = key;
            _insert(id);
        }
    }

    void SpaceMapXZ::getPairingObjectsAround(ObjectId id, std::vector<ObjectId> &out) const {
        const Object &object = _objects[id];
        out.clear();

        for (std::int16_t level = object.cellKey.level; level < std::int16_t(LEVELS_MAX); level++) {
            if (_levelCounts[level]) {
                const CellKey center = CellKey(level, object.position, _cellSize);
                CellKey key = center;

                for (int dx = -1; dx <= 1; dx++) {
                    for (int dz = -1; dz <= 1; dz++) {
                        key.x = std::int16_t(center.x + dx);
                        key.z = std::int16_t(center.z + dz);
                        const auto cell = _cells.find(key);
                        if (cell != _cells.end()) {
                            for (const ObjectId otherId : cell->second) {
                                const Object &other = _objects[otherId];
                                const float distX = other.position.x - object.position.x;
                                const float distZ = other.position.z - object.position.z;
                                const float radii = other.radius + object.radius;
                                const bool pairing = other.cellKey.level > object.cellKey.level || otherId > id;
                                if (pairing && distX * distX + distZ * distZ < radii * radii) {
                                    out.push_back(otherId);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    std::int16_t SpaceMapXZ::_getLevel(float radius) const {
        const float ratio = std::min(std::ceil(2.0f * radius / _cellSize), float(1 << LEVELS_MAX));
        return std::int16_t(std::min(int(std::bit_width(std::uint32_t(std::max(ratio, 1.0f)) - 1)), int(LEVELS_MAX - 1)));
    }

    void SpaceMapXZ::_insert(ObjectId id) {
        Object &object = _objects[id];
        std::vector<ObjectId> &cell = _cells[object.cellKey];
        object.cell = &cell;
        object.slot = std::uint32_t(cell.size());
        cell.push_back(id);
    }

    void SpaceMapXZ::_erase(ObjectId id) {
        Object &object = _objects[id];
        std::vector<ObjectId> &cell = *object.cell;
        const ObjectId last = cell.back();
        cell[object.slot] = last;
        _objects[last].slot = object.slot;
        cell.pop_back();
        object.cell = nullptr;
    }
}
