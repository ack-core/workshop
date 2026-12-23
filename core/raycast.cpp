
#include "raycast.h"
#include "util.h"
#include <list>
#include <limits>

namespace core {
    class BaseShapeImpl;
};

namespace {
    struct IntersectIntermediateInfo {
        const core::BaseShapeImpl *shape = nullptr;
        float t = std::numeric_limits<float>::max();
        math::vector3f spherePosition;
        int boxAxis;
        float boxSign;
        const math::transform3f *boxTransform;
        float cylinderCap;
        const math::transform3f *cylinderTransform;
    };
}

namespace core {
    class RaycastInterfaceImpl : public RaycastInterface {
    public:
        RaycastInterfaceImpl(const foundation::PlatformInterfacePtr &platform, const core::SceneInterfacePtr &scene) : _platform(platform), _scene(scene) {}
        ~RaycastInterfaceImpl() override {}

    public:
        void setSpaceCellSize(float size) override;
        auto addShape(const util::Description &desc, std::uint64_t uniqueId, std::uint64_t mask) -> ShapePtr override;
        auto rayCast(const math::vector3f &start, const math::vector3f &dir, float length, std::uint64_t mask) const -> RaycastResult override;
        auto getStatistics() const -> const StatInfo & override;
        void update(float dtSec) override;
        auto updateSpace(const BaseShapeImpl &shape) -> SpaceMap::ObjectId;

    private:
        const foundation::PlatformInterfacePtr _platform;
        const core::SceneInterfacePtr _scene;

        StatInfo _stats;
        SpaceMap _spaceMap = SpaceMap(1.0f);
        std::vector<std::shared_ptr<BaseShapeImpl>> _shapes;
        std::vector<const BaseShapeImpl *> _shapesBySpaceId;
    };
}

namespace core {
    class BaseShapeImpl : public RaycastInterface::Shape {
    public:
        const std::uint64_t uniqueId;
        std::uint64_t mask;
        const RaycastInterface::ShapeType type;
        bool enabled = true;
        SpaceMap::ObjectId spaceId = SpaceMap::INVALID_ID;

    public:
        BaseShapeImpl(RaycastInterfaceImpl &raycast, std::uint64_t id, std::uint64_t m, RaycastInterface::ShapeType t)
        : _raycast(raycast)
        , uniqueId(id)
        , mask(m)
        , type(t)
        {}

        ~BaseShapeImpl() override {}

        void setEnabled(bool value) override {
            enabled = value;
            spaceId = _raycast.updateSpace(*this);
        }
        void setMask(std::uint64_t value) override {
            mask = value;
        }
        
        const math::bound3f &getBounds() const {
            return _bounds;
        }
        virtual void preCast(const math::vector3f &start, const math::vector3f &dir, float length, IntersectIntermediateInfo &im) const = 0;
        virtual RaycastInterface::RaycastResult completeCast(const math::vector3f &start, const math::vector3f &dir, float length, const IntersectIntermediateInfo &im) const = 0;
        
    protected:
        template <typename T, typename F, math::bound3f(F::*)(const T &) const = &F::operator()>
        void _updateBounds(const std::vector<T> &elements, const F &getElementBounds) {
            _bounds = {};
            for (std::size_t i = 0; i < elements.size(); i++) {
                const math::bound3f bb = getElementBounds(elements[i]);
                _bounds = i == 0 ? bb : math::bound3f {
                    std::min(_bounds.xmin, bb.xmin), std::min(_bounds.ymin, bb.ymin), std::min(_bounds.zmin, bb.zmin),
                    std::max(_bounds.xmax, bb.xmax), std::max(_bounds.ymax, bb.ymax), std::max(_bounds.zmax, bb.zmax)
                };
            }
            spaceId = _raycast.updateSpace(*this);
        }

        RaycastInterfaceImpl &_raycast;
        math::bound3f _bounds = {};
    };
}

namespace core {
    class SphereShapeImpl : public BaseShapeImpl {
    public:
        SphereShapeImpl(RaycastInterfaceImpl &raycast, const core::SceneInterfacePtr &scene, const std::vector<math::vector3f> &points, const std::vector<double> &radiuses, std::uint64_t id, std::uint64_t m)
        : BaseShapeImpl(raycast, id, m, RaycastInterface::ShapeType::SPHERES)
        {
            for (std::size_t i = 0; i < points.size(); i++) {
                Sphere &element = _spheres.emplace_back(Sphere {});
                element.positionAndRadius = math::vector4f(points[i], float(radiuses[i]));
                element.finalTransform = math::transform3f::identity().translated(element.positionAndRadius.xyz);
                element.visual = scene->addBoundingSphere(points[i], float(radiuses[i]), math::color(1.0f, 0.0f, 1.0f, 0.7f));
            }
            _updateBounds(_spheres, _getElementBounds);
        }
        ~SphereShapeImpl() override {
            
        }
        void setTransform(const math::transform3f &trfm) override {
            for (Sphere &sphere : _spheres) {
                sphere.finalTransform = math::transform3f::identity().translated(sphere.positionAndRadius.xyz) * trfm;
                sphere.visual->setTransform(sphere.finalTransform);
            }
            _updateBounds(_spheres, _getElementBounds);
        }
        void preCast(const math::vector3f &start, const math::vector3f &dir, float length, IntersectIntermediateInfo &im) const override {
            for (const Sphere &sphere : _spheres) {
                const math::vector3f spherePosition(sphere.finalTransform.m41, sphere.finalTransform.m42, sphere.finalTransform.m43);
                const math::vector3f L = start - spherePosition;
                const float halfB = L.dot(dir);
                const float c = L.lengthSq() - sphere.positionAndRadius.w * sphere.positionAndRadius.w;
                const float d = halfB * halfB - c;
                if (d < 0.0f) {
                    continue;
                }
                const float sqrtD = std::sqrtf(d);
                float t = -halfB - sqrtD;
                if (t < 0.0f) {
                    t = -halfB + sqrtD;
                }
                if (t >= im.t || t > length || t < 0.0f) {
                    continue;
                }
                im.t = t;
                im.shape = this;
                im.spherePosition = spherePosition;
            }
        }
        RaycastInterface::RaycastResult completeCast(const math::vector3f &start, const math::vector3f &dir, float length, const IntersectIntermediateInfo &im) const override {
            RaycastInterface::RaycastResult result;
            result.uniqueId = uniqueId;
            result.point = start + dir * im.t;
            result.normal = (result.point - im.spherePosition).normalized(1.0f);
            return result;
        }
        
    private:
        struct Sphere {
            math::vector4f positionAndRadius;
            math::transform3f finalTransform;
            core::SceneInterface::BoundingSpherePtr visual;
        };
        static constexpr auto _getElementBounds = [](const Sphere &sphere) {
            return math::bound3f::getWorldBounds(sphere.finalTransform, sphere.positionAndRadius.w);
        };
        std::vector<Sphere> _spheres;
    };
}

namespace core {
    class BoxShapeImpl : public BaseShapeImpl {
    public:
        BoxShapeImpl(RaycastInterfaceImpl &raycast, const core::SceneInterfacePtr &scene, const std::vector<math::vector3f> &points, const std::vector<math::vector3f> &extents, std::uint64_t id, std::uint64_t m)
        : BaseShapeImpl(raycast, id, m, RaycastInterface::ShapeType::BOXES)
        {
            for (std::size_t i = 0; i < points.size(); i++) {
                Box &element = _boxes.emplace_back(Box {});
                element.position = points[i];
                element.bounds = {-extents[i].x, -extents[i].y, -extents[i].z, extents[i].x, extents[i].y, extents[i].z};
                element.finalTransform = math::transform3f::identity().translated(element.position);
                element.visual = scene->addBoundingBox(points[i], element.bounds, math::color(1.0f, 0.0f, 1.0f, 0.7f));
            }
            _updateBounds(_boxes, _getElementBounds);
        }
        ~BoxShapeImpl() override {
            
        }
        void setTransform(const math::transform3f &trfm) override {
            for (Box &box : _boxes) {
                box.finalTransform = math::transform3f::identity().translated(box.position) * trfm;
                box.visual->setTransform(box.finalTransform);
            }
            _updateBounds(_boxes, _getElementBounds);
        }
        void preCast(const math::vector3f &start, const math::vector3f &dir, float length, IntersectIntermediateInfo &im) const override {
            auto preCastSingle = [](const math::vector3f &localOrigin, const math::vector3f &localDir, float length, const math::bound3f &bb, IntersectIntermediateInfo &im) {
                float tEnter = -std::numeric_limits<float>::max();
                float tExit = std::numeric_limits<float>::max();
                int enterAxis = -1;
                int exitAxis = -1;

                const float minVal[3] = { bb.xmin, bb.ymin, bb.zmin };
                const float maxVal[3] = { bb.xmax, bb.ymax, bb.zmax };

                for (int i = 0; i < 3; ++i) {
                    const float origin = localOrigin.flat[i];
                    const float dir = localDir.flat[i];

                    if (std::fabs(dir) < std::numeric_limits<float>::epsilon()) {
                        if (origin < minVal[i] || origin > maxVal[i]) {
                            return false;
                        }
                        continue;
                    }
                    const float invDir = 1.0f / dir;
                    float t0 = (minVal[i] - origin) * invDir;
                    float t1 = (maxVal[i] - origin) * invDir;
                    if (t0 > t1) {
                        std::swap(t0, t1);
                    }
                    if (t0 > tEnter) {
                        tEnter = t0;
                        enterAxis = i;
                    }
                    if (t1 < tExit) {
                        tExit = t1;
                        exitAxis = i;
                    }
                }

                if (tEnter > tExit || tExit < 0.0f || tEnter > length) {
                    return false;
                }
                const float t = (tEnter >= 0.0f) ? tEnter : tExit;
                if (t >= im.t || t < 0.0f || t > length) {
                    return false;
                }
                im.t = t;
                im.boxAxis = (tEnter >= 0.0f) ? enterAxis : exitAxis;
                im.boxSign = (tEnter >= 0.0f ? (localDir.flat[im.boxAxis] < 0.0f) : (localDir.flat[im.boxAxis] > 0.0f)) ? 1.0f : -1.0f;
                return true;
            };
            
            for (const Box &box : _boxes) {
                const math::vector3f delta(start.x - box.finalTransform.m41, start.y - box.finalTransform.m42, start.z - box.finalTransform.m43);
                const math::vector3f localOrigin(
                    delta.x * box.finalTransform.m11 + delta.y * box.finalTransform.m12 + delta.z * box.finalTransform.m13,
                    delta.x * box.finalTransform.m21 + delta.y * box.finalTransform.m22 + delta.z * box.finalTransform.m23,
                    delta.x * box.finalTransform.m31 + delta.y * box.finalTransform.m32 + delta.z * box.finalTransform.m33
                );
                const math::vector3f localDir(
                    dir.x * box.finalTransform.m11 + dir.y * box.finalTransform.m12 + dir.z * box.finalTransform.m13,
                    dir.x * box.finalTransform.m21 + dir.y * box.finalTransform.m22 + dir.z * box.finalTransform.m23,
                    dir.x * box.finalTransform.m31 + dir.y * box.finalTransform.m32 + dir.z * box.finalTransform.m33
                );
                if (preCastSingle(localOrigin, localDir, length, box.bounds, im)) {
                    im.shape = this;
                    im.boxTransform = &box.finalTransform;
                }
            }
        }
        RaycastInterface::RaycastResult completeCast(const math::vector3f &start, const math::vector3f &dir, float length, const IntersectIntermediateInfo &im) const override {
            RaycastInterface::RaycastResult result;
            const float nx = im.boxSign * (im.boxAxis == 0 ? im.boxTransform->m11 : (im.boxAxis == 1 ? im.boxTransform->m21 : im.boxTransform->m31));
            const float ny = im.boxSign * (im.boxAxis == 0 ? im.boxTransform->m12 : (im.boxAxis == 1 ? im.boxTransform->m22 : im.boxTransform->m32));
            const float nz = im.boxSign * (im.boxAxis == 0 ? im.boxTransform->m13 : (im.boxAxis == 1 ? im.boxTransform->m23 : im.boxTransform->m33));
            result.normal = math::vector3f(nx, ny, nz).normalized(1.0f);
            result.point = start + dir * im.t;
            result.uniqueId = uniqueId;
            return result;
        }
        
    private:
        struct Box {
            math::vector3f position;
            math::bound3f bounds;
            math::transform3f finalTransform;
            core::SceneInterface::BoundingBoxPtr visual;
        };
        static constexpr auto _getElementBounds = [](const Box &box) {
            return math::bound3f::getWorldBounds(box.finalTransform, box.bounds);
        };
        std::vector<Box> _boxes;
    };
}

namespace core {
    class CylinderShapeImpl : public BaseShapeImpl {
    public:
        CylinderShapeImpl(RaycastInterfaceImpl &raycast, const core::SceneInterfacePtr &scene, const std::vector<math::vector3f> &points, const std::vector<double> &radiuses, const std::vector<double> &heights, std::uint64_t id, std::uint64_t m)
        : BaseShapeImpl(raycast, id, m, RaycastInterface::ShapeType::CYLINDERS)
        {
            const math::color color = math::color(1.0f, 0.0f, 1.0f, 0.7f);

            for (std::size_t i = 0; i < points.size(); i++) {
                Cylinder &element = _cylinders.emplace_back(Cylinder {});
                element.position = points[i];
                element.radius = float(radiuses[i]);
                element.halfHeight = 0.5f * float(heights[i]);
                element.finalTransform = math::transform3f::identity().translated(element.position);
                element.visual = scene->addLineSet();

                for (std::uint32_t s = 0; s < SEGMENTS; s++) {
                    const float a0 = 2.0f * MATH_PI * float(s) / float(SEGMENTS);
                    const float a1 = 2.0f * MATH_PI * float(s + 1) / float(SEGMENTS);
                    const math::vector3f p0 = math::vector3f(std::cos(a0), 0.0f, std::sin(a0)) * element.radius;
                    const math::vector3f p1 = math::vector3f(std::cos(a1), 0.0f, std::sin(a1)) * element.radius;
                    const math::vector3f h = math::vector3f(0.0f, element.halfHeight, 0.0f);
                    element.visual->setLine(s, p0 - h, p1 - h, color);
                    element.visual->setLine(SEGMENTS + s, p0 + h, p1 + h, color);
                    if (s % (SEGMENTS / 4) == 0) {
                        element.visual->setLine(2 * SEGMENTS + s / (SEGMENTS / 4), p0 - h, p0 + h, color);
                    }
                }
                element.visual->setTransform(element.finalTransform);
            }
            _updateBounds(_cylinders, _getElementBounds);
        }
        ~CylinderShapeImpl() override {

        }
        void setTransform(const math::transform3f &trfm) override {
            for (Cylinder &cylinder : _cylinders) {
                cylinder.finalTransform = math::transform3f::identity().translated(cylinder.position) * trfm;
                cylinder.visual->setTransform(cylinder.finalTransform);
            }
            _updateBounds(_cylinders, _getElementBounds);
        }
        void preCast(const math::vector3f &start, const math::vector3f &dir, float length, IntersectIntermediateInfo &im) const override {
            for (const Cylinder &cylinder : _cylinders) {
                const math::transform3f &tr = cylinder.finalTransform;
                const math::vector3f delta(start.x - tr.m41, start.y - tr.m42, start.z - tr.m43);
                const math::vector3f o(
                    delta.x * tr.m11 + delta.y * tr.m12 + delta.z * tr.m13,
                    delta.x * tr.m21 + delta.y * tr.m22 + delta.z * tr.m23,
                    delta.x * tr.m31 + delta.y * tr.m32 + delta.z * tr.m33
                );
                const math::vector3f d(
                    dir.x * tr.m11 + dir.y * tr.m12 + dir.z * tr.m13,
                    dir.x * tr.m21 + dir.y * tr.m22 + dir.z * tr.m23,
                    dir.x * tr.m31 + dir.y * tr.m32 + dir.z * tr.m33
                );
                const float rSq = cylinder.radius * cylinder.radius;
                float tBest = std::numeric_limits<float>::max();
                float cap = 0.0f;

                const float a = d.x * d.x + d.z * d.z;
                if (a > std::numeric_limits<float>::epsilon()) {
                    const float halfB = o.x * d.x + o.z * d.z;
                    const float disc = halfB * halfB - a * (o.x * o.x + o.z * o.z - rSq);
                    if (disc >= 0.0f) {
                        const float sqrtD = std::sqrt(disc);
                        for (const float t : {(-halfB - sqrtD) / a, (-halfB + sqrtD) / a}) {
                            if (t >= 0.0f && std::fabs(o.y + d.y * t) <= cylinder.halfHeight) {
                                tBest = t;
                                break;
                            }
                        }
                    }
                }
                if (std::fabs(d.y) > std::numeric_limits<float>::epsilon()) {
                    for (const float sign : {-1.0f, 1.0f}) {
                        const float t = (sign * cylinder.halfHeight - o.y) / d.y;
                        const float px = o.x + d.x * t;
                        const float pz = o.z + d.z * t;
                        if (t >= 0.0f && t < tBest && px * px + pz * pz <= rSq) {
                            tBest = t;
                            cap = sign;
                        }
                    }
                }
                if (tBest >= im.t || tBest > length) {
                    continue;
                }
                im.t = tBest;
                im.shape = this;
                im.cylinderCap = cap;
                im.cylinderTransform = &cylinder.finalTransform;
            }
        }
        RaycastInterface::RaycastResult completeCast(const math::vector3f &start, const math::vector3f &dir, float length, const IntersectIntermediateInfo &im) const override {
            RaycastInterface::RaycastResult result;
            const math::transform3f &tr = *im.cylinderTransform;
            const math::vector3f axis(tr.m21, tr.m22, tr.m23);
            const math::vector3f center(tr.m41, tr.m42, tr.m43);
            result.point = start + dir * im.t;

            if (im.cylinderCap != 0.0f) {
                result.normal = axis * im.cylinderCap;
            }
            else {
                const math::vector3f toPoint = result.point - center;
                const math::vector3f axialPart = axis * axis.dot(toPoint);
                result.normal = toPoint - axialPart;
            }

            result.normal = result.normal.normalized(1.0f);
            result.uniqueId = uniqueId;
            return result;
        }

    private:
        static const std::uint32_t SEGMENTS = 16;

        struct Cylinder {
            math::vector3f position;
            float radius;
            float halfHeight;
            math::transform3f finalTransform;
            core::SceneInterface::LineSetPtr visual;
        };
        static constexpr auto _getElementBounds = [](const Cylinder &cylinder) {
            const float r = cylinder.radius;
            const float h = cylinder.halfHeight;
            return math::bound3f::getWorldBounds(cylinder.finalTransform, {-r, -h, -r, r, h, r});
        };
        std::vector<Cylinder> _cylinders;
    };
}

namespace core {
    void RaycastInterfaceImpl::setSpaceCellSize(float size) {
        _spaceMap = SpaceMap(size);
        _shapesBySpaceId.clear();

        for (const std::shared_ptr<BaseShapeImpl> &shape : _shapes) {
            shape->spaceId = SpaceMap::INVALID_ID;
            shape->spaceId = updateSpace(*shape);
        }
    }

    auto RaycastInterfaceImpl::addShape(const util::Description &desc, std::uint64_t uniqueId, std::uint64_t mask) -> ShapePtr {
        const core::RaycastInterface::ShapeType shapeType = static_cast<core::RaycastInterface::ShapeType>(desc.getInteger("type", 0));
        const std::vector<math::vector3f> points = desc.getVector3fs("points");
        ShapePtr result;

        if (shapeType == core::RaycastInterface::ShapeType::SPHERES) {
            const std::vector<double> radiuses = desc.getNumbers("radiuses");
            result = _shapes.emplace_back(std::make_shared<SphereShapeImpl>(*this, _scene, points, radiuses, uniqueId, mask));
            _stats.spheresShapesCount++;
        }
        else if (shapeType == core::RaycastInterface::ShapeType::BOXES) {
            const std::vector<math::vector3f> extents = desc.getVector3fs("extents");
            result = _shapes.emplace_back(std::make_shared<BoxShapeImpl>(*this, _scene, points, extents, uniqueId, mask));
            _stats.boxesShapesCount++;
        }
        else if (shapeType == core::RaycastInterface::ShapeType::CYLINDERS) {
            const std::vector<double> radiuses = desc.getNumbers("radiuses");
            const std::vector<double> heights = desc.getNumbers("heights");
            result = _shapes.emplace_back(std::make_shared<CylinderShapeImpl>(*this, _scene, points, radiuses, heights, uniqueId, mask));
            _stats.cylindersShapesCount++;
        }
        else {
            _platform->logError("[RaycastInterfaceImpl::addShape] Unknown raycast shape type");
        }
        return result;
    }

    auto RaycastInterfaceImpl::rayCast(const math::vector3f &start, const math::vector3f &dir, float length, std::uint64_t mask) const -> RaycastResult {
        RaycastResult result;
        IntersectIntermediateInfo intermediate;
        _spaceMap.nearestObjectsAlongTheRay(start, dir * length, [&](SpaceMap::ObjectId id) {
            const BaseShapeImpl *shape = _shapesBySpaceId[id];
            if (shape->mask & mask) {
                shape->preCast(start, dir, length, intermediate);
                return intermediate.shape == shape;
            }
            return false;
        });
        if (intermediate.shape) {
            result = intermediate.shape->completeCast(start, dir, length, intermediate);
        }
        return result;
    }

    auto RaycastInterfaceImpl::getStatistics() const -> const StatInfo & {
        return _stats;
    }

    void RaycastInterfaceImpl::update(float dtSec) {
        util::cleanupUnused(_shapes, [this](std::shared_ptr<BaseShapeImpl> &shape) {
            shape->setEnabled(false);

            if (shape->type == ShapeType::SPHERES) {
                _stats.spheresShapesCount--;
            }
            else if (shape->type == ShapeType::BOXES) {
                _stats.boxesShapesCount--;
            }
            else {
                _stats.cylindersShapesCount--;
            }
        });
    }

    auto RaycastInterfaceImpl::updateSpace(const BaseShapeImpl &shape) -> SpaceMap::ObjectId {
        if (shape.enabled && shape.spaceId == SpaceMap::INVALID_ID) {
            const SpaceMap::ObjectId id = _spaceMap.addObject(shape.getBounds());
            _shapesBySpaceId.resize(std::max(_shapesBySpaceId.size(), std::size_t(id) + 1));
            _shapesBySpaceId[id] = &shape;
            return id;
        }
        if (shape.enabled) {
            _spaceMap.moveObject(shape.spaceId, shape.getBounds());
            return shape.spaceId;
        }
        if (shape.spaceId != SpaceMap::INVALID_ID) {
            _spaceMap.removeObject(shape.spaceId);
            _shapesBySpaceId[shape.spaceId] = nullptr;
        }
        return SpaceMap::INVALID_ID;
    }
}

namespace core {
    std::shared_ptr<RaycastInterface> RaycastInterface::instance(const foundation::PlatformInterfacePtr &platform, const core::SceneInterfacePtr &scene) {
        return std::make_shared<RaycastInterfaceImpl>(platform, scene);
    }
}

