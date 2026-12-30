// src/signs.h: die Tafel ueber einem Tor kommt samt Punkten vor die Pfeiler, alles andere bleibt, wo es ist.
#include <cstdio>

#include "signs.h"

namespace {
int bad = 0;
void expect(bool ok, const char* what) {
    if (!ok)
        std::printf("FEHLER %s\n", what), ++bad;
}
using dream::render::Frame;
void add(Frame& f, int list, float x, float y, float size, float z, std::uint32_t tsp, std::uint32_t isp, std::uint32_t tcw,
         float slant = 0) {
    dream::render::Polygon p;
    p.first = static_cast<std::uint32_t>(f.vertices.size());
    p.count = 4;
    p.tsp = tsp, p.isp = isp, p.tcw = tcw;
    for (int i = 0; i < 4; ++i)
        f.vertices.push_back({x + (i & 1 ? size : 0), y + (i > 1 ? size : 0), z + (i > 1 ? slant : 0)});
    f.lists[list].push_back(p);
}
Frame gate(int strips, float z, float slant = 0) {
    Frame f;
    add(f, 0, 0, 0, 100, 0.00125f, 0x20802452, 0x90000008, 0xba920);  // Pfeiler
    for (int i = 0; i < strips; ++i)                                  // Schatten knapp dahinter, dann die Ziffern
        add(f, 0, 300 + i, 110, 30, i < strips / 2 ? z * 0.9994f : z, 0x20800000, 0x90000001, 0, slant);
    add(f, 0, 200, 0, 100, 0.00125f, 0x20802452, 0x90000008, 0xba920);
    add(f, 2, 270, 115, 20, z, 0x3480244A, 0x90000008, 0x40bfd20);        // Punkt der Tafel
    add(f, 2, 270, 300, 20, z, 0x3480244A, 0x90000008, 0x40bfd20);        // ein Punkt im Labyrinth
    add(f, 2, 275, 115, 20, z * 1.02f, 0x3480244A, 0x90000008, 0x40bfd20);  // auf der Hoehe, aber naeher
    return f;
}
bool same(const Frame& a, const Frame& b, std::size_t from, std::size_t to) {
    for (std::size_t i = from; i < to; ++i)
        if (a.vertices[i].z != b.vertices[i].z)
            return false;
    return true;
}
}  // namespace

int main() {
    const Frame before = gate(40, 0.00124f);
    Frame f = before;
    expect(mspacman::lift_signs(f) == 1, "Tafel nicht erkannt");
    const std::size_t sign = 4, end = sign + 160, dot = end + 4;
    for (std::size_t i = 0; i < f.vertices.size(); ++i)
        expect(f.vertices[i].x == before.vertices[i].x && f.vertices[i].y == before.vertices[i].y, "auf dem Bildschirm verschoben");
    for (std::size_t i = sign; i < end; ++i)
        expect(f.vertices[i].z > 0.0013f && f.vertices[i].z < 0.00135f, "Ziffer nicht vor dem Pfeiler");
    expect(f.vertices[sign].z < f.vertices[end - 1].z, "Schatten vor den Ziffern");
    expect(f.vertices[dot].z == f.vertices[end - 1].z, "Punkt der Tafel nicht dabei");
    expect(same(f, before, 0, sign) && same(f, before, end, dot), "Pfeiler veraendert");
    expect(same(f, before, dot + 4, f.vertices.size()), "fremder Punkt veraendert");
    expect(f.max_z >= f.vertices[end - 1].z, "Tiefenbereich zu klein");
    for (const Frame& other : {gate(10, 0.00124f), gate(40, 0.99f), gate(40, 0.00124f, 1e-5f)}) {
        Frame g = other;
        expect(mspacman::lift_signs(g) == 0 && same(g, other, 0, g.vertices.size()), "fremder Koerper veraendert");
    }
    return bad != 0;
}
