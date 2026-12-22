#include <Geode/Geode.hpp>
#include <cmath>

using namespace geode::prelude;

#include <Geode/modify/HardStreak.hpp>
class $modify(TFHardStreak, HardStreak) {
    static void onModify(auto& self) {
        (void) self.setHookPriority("HardStreak::updateStroke", 99999999);
    }

    $override
    void updateStroke(float i_deltaTime) {
        if (!m_drawStreak) {
            return;
        }

        clear();

        if (!m_pointArray || getOpacity() == 0) {
            return;
        }

        const unsigned int l_pointCount = m_pointArray->count();
        if (l_pointCount == 0) {
            return;
        }

        const unsigned int l_loopCount = m_isSolid ? 1 : 2;
        const CCPoint l_position = getPosition();
        const CCPoint l_currentPoint = m_currentPoint - l_position;

        // Keep the game's point history in its original coordinate space.
        // Portal transitions can change the streak node transform while the
        // history is still being consumed, so only transform local copies.
        for (unsigned int i = 0; i < l_pointCount; i++) {
            auto* l_startNode = static_cast<PointNode*>(m_pointArray->objectAtIndex(i));
            if (!l_startNode) {
                continue;
            }

            CCPoint l_startPoint = l_startNode->m_point - l_position;
            CCPoint l_endPoint = l_currentPoint;

            if (i + 1 < l_pointCount) {
                auto* l_endNode = static_cast<PointNode*>(m_pointArray->objectAtIndex(i + 1));
                if (!l_endNode) {
                    continue;
                }
                l_endPoint = l_endNode->m_point - l_position;
            }

            if (l_startPoint == l_endPoint) {
                continue;
            }

            for (unsigned int l_loop = 0; l_loop < l_loopCount; l_loop++) {
                CCPoint l_segmentStart = l_startPoint;
                CCPoint l_segmentEnd = l_endPoint;

                if (m_isFlipped) {
                    CCPoint l_temp = l_segmentStart;
                    l_segmentStart = l_segmentEnd;
                    l_segmentEnd = l_temp;
                }

                const float l_size = m_waveSize * (l_loop == 0 ? 6.0f : 2.0f) * m_pulseSize;
                CCPoint l_offset = CCPointZero;

                if (l_size >= 1.0f && std::isfinite(l_size)) {
                    float l_angle = (atan2f(
                        l_segmentEnd.y - l_segmentStart.y,
                        l_segmentEnd.x - l_segmentStart.x
                    ) * 180.0f) / 3.141593f + 90.0f;

                    if (l_angle <= 360.0f) {
                        if (l_angle > 0.0f) {
                            l_angle += 360.0f;
                        }
                    } else {
                        l_angle -= 360.0f;
                    }

                    l_angle = (l_angle * 3.141593f) / 180.0f;
                    l_offset = CCPoint(
                        cosf(l_angle) * l_size * 0.5f,
                        sinf(l_angle) * l_size * 0.5f
                    );
                }

                // Avoid the original 0/0 path when the pulse width is below
                // one pixel. The intended offset is zero in that case.
                float l_mul = 0.0f;
                if (l_size >= 1.0f && std::isfinite(l_size)) {
                    const float l_ratio = fminf(
                        1.0f,
                        fmaxf(0.0f, fabsf(l_offset.x) / (l_size * 0.5f))
                    );
                    l_mul = tanf(asinf(l_ratio));
                }
                const float l_yOffset = fabsf(l_mul * fabsf(l_offset.x));

                bool l_cutoff;
                if (i + 1 < l_pointCount || l_loop != 0) {
                    l_cutoff = false;
                } else {
                    l_cutoff = !m_isFlipped;
                    if (!m_isFlipped && 10.0f < fabsf(ccpDistance(l_segmentStart, l_segmentEnd))) {
                        const float l_cutoffY = fabsf(l_mul * 4.0f);
                        l_segmentEnd.x -= 4.0f;
                        if (l_segmentEnd.y <= l_segmentStart.y) {
                            l_segmentEnd.y += l_cutoffY;
                        } else {
                            l_segmentEnd.y -= l_cutoffY;
                        }
                    }
                }

                CCPoint l_verts[4] = {
                    l_segmentStart, l_segmentStart,
                    l_segmentEnd, l_segmentEnd
                };
                CCPoint l_bounds = CCPoint(fabsf(l_offset.x), l_yOffset);
                if (l_verts[3].y <= l_verts[1].y) {
                    l_bounds.y = -l_bounds.y;
                }

                const bool l_startYLessThanEndY = l_verts[1].y < l_verts[3].y;
                l_verts[1] -= l_bounds;
                l_verts[3] += l_bounds;

                if (l_loop != 0) {
                    l_segmentStart += l_bounds;
                    l_segmentEnd -= l_bounds;
                }

                if (l_startYLessThanEndY) {
                    l_verts[0] = l_verts[1];
                    l_verts[1] = l_segmentStart;
                    l_verts[2] = l_verts[3];
                    l_verts[3] = l_segmentEnd;
                } else {
                    l_verts[0] = l_segmentStart;
                    l_verts[2] = l_segmentEnd;
                }

                if (l_cutoff) {
                    l_verts[2] = l_segmentEnd;
                    l_verts[3] = l_segmentEnd;
                }

                l_verts[0] = l_verts[0] - l_offset;
                l_verts[1] = l_verts[1] + l_offset;
                l_verts[2] = l_verts[2] + l_offset;
                l_verts[3] = l_verts[3] - l_offset;

                _ccColor3B l_color = {255, 255, 255};
                float l_opacity = getOpacity() / 255.0f;
                if (l_loop == 0) {
                    l_color = getColor();
                } else {
                    l_opacity *= 0.65f;
                }

                // Keep the original four-vertex polygon construction so the
                // characteristic triangular ends and silhouette are retained.
                drawPolygon(
                    l_verts,
                    4,
                    {
                        l_color.r / 255.0f,
                        l_color.g / 255.0f,
                        l_color.b / 255.0f,
                        l_opacity
                    },
                    0.0f,
                    {0, 0, 0, 0}
                );
            }
        }
    }
};
