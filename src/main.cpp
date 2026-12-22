#include <Geode/Geode.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <unordered_map>
#include <vector>

#include "utilities.hpp"

using namespace geode::prelude;

#include <Geode/modify/HardStreak.hpp>
class $modify(TFHardStreak, HardStreak) {
    static void onModify(auto& self) {
        (void) self.setHookPriority("HardStreak::updateStroke", 99999999);
    }

    void drawTriangle(CCPoint const& a, CCPoint const& b, CCPoint const& c, ccColor4B color) {
        const unsigned int needed = m_nBufferCount + 3u;
        if (needed > m_uBufferCapacity) {
            const unsigned int newCapacity = std::max(
                needed,
                std::max(6u, m_uBufferCapacity * 2u)
            );
            auto* newBuffer = static_cast<ccV2F_C4B_T2F*>(
                std::realloc(m_pBuffer, newCapacity * sizeof(ccV2F_C4B_T2F))
            );
            if (!newBuffer) return;
            m_pBuffer = newBuffer;
            m_uBufferCapacity = newCapacity;
        }

        m_pBuffer[m_nBufferCount++] = {{a.x, a.y}, color, {0.f, 0.f}};
        m_pBuffer[m_nBufferCount++] = {{b.x, b.y}, color, {0.f, 0.f}};
        m_pBuffer[m_nBufferCount++] = {{c.x, c.y}, color, {0.f, 0.f}};
        m_bDirty = true;
    }

    void drawBand(
        std::vector<CCPoint>& trailPath,
        float halfWidth,
        float extensionLength,
        ccColor4B color,
        bool pointedTip
    ) {
        if (trailPath.size() < 2 || !std::isfinite(halfWidth) ||
            !std::isfinite(extensionLength) || std::fabs(halfWidth) < 0.001f) return;

        const float firstOffset = m_isFlipped ? halfWidth : -halfWidth;
        const float lastOffset = m_isFlipped ? -halfWidth : halfWidth;

        std::vector<CCPoint> firstPoints;
        std::vector<CCPoint> lastPoints;
        std::vector<bool> firstLabels;
        std::vector<bool> lastLabels;

        std::tie(firstPoints, firstLabels) =
            trailfix::createOffset(trailPath, firstOffset, extensionLength);
        std::tie(lastPoints, lastLabels) =
            trailfix::createOffset(trailPath, lastOffset, extensionLength);

        if (firstPoints.size() != trailPath.size() ||
            lastPoints.size() != trailPath.size()) return;

        // Fix both sides of the offset band. Fixing only the first side can
        // leave self-intersections in the opposite side of sharp wave turns.
        trailfix::fixPoints(
            trailPath, firstOffset, firstPoints, firstLabels, lastPoints
        );
        trailfix::fixPoints(
            trailPath, lastOffset, lastPoints, lastLabels, firstPoints
        );

        // The original TrailFix tapers the end of the outer (main) band
        // into a sharp point. Keep that visual behavior without tapering
        // the inner white highlight band.
        if (pointedTip && !m_isFlipped) {
            const CCPoint tip = (firstPoints.back() + lastPoints.back()) * 0.5f;
            firstPoints.back() = tip;
            lastPoints.back() = tip;
        }

        for (size_t i = 0; i + 1 < firstPoints.size(); i++) {
            if (firstPoints[i] != firstPoints[i + 1]) {
                drawTriangle(firstPoints[i], firstPoints[i + 1], lastPoints[i + 1], color);
            }
            if (lastPoints[i] != lastPoints[i + 1]) {
                drawTriangle(lastPoints[i + 1], lastPoints[i], firstPoints[i], color);
            }
        }
    }

    $override
    void updateStroke(float i_deltaTime) {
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
        if (!m_drawStreak || !m_pointArray || getOpacity() == 0 || l_pointCount < 2) return;

        const CCPoint position = getPosition();
        std::vector<CCPoint> trailPath;
        trailPath.reserve(l_pointCount + 1);

        for (size_t i = 0; i < l_pointCount; i++) {
            auto* node = static_cast<PointNode*>(m_pointArray->objectAtIndex(i));
            if (!node) break;
            const CCPoint point = node->m_point - position;
            if (trailPath.empty() || trailPath.back() != point) trailPath.push_back(point);
        }

        const CCPoint currentPoint = m_currentPoint - position;
        if (trailPath.empty() || trailPath.back() != currentPoint) {
            trailPath.push_back(currentPoint);
        }
        if (trailPath.size() < 2) return;

        const float relativeFactor = 3.f * m_waveSize * m_pulseSize;
        if (!std::isfinite(relativeFactor) || std::fabs(relativeFactor) < 0.001f) return;

        const ccColor4B mainColor = {
            getColor().r, getColor().g, getColor().b, getOpacity()
        };
        drawBand(trailPath, relativeFactor, relativeFactor, mainColor, true);

        if (!m_isSolid) {
            const GLubyte innerOpacity = static_cast<GLubyte>(
                std::clamp(static_cast<float>(getOpacity()) * 0.65f, 0.f, 255.f)
            );
            const ccColor4B innerColor = {255, 255, 255, innerOpacity};
            drawBand(trailPath, relativeFactor / 3.f, relativeFactor, innerColor, false);
        }
    }
};
