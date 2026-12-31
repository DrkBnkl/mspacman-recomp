// Schneeflocken und aehnliche Punkte zeichnet das Spiel nicht in der Welt, sondern als Quadrate von genau 2 x 2 Punkten
// auf dem Bildschirm. Das Breitbild staucht nur die Welt; die Flocken wuerden beim Aufziehen zu liegenden Balken.
#pragma once
#include <cmath>
#include <cstdint>

#include "dream/render/display_list.h"

namespace mspacman {

// squeeze: 4:3 zum Bildformat, 1 heisst unveraendert. Liefert die Zahl der Flocken.
inline unsigned square_flakes(dream::render::Frame& frame, float squeeze) {
    constexpr std::uint32_t kPlain = 0x20800000;
    constexpr float kSize = 2.0f, kClose = 0.01f;
    if (squeeze == 1.0f)
        return 0;
    unsigned changed = 0;
    for (const auto& p : frame.lists[0]) {
        if (p.count != 4 || p.tcw != 0 || p.tsp != kPlain)
            continue;
        auto* v = &frame.vertices[p.first];  // links oben, rechts oben, links unten, rechts unten
        const auto is = [](float a, float b) { return std::abs(a - b) < kClose; };
        if (!is(v[1].x - v[0].x, kSize) || !is(v[2].y - v[0].y, kSize) || !is(v[1].y, v[0].y) || !is(v[2].x, v[0].x) ||
            !is(v[3].x, v[1].x) || !is(v[3].y, v[2].y))
            continue;
        const float middle = (v[0].x + v[1].x) / 2;
        for (int k = 0; k < 4; ++k)
            v[k].x = middle + (v[k].x - middle) * squeeze;
        ++changed;
    }
    return changed;
}

}  // namespace mspacman
