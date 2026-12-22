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

        const unsigned int pointCount = m_pointArray->count();
        if (pointCount == 0 || getOpacity() == 0)
            return;

        const unsigned int strokeCount = m_isSolid ? 1 : 2;
        const CCPoint position = getPosition();

        // HardStreak stores points in parent coordinates. Convert them to
        // local coordinates for drawing, then restore them before returning.
        for (unsigned int i = 0; i < pointCount; ++i) {
            auto* node = static_cast<PointNode*>(m_pointArray->objectAtIndex(i));
            if (!node)
                break;
            node->m_point -= position;
        }
        m_currentPoint -= position;

        for (unsigned int stroke = 0; stroke < strokeCount; ++stroke) {
            for (unsigned int i = 0; i < pointCount; ++i) {
                CCPoint current = static_cast<PointNode*>(m_pointArray->objectAtIndex(i))->m_point;
                CCPoint next = (i + 1 < pointCount)
                    ? static_cast<PointNode*>(m_pointArray->objectAtIndex(i + 1))->m_point
                    : m_currentPoint;

                if (current == next)
                    continue;

                // The flipped state reverses the segment direction. Keep this
                // behavior identical to the game's native HardStreak renderer.
                if (m_isFlipped) {
                    CCPoint temp = current;
                    current = next;
                    next = temp;
                }

                const float width = (stroke == 0 ? 6.0f : 2.0f) * m_waveSize * m_pulseSize;
                if (!std::isfinite(width) || width <= 0.0001f)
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
                const float tanValue = std::tanh(std::asinh(absCornerX / (width * 0.5f)));
                const float unknownValue = std::fabs(tanValue * absCornerX);

                // Preserve the pointed wave-trail tip on the flipped side.
                bool pointedTip = false;
                if (i >= pointCount - 1 && stroke == 0 && m_isFlipped) {
                    if (ccpDistance(current, next) > 10.0f) {
                        const float value = std::fabs(tanValue * 4.0f);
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

                CCPoint vertices[4];
                if (nextOuter.y > currentOuter.y) {
                    currentOuter.y -= unknownValue;
                    nextOuter.y += unknownValue;

                    vertices[0] = currentOuter - cornerOffset;
                    vertices[1] = current + cornerOffset;
                    vertices[2] = (pointedTip ? next : nextOuter) + cornerOffset;
                    vertices[3] = next - cornerOffset;
                } else {
                    currentOuter.y += unknownValue;
                    nextOuter.y -= unknownValue;

                    vertices[0] = current - cornerOffset;
                    vertices[1] = currentOuter + cornerOffset;
                    vertices[2] = next + cornerOffset;
                    vertices[3] = (pointedTip ? next : nextOuter) - cornerOffset;
                }

                _ccColor3B color = stroke == 0 ? getColor() : _ccColor3B{255, 255, 255};
                float opacity = static_cast<float>(getOpacity()) / 255.0f;
                if (stroke != 0)
                    opacity *= 0.65f;

                drawPolygon(
                    vertices,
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

        // Restore the stored points exactly as they were before rendering.
        for (unsigned int i = 0; i < pointCount; ++i) {
            auto* node = static_cast<PointNode*>(m_pointArray->objectAtIndex(i));
            if (!node)
                break;
            node->m_point += position;
        }
        m_currentPoint += position;
    }
};
