// Wendet src/random_levels.h auf alle ausgepackten Level an und prueft das Ergebnis unabhaengig davon.
//   scripts/extract-levels.py DATA0.BLT work/levels
//   c++ -std=c++20 -O2 -Isrc tests/random_levels_test.cpp -o work/levels-test && work/levels-test work/levels [Startwerte]
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>

#include "random_levels.h"

struct Ram {
    std::vector<std::uint8_t> d;
    template <class T> T get(std::uint32_t a) { if (a + sizeof(T) > d.size()) { ++bad; return 0; } T v; std::memcpy(&v, &d[a], sizeof v); return v; }
    template <class T> void put(std::uint32_t a, T v) { if (a + sizeof(T) > d.size()) { ++bad; return; } std::memcpy(&d[a], &v, sizeof v); }
    std::uint8_t read8(std::uint32_t a) { return get<std::uint8_t>(a); }
    std::uint16_t read16(std::uint32_t a) { return get<std::uint16_t>(a); }
    std::uint32_t read32(std::uint32_t a) { return get<std::uint32_t>(a); }
    void write8(std::uint32_t a, std::uint8_t v) { put(a, v); }
    void write16(std::uint32_t a, std::uint16_t v) { put(a, v); }
    void write32(std::uint32_t a, std::uint32_t v) { put(a, v); }
    int bad = 0;
};
struct Node { int x, y, z, kind, to[4], flag, id; };
struct Net { std::vector<Node> n; std::vector<char> plain; };

static int s16(Ram& m, std::uint32_t a) { return std::int16_t(m.read16(a)); }
static Net net(Ram& m, std::uint32_t a) {
    Net r; const int n = m.read32(a + 0xC0);
    for (int i = 0; i < n; ++i) { const auto p = a + 0xE4 + 20 * i; Node x{s16(m, p), s16(m, p + 2), s16(m, p + 4), s16(m, p + 6), {}, s16(m, p + 16), s16(m, p + 18)};
        for (int d = 0; d < 4; ++d) x.to[d] = s16(m, p + 8 + 2 * d);
        bool plain = !x.kind && !(x.flag & ~8);
        for (std::uint32_t o = 0; o < m.read32(0x5C); ++o) { const auto q = m.read32(0x60) + 24 * o;
            if (std::abs(s16(m, q) - x.x) < 90 && std::abs(s16(m, q + 4) - x.z) < 90) plain = false; }
        r.n.push_back(x); r.plain.push_back(plain); }
    return r;
}
// Bereiche verbundener freier Felder; closed: Felder, in die kein Weg mehr fuehrt, gehoeren zu keinem
static std::vector<int> regions(const Net& t, const std::vector<char>& closed) {
    std::vector<int> r(t.n.size(), -1); int c = 0;
    for (std::size_t s = 0; s < t.n.size(); ++s) { if (r[s] >= 0 || !t.plain[s] || closed[s]) continue;
        std::vector<int> q{int(s)}; r[s] = c;
        for (std::size_t k = 0; k < q.size(); ++k) for (int v : t.n[q[k]].to) if (v >= 0 && r[v] < 0 && t.plain[v] && !closed[v]) { r[v] = c; q.push_back(v); }
        ++c; }
    return r;
}

int main(int argc, char** argv) {
    const std::string dir = argv[1]; const int seeds = argc > 2 ? std::atoi(argv[2]) : 20;
    std::ifstream list(dir + "/levels.txt"); std::string line; int runs = 0, fails = 0, levels = 0, cutlevels = 0; mspacman::RandomResult sum;
    std::map<std::string, int> why;
    while (std::getline(list, line)) {
        std::istringstream in(line); std::string name; in >> name; std::uint32_t a;
        std::ifstream f(dir + "/" + name, std::ios::binary);
        const Ram raw{{std::istreambuf_iterator<char>(f), {}}};
        Ram far{std::vector<std::uint8_t>(0x70000, 0)};
        far.d.insert(far.d.end(), raw.d.begin(), raw.d.end()); far.d.resize(far.d.size() + 0x70000);
        while (in >> a) { ++levels;
            if (mspacman::RandomLevel<Ram>::find(far, 0x70000 + a) != 0x70000) { ++fails; ++why["Level-Objekt nicht gefunden"]; }
            int most = 0, pel = 0; std::set<std::vector<std::uint8_t>> kinds;
            for (int seed = 1; seed <= seeds; ++seed) { ++runs;
                Ram o = raw, m = raw; const auto r = mspacman::RandomLevel<Ram>::apply(m, 0, a, seed);
                Ram again = raw; mspacman::RandomLevel<Ram>::apply(again, 0, a, seed);
                std::set<std::string> bad; if (m.bad) bad.insert("Zugriff ausserhalb"); if (again.d != m.d) bad.insert("nicht wiederholbar");
                const Net A = net(o, a), B = net(m, a); const int n = A.n.size(); std::vector<char> closed(n, 0), none(n, 0); int shut = 0;
                // Entfernt ist, wohin ein Weg gekappt wurde, samt der Kettenglieder dahinter.
                std::vector<int> q;
                for (int i = 0; i < n; ++i) for (int d = 0; d < 4; ++d) if (const int v = A.n[i].to[d]; v >= 0 && B.n[i].to[d] < 0 && !closed[v]) { closed[v] = 1; q.push_back(v); }
                for (std::size_t k = 0; k < q.size(); ++k) for (int v : A.n[q[k]].to) if (v >= 0 && !closed[v] && A.plain[v] && A.n[v].id < 0 && std::count_if(A.n[v].to, A.n[v].to + 4, [](int w) { return w >= 0; }) == 2) { closed[v] = 1; q.push_back(v); }
                for (char c : closed) shut += c;
                if (shut != r.tiles) bad.insert("Zahl der entfernten Felder");
                const auto RA = regions(A, none), RB = regions(B, closed);
                std::map<int, int> to; for (int i = 0; i < n; ++i) if (!closed[i] && RA[i] >= 0) { auto [it, fresh] = to.emplace(RA[i], RB[i]); if (!fresh && it->second != RB[i]) bad.insert("Bereich zerfallen"); }
                for (int i = 0; i < n; ++i) if (!closed[i]) for (int d = 0; d < 4; ++d) { const int v = B.n[i].to[d]; if (v >= 0 && closed[v]) bad.insert("Weg in entferntes Feld"); if (v < 0 && A.n[i].to[d] >= 0 && !closed[A.n[i].to[d]]) bad.insert("Weg fehlt"); }
                for (int i = 0; i < n; ++i) if (closed[i] && !A.plain[i]) bad.insert("Sonderfeld entfernt");
                std::set<std::array<int, 3>> spots;
                for (std::uint32_t p = 0; p < m.read32(0x58); ++p) { const auto q = m.read32(0x54) + 20 * p; const int x0 = s16(o, q), z0 = s16(o, q + 4), x = s16(m, q), z = s16(m, q + 4); int from = -1, at = -1;
                    for (int i = 0; i < n; ++i) { if (std::abs(A.n[i].x - x0) < 25 && std::abs(A.n[i].z - z0) < 25 && from < 0) from = i;
                    }
                    if (from < 0) { if (x != x0 || z != z0) bad.insert("fremde Pille bewegt"); continue; }
                    const int X = x - (x0 - A.n[from].x), Z = z - (z0 - A.n[from].z);
                    for (int i = 0; i < n && at < 0; ++i) if (A.n[i].x == X && A.n[i].z == Z && !(x == x0 && z == z0 && i != from)) at = i;
                    if (at < 0) bad.insert("Pille neben dem Weg"); else { if (closed[at]) bad.insert("Pille auf entferntem Feld"); if (A.plain[from] ? RA[at] != RA[from] : at != from) bad.insert("Pille in anderem Bereich"); if (r.moved && A.plain[from] && !spots.insert({X, s16(m, q + 2), Z}).second) bad.insert("zwei Pillen auf einem Feld"); }
                    if (std::memcmp(&o.d[q + 6], &m.d[q + 6], 14)) bad.insert("Pillendaten"); }
                // Jede Pille, auch eine unbewegte: Das naechste Feld ist offen und vom Anfang aus so erreichbar wie zuvor.
                { const auto P = m.read32(0x54), S = m.read32(0x68); int start = -1, best = 1 << 30;
                  const auto nearest = [&](int x, int y, int z) { int at = -1, g = 1 << 30; for (int i = 0; i < n; ++i) { const int dx = A.n[i].x - x, dy = A.n[i].y - y, dz = A.n[i].z - z, e = dx * dx + dy * dy / 4 + dz * dz; if (e < g) g = e, at = i; } best = g; return at; };
                  start = nearest(s16(m, S), s16(m, S + 2), s16(m, S + 4)); (void)best;
                  const auto from = [&](const Net& t) { std::vector<char> v(n, 0); std::vector<int> q{start}; v[start] = 1; for (std::size_t k = 0; k < q.size(); ++k) for (int w : t.n[q[k]].to) if (w >= 0 && !v[w]) v[w] = 1, q.push_back(w); return v; };
                  const auto VA = from(A), VB = from(B);
                  for (std::uint32_t p = 0; p < m.read32(0x58); ++p) { const int a0 = nearest(s16(o, P + 20 * p), s16(o, P + 20 * p + 2), s16(o, P + 20 * p + 4)), b0 = nearest(s16(m, P + 20 * p), s16(m, P + 20 * p + 2), s16(m, P + 20 * p + 4));
                    if (closed[b0]) bad.insert("Pille auf gesperrtem Feld"); if (VA[a0] && !VB[b0]) bad.insert("Pille nicht mehr erreichbar"); } }
                // Kein Pillenpaar darf enger liegen als im Original erlaubt: Das Spiel zaehlte es nur einmal.
                { const auto P = m.read32(0x54); const int np = m.read32(0x58);
                  const auto gap = [&](Ram& r, int p, int q) { int g = std::abs(s16(r, P + 20 * p + 2) - s16(r, P + 20 * q + 2)) < 200 ? 0 : 999; for (int k : {0, 4}) g = std::max(g, std::abs(s16(r, P + 20 * p + k) - s16(r, P + 20 * q + k))); return g; };
                  for (int p = 0; p < np; ++p) for (int q = p + 1; q < np; ++q) if (gap(m, p, q) < 100 && gap(m, p, q) != gap(o, p, q)) bad.insert("Pillen zu dicht"); }
                // Wegweiser ablaufen
                const int kc = m.read32(a + 0xC4); const auto T = a + 0xE4 + 20 * n;
                if (r.cuts) for (int k = 0; k < kc; ++k) for (int t = 0; t < kc; ++t) { const auto w = T + 8 * kc + k * kc + t; if (k == t) continue; if (o.read8(w) > 3) { if (m.read8(w) != o.read8(w)) bad.insert("Sperre im Wegweiser"); continue; }
                    int i = m.read32(T + 8 * k), goal = m.read32(T + 8 * t), prev = -1, steps = 0; bool okold = true;
                    { int e = i, pr = -1, s = 0; while (e != goal && s++ < 2 * n) { int nx = -1; for (int j = 0; j < kc; ++j) if (int(o.read32(T + 8 * j)) == e) { const int dd = o.read8(T + 8 * kc + j * kc + t); nx = dd > 3 ? -1 : A.n[e].to[dd]; break; } else if (j == kc - 1) for (int v : A.n[e].to) if (v >= 0 && v != pr) { nx = v; break; } if (nx < 0) break; pr = e; e = nx; } okold = e == goal; }
                    while (i != goal && steps++ < 2 * n) { int nx = -1; bool junction = false; for (int j = 0; j < kc; ++j) if (int(m.read32(T + 8 * j)) == i) { junction = true; const int dd = m.read8(T + 8 * kc + j * kc + t); nx = dd > 3 ? -1 : B.n[i].to[dd]; break; }
                        if (!junction) for (int v : B.n[i].to) if (v >= 0 && v != prev) { nx = v; break; } if (nx < 0) break; prev = i; i = nx; }
                    if (i != goal && okold) bad.insert("Wegweiser fuehrt ins Leere"); }
                if (!bad.empty()) { ++fails; if (fails <= 12) { std::printf("FEHLER %s %x Start %d:", name.c_str(), a, seed); for (auto& s : bad) std::printf(" [%s]", s.c_str()); std::printf("\n"); } for (auto& s : bad) ++why[s]; }
                most = std::max(most, r.tiles); pel = r.pellets; sum.cuts += r.cuts; sum.tiles += r.tiles; sum.moved += r.moved; kinds.insert(m.d); }
            cutlevels += most > 0; if (pel) std::printf("%s %-6x Pillen %3d  Felder weg bis %2d  verschiedene %d\n", name.c_str(), a, pel, most, int(kinds.size())); }
    }
    std::printf("Netze %d, davon umgebaut %d, Laeufe %d, Fehler %d; Wegstuecke %d, Felder %d, Pillen bewegt %d\n", levels, cutlevels, runs, fails, sum.cuts, sum.tiles, sum.moved);
    for (auto& [k, v] : why) std::printf("  %s: %d\n", k.c_str(), v);
    return fails != 0;
}
