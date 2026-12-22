#include <Geode/Geode.hpp>
#include <cmath>

using namespace geode::prelude;

#include <Geode/modify/HardStreak.hpp>

class $modify(TFHardStreak, HardStreak) {
    static void onModify(auto& self) {
        (void) self.setHookPriority("HardStreak::updateStroke", 99999999);
    }

    $override
    void updateStroke(float dt) {
        if (!m_drawStreak)
            return;

        clear();
        if (m_pointArray->count() == 0 || getOpacity() == 0)
            return;

        const int strokeCount = m_isSolid ? 1 : 2;
        const CCPoint position = getPosition();

        // Match the game's native HardStreak coordinate conversion.
        CCObject* pointNode;
        CCARRAY_FOREACH(m_pointArray, pointNode) {
            static_cast<PointNode*>(pointNode)->m_point -= position;
        }
        m_currentPoint -= position;

        CCPoint points[4];

        for (int stroke = 0; stroke < strokeCount; ++stroke) {
            for (int i = 0; i < m_pointArray->count(); ++i) {
                CCPoint current = static_cast<PointNode*>(m_pointArray->objectAtIndex(i))->m_point;

                CCPoint next;
                if (i >= m_pointArray->count() - 1)
                    next = m_currentPoint;
                else
                    next = static_cast<PointNode*>(m_pointArray->objectAtIndex(i + 1))->m_point;

                if (current == next)
                    continue;

                if (m_isFlipped)
                    std::swap(current, next);

                for (int j = 0; j < 4; ++j)
                    points[j] = CCPointZero;

                const float width = (stroke == 0 ? 6.0f : 2.0f) * m_waveSize * m_pulseSize;
                if (width <= 0.0001f)
                    continue;

                CCPoint cornerOffset = CCPointZero;
                if (width >= 1.0f) {
                    const float angle = std::atan2(next.y - current.y, next.x - current.x)
                        + static_cast<float>(M_PI) * 0.5f;
                    cornerOffset = CCPoint(
                        std::cos(angle) * (width * 0.5f),
                        std::sin(angle) * (width * 0.5f)
                    );
                }

                const float absCornerX = std::fabs(cornerOffset.x);
                const double tanValue = std::tanh(std::asinh(absCornerX / (width * 0.5f)));
                const float unknownValue = std::fabs(static_cast<float>(tanValue) * absCornerX);

                bool pointedTip = false;
                if (i >= m_pointArray->count() - 1 && stroke == 0 && m_isFlipped) {
                    if (ccpDistance(current, next) > 10.0f) {
                        const float value = std::fabs(static_cast<float>(tanValue * 4.0));
                        current.x += 4.0f;
                        if (current.y >= next.y)
                            current.y -= value;
                        else
                            current.y += value;
                    }
                    pointedTip = true;
                }

                CCPoint currentOuter = current;
                CCPoint nextOuter = next;
                currentOuter.x -= absCornerX;
                nextOuter.x += absCornerX;

                if (stroke != 0) {
                    current.x += absCornerX;
                    next.x -= absCornerX;

                    if (nextOuter.y > currentOuter.y) {
                        current.y += unknownValue;
                        next.y -= unknownValue;
                    } else {
                        current.y -= unknownValue;
                        next.y += unknownValue;
                    }
                }

                if (nextOuter.y > currentOuter.y) {
                    currentOuter.y -= unknownValue;
                    nextOuter.y += unknownValue;

                    points[0] = currentOuter - cornerOffset;
                    points[1] = current + cornerOffset;
                    points[2] = (pointedTip ? next : nextOuter) + cornerOffset;
                    points[3] = next - cornerOffset;
                } else {
                    currentOuter.y += unknownValue;
                    nextOuter.y -= unknownValue;

                    points[0] = current - cornerOffset;
                    points[1] = currentOuter + cornerOffset;
                    points[2] = next + cornerOffset;
                    points[3] = (pointedTip ? next : nextOuter) - cornerOffset;
                }

                const _ccColor3B color = stroke == 0 ? getColor() : _ccColor3B{255, 255, 255};
                float opacity = static_cast<float>(getOpacity()) / 255.0f;
                if (stroke != 0)
                    opacity *= 0.65f;

                drawPolygon(
                    points,
                    4,
                    {
                        color.r / 255.0f,
                        color.g / 255.0f,
                        color.b / 255.0f,
                        opacity
                    },
                    0.0f,
                    {0, 0, 0, 0}
                );
            }
        }

        // Restore the points exactly as the native renderer does.
        CCARRAY_FOREACH(m_pointArray, pointNode) {
            static_cast<PointNode*>(pointNode)->m_point += position;
        }
        m_currentPoint += position;
    }
};
