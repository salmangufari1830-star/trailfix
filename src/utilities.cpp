#include "utilities.hpp"
#include <algorithm>
#include <cmath>

namespace trailfix {
    static constexpr float epsilon = 0.0001f;

    std::optional<CCPoint> getLineSegmentIntersection(
        CCPoint a1, CCPoint a2, CCPoint b1, CCPoint b2
    ) {
        if (a1 == a2 || b1 == b2) return std::nullopt;
        CCPoint d1 = a2 - a1;
        CCPoint d2 = b2 - b1;
        float cross = d1.cross(d2);
        if (std::fabs(cross) < epsilon) return std::nullopt;
        CCPoint delta = b1 - a1;
        float t1 = delta.cross(d2) / cross;
        float t2 = delta.cross(d1) / cross;
        if (t1 < -epsilon || t1 > 1.f + epsilon ||
            t2 < -epsilon || t2 > 1.f + epsilon) return std::nullopt;
        return a1 + d1 * t1;
    }

    CCPoint offsetPoint(
        std::optional<CCPoint> previousPoint,
        CCPoint currentPoint,
        std::optional<CCPoint> nextPoint,
        float distance
    ) {
        if (!previousPoint) {
            CCPoint normal = (currentPoint - *nextPoint).getPerp().normalize();
            return currentPoint + normal * distance;
        }
        if (!nextPoint) {
            CCPoint normal = (currentPoint - *previousPoint).getRPerp().normalize();
            return currentPoint + normal * distance;
        }

        CCPoint n1 = (currentPoint - *previousPoint).getRPerp().normalize();
        CCPoint n2 = (currentPoint - *nextPoint).getPerp().normalize();
        CCPoint bisector = (n1 + n2).normalize();
        float denominator = std::sqrt(std::max(0.0001f, 0.5f + 0.5f * n1.dot(n2)));
        return currentPoint + bisector * (distance / denominator);
    }

    std::tuple<std::vector<CCPoint>, std::vector<bool>> createOffset(
        std::vector<CCPoint>& trailPath,
        float offset,
        float extensionLength
    ) {
        std::vector<CCPoint> points;
        std::vector<bool> labels;
        if (trailPath.size() < 2) return {points, labels};

        points.reserve(trailPath.size());
        labels.reserve(trailPath.size() - 1);

        for (size_t i = 0; i < trailPath.size(); i++) {
            std::optional<CCPoint> previousPoint;
            std::optional<CCPoint> nextPoint;
            CCPoint currentPoint = trailPath[i];
            if (i > 0) previousPoint = trailPath[i - 1];
            if (i + 1 < trailPath.size()) nextPoint = trailPath[i + 1];

            if (!previousPoint) {
                currentPoint -= (*nextPoint - currentPoint).normalize() * extensionLength;
            } else if (!nextPoint) {
                float length = previousPoint->getDistance(currentPoint);
                float extension = (length > extensionLength + 5.f) ? -5.f : extensionLength - length;
                currentPoint += (currentPoint - *previousPoint).normalize() * extension;
            }

            CCPoint point = offsetPoint(previousPoint, currentPoint, nextPoint, offset);
            points.push_back(point);
            if (!previousPoint) continue;

            CCPoint actualDirection = (currentPoint - *previousPoint).normalize();
            CCPoint trailDirection = point - points[points.size() - 2];
            if (trailDirection.isZero()) {
                labels.push_back(true);
            } else {
                trailDirection = trailDirection.normalize();
                labels.push_back(actualDirection.dot(trailDirection) >= -1.f + epsilon);
            }
        }
        return {points, labels};
    }

    void fixPoints(
        std::vector<CCPoint>& trailPath,
        float offset,
        std::vector<CCPoint>& points,
        std::vector<bool>& labels,
        std::vector<CCPoint>& otherPoints
    ) {
        if (points.size() < 3 || labels.size() + 1 != points.size() ||
            otherPoints.size() != points.size() || trailPath.size() != points.size()) return;

        for (size_t i = 0; i < labels.size(); i++) {
            if (labels[i]) continue;
            if (i + 1 < labels.size() && !labels[i + 1] &&
                trailPath[i + 1].getDistanceSq(trailPath[i]) >
                trailPath[i + 2].getDistanceSq(trailPath[i + 1])) continue;

            CCPoint nextA, nextB, prevA, prevB;
            bool nextFinished = false;
            bool prevFinished = false;

            if (i == 0) {
                nextA = points[0];
                nextB = otherPoints[0];
            } else {
                nextA = points[i - 1];
                nextB = offsetPoint(trailPath[i - 1], trailPath[i], std::nullopt, offset);
            }

            if (i + 2 >= points.size()) {
                prevA = points.back();
                prevB = otherPoints.back();
            } else {
                prevA = points[i + 2];
                prevB = offsetPoint(std::nullopt, trailPath[i + 1], trailPath[i + 2], offset);
            }

            for (size_t j = 2; j < points.size() + 1; j++) {
                if (i + j >= points.size() && !nextFinished) {
                    nextFinished = true;
                    auto intersection = getLineSegmentIntersection(
                        points.back(), otherPoints.back(), nextA, nextB
                    );
                    if (intersection) {
                        for (size_t k = i; k < points.size(); k++) points[k] = *intersection;
                        for (size_t k = i; k < labels.size(); k++) labels[k] = true;
                        break;
                    }
                }

                if (i + 1 < j && !prevFinished) {
                    prevFinished = true;
                    auto intersection = getLineSegmentIntersection(
                        points[0], otherPoints[0], prevA, prevB
                    );
                    if (intersection) {
                        for (size_t k = 0; k < i + 2; k++) points[k] = *intersection;
                        for (size_t k = 0; k < i + 1; k++) labels[k] = true;
                        break;
                    }
                }

                if (!nextFinished) {
                    auto intersection = getLineSegmentIntersection(
                        points[i - 1 + j], points[i + j], nextA, nextB
                    );
                    if (intersection) {
                        for (size_t k = i; k < i + j; k++) points[k] = *intersection;
                        for (size_t k = i; k < i + j - 1; k++) labels[k] = true;
                        break;
                    }
                }

                if (!prevFinished) {
                    auto intersection = getLineSegmentIntersection(
                        points[i + 1 - j], points[i + 2 - j], prevA, prevB
                    );
                    if (intersection) {
                        for (size_t k = i + 2 - j; k < i + 2; k++) points[k] = *intersection;
                        for (size_t k = i + 2 - j; k < i + 1; k++) labels[k] = true;
                        break;
                    }
                }

                if (nextFinished && prevFinished) break;
            }
        }
    }
}
