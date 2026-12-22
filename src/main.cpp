#include <Geode/Geode.hpp>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

using namespace geode::prelude;

#include <Geode/modify/HardStreak.hpp>
class $modify(TFHardStreak, HardStreak) {
    static void onModify(auto& self) {
        (void) self.setHookPriority("HardStreak::updateStroke", 99999999);
    }

    $override
    void updateStroke(float i_deltaTime) {
        // Temporary diagnostics: log each HardStreak instance periodically.
        // Pointer identity lets us compare the two player streak objects without
        // assuming an undocumented P1/P2 ownership field.
        static std::unordered_map<std::uintptr_t, unsigned> l_diagFrames;
        const auto l_id = reinterpret_cast<std::uintptr_t>(this);
        const unsigned l_frame = ++l_diagFrames[l_id];
        const bool l_logThisFrame = (l_frame == 1 || l_frame % 60 == 0);

        const size_t l_pointCount = m_pointArray ? m_pointArray->count() : 0;
        if (l_logThisFrame) {
            CCPoint l_first = CCPointZero;
            CCPoint l_last = CCPointZero;
            if (l_pointCount > 0) {
                auto* l_firstNode = static_cast<PointNode*>(m_pointArray->objectAtIndex(0));
                auto* l_lastNode = static_cast<PointNode*>(m_pointArray->objectAtIndex(l_pointCount - 1));
                if (l_firstNode) l_first = l_firstNode->m_point;
                if (l_lastNode) l_last = l_lastNode->m_point;
            }

            log::info(
                "[TrailFix-DIAG] id={} parent={} draw={} opacity={} points={} solid={} flipped={} waveSize={} pulseSize={} pos=({}, {}) current=({}, {}) first=({}, {}) last=({}, {})",
                l_id,
                reinterpret_cast<std::uintptr_t>(getParent()),
                m_drawStreak,
                getOpacity(),
                l_pointCount,
                m_isSolid,
                m_isFlipped,
                m_waveSize,
                m_pulseSize,
                getPosition().x,
                getPosition().y,
                m_currentPoint.x,
                m_currentPoint.y,
                l_first.x,
                l_first.y,
                l_last.x,
                l_last.y
            );
        }

        clear();

        if (!m_drawStreak || !m_pointArray || getOpacity() == 0) {
            return;
        }

        if (l_pointCount == 0) {
            return;
        }

        const CCPoint l_position = getPosition();
        std::vector<CCPoint> l_trailPath;
        l_trailPath.reserve(l_pointCount + 1);

        for (size_t i = 0; i < l_pointCount; i++) {
            auto* l_node = static_cast<PointNode*>(m_pointArray->objectAtIndex(i));
            if (!l_node) {
                break;
            }

            const CCPoint l_point = l_node->m_point - l_position;
            if (l_trailPath.empty() || l_trailPath.back() != l_point) {
                l_trailPath.push_back(l_point);
            }
        }

        const CCPoint l_currentPoint = m_currentPoint - l_position;
        if (l_trailPath.empty() || l_trailPath.back() != l_currentPoint) {
            l_trailPath.push_back(l_currentPoint);
        }

        if (l_trailPath.size() < 2) {
            return;
        }

        const size_t l_loopCount = m_isSolid ? 1 : 2;
        for (size_t l_loop = 0; l_loop < l_loopCount; l_loop++) {
            for (size_t i = 0; i + 1 < l_trailPath.size(); i++) {
                CCPoint l_segmentStart = l_trailPath[i];
                CCPoint l_segmentEnd = l_trailPath[i + 1];

                if (l_segmentStart == l_segmentEnd) {
                    continue;
                }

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
                        if (l_angle > 0.0f) l_angle += 360.0f;
                    } else {
                        l_angle -= 360.0f;
                    }

                    l_angle = (l_angle * 3.141593f) / 180.0f;
                    l_offset = CCPoint(
                        cosf(l_angle) * l_size * 0.5f,
                        sinf(l_angle) * l_size * 0.5f
                    );
                }

                float l_mul = 0.0f;
                if (l_size >= 1.0f && std::isfinite(l_size)) {
                    const float l_ratio = fminf(
                        1.0f,
                        fmaxf(0.0f, fabsf(l_offset.x) / (l_size * 0.5f))
                    );
                    l_mul = tanf(asinf(l_ratio));
                }
                const float l_yOffset = fabsf(l_mul * fabsf(l_offset.x));

                bool l_cutoff = false;
                if (i + 2 == l_trailPath.size() && l_loop == 0) {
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
                if (l_verts[3].y <= l_verts[1].y) l_bounds.y = -l_bounds.y;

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