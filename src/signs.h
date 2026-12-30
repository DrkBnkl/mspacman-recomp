// Die Tafeln ueber den Toren (ein Punkt, die noetige Zahl, ein Punkt): flach, immer zur Kamera gedreht und breiter als
// das Tor. Darum stecken ihre Raender in den Pfeilern, von "28" bleibt etwa nur die 8. Hier rueckt die ganze Tafel im
// fertigen Bild ein Stueck vor, auf dem Bildschirm bleibt sie, wo sie war. Was deutlich naeher ist, verdeckt sie weiter.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "dream/render/display_list.h"

namespace mspacman {

inline unsigned lift_signs(dream::render::Frame& frame) {
    using dream::render::Polygon;
    // Ziffern und ihr Schatten sind Koerper ohne Textur, aber jeder Streifen liegt in genau einer Tiefe. Sonst gibt es
    // so viele hintereinander nirgends.
    constexpr std::uint32_t kPlain = 0x20800000, kPlainIsp = 0x90000001, kDot = 0x3480244A;
    constexpr std::size_t kLeast = 20;
    constexpr float kLift = 1.06f;
    auto& solid = frame.lists[0];
    auto flat = [&](const Polygon& p) {
        if (p.tcw != 0 || p.tsp != kPlain || p.isp != kPlainIsp || p.count < 3)
            return 0.0f;
        const float z = frame.vertices[p.first].z;
        for (std::uint32_t k = 1; k < p.count; ++k)
            if (frame.vertices[p.first + k].z != z)
                return 0.0f;
        return z > 0.0f && z < 0.1f ? z : 0.0f;  // die Anzeige am Bildrand liegt ganz vorn
    };
    auto lift = [&](const Polygon& p) {
        for (std::uint32_t k = 0; k < p.count; ++k) {
            float& z = frame.vertices[p.first + k].z;
            z *= kLift;
            frame.max_z = std::max(frame.max_z, z);
        }
    };
    unsigned changed = 0;
    for (std::size_t s = 0; s < solid.size();) {
        const float z = flat(solid[s]);
        std::size_t e = s + 1;
        if (z > 0.0f)
            while (e < solid.size() && std::abs(flat(solid[e]) - z) < 0.002f * z)
                ++e;
        if (z > 0.0f && e - s >= kLeast) {
            float top = 1e9f, bottom = -1e9f, left = 1e9f, right = -1e9f, front = z, back = z;
            for (std::size_t i = s; i < e; ++i)
                for (std::uint32_t k = 0; k < solid[i].count; ++k) {
                    const auto& v = frame.vertices[solid[i].first + k];
                    top = std::min(top, v.y), bottom = std::max(bottom, v.y);
                    left = std::min(left, v.x), right = std::max(right, v.x);
                    front = std::max(front, v.z), back = std::min(back, v.z);
                }
            // Die Punkte daneben: dieselbe Tiefe, auf gleicher Hoehe, hoechstens eine Tafelbreite entfernt.
            const float width = right - left;
            for (const Polygon& p : frame.lists[2]) {
                if (p.tsp != kDot || p.count != 4)
                    continue;
                const auto &a = frame.vertices[p.first], &b = frame.vertices[p.first + 3];
                const float x = (a.x + b.x) / 2, y = (a.y + b.y) / 2;
                if (a.z >= back * 0.999f && a.z <= front * 1.001f && y > top && y < bottom && x > left - width && x < right + width)
                    lift(p);
            }
            for (std::size_t i = s; i < e; ++i)
                lift(solid[i]);
            ++changed;
        }
        s = e;
    }
    return changed;
}

}  // namespace mspacman
