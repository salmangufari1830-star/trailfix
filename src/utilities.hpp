#pragma once

#include <Geode/Geode.hpp>
#include <optional>
#include <tuple>
#include <vector>

namespace trailfix {
    using cocos2d::CCPoint;

    std::optional<CCPoint> getLineSegmentIntersection(
        CCPoint a1, CCPoint a2, CCPoint b1, CCPoint b2
    );

    CCPoint offsetPoint(
        std::optional<CCPoint> previousPoint,
        CCPoint currentPoint,
        std::optional<CCPoint> nextPoint,
        float distance
    );

    std::tuple<std::vector<CCPoint>, std::vector<bool>> createOffset(
        std::vector<CCPoint>& trailPath,
        float offset,
        float extensionLength
    );

    void fixPoints(
        std::vector<CCPoint>& trailPath,
        float offset,
        std::vector<CCPoint>& points,
        std::vector<bool>& labels,
        std::vector<CCPoint>& otherPoints
    );
}
