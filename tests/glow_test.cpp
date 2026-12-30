// src/glow.h: Pille und Leuchten liegen vor Wand und Boden, bleiben auf dem Bildschirm, wo sie waren, und fremde
// Flaechen bleiben unberuehrt.
#include <cmath>
#include <cstdio>

#include "glow.h"

namespace {
int bad = 0;
void expect(bool ok, const char* what) {
    if (!ok)
        std::printf("FEHLER %s\n", what), ++bad;
}
dream::render::Frame glow(std::uint32_t color) {
    dream::render::Frame f;
    const auto quad = [&](float half, float z, std::uint32_t tsp, std::uint32_t c) {
        dream::render::Polygon p;
        p.count = 4;
        p.tsp = tsp;
        p.first = static_cast<std::uint32_t>(f.vertices.size());
        for (int i = 0; i < 4; ++i)
            f.vertices.push_back({320 + (i & 1 ? half : -half), 220 + (i > 1 ? half : -half), z, i & 1 ? 1.0f : 0.0f,
                                  i > 1 ? 1.0f : 0.0f, c, 0});
        f.lists[2].push_back(p);
    };
    quad(20, 0.001f, 0x849024D3, color);
    quad(5, 0.0010005f, 0x3480244A, 0xFFB5B5B5);
    return f;
}
float turn(const dream::render::Vertex* v) {
    return (v[1].x - v[0].x) * (v[2].y - v[0].y) - (v[1].y - v[0].y) * (v[2].x - v[0].x);
}
}  // namespace

int main() {
    // Eine Kamera, 60 Grad nach unten geneigt: Hoehe 1 hebt das Bild um 0,5 und bringt 0,87 naeher heran; 1 von ihr weg
    // hebt das Bild um 0,87 und bringt 0,5 weiter weg.
    const mspacman::GlowCamera camera{-0.5f, -0.8660254f, -0.8660254f, 0.5f};
    const auto before = glow(0xFFFFFF00);
    auto f = before;
    const float sense = turn(f.vertices.data());
    expect(mspacman::upright_glows(f, camera) == 1, "nicht erkannt");
    expect(f.lists[2].size() == 6, "Mitte, Pille und vier Randstuecke");
    // Kehrwert der Entfernung in Bildzeile y auf einer Flaeche durch einen Punkt in Zeile y0, Entfernung 1000.
    const auto plane = [](float y, float y0, float dy, float dw) {
        const float a = (y0 - 240) / 640, b = (y - 240) / 640;
        return 1 / (1000 + (b * 1000 - a * 1000) / (dy - b * dw) * dw);
    };
    for (const auto& p : f.lists[2]) {
        expect(p.count == 4 && turn(&f.vertices[p.first]) * sense > 0, "Umlaufsinn");
        for (std::uint32_t i = 0; i < p.count; ++i) {
            const auto& v = f.vertices[p.first + i];
            const float wall = plane(v.y, 220, camera.up_y, camera.up_w);
            const float ground = plane(v.y, 215, camera.away_y, camera.away_w);  // bis zur Oberkante der Pille
            if (v.y < 201)
                expect(v.z > wall, "steckt in der Wand");
            expect(v.z > ground, "steckt im Boden");
            expect(v.z < 0.001f * 1.08f, "zu weit vorn");
        }
    }
    for (int i = 0; i < 4; ++i)
        expect(f.vertices[4 + i].x == before.vertices[4 + i].x && f.vertices[4 + i].y == before.vertices[4 + i].y,
               "Pille verschoben");
    expect(f.vertices[4].z > f.vertices[f.lists[2][0].first].z, "Pille hinter dem Leuchten");
    auto other = glow(0xFF00C561);
    expect(mspacman::upright_glows(other, camera) == 0 && other.lists[2].size() == 2 &&
               other.vertices[4].z == before.vertices[4].z, "fremde Flaeche veraendert");
    auto shock = glow(0xFFB5B5B5);
    expect(mspacman::upright_glows(shock, camera) == 0 && shock.lists[2].size() == 2, "Leuchten um eine Figur veraendert");
    auto early = glow(0xFFFFFF00);
    expect(mspacman::upright_glows(early, {}) == 0, "ohne Kamera veraendert");
    return bad != 0;
}
