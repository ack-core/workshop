
#include "simulation.h"
#include "util.h"
#include <algorithm>
#include <numeric>
#include <span>
#include <vector>

namespace core {
    class CollisionBodyBaseXZ : public SimulationInterface::Body {
    public:
        bool enabled = true;
        bool movable = false;

    public:
        ~CollisionBodyBaseXZ() override {}
    };
}

namespace core {
    class DynamicBodyBaseXZ : public CollisionBodyBaseXZ {
    public:
        const float invMass;
        math::transform3f transform;
        std::uint32_t group = 0;

    public:
        DynamicBodyBaseXZ(float m) : invMass(m >= 1.0f ? 1.0f / m : 0.0f), transform(math::transform3f::identity()) {
            movable = true;
        }
        ~DynamicBodyBaseXZ() override {}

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
        void setDamping(float percent) override {
            _damping = std::log(std::max(percent, std::numeric_limits<float>::min()) / 100.0f);
        }
        void update(float dtSec, const math::vector3f &gravity) {
            const math::vector3f v = (getVelocity() + gravity * dtSec) * std::exp(_damping * dtSec);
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
        float _damping = 0.0f;

    private:
        float _impulseFade = 0.0f;
        math::vector3f _impulse = {0.0f, 0.0f, 0.0f};
        math::vector3f _prevpos = {0.0f, 0.0f, 0.0f};
    };
}

namespace core {
    class CircleXZImpl : public DynamicBodyBaseXZ {
    public:
        const float radius;
        SpaceMapXZ::ObjectId spaceId = SpaceMapXZ::INVALID_ID;

    public:
        CircleXZImpl(const core::SceneInterfacePtr &scene, float m, float r) : DynamicBodyBaseXZ(m), radius(r) {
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
    class RotatingBodyBaseXZ : public DynamicBodyBaseXZ {
    public:
        float invInertia = 0.0f;

    public:
        RotatingBodyBaseXZ(float m) : DynamicBodyBaseXZ(m) {}
        ~RotatingBodyBaseXZ() override {}

        float getRadius() const override {
            return 0.0f;
        }
        void setTransform(const math::transform3f &trfm) override {
            _angle = _prevAngle = std::atan2(trfm.m31, trfm.m33);
            DynamicBodyBaseXZ::setTransform(math::transform3f({0, 1, 0}, -_angle).translated(trfm.v3.xyz));
        }
        void update(float dtSec, const math::vector3f &gravity) {
            const float angularVelocity = (_angle - _prevAngle) / _lastDt * std::exp(_damping * dtSec);
            DynamicBodyBaseXZ::update(dtSec, gravity);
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
                DynamicBodyBaseXZ::push(offset * (invMass / w), contact);
                _applyAngle();
            }
            else {
                DynamicBodyBaseXZ::push(offset, contact);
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
    class ConvexXZImpl : public RotatingBodyBaseXZ {
    public:
        std::vector<math::vector3f> localPoints;
        std::vector<math::vector3f> points;

    public:
        ConvexXZImpl(const core::SceneInterfacePtr &scene, float m, const std::vector<math::vector3f> &src, const math::vector3f &center) : RotatingBodyBaseXZ(m) {
            for (const math::vector3f &point : src) {
                localPoints.emplace_back(point.x - center.x, 0.0f, point.z - center.z);
            }

            float area = 0.0f;
            float moment = 0.0f;

            for (std::size_t i = 0; i < localPoints.size(); i++) {
                const math::vector3f &a = localPoints[i];
                const math::vector3f &b = localPoints[(i + 1) % localPoints.size()];
                const float cross = a.x * b.z - b.x * a.z;
                area += cross;
                moment += cross * (a.x * a.x + a.x * b.x + b.x * b.x + a.z * a.z + a.z * b.z + b.z * b.z);
            }

            const float inertiaPerMass = std::fabs(area) > std::numeric_limits<float>::epsilon() ? moment / (6.0f * area) : 0.0f;
            invInertia = invMass / std::max(inertiaPerMass, std::numeric_limits<float>::epsilon());
            points = localPoints;

            _visual = scene->addLineSet();
            _visual->fillAsClosedPolygon(localPoints, {0.0f, 1.0f, 1.0f, 0.7f});
        }
        ~ConvexXZImpl() override {}

        SimulationInterface::ShapeType getType() const override {
            return SimulationInterface::ShapeType::ConvexXZ;
        }
        void setTransform(const math::transform3f &trfm) override {
            RotatingBodyBaseXZ::setTransform(trfm);
            _updatePoints();
        }
        void update(float dtSec, const math::vector3f &gravity) {
            RotatingBodyBaseXZ::update(dtSec, gravity);
            _updatePoints();
        }
        void push(const math::vector3f &offset, const math::vector3f &contact) override {
            RotatingBodyBaseXZ::push(offset, contact);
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
    float crossXZ(const math::vector3f &o, const math::vector3f &a, const math::vector3f &b) {
        return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x);
    }

    bool isConvexXZ(const std::vector<math::vector3f> &points, const std::vector<std::size_t> &polygon) {
        for (std::size_t i = 0; i < polygon.size(); i++) {
            const std::size_t next = (i + 1) % polygon.size();
            if (crossXZ(points[polygon[i]], points[polygon[next]], points[polygon[(next + 1) % polygon.size()]]) < -std::numeric_limits<float>::epsilon()) {
                return false;
            }
        }
        return true;
    }

    std::vector<std::size_t> mergeByCommonEdgeXZ(const std::vector<std::size_t> &a, const std::vector<std::size_t> &b) {
        std::vector<std::size_t> result;
        for (std::size_t i = 0; i < a.size(); i++) {
            for (std::size_t j = 0; j < b.size(); j++) {
                if (a[i] == b[(j + 1) % b.size()] && a[(i + 1) % a.size()] == b[j]) {
                    for (std::size_t k = 0; k < a.size(); k++) {
                        result.emplace_back(a[(i + 1 + k) % a.size()]);
                    }
                    for (std::size_t k = 2; k < b.size(); k++) {
                        result.emplace_back(b[(j + k) % b.size()]);
                    }
                    return result;
                }
            }
        }
        return result;
    }

    // Ear clipping followed by Hertel-Mehlhorn merging of triangles. Polygon must be simple
    //
    std::vector<std::vector<math::vector3f>> splitConvexXZ(std::vector<math::vector3f> points) {
        float area = 0.0f;
        for (std::size_t i = 0; i < points.size(); i++) {
            area += crossXZ({0.0f, 0.0f, 0.0f}, points[i], points[(i + 1) % points.size()]);
        }
        if (area < 0.0f) {
            std::reverse(points.begin(), points.end());
        }

        std::vector<std::size_t> ring(points.size());
        std::iota(ring.begin(), ring.end(), 0);

        if (isConvexXZ(points, ring)) {
            return {points};
        }

        std::vector<std::vector<std::size_t>> parts;
        while (ring.size() > 3) {
            std::size_t i = 0;
            for (; i < ring.size(); i++) {
                const std::size_t a = ring[(i + ring.size() - 1) % ring.size()];
                const std::size_t b = ring[i];
                const std::size_t c = ring[(i + 1) % ring.size()];
                const float cross = crossXZ(points[a], points[b], points[c]);

                if (std::fabs(cross) <= std::numeric_limits<float>::epsilon()) {
                    break;
                }
                if (cross > 0.0f && std::none_of(ring.begin(), ring.end(), [&](std::size_t p) {
                    return p != a && p != b && p != c && crossXZ(points[a], points[b], points[p]) >= 0.0f && crossXZ(points[b], points[c], points[p]) >= 0.0f && crossXZ(points[c], points[a], points[p]) >= 0.0f;
                })) {
                    parts.push_back({a, b, c});
                    break;
                }
            }
            if (i == ring.size()) {
                break;
            }
            ring.erase(ring.begin() + i);
        }
        parts.emplace_back(std::move(ring));

        for (std::size_t a = 0; a < parts.size(); a++) {
            for (std::size_t b = a + 1; b < parts.size(); b++) {
                std::vector<std::size_t> merged = mergeByCommonEdgeXZ(parts[a], parts[b]);
                if (merged.size() && isConvexXZ(points, merged)) {
                    parts[a] = std::move(merged);
                    parts.erase(parts.begin() + b);
                    b = a;
                }
            }
        }

        std::vector<std::vector<math::vector3f>> result;
        for (const std::vector<std::size_t> &part : parts) {
            std::vector<math::vector3f> &polygon = result.emplace_back();
            for (std::size_t index : part) {
                polygon.emplace_back(points[index]);
            }
        }
        return result;
    }
}

namespace core {
    class ObstaclePolygonXZImpl : public CollisionBodyBaseXZ {
    public:
        std::vector<std::vector<math::vector3f>> parts;

    public:
        ObstaclePolygonXZImpl(const core::SceneInterfacePtr &scene, std::vector<math::vector3f> &&src) : parts(splitConvexXZ(src)), _srcParts(parts), _src(std::move(src)) {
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
            for (std::size_t i = 0; i < parts.size(); i++) {
                for (std::size_t k = 0; k < parts[i].size(); k++) {
                    parts[i][k] = _srcParts[i][k].transformed(ctransform, true);
                }
            }
            _transform = trfm;
            _visual->setTransform(ctransform);
        }
        const math::vector3f getVelocity() const override {
            return {};
        }
        void setVelocity(const math::vector3f &v) override {}
        void addImpulse(const math::vector3f &impulse, float timeSec) override {}
        void setDamping(float percent) override {}

    private:
        math::transform3f _transform = math::transform3f::identity();
        std::vector<std::vector<math::vector3f>> _srcParts;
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

    // Separating axis test for convex polygons. Normal points from a to b
    //
    bool checkCollisionPolygonPolygonXZ(std::span<const math::vector3f> a, std::span<const math::vector3f> b, CollisionInfo &info, math::vector3f &contact) {
        float penetration = std::numeric_limits<float>::max();
        math::vector3f normal = {0.0f, 0.0f, 0.0f};
        bool isAxisOfA = true;

        const auto projectXZ = [](std::span<const math::vector3f> points, const math::vector3f &axis, float &min, float &max) {
            min = std::numeric_limits<float>::max();
            max = -std::numeric_limits<float>::max();
            for (const math::vector3f &point : points) {
                const float projection = point.x * axis.x + point.z * axis.z;
                min = std::min(min, projection);
                max = std::max(max, projection);
            }
        };
        const auto deepestXZ = [&penetration, &projectXZ](std::span<const math::vector3f> points, const math::vector3f &direction) {
            float min, max;
            projectXZ(points, direction, min, max);
            math::vector3f summ = {0.0f, 0.0f, 0.0f};
            float weights = 0.0f;
            for (const math::vector3f &point : points) {
                const float weight = point.x * direction.x + point.z * direction.z - max + penetration;
                if (weight > 0.0f) {
                    summ = summ + point * weight;
                    weights += weight;
                }
            }
            return summ / weights;
        };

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

            if ((isInside || distance < obj.radius) && distance > std::numeric_limits<float>::epsilon()) {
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
}

namespace core {
    void resolveCollisionXZ(const CollisionInfo &info, DynamicBodyBaseXZ &a, DynamicBodyBaseXZ &b, const math::vector3f &contact) {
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
    class CircleCircleConstraintXZImpl : public SimulationInterface::Constraint {
    public:
        const std::weak_ptr<CircleXZImpl> a;
        const std::weak_ptr<CircleXZImpl> b;
        const float distance;

    public:
        CircleCircleConstraintXZImpl(const core::SceneInterfacePtr &scene, const std::shared_ptr<CircleXZImpl> &a, const std::shared_ptr<CircleXZImpl> &b, float distance) : a(a), b(b), distance(distance) {
            _visual = scene->addLineSet();
        }
        ~CircleCircleConstraintXZImpl() override {}

        bool isExpired() const {
            return a.expired() || b.expired();
        }
        void resolve() {
            const std::shared_ptr<CircleXZImpl> first = a.lock();
            const std::shared_ptr<CircleXZImpl> second = b.lock();

            if (first->enabled && second->enabled) {
                const math::vector3f d = second->transform.v3.xyz - first->transform.v3.xyz;
                const float current = d.xz.length();

                if (current > std::numeric_limits<float>::epsilon()) {
                    CollisionInfo info;
                    info.normal = math::vector3f(d.x / current, 0.0f, d.z / current);
                    info.penetration = distance - current;
                    resolveCollisionXZ(info, *first, *second, second->transform.v3.xyz);
                }
            }
        }
        void updateVisual() {
            const std::shared_ptr<CircleXZImpl> first = a.lock();
            const std::shared_ptr<CircleXZImpl> second = b.lock();

            _visual->setEnabled(first->enabled && second->enabled);
            _visual->setLine(0, first->transform.v3.xyz, second->transform.v3.xyz, {0.0f, 0.5f, 1.0f, 0.7f});
        }

    private:
        core::SceneInterface::LineSetPtr _visual;
    };
}

namespace core {
    class CircleConvexConstraintXZImpl : public SimulationInterface::Constraint {
    public:
        const std::weak_ptr<CircleXZImpl> circle;
        const std::weak_ptr<ConvexXZImpl> convex;
        const std::size_t vertexIndex;
        const float distance;

    public:
        CircleConvexConstraintXZImpl(const core::SceneInterfacePtr &scene, const std::shared_ptr<CircleXZImpl> &circle, const std::shared_ptr<ConvexXZImpl> &convex, std::size_t vertexIndex, float distance) : circle(circle), convex(convex), vertexIndex(vertexIndex), distance(distance) {
            _visual = scene->addLineSet();
        }
        ~CircleConvexConstraintXZImpl() override {}

        bool isExpired() const {
            return circle.expired() || convex.expired();
        }
        void resolve() {
            const std::shared_ptr<CircleXZImpl> c = circle.lock();
            const std::shared_ptr<ConvexXZImpl> p = convex.lock();

            if (c->enabled && p->enabled) {
                const math::vector3f vertex = p->points[vertexIndex];
                const math::vector3f d = c->transform.v3.xyz - vertex;
                const float current = d.xz.length();

                if (current > std::numeric_limits<float>::epsilon()) {
                    CollisionInfo info;
                    info.normal = math::vector3f(d.x / current, 0.0f, d.z / current);
                    info.penetration = distance - current;
                    resolveCollisionXZ(info, *p, *c, vertex);
                }
            }
        }
        void updateVisual() {
            const std::shared_ptr<CircleXZImpl> c = circle.lock();
            const std::shared_ptr<ConvexXZImpl> p = convex.lock();

            _visual->setEnabled(c->enabled && p->enabled);
            _visual->setLine(0, p->points[vertexIndex], c->transform.v3.xyz, {0.0f, 0.5f, 1.0f, 0.7f});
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
            else if (shapeType == core::SimulationInterface::ShapeType::ConvexXZ) {
                const float mass = float(desc.getNumber("mass", 0.0));
                const math::vector3f center = desc.getVector3f("center", {0.0f, 0.0f, 0.0f});
                result = _convexesXZ.emplace_back(std::make_shared<ConvexXZImpl>(_scene, mass, desc.getVector3fs("points"), center));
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

        auto addCircleCircleConstraintXZ(const BodyPtr &a, const BodyPtr &b, float distance) -> ConstraintPtr override {
            if (a == nullptr || b == nullptr || a == b || a->getType() != ShapeType::CircleXZ || b->getType() != ShapeType::CircleXZ) {
                _platform->logError("[SimulationInterfaceImpl::addCircleCircleConstraintXZ] Invalid bodies");
                return nullptr;
            }
            const std::shared_ptr<CircleXZImpl> first = std::static_pointer_cast<CircleXZImpl>(a);
            const std::shared_ptr<CircleXZImpl> second = std::static_pointer_cast<CircleXZImpl>(b);

            if (_joinGroups(*first, *second) == false) {
                _platform->logError("[SimulationInterfaceImpl::addCircleCircleConstraintXZ] Bodies belong to different constraint groups");
                return nullptr;
            }
            return _constraintsCircleCircleXZ.emplace_back(std::make_shared<CircleCircleConstraintXZImpl>(_scene, first, second, distance));
        }

        auto addCircleConvexConstraintXZ(const BodyPtr &circleBody, const BodyPtr &convexBody, std::size_t convexVertexIndex, float distance) -> ConstraintPtr override {
            if (circleBody == nullptr || convexBody == nullptr || circleBody->getType() != ShapeType::CircleXZ || convexBody->getType() != ShapeType::ConvexXZ) {
                _platform->logError("[SimulationInterfaceImpl::addCircleConvexConstraintXZ] Invalid bodies");
                return nullptr;
            }
            const std::shared_ptr<CircleXZImpl> circle = std::static_pointer_cast<CircleXZImpl>(circleBody);
            const std::shared_ptr<ConvexXZImpl> convex = std::static_pointer_cast<ConvexXZImpl>(convexBody);

            if (convexVertexIndex >= convex->points.size()) {
                _platform->logError("[SimulationInterfaceImpl::addCircleConvexConstraintXZ] Vertex index is out of range");
                return nullptr;
            }
            if (_joinGroups(*circle, *convex) == false) {
                _platform->logError("[SimulationInterfaceImpl::addCircleConvexConstraintXZ] Bodies belong to different constraint groups");
                return nullptr;
            }
            return _constraintsCircleConvexXZ.emplace_back(std::make_shared<CircleConvexConstraintXZImpl>(_scene, circle, convex, convexVertexIndex, distance));
        }

        void setGravity(const math::vector3f &gravity) override {
            _gravity = gravity;
        }

        void update(float dtSec) override {
            util::cleanupUnused(_circlesXZ, [this](std::shared_ptr<CircleXZImpl> &circle) {
                _circlesMap.removeObject(circle->spaceId);
                _circlesBySpaceId[circle->spaceId] = nullptr;
            });
            util::cleanupUnused(_convexesXZ);
            util::cleanupUnused(_obstaclesXZ);
            util::cleanupUnused(_constraintsCircleCircleXZ);
            std::erase_if(_constraintsCircleCircleXZ, [](const std::shared_ptr<CircleCircleConstraintXZImpl> &constraint) {
                return constraint->isExpired();
            });
            util::cleanupUnused(_constraintsCircleConvexXZ);
            std::erase_if(_constraintsCircleConvexXZ, [](const std::shared_ptr<CircleConvexConstraintXZImpl> &constraint) {
                return constraint->isExpired();
            });

            _statistics = StatInfo {_circlesXZ.size(), _convexesXZ.size(), _obstaclesXZ.size(), _constraintsCircleCircleXZ.size() + _constraintsCircleConvexXZ.size()};

            for (std::shared_ptr<CircleXZImpl> &obj : _circlesXZ) {
                if (obj->enabled && obj->movable) {
                    obj->update(dtSec, _gravity);
                }
            }
            for (std::shared_ptr<ConvexXZImpl> &obj : _convexesXZ) {
                if (obj->enabled && obj->movable) {
                    obj->update(dtSec, _gravity);
                }
            }

            for (std::shared_ptr<CircleCircleConstraintXZImpl> &constraint : _constraintsCircleCircleXZ) {
                constraint->resolve();
            }
            for (std::shared_ptr<CircleConvexConstraintXZImpl> &constraint : _constraintsCircleConvexXZ) {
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
                    if (other.enabled && (other.group == 0 || other.group != _circlesXZ[i]->group)) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionCircleCircleXZ(*_circlesXZ[i], other, info)) {
                            resolveCollisionXZ(info, *_circlesXZ[i], other, contact);
                        }
                    }
                }
                for (std::size_t c = 0; c < _obstaclesXZ.size(); c++) {
                    if (_obstaclesXZ[c]->enabled) {
                        for (const std::vector<math::vector3f> &part : _obstaclesXZ[c]->parts) {
                            _statistics.collisionChecksCount++;
                            if (checkCollisionCirclePolygonXZ(*_circlesXZ[i], part, info, contact)) {
                                resolveCollisionCircleObstacleXZ(info, *_circlesXZ[i], *_obstaclesXZ[c]);
                            }
                        }
                    }
                }
            }
            for (std::size_t i = 0; i < _convexesXZ.size(); i++) {
                ConvexXZImpl &convex = *_convexesXZ[i];
                if (convex.enabled == false) {
                    continue;
                }
                for (std::size_t c = 0; c < _circlesXZ.size(); c++) {
                    if (_circlesXZ[c]->enabled && (convex.group == 0 || convex.group != _circlesXZ[c]->group)) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionCirclePolygonXZ(*_circlesXZ[c], convex.points, info, contact)) {
                            resolveCollisionXZ(info, convex, *_circlesXZ[c], contact);
                        }
                    }
                }
                for (std::size_t c = i + 1; c < _convexesXZ.size(); c++) {
                    if (_convexesXZ[c]->enabled) {
                        _statistics.collisionChecksCount++;
                        if (checkCollisionPolygonPolygonXZ(convex.points, _convexesXZ[c]->points, info, contact)) {
                            resolveCollisionXZ(info, convex, *_convexesXZ[c], contact);
                        }
                    }
                }
                for (std::size_t c = 0; c < _obstaclesXZ.size(); c++) {
                    if (_obstaclesXZ[c]->enabled && convex.movable) {
                        for (const std::vector<math::vector3f> &part : _obstaclesXZ[c]->parts) {
                            _statistics.collisionChecksCount++;
                            if (checkCollisionPolygonPolygonXZ(part, convex.points, info, contact)) {
                                convex.push(info.normal * info.penetration, contact);
                            }
                        }
                    }
                }
            }

            for (std::shared_ptr<CircleXZImpl> &obj : _circlesXZ) {
                if (obj->enabled) {
                    obj->updateVisual();
                }
            }
            for (std::shared_ptr<ConvexXZImpl> &obj : _convexesXZ) {
                if (obj->enabled) {
                    obj->updateVisual();
                }
            }
            for (std::shared_ptr<CircleCircleConstraintXZImpl> &constraint : _constraintsCircleCircleXZ) {
                constraint->updateVisual();
            }
            for (std::shared_ptr<CircleConvexConstraintXZImpl> &constraint : _constraintsCircleConvexXZ) {
                constraint->updateVisual();
            }
        }

        auto getStatistics() const -> const StatInfo & override {
            return _statistics;
        }

    private:
        bool _joinGroups(DynamicBodyBaseXZ &a, DynamicBodyBaseXZ &b) {
            if (a.group && b.group && a.group != b.group) {
                return false;
            }
            std::uint32_t group = std::max(a.group, b.group);
            if (group == 0) {
                group = ++_lastGroup;
            }
            a.group = group;
            b.group = group;
            return true;
        }

    private:
        const foundation::PlatformInterfacePtr _platform;
        const core::SceneInterfacePtr _scene;

        std::uint32_t _lastGroup = 0x1000;
        math::vector3f _gravity = {0.0f, 0.0f, 0.0f};

        std::vector<std::shared_ptr<CircleXZImpl>> _circlesXZ;
        std::vector<std::shared_ptr<ConvexXZImpl>> _convexesXZ;
        std::vector<std::shared_ptr<ObstaclePolygonXZImpl>> _obstaclesXZ;
        std::vector<std::shared_ptr<CircleCircleConstraintXZImpl>> _constraintsCircleCircleXZ;
        std::vector<std::shared_ptr<CircleConvexConstraintXZImpl>> _constraintsCircleConvexXZ;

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

