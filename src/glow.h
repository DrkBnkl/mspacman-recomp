// Die grossen Pillen: eine flache Scheibe und dahinter ihr Leuchten, beide immer zur Kamera gedreht. Die Kamera schaut
// schraeg von oben, darum lehnen die Flaechen nach hinten: Oben steckt das Leuchten in der Wand, unten, wo die Pille beim
// Auf und Ab tief kommt, stecken beide im Boden, und die Schnittkante ist gerade. Hier wird das fertige Bild geaendert,
// nicht das Spiel: Der obere Rand rueckt so weit vor, als stuende die Flaeche senkrecht wie die Wand, der Rest so weit,
// dass er auch ueber einem Boden liegt, der hoeher reicht als die Pille. Auf dem Bildschirm bleibt alles, wo es war,
// und was davor steht, verdeckt es weiter.
// Dasselbe Leuchten in anderer Farbe umgibt Figuren, etwa beim Stromschlag. Es bleibt, wie es ist: Weiter vorn
// ueberstrahlt es die Figur, und nur unten vorgezogen bekommt es eine schiefe Kante statt der geraden (ausprobiert).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "dream/render/display_list.h"

namespace mspacman {

// Wie sich Bildhoehe (mal Entfernung, in 640 Punkten) und Entfernung aendern, wenn ein Punkt in der Welt hoeher liegt
// (up) oder waagerecht von der Kamera weg (away; das Mass ist gleich, nur das Verhaeltnis zaehlt).
struct GlowCamera {
    float up_y = 0, up_w = 0, away_y = 0, away_w = 0;
};

inline unsigned upright_glows(dream::render::Frame& frame, const GlowCamera& camera) {
    using dream::render::Vertex;
    // Mischart und Farbe des Leuchtens. Die Adresse der Textur ist nicht in jedem Level dieselbe.
    constexpr std::uint32_t kGlow = 0x849024D3, kGlowColor = 0xFFFFFF00, kPill = 0x3480244A;
    unsigned changed = 0;
    auto& list = frame.lists[2];
    std::vector<dream::render::Polygon> added;
    for (std::size_t n = 0; n < list.size(); ++n) {
        auto& polygon = list[n];
        if (polygon.tsp != kGlow || polygon.count != 4 || frame.vertices[polygon.first].base != kGlowColor)
            continue;
        const Vertex* v = &frame.vertices[polygon.first];
        const float z = v[0].z;
        if (!(z > 0.0f && z < 0.1f) || v[1].z != z || v[2].z != z || v[3].z != z)
            continue;
        const float middle = (v[0].y + v[1].y + v[2].y + v[3].y) / 4;
        const float at = camera.up_y - (middle - 240.0f) / 640.0f * camera.up_w;
        if (at == 0.0f)
            continue;
        // 1/w ist auf jeder ebenen Flaeche linear in den Bildpunkten.
        const float slope = camera.up_w / 640.0f / at;
        if (!(slope > 0.0f && slope < 0.02f))  // Kamera von unten oder fast senkrecht von oben
            continue;
        const float flat_at = camera.away_y - (middle - 240.0f) / 640.0f * camera.away_w;
        float floor = flat_at == 0.0f ? 0.0f : -camera.away_w / 640.0f / flat_at;  // der Boden kommt nach unten naeher
        if (!(floor > 0.0f && floor < 0.02f))
            floor = 0.0f;
        // Ein inneres Feld bleibt eben: Davor liegt die Pille, eine flache Scheibe knapp vor dem Leuchten. Ecken und
        // Texturpunkte bleiben von Bild zu Bild dieselben, das brauchen die Zwischenbilder.
        constexpr float kInner = 0.3f;
        const float x = (v[0].x + v[1].x + v[2].x + v[3].x) / 4;
        const float tu = (v[0].u + v[1].u + v[2].u + v[3].u) / 4, tv = (v[0].v + v[1].v + v[2].v + v[3].v) / 4;
        const float half = std::hypot(v[0].x - x, v[0].y - middle);  // Mitte bis Ecke
        const float lift = 1.0f + floor * (0.3f + kInner) * half;
        Vertex outer[4] = {v[0], v[1], v[3], v[2]}, inner[4];  // aus dem Streifen ein Umlauf
        for (int i = 0; i < 4; ++i) {
            Vertex &o = outer[i], &in = inner[i];
            in = o;
            in.x = x + kInner * (o.x - x);
            in.y = middle + kInner * (o.y - middle);
            in.u = tu + kInner * (o.u - tu);
            in.v = tv + kInner * (o.v - tv);
            in.z = z * lift;
            o.z = z * (lift + slope * std::max(0.0f, middle - o.y) +
                       floor * std::max(0.0f, o.y - middle - kInner * half));
            frame.max_z = std::max(frame.max_z, o.z);
        }
        // Die Pille kommt gleich nach ihrem Leuchten. Ausserhalb des Bildes laesst das Spiel sie weg.
        if (n + 1 < list.size() && list[n + 1].tsp == kPill && list[n + 1].count == 4) {
            Vertex* p = &frame.vertices[list[n + 1].first];
            const float px = (p[0].x + p[1].x + p[2].x + p[3].x) / 4, py = (p[0].y + p[1].y + p[2].y + p[3].y) / 4;
            if (std::abs(px - x) < 2.0f && std::abs(py - middle) < 2.0f && std::abs(p[0].z / z - 1.0f) < 0.01f)
                for (int i = 0; i < 4; ++i) {
                    p[i].z *= lift;
                    frame.max_z = std::max(frame.max_z, p[i].z);
                }
        }
        const dream::render::Polygon like = polygon;
        polygon.first = static_cast<std::uint32_t>(frame.vertices.size());
        frame.vertices.insert(frame.vertices.end(), {inner[0], inner[1], inner[3], inner[2]});
        for (int i = 0; i < 4; ++i) {
            const int k = (i + 1) % 4;
            added.push_back(like);
            added.back().first = static_cast<std::uint32_t>(frame.vertices.size());
            frame.vertices.insert(frame.vertices.end(), {outer[i], outer[k], inner[i], inner[k]});
        }
        ++changed;
    }
    list.insert(list.end(), added.begin(), added.end());
    return changed;
}

}  // namespace mspacman
