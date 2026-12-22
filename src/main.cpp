#include <Geode/Geode.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

using namespace geode::prelude;

namespace tf_drawfix {
    constexpr float epsilon = 0.00001f;

    CCPoint normalize(CCPoint const& point) {
        float length = std::sqrt(point.x * point.x + point.y * point.y);
        if (length <= epsilon) return CCPointZero;
        return CCPoint(point.x / length, point.y / length);
    }

    std::optional<CCPoint> lineIntersection(
        CCPoint const& a1, CCPoint const& a2,
        CCPoint const& b1, CCPoint const& b2
    ) {
        CCPoint a = a2 - a1;
        CCPoint b = b2 - b1;
        float denominator = a.cross(b);
        if (std::fabs(denominator) <= epsilon) return std::nullopt;

        CCPoint delta = b1 - a1;
        float t = delta.cross(b) / denominator;
        float u = delta.cross(a) / denominator;

        if (t < -epsilon || t > 1.f + epsilon ||
            u < -epsilon || u > 1.f + epsilon) {
            return std::nullopt;
        }

        return a1 + a * t;
    }

    // Build one side of the wave trail using miter joins.
    // The source trail points are never modified.
    std::vector<CCPoint> makeOffsetPath(
        std::vector<CCPoint> const& path,
        float distance
    ) {
        std::vector<CCPoint> result;
        result.reserve(path.size());

        if (path.size() < 2) return result;

        for (size_t i = 0; i < path.size(); ++i) {
            CCPoint current = path[i];

            if (i == 0) {
                CCPoint normal = normalize((current - path[i + 1]).getPerp());
                result.push_back(current + normal * distance);
                continue;
            }

            if (i + 1 == path.size()) {
                CCPoint normal = normalize((current - path[i - 1]).getRPerp());
                result.push_back(current + normal * distance);
                continue;
            }

            CCPoint n1 = normalize((current - path[i - 1]).getRPerp());
            CCPoint n2 = normalize((current - path[i + 1]).getPerp());
            CCPoint bisector = normalize(n1 + n2);

            if (bisector == CCPointZero) {
                result.push_back(current + n1 * distance);
                continue;
            }

            float denominator = std::sqrt(std::max(
                0.05f,
                0.5f + 0.5f * n1.dot(n2)
            ));
            result.push_back(current + bisector * (distance / denominator));
        }

        return result;
    }

    // Collapse the section of an offset path that folds back through itself.
    // Keeping the point count unchanged preserves correspondence with the
    // opposite side of the trail when the strip is triangulated.
    void removeSelfIntersections(std::vector<CCPoint>& points) {
        if (points.size() < 4) return;

        size_t safety = points.size() * points.size();
        bool changed = true;

        while (changed && safety-- > 0) {
            changed = false;

            for (size_t i = 0; i + 2 < points.size() && !changed; ++i) {
                for (size_t j = i + 2; j + 1 < points.size(); ++j) {
                    auto intersection = lineIntersection(
                        points[i], points[i + 1],
                        points[j], points[j + 1]
                    );

                    if (!intersection) continue;

                    for (size_t k = i + 1; k <= j; ++k) {
                        points[k] = *intersection;
                    }

                    changed = true;
                    break;
                }
            }
        }
    }
}

class $modify(TFHardStreak, HardStreak) {
    static void onModify(auto& self) {
        (void) self.setHookPriority("HardStreak::updateStroke", 99999999);
    }

    $override
    void updateStroke(float i_deltaTime) {
        clear();

        if (!m_drawStreak || m_pointArray->count() == 0 || getOpacity() == 0) {
            return;
        }

        // Work in HardStreak-local coordinates without temporarily changing
        // the game's stored PointNode coordinates.
        CCPoint position = getPosition();
        std::vector<CCPoint> trailPath;
        trailPath.reserve(m_pointArray->count() + 1);

        for (unsigned int i = 0; i < m_pointArray->count(); ++i) {
            auto* pointNode = static_cast<PointNode*>(m_pointArray->objectAtIndex(i));
            if (!pointNode) break;

            CCPoint point = pointNode->m_point - position;
            if (trailPath.empty() || trailPath.back() != point) {
                trailPath.push_back(point);
            }
        }

        CCPoint currentPoint = m_currentPoint - position;
        if (trailPath.empty() || trailPath.back() != currentPoint) {
            trailPath.push_back(currentPoint);
        }

        if (trailPath.size() < 2) return;

        unsigned int loopCount = m_isSolid ? 1 : 2;
        float flip = m_isFlipped ? -1.f : 1.f;

        for (unsigned int loop = 0; loop < loopCount; ++loop) {
            float halfWidth = m_waveSize * (loop == 0 ? 3.f : 1.f) * m_pulseSize;
            if (halfWidth <= tf_drawfix::epsilon) continue;

            std::vector<CCPoint> leftPoints =
                tf_drawfix::makeOffsetPath(trailPath, halfWidth * flip);
            std::vector<CCPoint> rightPoints =
                tf_drawfix::makeOffsetPath(trailPath, -halfWidth * flip);

            tf_drawfix::removeSelfIntersections(leftPoints);
            tf_drawfix::removeSelfIntersections(rightPoints);

            // Preserve TrailFix's pointed outer trail tip. The inner highlight
            // remains unchanged, matching the original two-pass appearance.
            if (loop == 0 && !m_isFlipped &&
                ccpDistance(trailPath[trailPath.size() - 2], trailPath.back()) > 10.f) {
                leftPoints.back() = trailPath.back();
                rightPoints.back() = trailPath.back();
            }

            _ccColor3B color = loop == 0 ? getColor() : _ccColor3B{255, 255, 255};
            float opacity = getOpacity() / 255.f;
            if (loop != 0) opacity *= 0.65f;

            ccColor4F fill = {
                color.r / 255.f,
                color.g / 255.f,
                color.b / 255.f,
                opacity
            };

            for (size_t i = 0; i + 1 < trailPath.size(); ++i) {
                if (leftPoints[i] == leftPoints[i + 1] &&
                    rightPoints[i] == rightPoints[i + 1]) {
                    continue;
                }

                CCPoint vertices[4] = {
                    leftPoints[i],
                    rightPoints[i],
                    rightPoints[i + 1],
                    leftPoints[i + 1]
                };

                drawPolygon(vertices, 4, fill, 0.0, {0, 0, 0, 0});
            }
        }
    }
};
