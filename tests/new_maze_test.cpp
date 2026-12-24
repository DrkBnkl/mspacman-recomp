// Baut mit src/new_maze.h auf allen ausgepackten Leveln neue Labyrinthe und prueft sie unabhaengig davon.
//   scripts/extract-levels.py DATA0.BLT work/levels
//   c++ -std=c++20 -O2 -Isrc tests/new_maze_test.cpp -o work/maze-test && work/maze-test work/levels [Startwerte] [erster]
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>

#include "new_maze.h"

struct Ram {
    std::vector<std::uint8_t> d;
    int bad = 0;
    template <class T> T get(std::uint32_t a) { if (std::uint64_t(a) + sizeof(T) > d.size()) { ++bad; return 0; } T v; std::memcpy(&v, &d[a], sizeof v); return v; }
    template <class T> void put(std::uint32_t a, T v) { if (std::uint64_t(a) + sizeof(T) > d.size()) { ++bad; return; } std::memcpy(&d[a], &v, sizeof v); }
    std::uint8_t read8(std::uint32_t a) { return get<std::uint8_t>(a); }
    std::uint16_t read16(std::uint32_t a) { return get<std::uint16_t>(a); }
    std::uint32_t read32(std::uint32_t a) { return get<std::uint32_t>(a); }
    void write8(std::uint32_t a, std::uint8_t v) { put(a, v); }
    void write16(std::uint32_t a, std::uint16_t v) { put(a, v); }
    void write32(std::uint32_t a, std::uint32_t v) { put(a, v); }
};
struct Node { int x, y, z, kind, to[4], flag, id; bool same(const Node& o) const { return x == o.x && y == o.y && z == o.z; } };
struct Quad { int n, x[4], y[4], z[4], normal[3], d, x0, x1, y0, y1, z0, z1, size, list; bool ok; };
using Bad = std::set<std::string>;

static int s16(Ram& m, std::uint32_t a) { return std::int16_t(m.read16(a)); }
static std::vector<Node> net(Ram& m, std::uint32_t a) {
    std::vector<Node> r(m.read32(a + 0xC0));
    for (std::size_t i = 0; i < r.size(); ++i) {
        const std::uint32_t p = a + 0xE4 + 20 * std::uint32_t(i);
        r[i] = {s16(m, p), s16(m, p + 2), s16(m, p + 4), s16(m, p + 6), {s16(m, p + 8), s16(m, p + 10), s16(m, p + 12), s16(m, p + 14)}, s16(m, p + 16), s16(m, p + 18)};
    }
    return r;
}
static std::vector<Quad> quads(Ram& m) {
    std::vector<Quad> r;
    const std::uint32_t P = m.read32(0x20), count = m.read32(0x24);
    for (std::uint32_t s = 0; s <= m.read32(0x84); ++s)
        for (int l = 0; l < 18; ++l) {
            const std::uint32_t h = 0x90 + 200 * s + 16 + 8 * l, c = m.read32(h), o = m.read32(h + 4);
            if (!c || c > 4000 || o > m.d.size()) continue;
            const int size = l % 4 < 2 ? 44 : 56;
            for (std::uint32_t k = 0; k < c; ++k) {
                Quad q{}; const std::uint32_t at = o + size * k; q.size = size; q.list = l; q.ok = true;
                q.x0 = q.y0 = q.z0 = 99999; q.x1 = q.y1 = q.z1 = -99999;
                for (; q.n < 4; ++q.n) {
                    const std::uint32_t i = m.read16(at + 2 * q.n); if (i == 0xFFFF) break;
                    if (i >= count) { q.ok = false; break; }
                    const int x = q.x[q.n] = s16(m, P + 8 * i), y = q.y[q.n] = s16(m, P + 8 * i + 2), z = q.z[q.n] = s16(m, P + 8 * i + 4);
                    q.x0 = std::min(q.x0, x), q.x1 = std::max(q.x1, x), q.y0 = std::min(q.y0, y), q.y1 = std::max(q.y1, y), q.z0 = std::min(q.z0, z), q.z1 = std::max(q.z1, z);
                }
                for (int j = 0; j < 3; ++j) q.normal[j] = s16(m, at + 8 + 2 * j);
                q.d = s16(m, at + 14); r.push_back(q);
            }
        }
    return r;
}
// Boden, wie ihn das Spiel sucht: im Kollisionsraster (Level +0x28), Adresse = Level + 0x329C + Verweis.
static bool ground(Ram& m, const Node& t) {
    const std::uint32_t g = m.read32(0x28), P = m.read32(0x20); const int dx = int(m.read32(g + 12)), dz = int(m.read32(g + 20)); if (dx <= 0 || dz <= 0) return false;
    const int i = std::clamp((t.x - int(m.read32(g))) / dx + 16, 0, 31), k = std::clamp((t.z - int(m.read32(g + 8))) / dz + 16, 0, 31);
    const std::uint32_t c = g + 24 + 8 * std::uint32_t(32 * k + i), first = m.read32(c), count = m.read32(c + 4);
    for (std::uint32_t f = first; f < first + count && count < 4000; ++f) {
        const std::uint32_t at = m.read32(g + 8224 + 4 * f) + 0x329C; int x0 = 99999, x1 = -99999, z0 = x0, z1 = x1, y0 = x0, y1 = x1;
        for (int j = 0; j < 4; ++j) if (const std::uint32_t v = m.read16(at + 2 * j); v != 0xFFFF) { const int x = s16(m, P + 8 * v), y = s16(m, P + 8 * v + 2), z = s16(m, P + 8 * v + 4); x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y), z0 = std::min(z0, z), z1 = std::max(z1, z); }
        if (m.read8(at + 18) && s16(m, at + 10) < -2000 && x0 <= t.x && x1 >= t.x && z0 <= t.z && z1 >= t.z && y0 >= t.y - 40 && y1 <= t.y + 110) return true;
    }
    return false;
}
// Alle Verweise des Rasters auf Flaechen der Listen; dazu die Zahl der Flaechen mit Kennzeichen 18.
static bool refs_ok(Ram& m) {
    std::set<std::uint32_t> all, solid, seen;
    for (std::uint32_t s = 0; s <= m.read32(0x84); ++s) for (int l = 0; l < 18; ++l) { const std::uint32_t h = 0x90 + 200 * s + 16 + 8 * l, c = m.read32(h), o = m.read32(h + 4); if (!c || c > 4000 || o > m.d.size()) continue; for (std::uint32_t k = 0; k < c; ++k) { const std::uint32_t at = o + (l % 4 < 2 ? 44 : 56) * k; all.insert(at); if (m.read8(at + 18)) solid.insert(at); } }
    const std::uint32_t g = m.read32(0x28); std::uint32_t n = 0; for (std::uint32_t c = 0; c < 1025; ++c) n = std::max(n, m.read32(g + 24 + 8 * c) + m.read32(g + 28 + 8 * c));
    if (n > 60000) return false;
    for (std::uint32_t k = 0; k < n; ++k) { const std::uint32_t at = m.read32(g + 8224 + 4 * k) + 0x329C; if (!all.count(at)) return false; seen.insert(at); }
    return seen == solid;
}
// Feldsuche (Level +0x18): steht jedes Feld in seiner groben Zelle? Zahl der Felder ohne Eintrag.
static int unlisted(Ram& m, const std::vector<Node>& t, const std::vector<char>* skip) {
    const std::uint32_t q = m.read32(0x18), g = m.read32(0x28); if (!q) return 0; const int dx = 2 * int(m.read32(g + 12)), dz = 2 * int(m.read32(g + 20)); int miss = 0; if (!dx || !dz) return 0;
    for (std::size_t i = 0; i < t.size(); ++i) { if (skip && (*skip)[i]) continue; const int x = std::clamp((t[i].x - int(m.read32(g))) / dx + 8, 0, 15), z = std::clamp((t[i].z - int(m.read32(g + 8))) / dz + 8, 0, 15); const std::uint32_t c = q + 8 * std::uint32_t(16 * z + x), first = m.read32(c), count = m.read32(c + 4); bool in = false; for (std::uint32_t k = first; k < first + count && count < 4000; ++k) in = in || m.read32(q + 2048 + 8 * k + 4) == i; miss += !in; }
    return miss;
}
static bool open_field(Ram& m, const Node& a) {
    if (a.kind || (a.flag & ~8)) return false;
    for (std::uint32_t o = 0; o < m.read32(0x5C); ++o) { const auto q = m.read32(0x60) + 24 * o; if (std::abs(s16(m, q) - a.x) < 90 && std::abs(s16(m, q + 4) - a.z) < 90) return false; }
    return true;
}
static std::vector<char> walk(const std::vector<Node>& t, int from, const std::vector<char>* only) {
    std::vector<char> v(t.size(), 0); std::vector<int> q{from}; v[from] = 1;
    for (std::size_t k = 0; k < q.size(); ++k) for (int w : t[q[k]].to) if (w >= 0 && !v[w]) { v[w] = 1; if (!only || (*only)[w]) q.push_back(w); }
    return v;
}
static int find(const std::vector<Node>& t, int x, int y, int z, int r) {
    int at = -1, g = 1 << 30;
    for (std::size_t i = 0; i < t.size(); ++i) { const int e = std::max(std::abs(t[i].x - x), std::abs(t[i].z - z)); if (e <= r && std::abs(t[i].y - y) < 300 && e < g) g = e, at = int(i); }
    return at;
}

int main(int argc, char** argv) {
    const std::string dir = argv[1];
    const int seeds = argc > 2 ? std::atoi(argv[2]) : 10, first = argc > 3 ? std::atoi(argv[3]) : 1;
    std::ifstream list(dir + "/levels.txt"); std::string line; int runs = 0, fails = 0, levels = 0; std::map<std::string, int> why;
    while (std::getline(list, line)) {
        std::istringstream in(line); std::string name; in >> name; std::uint32_t a;
        std::ifstream f(dir + "/" + name, std::ios::binary); const Ram raw{{std::istreambuf_iterator<char>(f), {}}};
        while (in >> a) {
            int built = 0, fresh = 0, most = 0; std::set<std::vector<std::uint8_t>> kinds;
            for (int seed = first; seed < first + seeds; ++seed) {
                Ram o = raw; o.d.resize((raw.d.size() + 0x20000) & ~std::size_t(15)); const auto extra = std::uint32_t(o.d.size()); o.d.resize(extra + 0x80000);
                Ram m = o, again = o; const auto r = mspacman::NewMaze<Ram>::apply(m, 0, a, seed, extra, 0x40000);
                if (!r.built) { if (!std::equal(raw.d.begin(), raw.d.end(), m.d.begin())) ++fails, ++why["nicht gebaut, aber veraendert"]; continue; }
                mspacman::NewMaze<Ram>::apply(again, 0, a, seed, extra, 0x40000);
                ++runs; ++built; fresh = std::max(fresh, r.fresh); most = std::max(most, r.path); kinds.insert({m.d.begin(), m.d.begin() + long(raw.d.size())});
                Bad bad; if (m.bad) bad.insert("Zugriff ausserhalb"); if (again.d != m.d) bad.insert("nicht wiederholbar");
                const auto A = net(o, a), B = net(m, a); const int n = int(A.size());
                std::vector<char> openA(n), openB(n), idle(n, 0);
                for (int i = 0; i < n; ++i) openA[i] = open_field(o, A[i]), idle[i] = std::all_of(B[i].to, B[i].to + 4, [](int v) { return v < 0; }), openB[i] = openA[i] && !idle[i];
                // 1. Felder: Verbindungen gelten in beide Richtungen und gehen genau ein Feld weit; Sonderfelder bleiben.
                int joints = 0;
                for (int i = 0; i < n; ++i) { int out = 0;
                    for (int d = 0; d < 4; ++d) if (const int v = B[i].to[d]; v >= 0) { ++out; if (v >= n || B[v].to[(d + 2) & 3] != i) { bad.insert("Verbindung einseitig"); continue; }
                        static const int side[4][2] = {{0, 148}, {-148, 0}, {0, -148}, {148, 0}}; if (openA[i] && openA[v] && (B[v].x - B[i].x != side[d][0] || B[v].z - B[i].z != side[d][1])) if (!(A[i].same(B[i]) && A[v].same(B[v]))) bad.insert("Verbindung ueberspringt etwas"); }
                    if (!openA[i]) { if (!A[i].same(B[i]) || A[i].kind != B[i].kind || ((A[i].flag ^ B[i].flag) & ~8)) bad.insert("Sonderfeld veraendert"); for (int d = 0; d < 4; ++d) if ((A[i].to[d] < 0) != (B[i].to[d] < 0)) bad.insert("Sonderfeld anders verbunden"); }
                    const bool joint = !idle[i] && out != 2; if (joint != (B[i].id >= 0) || joint != !!(B[i].flag & 8) || (joint && B[i].id != joints)) bad.insert("Kreuzungsnummer"); joints += joint;
                    if (out == 1 && openA[i]) { bool before = false; for (int k = 0; k < n; ++k) before = before || A[k].same(B[i]); if (!before) bad.insert("neue Sackgasse"); }
                    for (int k = 0; k < i; ++k) if (!idle[i] && !idle[k] && B[i].same(B[k])) bad.insert("zwei Felder an einer Stelle"); }
                if (joints != int(m.read32(a + 0xC4))) bad.insert("Zahl der Kreuzungen");
                // 2. Was im Original ueber freie Felder zusammenhing, haengt auch jetzt zusammen (Tueren duerfen zu sein).
                for (int i = 0; i < n; ++i) if (!openA[i]) { const auto VA = walk(A, i, &openA), VB = walk(B, i, &openB); for (int k = 0; k < n; ++k) if (!openA[k] && VA[k] != VB[k]) bad.insert("Sonderfelder anders erreichbar"); }
                // 3. Pillen: gleich viele, auf Feldern, mit Abstand, vom Anfang aus erreichbar wie zuvor.
                const auto P = m.read32(0x54), S = m.read32(0x68); const int np = int(m.read32(0x58)); int start = find(A, s16(o, S), s16(o, S + 2), s16(o, S + 4), 400), start2 = find(B, s16(o, S), s16(o, S + 2), s16(o, S + 4), 400);
                if (np != int(o.read32(0x58)) || (start < 0) != (start2 < 0)) bad.insert("Start oder Pillenzahl");
                if (start >= 0 && start2 >= 0) { const auto VA = walk(A, start, nullptr), VB = walk(B, start2, nullptr); int ra = 0, rb = 0;
                    for (int p = 0; p < np; ++p) { const int x = find(A, s16(o, P + 20 * p), s16(o, P + 20 * p + 2), s16(o, P + 20 * p + 4), 90), y = find(B, s16(m, P + 20 * p), s16(m, P + 20 * p + 2), s16(m, P + 20 * p + 4), 90); ra += x >= 0 && VA[x]; rb += y >= 0 && VB[y]; if (x >= 0 && (y < 0 || idle[y])) bad.insert("Pille neben dem Weg"); }
                    if (rb < ra) bad.insert("Pille nicht erreichbar"); }
                { const auto gap = [&](Ram& q, int i, int k) { int g = std::abs(s16(q, P + 20 * i + 2) - s16(q, P + 20 * k + 2)) < 200 ? 0 : 999; for (int e : {0, 4}) g = std::max(g, std::abs(s16(q, P + 20 * i + e) - s16(q, P + 20 * k + e))); return g; };
                  for (int i = 0; i < np; ++i) for (int k = i + 1; k < np; ++k) if (gap(m, i, k) < 100 && gap(o, i, k) != gap(m, i, k)) bad.insert("Pillen zu dicht"); }
                // 4. Wegweiser: jeder Eintrag fuehrt auf kuerzestem Weg zum Ziel.
                { const auto T = a + 0xE4 + 20 * std::uint32_t(n); std::vector<int> J; for (int k = 0; k < joints; ++k) J.push_back(int(m.read32(T + 8 * k)));
                  if (T + 8 * joints + joints * joints > a + 0xE4 + 20 * n + 8 * o.read32(a + 0xC4) + o.read32(a + 0xC4) * o.read32(a + 0xC4)) bad.insert("Wegweiser zu gross");
                  for (int t = 0; t < joints; ++t) { std::vector<int> dist(n, 99999), q{J[t]}; if (B[J[t]].id != t) bad.insert("Wegweiser-Kopf"); dist[J[t]] = 0; for (std::size_t k = 0; k < q.size(); ++k) for (int w : B[q[k]].to) if (w >= 0 && dist[w] == 99999) dist[w] = dist[q[k]] + 1, q.push_back(w);
                    for (int k = 0; k < joints; ++k) { const int dir = m.read8(T + 8 * joints + k * joints + t); if (k == t || dist[J[k]] == 99999 ? dir != 255 : dir > 3 || B[J[k]].to[dir] < 0 || dist[B[J[k]].to[dir]] != dist[J[k]] - 1) bad.insert("Wegweiser falsch"); } } }
                // 5. Bild: Unter jedem neuen Feld liegt Boden, auf keinem steht eine Mauer, jede Flaeche liegt in ihrer Ebene.
                { const auto QA = quads(o), QB = quads(m); if (int(QB.size()) != r.faces_after) bad.insert("Flaechenzahl"); std::set<std::array<int, 12>> old; const auto key = [](const Quad& q) { std::array<int, 12> k{}; for (int j = 0; j < q.n; ++j) k[3 * j] = q.x[j], k[3 * j + 1] = q.y[j], k[3 * j + 2] = q.z[j]; return k; }; for (const auto& q : QA) old.insert(key(q));
                  for (const auto& q : QB) { if (!q.ok) { bad.insert("Eckpunkt fehlt"); continue; } if (old.count(key(q))) continue; for (int j = 0; j < q.n; ++j) if (std::abs((double(q.normal[0]) * q.x[j] + double(q.normal[1]) * q.y[j] + double(q.normal[2]) * q.z[j]) / 4096 + q.d) > 3) bad.insert("Flaeche verzogen"); if (q.n != 4 || (q.x1 - q.x0 > 160) || (q.z1 - q.z0 > 160)) bad.insert("Flaeche verzerrt"); }
                  int dx = 0, dz = 0; { std::map<std::pair<int, int>, int> vote; for (const auto& q : QA) if (q.size == 56 && q.n == 4 && q.y0 == q.y1 && std::abs(q.x1 - q.x0 - 148) < 5 && std::abs(q.z1 - q.z0 - 148) < 5) for (const auto& t : A) if (std::abs((q.x0 + q.x1) / 2 - t.x) < 41 && std::abs((q.z0 + q.z1) / 2 - t.z) < 41 && q.y0 - t.y > 10 && q.y0 - t.y < 110) ++vote[{(q.x0 + q.x1) / 2 - t.x, (q.z0 + q.z1) / 2 - t.z}]; int g = 0; for (auto& [k, c] : vote) if (c > g) g = c, dx = k.first, dz = k.second; }
                  for (int i = 0; i < n; ++i) { if (idle[i] || A[i].same(B[i])) continue; bool was = false; for (const auto& t : A) was = was || t.same(B[i]); if (was) continue;
                    double floor = 0; for (const auto& q : QB) { if (!q.ok || q.n < 3 || q.size != 56) continue; const int cx = B[i].x + dx, cz = B[i].z + dz; const bool here = q.x0 < cx + 60 && q.x1 > cx - 60 && q.z0 < cz + 60 && q.z1 > cz - 60;
                        if (here && q.y0 == q.y1 && q.y0 > B[i].y && q.y0 < B[i].y + 110) floor += double(std::min(q.x1, cx + 74) - std::max(q.x0, cx - 74)) * (std::min(q.z1, cz + 74) - std::max(q.z0, cz - 74)); if (here && q.y1 < B[i].y + 10 && q.y0 > B[i].y - 160) bad.insert("Mauer im Gang"); }
                    if (floor < 0.9 * 148 * 148) bad.insert("Boden fehlt"); } }
                // 6. Trittflaechen (unsichtbar, Listen 16 und 17): Hatten alle Wegfelder eine, hat jedes neue auch genau eine, auf gleicher Hoehe.
                { const auto QA = quads(o), QB = quads(m); const auto tread = [](const std::vector<Quad>& Q, const Node& t) { std::vector<int> y; for (const auto& q : Q) if (q.ok && q.list >= 16 && q.n == 4 && q.y0 == q.y1 && std::abs(q.y0 - t.y) < 110 && std::abs((q.x0 + q.x1) / 2 - t.x) < 20 && std::abs((q.z0 + q.z1) / 2 - t.z) < 20) y.push_back(q.y0 - t.y); return y; };
                  int with = 0, all = 0; std::set<int> heights; for (int i = 0; i < n; ++i) if (openA[i]) { const auto y = tread(QA, A[i]); ++all; with += !y.empty(); heights.insert(y.begin(), y.end()); }
                  for (int i = 0; i < n; ++i) { if (idle[i] || A[i].same(B[i])) continue; bool was = false; for (const auto& t : A) was = was || t.same(B[i]); if (was) continue; const auto y = tread(QB, B[i]); if (with * 10 > all * 9 ? y.size() != 1 || !heights.count(y[0]) : y.size() > 1) bad.insert("Trittflaeche fehlt"); } }
                // 7. Suchraster des Spiels: Boden unter jedem Feld, das begehbar ist wie im Original; Verweise treffen; Feldsuche vollstaendig.
                { if (!refs_ok(o)) bad.insert("Raster des Originals falsch verstanden"); if (!refs_ok(m)) bad.insert("Kollisionsraster"); if (unlisted(m, B, &idle) > unlisted(o, A, nullptr)) bad.insert("Feldsuche");
                  for (int i = 0; i < n; ++i) { if (idle[i]) continue; int was = -1; for (int k = 0; k < n; ++k) if (A[k].same(B[i])) was = k; if (!ground(m, B[i]) && (was < 0 || ground(o, A[was]))) bad.insert("kein Boden im Raster"); } }
                if (!bad.empty()) { ++fails; if (fails <= 12) { std::printf("FEHLER %s %x Start %d:", name.c_str(), a, seed); for (const auto& s : bad) std::printf(" [%s]", s.c_str()); std::printf("\n"); } for (const auto& s : bad) ++why[s]; }
            }
            levels += built > 0; if (built) std::printf("%s gebaut %d/%d  Weg %3d  neu bis %2d  verschiedene %d\n", name.c_str(), built, seeds, most, fresh, int(kinds.size()));
        }
    }
    std::printf("Abschnitte %d, Laeufe %d, Fehler %d\n", levels, runs, fails);
    for (const auto& [k, v] : why) std::printf("  %s: %d\n", k.c_str(), v);
    return fails != 0;
}
