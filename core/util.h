
#pragma once
#include <foundation/math.h>

#include <bit>
#include <cstdint>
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
        bool update(float dtSec);
        bool hasReached_0();
        bool hasReached_1();
        bool inProgress() const;

    private:
        float (*_func)(float) = [](float x) { return x; };
        float _length = 0.0f;
        float _koeff = 0.0f;
        bool  _direction = false;
        bool  _reached = false;
    };
}

namespace core {
    // Sparse hierarchical grid in XZ, Y is ignored
    // Object is placed into one cell of the lowest level where it fits entirely
    // Cell (0, 0) center is in {0, 0} coordinates
    //
    class SpaceMapXZ {
    public:
        using ObjectId = std::uint32_t;
        static constexpr ObjectId INVALID_ID = ObjectId(-1);

        SpaceMapXZ(float cellSize);

        ObjectId addObject(const math::vector3f &position, float radius);
        void removeObject(ObjectId id);
        void moveObject(ObjectId id, const math::vector3f &position);

        // Objects intersecting with object 'id' in XZ
        // Each pair is reported once: from the same level only objects with id greater than passed one
        void getPairingObjectsAround(ObjectId id, std::vector<ObjectId> &out) const;

    private:
        static constexpr std::uint32_t LEVELS_MAX = 16;

        struct CellKey {
            std::int32_t level = 0;
            std::int16_t x = 0;
            std::int16_t z = 0;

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
            math::vector3f position;
            float radius = 0.0f;
            CellKey cellKey;
            std::vector<ObjectId> *cell = nullptr;
            std::uint32_t slot = 0;
        };

        CellKey _getCellKey(const math::vector3f &position, float radius) const;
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
    // Sparse hierarchical grid in XYZ
    // Object is placed into one cell of the lowest level where its bounding box fits entirely
    // Cell (0, 0, 0) center is in {0, 0, 0} coordinates
    //
    class SpaceMapXYZ {
    public:
        using ObjectId = std::uint32_t;
        static constexpr ObjectId INVALID_ID = ObjectId(-1);

        SpaceMapXYZ(float cellSize);

        ObjectId addObject(const math::bound3f &bb);
        void removeObject(ObjectId id);
        void moveObject(ObjectId id, const math::bound3f &bb);

        // Objects whose bounding boxes are crossed by segment [start, start + dir]
        // Cells are traversed with 3D supercover
        void getObjectsAlongTheRay(const math::vector3f &start, const math::vector3f &dir, std::vector<ObjectId> &out) const;

    private:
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