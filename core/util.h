
#pragma once
#include <foundation/math.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <vector>

namespace core {
    class Easing {
    public:
        enum class Formula {
            INOUT1,
            INOUT2,
            INCUBIC,
            OUTCUBIC,
        };

        Easing(Formula f, float lengthSec);

        float getKoeff() const;

        void goTo_0();
        void goTo_1();
        bool inProgress() const;

        // Calls reached_0() or reached_1() once on the step where the end point is reached
        // Returns true while the end point is not reached
        //
        template <typename A, typename B, void(A::*)() const = &A::operator(), void(B::*)() const = &B::operator()>
        bool update(float dtSec, A &&reached_0, B &&reached_1) {
            if (_direction) {
                if (_koeff < 1.0f) {
                    _koeff += dtSec / _length;
                    if (_koeff >= 1.0f) {
                        _koeff = 1.0f;
                        reached_1();
                        return false;
                    }
                    return true;
                }
            }
            else {
                if (_koeff > 0.0f) {
                    _koeff -= dtSec / _length;
                    if (_koeff <= 0.0f) {
                        _koeff = 0.0f;
                        reached_0();
                        return false;
                    }
                    return true;
                }
            }
            return false;
        }

    private:
        float (*_func)(float) = [](float x) { return x; };
        float _length = 0.0f;
        float _koeff = 0.0f;
        bool  _direction = false;
    };
}

namespace core {
    // Sparse hierarchical grid in XYZ
    // Object is placed into one cell of the lowest level where its bounding box fits entirely
    // Cell (0, 0, 0) center is in {0, 0, 0} coordinates
    //
    class SpaceMap {
    public:
        using ObjectId = std::uint32_t;
        static constexpr ObjectId INVALID_ID = ObjectId(-1);

        SpaceMap(float cellSize);

        ObjectId addObject(const math::bound3f &bb);
        void removeObject(ObjectId id);
        void moveObject(ObjectId id, const math::bound3f &bb);
        void setCellSize(float cellSize);

        // Calls check(id) for objects whose bounding boxes are crossed by segment [start, start + dir]
        // Cells are traversed with 3D supercover. On each level traversal stops after the step where check returned true
        //
        template <typename F, bool(F::*)(ObjectId) const = &F::operator()>
        void nearestObjectsAlongTheRay(const math::vector3f &start, const math::vector3f &dir, F &&check) const {
            for (std::int16_t level = 0; level < std::int16_t(LEVELS_MAX); level++) {
                if (_levelCounts[level]) {
                    bool hit = false;
                    auto collect = [&](const CellKey &key) {
                        const auto cell = _cells.find(key);
                        if (cell != _cells.end()) {
                            for (const ObjectId id : cell->second) {
                                if (math::intersectSegmentBBox(start, dir, _objects[id].bb) && check(id)) {
                                    hit = true;
                                }
                            }
                        }
                    };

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

                    while (!hit && left[0] + left[1] + left[2]) {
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

    protected:
        static constexpr std::uint32_t LEVELS_MAX = 16;

        struct CellKey {
            std::int16_t level = 0;
            std::int16_t coord[3] = {};

            CellKey() = default;
            CellKey(std::int16_t level, const math::vector3f &position, float cellSize);

            bool operator==(const CellKey &) const = default;
        };
        struct CellKeyHash {
            std::size_t operator()(const CellKey &key) const {
                return std::hash<std::uint64_t>{}(std::bit_cast<std::uint64_t>(key));
            }
        };

        struct Object {
            math::bound3f bb;
            CellKey cellKey;
            std::vector<ObjectId> *cell = nullptr;
            std::uint32_t slot = 0;
        };

        CellKey _getCellKey(const math::bound3f &bb) const;
        void _insert(ObjectId id);
        void _erase(ObjectId id);

        float _cellSize;
        std::uint32_t _levelCounts[LEVELS_MAX] = {};
        std::vector<Object> _objects;
        std::vector<ObjectId> _freeIds;
        std::unordered_map<CellKey, std::vector<ObjectId>, CellKeyHash> _cells;
    };
}

namespace core {
    // SpaceMap of circles in XZ, Y is ignored
    //
    class SpaceMapXZ : private SpaceMap {
    public:
        using SpaceMap::ObjectId;
        using SpaceMap::INVALID_ID;
        using SpaceMap::SpaceMap;
        using SpaceMap::removeObject;
        using SpaceMap::setCellSize;

        ObjectId addObject(const math::vector3f &position, float radius);
        void moveObject(ObjectId id, const math::vector3f &position);

        // Objects intersecting with object 'id' in XZ
        // Each pair is reported once: from the same level only objects with id greater than passed one
        void getPairingObjectsAround(ObjectId id, std::vector<ObjectId> &out) const;

        // Objects intersecting or touching circle (position, radius) in XZ
        void getObjectsInRadius(const math::vector3f &position, float radius, std::vector<ObjectId> &out) const;
    };
}
