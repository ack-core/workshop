
#include "util.h"
#include <algorithm>
#include <cmath>
#include <limits>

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
        object.cellKey = _getCellKey(position, radius);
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
        const CellKey key = _getCellKey(position, object.radius);
        object.position = position;

        if (key != object.cellKey) {
            _erase(id);
            _levelCounts[object.cellKey.level]--;
            _levelCounts[key.level]++;
            object.cellKey = key;
            _insert(id);
        }
    }

    void SpaceMapXZ::getPairingObjectsAround(ObjectId id, std::vector<ObjectId> &out) const {
        const Object &object = _objects[id];
        out.clear();

        const math::vector3f extent = {object.radius, 0.0f, object.radius};

        for (std::int16_t level = std::int16_t(object.cellKey.level); level < std::int16_t(LEVELS_MAX); level++) {
            if (_levelCounts[level]) {
                const CellKey min = CellKey(level, object.position - extent, _cellSize);
                const CellKey max = CellKey(level, object.position + extent, _cellSize);
                CellKey key = min;

                for (key.x = min.x; key.x <= max.x; key.x++) {
                    for (key.z = min.z; key.z <= max.z; key.z++) {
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

    SpaceMapXZ::CellKey SpaceMapXZ::_getCellKey(const math::vector3f &position, float radius) const {
        const math::vector3f extent = {radius, 0.0f, radius};
        const float ratio = std::min(std::ceil(2.0f * radius / _cellSize), float(1 << LEVELS_MAX));
        std::int16_t level = std::int16_t(std::bit_width(std::uint32_t(std::max(ratio, 1.0f)) - 1));

        for (; level < std::int16_t(LEVELS_MAX - 1); level++) {
            if (CellKey(level, position - extent, _cellSize) == CellKey(level, position + extent, _cellSize)) {
                break;
            }
        }

        return CellKey(level, position, _cellSize);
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

namespace core {
    SpaceMapXYZ::CellKey::CellKey(std::int16_t level, const math::vector3f &position, float cellSize) : level(level) {
        const float levelSize = cellSize * float(1 << level);
        coord[0] = std::int16_t(std::floor(position.x / levelSize + 0.5f));
        coord[1] = std::int16_t(std::floor(position.y / levelSize + 0.5f));
        coord[2] = std::int16_t(std::floor(position.z / levelSize + 0.5f));
    }

    SpaceMapXYZ::SpaceMapXYZ(float cellSize) : _cellSize(cellSize) {}

    SpaceMapXYZ::ObjectId SpaceMapXYZ::addObject(const math::bound3f &bb) {
        ObjectId id = ObjectId(_objects.size());
        if (_freeIds.empty()) {
            _objects.emplace_back();
        }
        else {
            id = _freeIds.back();
            _freeIds.pop_back();
        }

        Object &object = _objects[id];
        object.bb = bb;
        object.cellKey = _getCellKey(bb);
        _levelCounts[object.cellKey.level]++;
        _insert(id);
        return id;
    }

    void SpaceMapXYZ::removeObject(ObjectId id) {
        _levelCounts[_objects[id].cellKey.level]--;
        _erase(id);
        _freeIds.push_back(id);
    }

    void SpaceMapXYZ::moveObject(ObjectId id, const math::bound3f &bb) {
        Object &object = _objects[id];
        const CellKey key = _getCellKey(bb);
        object.bb = bb;

        if (key != object.cellKey) {
            _erase(id);
            _levelCounts[object.cellKey.level]--;
            _levelCounts[key.level]++;
            object.cellKey = key;
            _insert(id);
        }
    }

    void SpaceMapXYZ::getObjectsAlongTheRay(const math::vector3f &start, const math::vector3f &dir, std::vector<ObjectId> &out) const {
        out.clear();

        auto collect = [&](const CellKey &key) {
            const auto cell = _cells.find(key);
            if (cell != _cells.end()) {
                for (const ObjectId id : cell->second) {
                    if (math::intersectSegmentBBox(start, dir, _objects[id].bb)) {
                        out.push_back(id);
                    }
                }
            }
        };

        for (std::int16_t level = 0; level < std::int16_t(LEVELS_MAX); level++) {
            if (_levelCounts[level]) {
                const float levelSize = _cellSize * float(1 << level);
                const CellKey last = CellKey(level, start + dir, _cellSize);
                CellKey key = CellKey(level, start, _cellSize);
                int step[3], left[3];
                float tMax[3], diff[3];

                for (int a = 0; a < 3; a++) {
                    const float u = start.flat[a] / levelSize + 0.5f;
                    const float d = std::fabs(dir.flat[a]) / levelSize;
                    step[a] = dir.flat[a] < 0.0f ? -1 : 1;
                    left[a] = std::abs(last.coord[a] - key.coord[a]);
                    diff[a] = d > 0.0f ? 1.0f / d : std::numeric_limits<float>::max();
                    tMax[a] = d > 0.0f ? (step[a] > 0 ? float(key.coord[a]) + 1.0f - u : u - float(key.coord[a])) * diff[a] : std::numeric_limits<float>::max();
                }

                collect(key);

                while (left[0] + left[1] + left[2]) {
                    float tMin = std::numeric_limits<float>::max();
                    for (int a = 0; a < 3; a++) {
                        if (left[a]) {
                            tMin = std::min(tMin, tMax[a]);
                        }
                    }

                    int mask = 0;
                    for (int a = 0; a < 3; a++) {
                        if (left[a] && tMax[a] - tMin <= std::numeric_limits<float>::epsilon()) {
                            mask |= 1 << a;
                        }
                    }

                    for (int sub = 1; sub <= mask; sub++) {
                        if ((sub & mask) == sub) {
                            CellKey corner = key;
                            for (int a = 0; a < 3; a++) {
                                if (sub & (1 << a)) {
                                    corner.coord[a] += step[a];
                                }
                            }
                            collect(corner);
                        }
                    }

                    for (int a = 0; a < 3; a++) {
                        if (mask & (1 << a)) {
                            key.coord[a] += step[a];
                            tMax[a] += diff[a];
                            left[a]--;
                        }
                    }
                }
            }
        }
    }

    SpaceMapXYZ::CellKey SpaceMapXYZ::_getCellKey(const math::bound3f &bb) const {
        const math::vector3f bbMin = {bb.xmin, bb.ymin, bb.zmin};
        const math::vector3f bbMax = {bb.xmax, bb.ymax, bb.zmax};
        const float size = std::max(std::max(bbMax.x - bbMin.x, bbMax.y - bbMin.y), bbMax.z - bbMin.z);
        const float ratio = std::min(std::ceil(size / _cellSize), float(1 << LEVELS_MAX));
        std::int16_t level = std::int16_t(std::bit_width(std::uint32_t(std::max(ratio, 1.0f)) - 1));

        for (; level < std::int16_t(LEVELS_MAX - 1); level++) {
            if (CellKey(level, bbMin, _cellSize) == CellKey(level, bbMax, _cellSize)) {
                break;
            }
        }

        return CellKey(level, (bbMin + bbMax) * 0.5f, _cellSize);
    }

    void SpaceMapXYZ::_insert(ObjectId id) {
        Object &object = _objects[id];
        std::vector<ObjectId> &cell = _cells[object.cellKey];
        object.cell = &cell;
        object.slot = std::uint32_t(cell.size());
        cell.push_back(id);
    }

    void SpaceMapXYZ::_erase(ObjectId id) {
        Object &object = _objects[id];
        std::vector<ObjectId> &cell = *object.cell;
        const ObjectId last = cell.back();
        cell[object.slot] = last;
        _objects[last].slot = object.slot;
        cell.pop_back();
        object.cell = nullptr;
    }
}
