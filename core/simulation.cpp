
#include "simulation.h"
#include "util.h"
#include <span>
#include <vector>

namespace {
    void projectXZ(std::span<const math::vector3f> points, const math::vector3f& axis, float& min, float& max) {
        min = std::numeric_limits<float>::max();
        max = -std::numeric_limits<float>::max();
        for (const math::vector3f& point : points) {
            const float projection = point.x * axis.x + point.z * axis.z;
            min = std::min(min, projection);
            max = std::max(max, projection);
        }
    }
    math::vector3f deepestXZ(std::span<const math::vector3f> points, const math::vector3f& direction) {
        float min, max;
        projectXZ(points, direction, min, max);
        math::vector3f summ = { 0.0f, 0.0f, 0.0f };
        float count = 0.0f;
        for (const math::vector3f& point : points) {
            if (point.x * direction.x + point.z * direction.z > max - 1.0e-4f) {
                summ = summ + point;
                count += 1.0f;
            }
        }
        return summ / count;
    }
}

namespace core {
    class CollisionBodyBase : public SimulationInterface::Body {
    public:
        bool enabled = true;
        bool movable = false;

    public:
        ~CollisionBodyBase() override {}
    };
}

namespace core {
    class DynamicBodyBase : public CollisionBodyBase {
    public:
        const float invMass;
        math::transform3f transform;

    public:
        DynamicBodyBase(float m) : invMass(m >= 1.0f ? 1.0f / m : 0.0f), transform(math::transform3f::identity()) {
            movable = true;
        }
        ~DynamicBodyBase() override {}

        void setEnabled(bool value) override {
            enabled = value;
        }
        void setMovable(bool value) override {
            movable = value;
        }
        void setTransform(const math::transform3f &trfm) override {
            transform = trfm;
            _prevpos = transform.v3.xyz;
            _lastDt = 1.0f;
        }
        void setVelocity(const math::vector3f &v) override {
            _prevpos = transform.v3.xyz - math::vector3f(v.x, 0.0f, v.z);
            _lastDt = 1.0f;
        }
        const math::transform3f getTransform() const override {
            return transform;
        }
        const math::vector3f getVelocity() const override {
            return (transform.v3.xyz - _prevpos) / _lastDt;
        }
        void addImpulse(const math::vector3f &impulse, float timeSec) override {
            _impulse = _impulse + math::vector3f(impulse.x, 0.0f, impulse.z);
            _impulseFade = std::log(100.0f) / std::max(timeSec, std::numeric_limits<float>::epsilon());
        }
        void update(float dtSec, const math::vector3f &gravity, float damping) {
            const math::vector3f v = (getVelocity() + gravity * dtSec) * std::exp(damping * dtSec);
            const math::vector3f impulseOffset = _impulse * dtSec;
            _prevpos = transform.v3.xyz + impulseOffset;
            _lastDt = std::max(dtSec, std::numeric_limits<float>::epsilon());
            transform.v3.xyz = transform.v3.xyz + math::vector3f(v.x, 0.0f, v.z) * dtSec + impulseOffset;
            _impulse = _impulse.lengthSq() > std::numeric_limits<float>::epsilon() ? _impulse * std::exp(-_impulseFade * dtSec) : math::vector3f(0.0f, 0.0f, 0.0f);
        }
        virtual float invMassAt(const math::vector3f& direction, const math::vector3f& contact) const {
            return invMass;
        }
        virtual void push(const math::vector3f &offset, const math::vector3f &contact) {
            transform.v3.xyz = transform.v3.xyz + offset;
        }

    protected:
        float _lastDt = 1.0f;

    private:
        float _impulseFade = 0.0f;
        math::vector3f _impulse = {0.0f, 0.0f, 0.0f};
        math::vector3f _prevpos = {0.0f, 0.0f, 0.0f};
    };
}

namespace core {
    class CircleXZImpl : public DynamicBodyBase {
    public:
        const float radius;
        SpaceMapXZ::ObjectId spaceId = SpaceMapXZ::INVALID_ID;

    public:
        CircleXZImpl(const core::SceneInterfacePtr &scene, float m, float r) : DynamicBodyBase(m), radius(r) {
            _visual = scene->addLineSet();
            _visual->fillAsCircle(24, radius, {0.0f, 1.0f, 1.0f, 0.7f});
        }
        ~CircleXZImpl() override {}

        SimulationInterface::ShapeType getType() const override {
            return SimulationInterface::ShapeType::CircleXZ;
        }
        float getRadius() const override {
            return radius;
        }
        void updateVisual() {
            _visual->setPosition(transform.v3.xyz);
        }

    private:
        core::SceneInterface::LineSetPtr _visual;
    };
}

namespace core {
    class RotatingBodyBase : public DynamicBodyBase {
    public:
        const float invInertia;

    public:
        RotatingBodyBase(float m, float inertiaPerMass) : DynamicBodyBase(m), invInertia(invMass / std::max(inertiaPerMass, std::numeric_limits<float>::epsilon())) {}
        ~RotatingBodyBase() override {}

        float getRadius() const override {
            return 0.0f;
        }
        void setTransform(const math::transform3f &trfm) override {
            _angle = _prevAngle = std::atan2(trfm.m31, trfm.m33);
            DynamicBodyBase::setTransform(math::transform3f({0, 1, 0}, -_angle).translated(trfm.v3.xyz));
        }
        void update(float dtSec, const math::vector3f &gravity, float damping) {
            const float angularVelocity = (_angle - _prevAngle) / _lastDt * std::exp(damping * dtSec);
            DynamicBodyBase::update(dtSec, gravity, damping);
            _prevAngle = _angle;
            _angle += angularVelocity * dtSec;
            _applyAngle();
        }
        float invMassAt(const math::vector3f &direction, const math::vector3f &contact) const override {
            const float lengthSq = direction.xz.lengthSq();
            const float rn = _cross(contact, direction);
            return lengthSq > std::numeric_limits<float>::epsilon() ? invMass + rn * rn / lengthSq * invInertia : invMass;
        }
        void push(const math::vector3f &offset, const math::vector3f &contact) override {
            const float w = invMassAt(offset, contact);
            if (w > std::numeric_limits<float>::epsilon()) {
                _angle += _cross(contact, offset) * invInertia / w;
                DynamicBodyBase::push(offset * (invMass / w), contact);
                _applyAngle();
            }
            else {
                DynamicBodyBase::push(offset, contact);
            }
        }

    private:
        float _cross(const math::vector3f &contact, const math::vector3f &v) const {
            const math::vector3f r = contact - transform.v3.xyz;
            return r.z * v.x - r.x * v.z;
        }
        void _applyAngle() {
            transform = math::transform3f({0, 1, 0}, -_angle).translated(transform.v3.xyz);
        }

    private:
        float _angle = 0.0f;
        float _prevAngle = 0.0f;
    };
}

namespace core {
    struct QuadXZCorners {
        math::vector3f points[4];
    };

    class QuadXZImpl : public RotatingBodyBase {
    public:
        const float halfWidth;
        const float halfLength;

    public:
        QuadXZImpl(const core::SceneInterfacePtr &scene, float m, float hw, float hl) : RotatingBodyBase(m, (hw * hw + hl * hl) / 3.0f), halfWidth(hw), halfLength(hl) {
            _visual = scene->addLineSet();
            _visual->fillAsClosedPolygon({{-hw, 0.0f, -hl}, {hw, 0.0f, -hl}, {hw, 0.0f, hl}, {-hw, 0.0f, hl}}, {0.0f, 1.0f, 1.0f, 0.7f});
        }
        ~QuadXZImpl() override {}

        SimulationInterface::ShapeType getType() const override {
            return SimulationInterface::ShapeType::QuadXZ;
        }
        auto corners() const -> QuadXZCorners {
            const math::vector3f &p = transform.v3.xyz;
            const math::vector3f x = transform.v0.xyz * halfWidth;
            const math::vector3f z = transform.v2.xyz * halfLength;
            return {{p - x - z, p + x - z, p + x + z, p - x + z}};
        }
        void updateVisual() {
            _visual->setTransform(transform);
        }

    private:
        core::SceneInterface::LineSetPtr _visual;
    };
}

namespace {
    std::vector<math::vector3f> relativeXZ(const std::vector<math::vector3f> &points, const math::vector3f &center) {
        std::vector<math::vector3f> result;
        for (const math::vector3f &point : points) {
            result.emplace_back(point.x - center.x, 0.0f, point.z - center.z);
        }
        return result;
    }
    float inertiaPerMassXZ(const std::vector<math::vector3f> &points) {
        float area = 0.0f;
        float moment = 0.0f;
        for (std::size_t i = 0; i < points.size(); i++) {
            const math::vector3f &a = points[i];
            const math::vector3f &b = points[(i + 1) % points.size()];
            const float cross = a.x * b.z - b.x * a.z;
            area += cross;
            moment += cross * (a.x * a.x + a.x * b.x + b.x * b.x + a.z * a.z + a.z * b.z + b.z * b.z);
        }
        return std::fabs(area) > std::numeric_limits<float>::epsilon() ? moment / (6.0f * area) : 0.0f;
    }
}

namespace core {
    class PolygonXZImpl : public RotatingBodyBase {
    public:
        const std::vector<math::vector3f> localPoints;
        std::vector<math::vector3f> points;

    public:
        PolygonXZImpl(const core::SceneInterfacePtr &scene, float m, const std::vector<math::vector3f> &src, const math::vector3f &center) : RotatingBodyBase(m, inertiaPerMassXZ(relativeXZ(src, center))), localPoints(relativeXZ(src, center)), points(localPoints) {
            _visual = scene->addLineSet();
            _visual->fillAsClosedPolygon(localPoints, {0.0f, 1.0f, 1.0f, 0.7f});
        }
        ~PolygonXZImpl() override {}

        SimulationInterface::ShapeType getType() const override {
            return SimulationInterface::ShapeType::PolygonXZ;
        }
        void setTransform(const math::transform3f &trfm) override {
            RotatingBodyBase::setTransform(trfm);
            _updatePoints();
        }
        void update(float dtSec, const math::vector3f &gravity, float damping) {
            RotatingBodyBase::update(dtSec, gravity, damping);
            _updatePoints();
        }
        void push(const math::vector3f &offset, const math::vector3f &contact) override {
            RotatingBodyBase::push(offset, contact);
            _updatePoints();
        }
        void updateVisual() {
            _visual->setTransform(transform);
        }

    private:
        void _updatePoints() {
            for (std::size_t i = 0; i < localPoints.size(); i++) {
                points[i] = localPoints[i].transformed(transform, true);
            }
        }

    private:
        core::SceneInterface::LineSetPtr _visual;
    };
}

namespace core {
    class ObstaclePolygonXZImpl : public CollisionBodyBase {
    public:
        std::vector<math::vector3f> points;
        
    public:
        ObstaclePolygonXZImpl(const core::SceneInterfacePtr &scene, std::vector<math::vector3f> &&src) : points(src), _src(std::move(src)) {
            _visual = scene->addLineSet();
            _visual->fillAsClosedPolygon(_src, {0.0f, 1.0f, 1.0f, 0.7f});
        }
        ~ObstaclePolygonXZImpl() override {}
        
        void setEnabled(bool value) override {
            enabled = value;
        }
        void setMovable(bool value) override {}
        SimulationInterface::ShapeType getType() const override {
            return SimulationInterface::ShapeType::ObstaclePolygonXZ;
        }
        float getRadius() const override {
            return 0.0f;
        }
        const math::transform3f getTransform() const override {
            return _transform;
        }
        void setTransform(const math::transform3f &trfm) override {
            const math::vector3f translation = math::vector3f(trfm.m41, trfm.m42, trfm.m43);
            const float yaw = std::atan2(trfm.m31, trfm.m33);
            math::transform3f ctransform = math::transform3f({0, 1, 0}, -yaw).translated(translation);
            points.clear();
            for (math::vector3f &point : _src) {
                points.emplace_back(point.transformed(ctransform, true));
            }
            _transform = trfm;
            _visual->setTransform(ctransform);
        }
        const math::vector3f getVelocity() const override {
            return {};
        }
        void setVelocity(const math::vector3f &v) override {}
        void addImpulse(const math::vector3f &impulse, float timeSec) override {}

    private:
        math::transform3f _transform = math::transform3f::identity();
        std::vector<math::vector3f> _src;
        core::SceneInterface::LineSetPtr _visual;
    };
}

namespace core {
    struct CollisionInfo {
        math::vector3f normal = {0, 0, 0};
        float penetration = -1.0f;
    };
    
    bool checkCollisionCircleCircleXZ(const CircleXZImpl &a, const CircleXZImpl &b, CollisionInfo &info) {
        const math::vector3f d = b.transform.v3.xyz - a.transform.v3.xyz;
        const float distSq = d.x * d.x + d.z * d.z;
        const float minDist = a.radius + b.radius;
        const float minDistSq = minDist * minDist;
        
        if (distSq < minDistSq && distSq > std::numeric_limits<float>::epsilon()) {
            const float distance = std::sqrtf(distSq);
            info.penetration = minDist - distance;
            info.normal.x = d.x / distance;
            info.normal.z = d.z / distance;
            return true;
        }
        return false;
    }
    bool checkCollisionQuadCircleXZ(const QuadXZImpl &a, const CircleXZImpl &b, CollisionInfo &info, math::vector3f &contact) {
        const math::vector3f &axisX = a.transform.v0.xyz;
        const math::vector3f &axisZ = a.transform.v2.xyz;
        const math::vector3f d = b.transform.v3.xyz - a.transform.v3.xyz;
        const float lx = d.x * axisX.x + d.z * axisX.z;
        const float lz = d.x * axisZ.x + d.z * axisZ.z;
        const float cx = std::max(-a.halfWidth, std::min(a.halfWidth, lx));
        const float cz = std::max(-a.halfLength, std::min(a.halfLength, lz));
        const math::vector3f offset = axisX * (lx - cx) + axisZ * (lz - cz);
        const float distance = offset.xz.length();

        if (distance > std::numeric_limits<float>::epsilon()) {
            if (distance < b.radius) {
                info.penetration = b.radius - distance;
                info.normal = math::vector3f(offset.x / distance, 0.0f, offset.z / distance);
                contact = b.transform.v3.xyz - offset;
                return true;
            }
            return false;
        }

        const float overlapX = a.halfWidth - std::fabs(lx);
        const float overlapZ = a.halfLength - std::fabs(lz);
        const bool alongX = overlapX < overlapZ;
        info.penetration = (alongX ? overlapX : overlapZ) + b.radius;
        info.normal = alongX ? axisX * std::copysign(1.0f, lx) : axisZ * std::copysign(1.0f, lz);
        contact = b.transform.v3.xyz + info.normal * (alongX ? overlapX : overlapZ);
        return true;
    }

    // Separating axis test for convex polygons. Normal points from a to b
    //
    bool checkCollisionPolygonsXZ(std::span<const math::vector3f> a, std::span<const math::vector3f> b, CollisionInfo &info, math::vector3f &contact) {
        float penetration = std::numeric_limits<float>::max();
        math::vector3f normal = {0.0f, 0.0f, 0.0f};
        bool isAxisOfA = true;

        for (const std::span<const math::vector3f> &polygon : {a, b}) {
            for (std::size_t i = 0; i < polygon.size(); i++) {
                const math::vector3f edge = polygon[(i + 1) % polygon.size()] - polygon[i];
                const float length = edge.xz.length();
                if (length > std::numeric_limits<float>::epsilon()) {
                    const math::vector3f axis = math::vector3f(edge.z / length, 0.0f, -edge.x / length);
                    float amin, amax, bmin, bmax;
                    projectXZ(a, axis, amin, amax);
                    projectXZ(b, axis, bmin, bmax);

                    const float forward = amax - bmin;
                    const float backward = bmax - amin;
                    if (forward <= 0.0f || backward <= 0.0f) {
                        return false;
                    }
                    if (std::min(forward, backward) < penetration) {
                        penetration = std::min(forward, backward);
                        normal = forward < backward ? axis : axis * -1.0f;
                        isAxisOfA = polygon.data() == a.data();
                    }
                }
            }
        }

        if (penetration == std::numeric_limits<float>::max()) {
            return false;
        }

        info.penetration = penetration;
        info.normal = normal;
        contact = isAxisOfA ? deepestXZ(b, normal * -1.0f) : deepestXZ(a, normal);
        return true;
    }

    // Separating axis test with quad projected by its extents. Normal points from obstacle to quad
    //
    bool checkCollisionQuadObstacleXZ(const QuadXZImpl &quad, const ObstaclePolygonXZImpl &obstacle, CollisionInfo &info, math::vector3f &contact) {
        const math::vector3f &p = quad.transform.v3.xyz;
        const math::vector3f &axisX = quad.transform.v0.xyz;
        const math::vector3f &axisZ = quad.transform.v2.xyz;
        float penetration = std::numeric_limits<float>::max();
        math::vector3f normal = {0.0f, 0.0f, 0.0f};
        bool isObstacleAxis = true;

        const auto separated = [&](const math::vector3f &axis, bool obstacleAxis) {
            float omin, omax;
            projectXZ(obstacle.points, axis, omin, omax);
            const float center = p.x * axis.x + p.z * axis.z;
            const float extent = quad.halfWidth * std::fabs(axisX.x * axis.x + axisX.z * axis.z) + quad.halfLength * std::fabs(axisZ.x * axis.x + axisZ.z * axis.z);
            const float forward = omax - center + extent;
            const float backward = center + extent - omin;
            if (forward <= 0.0f || backward <= 0.0f) {
                return true;
            }
            if (std::min(forward, backward) < penetration) {
                penetration = std::min(forward, backward);
                normal = forward < backward ? axis : axis * -1.0f;
                isObstacleAxis = obstacleAxis;
            }
            return false;
        };

        for (std::size_t i = 0; i < obstacle.points.size(); i++) {
            const math::vector3f edge = obstacle.points[(i + 1) % obstacle.points.size()] - obstacle.points[i];
            const float length = edge.xz.length();
            if (length > std::numeric_limits<float>::epsilon() && separated(math::vector3f(edge.z / length, 0.0f, -edge.x / length), true)) {
                return false;
            }
        }
        if (separated(axisX, false) || separated(axisZ, false) || penetration == std::numeric_limits<float>::max()) {
            return false;
        }

        info.penetration = penetration;
        info.normal = normal;
        contact = isObstacleAxis ? deepestXZ(quad.corners().points, normal * -1.0f) : deepestXZ(obstacle.points, normal);
        return true;
    }

    // Normal points from polygon to circle
    //
    bool checkCollisionCirclePolygonXZ(const CircleXZImpl &obj, std::span<const math::vector3f> points, CollisionInfo &info, math::vector3f &contact) {
        float minDistSq = std::numeric_limits<float>::max();
        bool isInside = false;
        math::vector3f closestPoint;
        const math::vector3f objpos = obj.transform.v3.xyz;

        for (std::size_t i = 0; i < points.size(); i++) {
            const math::vector3f &a = points[i];
            const math::vector3f &b = points[(i + 1) % points.size()];
            const math::vector3f edge = b - a;
            const math::vector3f toObj = objpos - a;
            const float t = std::max(0.0f, std::min(1.0f, (toObj.x * edge.x + toObj.z * edge.z) / edge.xz.lengthSq()));
            const math::vector3f pointOnEdge = math::vector3f(a.x + t * edge.x, 0.0f, a.z + t * edge.z);
            const float distSq = (objpos.xz - pointOnEdge.xz).lengthSq();
            if (minDistSq > distSq) {
                minDistSq = distSq;
                closestPoint = pointOnEdge;
            }
            if ((a.z > objpos.z) != (b.z > objpos.z) && (objpos.x < edge.x * (objpos.z - a.z) / edge.z + a.x)) {
                isInside = !isInside;
            }
        }
        
        if (minDistSq < std::numeric_limits<float>::max()) {
            const float distance = std::sqrtf(minDistSq);
            if (isInside || distance < obj.radius) {
                const float sign = isInside ? -1.0f : 1.0f;
                info.penetration = isInside ? distance + obj.radius : obj.radius - distance;
                info.normal.x = sign * (objpos.x - closestPoint.x) / distance;
                info.normal.z = sign * (objpos.z - closestPoint.z) / distance;
                contact = closestPoint;
                return true;
            }
        }
        
        return false;
    }

    void resolveCollisionXZ(const CollisionInfo &info, DynamicBodyBase &a, DynamicBodyBase &b, const math::vector3f &contact) {
        const math::vector3f push = info.normal * info.penetration;
        if (a.movable && b.movable) {
            const float aw = a.invMassAt(info.normal, contact);
            const float invMassSumm = aw + b.invMassAt(info.normal, contact);
            const float aShare = invMassSumm > 0.0f ? aw / invMassSumm : 0.5f;
            a.push(push * -aShare, contact);
            b.push(push * (1.0f - aShare), contact);
        }
        else if (a.movable) {
            a.push(push * -1.0f, contact);
        }
        else if (b.movable) {
            b.push(push, contact);
        }
    }
    void resolveCollisionCircleObstacleXZ(const CollisionInfo &info, CircleXZImpl &obj, ObstaclePolygonXZImpl &obstacle) {
        if (obj.movable) {
            obj.transform.v3.xyz = obj.transform.v3.xyz + info.normal * info.penetration;
        }
    }

}

namespace core {
    class DistanceConstraintImpl : public SimulationInterface::Constraint {
    public:
        const std::weak_ptr<CircleXZImpl> a;
        const std::weak_ptr<CollisionBodyBase> b;
        const float distance;

    public:
        DistanceConstraintImpl(const core::SceneInterfacePtr &scene, const std::shared_ptr<CircleXZImpl> &a, const std::shared_ptr<CollisionBodyBase> &b, float distance) : a(a), b(b), distance(distance) {
            _visual = scene->addLineSet();
        }
        ~DistanceConstraintImpl() override {}

        bool isExpired() const {
            return a.expired() || b.expired();
        }
        void resolve() {
            const std::shared_ptr<CircleXZImpl> circle = a.lock();
            const std::shared_ptr<CollisionBodyBase> other = b.lock();

            if (circle->enabled && other->enabled) {
                const math::vector3f d = other->getTransform().v3.xyz - circle->transform.v3.xyz;
                const float current = d.xz.length();

                if (current > std::numeric_limits<float>::epsilon()) {
                    CollisionInfo info;
                    info.normal = math::vector3f(d.x / current, 0.0f, d.z / current);
                    info.penetration = distance - current;

                    if (other->getType() != SimulationInterface::ShapeType::ObstaclePolygonXZ) {
                        DynamicBodyBase &body = static_cast<DynamicBodyBase &>(*other);
                        resolveCollisionXZ(info, *circle, body, body.transform.v3.xyz);
                    }
                    else if (circle->movable) {
                        circle->transform.v3.xyz -= info.normal * info.penetration;
                    }
                }
            }
        }
        void updateVisual() {
            const std::shared_ptr<CircleXZImpl> circle = a.lock();
            const std::shared_ptr<CollisionBodyBase> other = b.lock();

            _visual->setEnabled(circle->enabled && other->enabled);
            _visual->setLine(0, circle->transform.v3.xyz, other->getTransform().v3.xyz, {0.0f, 0.5f, 1.0f, 0.7f});
        }

    private:
        core::SceneInterface::LineSetPtr _visual;
    };
}

namespace core {
    class SimulationInterfaceImpl : public SimulationInterface {
    public:
        SimulationInterfaceImpl(const foundation::PlatformInterfacePtr &platform, const core::SceneInterfacePtr &scene) : _platform(platform), _scene(scene) {}
        ~SimulationInterfaceImpl() override {}
        
    public:
        auto addBody(const util::Description &desc) -> BodyPtr override {
            const core::SimulationInterface::ShapeType shapeType = static_cast<core::SimulationInterface::ShapeType>(desc.getInteger("type", 0));
            BodyPtr result;
            
            if (shapeType == core::SimulationInterface::ShapeType::CircleXZ) {
                const float mass = float(desc.getNumber("mass", 0.0));
                const float radius = float(desc.getNumber("radius", 1.0));
                CircleXZImpl &circle = *_circlesXZ.emplace_back(std::make_shared<CircleXZImpl>(_scene, mass, radius));
                circle.spaceId = _circlesMap.addObject(circle.transform.v3.xyz, radius);
                _circlesBySpaceId.resize(std::max(_circlesBySpaceId.size(), std::size_t(circle.spaceId) + 1));
                _circlesBySpaceId[circle.spaceId] = &circle;
                result = _circlesXZ.back();
            }
            else if (shapeType == core::SimulationInterface::ShapeType::QuadXZ) {
                const float mass = float(desc.getNumber("mass", 0.0));
                const float halfWidth = float(desc.getNumber("halfWidth", 1.0));
                const float halfLength = float(desc.getNumber("halfLength", 1.0));
                result = _quadsXZ.emplace_back(std::make_shared<QuadXZImpl>(_scene, mass, halfWidth, halfLength));
            }
            else if (shapeType == core::SimulationInterface::ShapeType::PolygonXZ) {
                const float mass = float(desc.getNumber("mass", 0.0));
                const math::vector3f center = desc.getVector3f("center", {0.0f, 0.0f, 0.0f});
                result = _polygonsXZ.emplace_back(std::make_shared<PolygonXZImpl>(_scene, mass, desc.getVector3fs("points"), center));
            }
            else if (shapeType == core::SimulationInterface::ShapeType::ObstaclePolygonXZ) {
                std::vector<math::vector3f> points = desc.getVector3fs("points");
                result = _obstaclesXZ.emplace_back(std::make_shared<ObstaclePolygonXZImpl>(_scene, std::move(points)));
            }
            else {
                _platform->logError("[SimulationInterfaceImpl::addBody] Unknown collision shape type");
            }
            return result;
        }
        auto addConstraint(const BodyPtr &a, const BodyPtr &b, float distance) -> ConstraintPtr override {
            if (a == nullptr || b == nullptr || a == b || (a->getType() != ShapeType::CircleXZ && b->getType() != ShapeType::CircleXZ)) {
                _platform->logError("[SimulationInterfaceImpl::addConstraint] Invalid bodies");
                return nullptr;
            }
            if (a->getType() != ShapeType::CircleXZ) {
                return addConstraint(b, a, distance);
            }
            return _constraints.emplace_back(std::make_shared<DistanceConstraintImpl>(_scene, std::static_pointer_cast<CircleXZImpl>(a), std::static_pointer_cast<CollisionBodyBase>(b), distance));
        }
        void setGravity(const math::vector3f &gravity) override {
            _gravity = gravity;
        }
        void setDamping(float percent) override {
            _damping = std::log(std::max(percent, std::numeric_limits<float>::min()) / 100.0f);
        }
        void update(float dtSec) override {
            util::cleanupUnused(_circlesXZ, [this](std::shared_ptr<CircleXZImpl> &circle) {
                _circlesMap.removeObject(circle->spaceId);
                _circlesBySpaceId[circle->spaceId] = nullptr;
            });
            util::cleanupUnused(_quadsXZ);
            util::cleanupUnused(_polygonsXZ);
            util::cleanupUnused(_obstaclesXZ);
            util::cleanupUnused(_constraints);
            std::erase_if(_constraints, [](const std::shared_ptr<DistanceConstraintImpl> &constraint) { return constraint->isExpired(); });

            _statistics = StatInfo {_circlesXZ.size(), _quadsXZ.size(), _polygonsXZ.size(), _obstaclesXZ.size(), _constraints.size()};

            for (std::shared_ptr<CircleXZImpl> &obj : _circlesXZ) {
                if (obj->enabled && obj->movable) {
                    obj->update(dtSec, _gravity, _damping);
                }
            }
            for (std::shared_ptr<QuadXZImpl> &obj : _quadsXZ) {
                if (obj->enabled && obj->movable) {
                    obj->update(dtSec, _gravity, _damping);
                }
            }
            for (std::shared_ptr<PolygonXZImpl> &obj : _polygonsXZ) {
                if (obj->enabled && obj->movable) {
                    obj->update(dtSec, _gravity, _damping);
                }
            }

            for (std::shared_ptr<DistanceConstraintImpl> &constraint : _constraints) {
                constraint->resolve();
            }

            for (std::shared_ptr<CircleXZImpl> &obj : _circlesXZ) {
                _circlesMap.moveObject(obj->spaceId, obj->transform.v3.xyz);
            }

            CollisionInfo info;
            math::vector3f contact;
            for (std::size_t i = 0; i < _circlesXZ.size(); i++) {
                if (_circlesXZ[i]->enabled == false) {
                    continue;
                }
                _circlesMap.getPairingObjectsAround(_circlesXZ[i]->spaceId, _circlesAround);
                for (SpaceMapXZ::ObjectId otherId : _circlesAround) {
                    CircleXZImpl &other = *_circlesBySpaceId[otherId];
                    if (other.enabled) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionCircleCircleXZ(*_circlesXZ[i], other, info)) {
                            resolveCollisionXZ(info, *_circlesXZ[i], other, contact);
                        }
                    }
                }
                for (std::size_t c = 0; c < _obstaclesXZ.size(); c++) {
                    if (_obstaclesXZ[c]->enabled) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionCirclePolygonXZ(*_circlesXZ[i], _obstaclesXZ[c]->points, info, contact)) {
                            resolveCollisionCircleObstacleXZ(info, *_circlesXZ[i], *_obstaclesXZ[c]);
                        }
                    }
                }
            }
            for (std::size_t i = 0; i < _quadsXZ.size(); i++) {
                QuadXZImpl &quad = *_quadsXZ[i];
                if (quad.enabled == false) {
                    continue;
                }
                for (std::size_t c = 0; c < _circlesXZ.size(); c++) {
                    if (_circlesXZ[c]->enabled) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionQuadCircleXZ(quad, *_circlesXZ[c], info, contact)) {
                            resolveCollisionXZ(info, quad, *_circlesXZ[c], contact);
                        }
                    }
                }
                for (std::size_t c = i + 1; c < _quadsXZ.size(); c++) {
                    if (_quadsXZ[c]->enabled) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionPolygonsXZ(quad.corners().points, _quadsXZ[c]->corners().points, info, contact)) {
                            resolveCollisionXZ(info, quad, *_quadsXZ[c], contact);
                        }
                    }
                }
                for (std::size_t c = 0; c < _obstaclesXZ.size(); c++) {
                    if (_obstaclesXZ[c]->enabled && quad.movable) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionQuadObstacleXZ(quad, *_obstaclesXZ[c], info, contact)) {
                            quad.push(info.normal * info.penetration, contact);
                        }
                    }
                }
            }
            for (std::size_t i = 0; i < _polygonsXZ.size(); i++) {
                PolygonXZImpl &polygon = *_polygonsXZ[i];
                if (polygon.enabled == false) {
                    continue;
                }
                for (std::size_t c = 0; c < _circlesXZ.size(); c++) {
                    if (_circlesXZ[c]->enabled) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionCirclePolygonXZ(*_circlesXZ[c], polygon.points, info, contact)) {
                            resolveCollisionXZ(info, polygon, *_circlesXZ[c], contact);
                        }
                    }
                }
                for (std::size_t c = 0; c < _quadsXZ.size(); c++) {
                    if (_quadsXZ[c]->enabled) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionPolygonsXZ(polygon.points, _quadsXZ[c]->corners().points, info, contact)) {
                            resolveCollisionXZ(info, polygon, *_quadsXZ[c], contact);
                        }
                    }
                }
                for (std::size_t c = i + 1; c < _polygonsXZ.size(); c++) {
                    if (_polygonsXZ[c]->enabled) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionPolygonsXZ(polygon.points, _polygonsXZ[c]->points, info, contact)) {
                            resolveCollisionXZ(info, polygon, *_polygonsXZ[c], contact);
                        }
                    }
                }
                for (std::size_t c = 0; c < _obstaclesXZ.size(); c++) {
                    if (_obstaclesXZ[c]->enabled && polygon.movable) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionPolygonsXZ(_obstaclesXZ[c]->points, polygon.points, info, contact)) {
                            polygon.push(info.normal * info.penetration, contact);
                        }
                    }
                }
            }

            for (std::shared_ptr<CircleXZImpl> &obj : _circlesXZ) {
                if (obj->enabled) {
                    obj->updateVisual();
                }
            }
            for (std::shared_ptr<QuadXZImpl> &obj : _quadsXZ) {
                if (obj->enabled) {
                    obj->updateVisual();
                }
            }
            for (std::shared_ptr<PolygonXZImpl> &obj : _polygonsXZ) {
                if (obj->enabled) {
                    obj->updateVisual();
                }
            }
            for (std::shared_ptr<DistanceConstraintImpl> &constraint : _constraints) {
                constraint->updateVisual();
            }
        }
        auto getStatistics() const -> const StatInfo & override {
            return _statistics;
        }

    private:
        const foundation::PlatformInterfacePtr _platform;
        const core::SceneInterfacePtr _scene;

        float _damping = 0.0f;
        math::vector3f _gravity = {0.0f, 0.0f, 0.0f};

        std::vector<std::shared_ptr<CircleXZImpl>> _circlesXZ;
        std::vector<std::shared_ptr<QuadXZImpl>> _quadsXZ;
        std::vector<std::shared_ptr<PolygonXZImpl>> _polygonsXZ;
        std::vector<std::shared_ptr<ObstaclePolygonXZImpl>> _obstaclesXZ;
        std::vector<std::shared_ptr<DistanceConstraintImpl>> _constraints;

        SpaceMapXZ _circlesMap = SpaceMapXZ(1.0f);
        std::vector<CircleXZImpl *> _circlesBySpaceId;
        std::vector<SpaceMapXZ::ObjectId> _circlesAround;

        StatInfo _statistics;
    };
}

namespace core {
    std::shared_ptr<SimulationInterface> SimulationInterface::instance(const foundation::PlatformInterfacePtr &platform, const core::SceneInterfacePtr &scene) {
        return std::make_shared<SimulationInterfaceImpl>(platform, scene);
    }
}

