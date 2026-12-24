// Zufallslevel: baut ein Labyrinth beim Laden um, noch bevor Figuren gesetzt werden. Aufbau der
// Leveldaten: docs/FINDINGS.md, "Random levels in the 3D worlds". Ram braucht read8/16/32 und write8/16/32, damit
// tests/random_levels_test.cpp denselben Code auf alle Level der Disc anwenden kann.
//
// Loesbar bleibt ein Level so: "Frei" heisst ein Feld ohne Gegenstand, Schalter, Tuer oder Sonderrolle.
// Ein Wegstueck aus freien Feldern faellt nur weg, wenn seine Enden ueber freie Felder verbunden bleiben,
// und Pillen wandern nur innerhalb eines zusammenhaengenden freien Bereichs. Was im Original
// erreichbar ist, bleibt es also auch dann, wenn Tueren erst spaeter aufgehen.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace mspacman {

struct RandomResult {
    int nodes = 0, pellets = 0, moved = 0, cuts = 0, tiles = 0, faces = 0, routes = 0;
};

template <class Ram>
class RandomLevel {
public:
    // level: Level-Objekt, area: Wegnetz darin. Ohne passende Daten geschieht nichts.
    static RandomResult apply(Ram& m, std::uint32_t level, std::uint32_t area, std::uint32_t seed) {
        RandomLevel r(m, level, area);
        if (r.load()) {
            r.seed(seed);
            // Kein Platz fuer alle Pillen: weniger Wege sperren, dann gar keine, sonst bleibt es original.
            for (int share : {4, 6, 9, 14, 24, 0}) {
                r.cut(share);
                if (r.scatter())
                    break;
                r.undo();
            }
        }
        return r.out_;
    }

    // Das Level-Objekt zum Wegnetz: Es steht davor und fuehrt das Netz in seiner Objektliste. 0: keins.
    static std::uint32_t find(Ram& m, std::uint32_t area) {
        for (std::uint32_t back = 0x100; back < 0x60000; back += 4) {
            const std::uint32_t at = area - back, count = m.read32(at + 0x5C), list = m.read32(at + 0x60);
            const std::uint32_t sectors = m.read32(at + 0x84), points = m.read32(at + 0x20);
            if (count - 1 >= 400 || list - 0x90 >= 0x60000 || sectors > 200 || (points != 0x329C && points < 0x1000000))
                continue;  // groesser: src/new_maze.h hat die Eckpunkte ausgelagert
            for (std::uint32_t o = 0; o < count; ++o)
                if (m.read32(at + list + 24 * o + 16) == back)
                    return at;
        }
        return 0;
    }

protected:  // src/new_maze.h baut darauf auf
    struct Pellet { std::uint32_t at; int node; };
    struct Spot { int x, y, z; };
    struct Write { std::uint32_t at, value; int size; };

    RandomLevel(Ram& m, std::uint32_t level, std::uint32_t area) : m(m), L(level), A(area) {}

    void put(std::uint32_t at, std::uint32_t value, int size) {
        before_.push_back({at, size == 1 ? m.read8(at) : size == 2 ? m.read16(at) : m.read32(at), size});
        write(at, value, size);
    }
    void write(std::uint32_t at, std::uint32_t value, int size) {
        if (size == 1)
            m.write8(at, static_cast<std::uint8_t>(value));
        else if (size == 2)
            m.write16(at, static_cast<std::uint16_t>(value));
        else
            m.write32(at, value);
    }
    void undo() {
        for (; !before_.empty(); before_.pop_back())
            write(before_.back().at, before_.back().value, before_.back().size);
        g_ = original_;
        gone_.assign(n_, 0);
        out_ = {.nodes = out_.nodes, .pellets = out_.pellets};
    }

    int s16(std::uint32_t a) { return static_cast<std::int16_t>(m.read16(a)); }
    std::uint32_t node(int i) const { return A + 0xE4 + 20 * static_cast<std::uint32_t>(i); }
    std::uint32_t rnd() { r_ ^= r_ << 13; r_ ^= r_ >> 17; r_ ^= r_ << 5; return r_; }
    template <class T> void shuffle(std::vector<T>& v) {
        for (std::size_t k = v.size(); k > 1; --k)
            std::swap(v[k - 1], v[rnd() % k]);
    }
    int degree(int i) const { return static_cast<int>(std::count_if(g_[i].begin(), g_[i].end(), [](int v) { return v >= 0; })); }

    // Bloecke zum Schieben oder Zerbrechen: Faellt ein Umweg weg, koennte ein Block den Weg fuer immer
    // versperren. Erkannt am Texturnamen (Liste ab +0x48 zu 12 Byte); solche Abschnitte bleiben original.
    bool has_blocks() {
        const std::uint32_t from = L + m.read32(L + 0x48), to = std::min(L + m.read32(L + 0x68), from + 12 * 200);
        for (std::uint32_t at = from; at + 12 <= to; at += 12) {
            char name[9] = {};
            for (std::uint32_t k = 0; k < 8; ++k)
                name[k] = static_cast<char>(m.read8(at + k));
            const std::string_view n = name;
            if (n == "B_BLK1" || n == "ICE_BLK" || n.substr(0, 6) == "BRKBLK")
                return true;
        }
        return false;
    }

    bool load() {
        n_ = static_cast<int>(m.read32(A + 0xC0));
        kc_ = static_cast<int>(m.read32(A + 0xC4));
        const std::uint32_t pc = m.read32(L + 0x58), oc = m.read32(L + 0x5C);
        if (n_ < 8 || n_ > 600 || kc_ < 1 || kc_ > 255 || kc_ > n_ || !pc || pc > 160 || oc > 400 || has_blocks())
            return false;
        pos_.resize(n_);
        g_.resize(n_);
        free_.assign(n_, 1);
        keep_.assign(n_, 0);
        for (int i = 0; i < n_; ++i) {
            pos_[i] = {s16(node(i)), s16(node(i) + 2), s16(node(i) + 4)};
            for (int d = 0; d < 4; ++d)
                if ((g_[i][d] = s16(node(i) + 8 + 2 * d)) >= n_)
                    return false;
            if (s16(node(i) + 6) || (s16(node(i) + 16) & ~8))
                free_[i] = 0;
        }
        for (int i = 0; i < n_; ++i)  // nur Netze mit beidseitigen Verbindungen
            for (int d = 0; d < 4; ++d)
                if (const int v = g_[i][d]; v >= 0 && g_[v][(d + 2) & 3] != i)
                    return false;
        const std::uint32_t objects = L + m.read32(L + 0x60);
        for (std::uint32_t o = 0; o < oc; ++o) {
            const int x = s16(objects + 24 * o), z = s16(objects + 24 * o + 4);
            for (int i = 0; i < n_; ++i)
                if (std::abs(x - pos_[i].x) < 90 && std::abs(z - pos_[i].z) < 90)
                    free_[i] = 0;
        }
        for (std::uint32_t p = 0; p < pc; ++p) {
            const std::uint32_t at = L + m.read32(L + 0x54) + 20 * p;
            bool moves = false;
            for (int i = 0; i < n_; ++i)
                if (std::abs(s16(at) - pos_[i].x) < 25 && std::abs(s16(at + 4) - pos_[i].z) < 25 &&
                    std::abs(s16(at + 2) - pos_[i].y) < 120) {
                    pellets_.push_back({at, i});
                    moves = free_[i];
                    break;
                }
            if (moves)
                continue;
            fixed_.push_back({s16(at), s16(at + 2), s16(at + 4)});
            for (int i = 0; i < n_; ++i)  // der Weg dorthin bleibt
                if (std::abs(s16(at) - pos_[i].x) < 120 && std::abs(s16(at + 4) - pos_[i].z) < 120)
                    keep_[i] = 1;
        }
        out_.nodes = n_;
        out_.pellets = static_cast<int>(pellets_.size());
        gone_.assign(n_, 0);
        original_ = g_;
        return !pellets_.empty();
    }

    // Derselbe Startwert ergibt immer dasselbe Labyrinth, auch nach Tod oder Rueckkehr.
    void seed(std::uint32_t s) {
        r_ = 2166136261u ^ (s * 2654435761u);
        for (const Spot& p : pos_)
            for (int v : {p.x, p.y, p.z})
                r_ = (r_ ^ static_cast<std::uint32_t>(v)) * 16777619u;
        if (!r_)
            r_ = 1;
    }

    // Felder, die von start aus ueber freie Felder erreichbar sind (start selbst eingeschlossen).
    std::vector<char> reach(const std::vector<std::array<int, 4>>& g, int start) const {
        std::vector<char> v(n_, 0);
        std::vector<int> q{start};
        v[start] = 1;
        for (std::size_t k = 0; k < q.size(); ++k)
            for (int w : g[q[k]])
                if (w >= 0 && !v[w]) {
                    v[w] = 1;
                    if (free_[w])
                        q.push_back(w);
                }
        return v;
    }

    struct Face { std::uint32_t at; int size, corners; std::array<int, 4> index; int x0, x1, y0, y1, z0, z1; float area; int sector, list; };

    void read_faces(bool upright = false) {  // upright: auch senkrechte
        const std::uint32_t points = L + m.read32(L + 0x20);
        const int count = static_cast<int>(m.read32(L + 0x24));
        const std::uint32_t end = m.read32(L + 0x20) + 8 * static_cast<std::uint32_t>(count);
        const int sectors = static_cast<int>(std::min<std::uint32_t>(m.read32(L + 0x84) + 1, 200));
        for (int s = 0; s < sectors; ++s) {
            const std::uint32_t h = L + 0x90 + 200 * static_cast<std::uint32_t>(s);
            for (int list = 0; list < 18; ++list) {
                const std::uint32_t c = m.read32(h + 16 + 8 * list), offset = m.read32(h + 20 + 8 * list), at = L + offset;
                if (c > 4000 || offset < end || offset > 0x60000)
                    continue;
                const int size = list % 4 < 2 ? 44 : 56;
                for (std::uint32_t k = 0; k < c; ++k) {
                    Face f{at + size * k, size, 0, {}, 99999, -99999, 99999, -99999, 99999, -99999, 0.0f, s, list};
                    Spot p[4];
                    for (int j = 0; j < 4; ++j) {
                        f.index[j] = m.read16(f.at + 2 * j);
                        if (f.index[j] >= count)
                            break;
                        const std::uint32_t v = points + 8 * static_cast<std::uint32_t>(f.index[j]);
                        p[j] = {s16(v), s16(v + 2), s16(v + 4)};
                        f.x0 = std::min(f.x0, p[j].x), f.x1 = std::max(f.x1, p[j].x);
                        f.y0 = std::min(f.y0, p[j].y), f.y1 = std::max(f.y1, p[j].y);
                        f.z0 = std::min(f.z0, p[j].z), f.z1 = std::max(f.z1, p[j].z);
                        ++f.corners;
                    }
                    const auto tri = [&](int a, int b, int e) {
                        return 0.5f * std::abs(float(p[b].x - p[a].x) * float(p[e].z - p[a].z) - float(p[e].x - p[a].x) * float(p[b].z - p[a].z));
                    };
                    if (f.corners >= 3)
                        f.area = tri(0, 1, 2) + (f.corners == 4 ? tri(1, 2, 3) : 0.0f);
                    if (f.area > 0.0f || (upright && f.corners >= 3))
                        faces_.push_back(f);
                }
            }
        }
    }

    // Manche Welten sind gegen ihr Wegnetz verschoben: haeufigster Abstand Kachelmitte zu Feld.
    void align() {
        std::vector<std::array<int, 3>> votes;  // dx, dz, Stimmen
        for (const Face& f : faces_) {
            if (f.size != 56 || std::abs(f.x1 - f.x0 - 148) > 8 || std::abs(f.z1 - f.z0 - 148) > 8)
                continue;
            const int x = (f.x0 + f.x1) / 2, z = (f.z0 + f.z1) / 2;
            for (const Spot& p : pos_) {
                const int dx = x - p.x, dz = z - p.z;
                if (std::abs(dx) > 40 || std::abs(dz) > 40 || f.y0 < p.y + 25 || f.y1 > p.y + 142)
                    continue;
                const auto it = std::find_if(votes.begin(), votes.end(), [&](const auto& v) { return v[0] == dx && v[1] == dz; });
                if (it == votes.end())
                    votes.push_back({dx, dz, 1});
                else
                    ++(*it)[2];
            }
        }
        int most = 0;
        for (const auto& v : votes)
            if (v[2] > most)
                most = v[2], shift_x_ = v[0], shift_z_ = v[1];
    }

    // Die Bodenflaechen genau dieser Kachel. Leer, wenn sie die Kachel nicht decken: Dann bliebe
    // Boden sichtbar, wo kein Weg mehr ist, oder ein Nachbar verloere seinen.
    std::vector<int> floor_of(int i) const {
        std::vector<int> own;
        float area = 0.0f;
        const Spot p{pos_[i].x + shift_x_, pos_[i].y, pos_[i].z + shift_z_};
        for (std::size_t k = 0; k < faces_.size(); ++k) {
            const Face& f = faces_[k];
            if (f.y0 < p.y + 25 || f.y1 > p.y + 142 || f.x1 <= p.x - 70 || f.x0 >= p.x + 70 || f.z1 <= p.z - 70 || f.z0 >= p.z + 70)
                continue;
            if (f.x0 < p.x - 79 || f.x1 > p.x + 79 || f.z0 < p.z - 79 || f.z1 > p.z + 79)
                return {};
            own.push_back(static_cast<int>(k));
            if (f.size == 56)
                area += f.area;
        }
        return area > 0.9f * 148 * 148 ? own : std::vector<int>{};
    }

    // Die naechste flache Flaeche unterhalb der Wege: Sie leiht der Luecke ihre Textur.
    int ground_near(int i) const {
        int best = -1, near = 500;
        const Spot& p = pos_[i];
        for (std::size_t k = 0; k < faces_.size(); ++k) {
            const Face& f = faces_[k];
            if (f.size != 56 || f.corners != 4 || f.y1 - f.y0 > 8 || f.y0 < p.y + 143 || f.y0 > p.y + 400 || f.x1 - f.x0 < 90 || f.z1 - f.z0 < 90)
                continue;
            const int d = std::abs((f.x0 + f.x1) / 2 - p.x) + std::abs((f.z0 + f.z1) / 2 - p.z);
            if (d < near)
                near = d, best = static_cast<int>(k);
        }
        return best;
    }

    void cut(int share) {
        if (!share || pellets_.size() < 12)
            return;  // Raetsel, Bruecken und Verbindungen bleiben, wie sie sind
        if (faces_.empty()) {
            read_faces();
            align();
        }
        std::vector<std::vector<int>> chains;
        std::vector<char> seen(n_, 0);
        const auto plain = [&](int i) { return free_[i] && !keep_[i] && degree(i) == 2 && s16(node(i) + 18) < 0; };
        for (int i = 0; i < n_; ++i) {
            if (seen[i] || !plain(i))
                continue;
            std::vector<int> c{i};
            seen[i] = 1;
            for (std::size_t k = 0; k < c.size(); ++k)
                for (int v : g_[c[k]])
                    if (v >= 0 && !seen[v] && plain(v)) {
                        seen[v] = 1;
                        c.push_back(v);
                    }
            chains.push_back(c);
        }
        shuffle(chains);
        const int limit = std::max(3, n_ / share);
        for (const auto& c : chains) {
            if (out_.tiles + static_cast<int>(c.size()) > limit)
                continue;
            auto h = g_;
            std::vector<int> ends;
            for (int i : c)
                for (int d = 0; d < 4; ++d)
                    if (const int v = g_[i][d]; v >= 0 && std::find(c.begin(), c.end(), v) == c.end()) {
                        ends.push_back(v);
                        h[v][(d + 2) & 3] = -1;  // hinein geht es nicht mehr, hinaus schon
                    }
            // Beide Enden brauchen danach noch zwei Wege (keine neuen Sackgassen).
            if (ends.size() != 2 || ends[0] == ends[1] || degree(ends[0]) < 3 || degree(ends[1]) < 3 ||
                !free_[ends[0]] || !free_[ends[1]] || !reach(h, ends[0])[ends[1]])
                continue;
            std::vector<std::vector<int>> floors;
            std::vector<int> grounds;
            for (int i : c) {
                floors.push_back(floor_of(i));
                grounds.push_back(ground_near(i));
                if (floors.back().empty())
                    break;
            }
            if (floors.size() != c.size() || floors.back().empty())
                continue;
            g_ = h;
            ++out_.cuts;
            for (std::size_t k = 0; k < c.size(); ++k) {
                gone_[c[k]] = 1;
                ++out_.tiles;
                repaint(floors[k], grounds[k] < 0 ? 0 : faces_[grounds[k]].at);
            }
        }
        if (!out_.cuts)
            return;
        for (int i = 0; i < n_; ++i)
            for (int d = 0; d < 4; ++d)
                put(node(i) + 8 + 2 * d, static_cast<std::uint32_t>(g_[i][d]), 2);
        reroute();
    }

    void repaint(const std::vector<int>& floor, std::uint32_t ground) {
        for (int k : floor) {
            const Face& f = faces_[k];
            if (f.size == 56 && ground)
                for (std::uint32_t w = 8; w < 56; w += 4)
                    put(f.at + w, m.read32(ground + w), 4);
            else if (f.size == 56)  // kein Grund darunter: Kachel stark abdunkeln (Eckfarben)
                for (std::uint32_t w = 28; w < 44; w += 4)
                    put(f.at + w, m.read32(f.at + w) >> 2 & 0x3F3F3F, 4);
            else  // unsichtbare Zusatzflaeche des Wegs: zu einem Punkt zusammenziehen
                for (int j = 1; j < f.corners; ++j)
                    put(f.at + 2 * j, static_cast<std::uint32_t>(f.index[0]), 2);
            ++out_.faces;
        }
    }

    // Wegweiser der Geister: Kreuzungen als {Feld, Zeiger}, dahinter je Kreuzung eine Zeile mit der
    // Richtung zu jeder anderen (255: keine). Zeiger setzt das Spiel erst danach.
    void reroute() {
        const std::uint32_t table = node(n_), rows = table + 8 * static_cast<std::uint32_t>(kc_);
        for (int t = 0; t < kc_; ++t) {
            const int goal = static_cast<int>(m.read32(table + 8 * t));
            if (goal < 0 || goal >= n_)
                continue;
            std::vector<int> d(n_, 99999), q{goal};
            d[goal] = 0;
            for (std::size_t k = 0; k < q.size(); ++k)
                for (int w : g_[q[k]])
                    if (w >= 0 && d[w] == 99999)
                        d[w] = d[q[k]] + 1, q.push_back(w);
            for (int k = 0; k < kc_; ++k) {
                const int from = static_cast<int>(m.read32(table + 8 * k));
                const std::uint32_t at = rows + static_cast<std::uint32_t>(k * kc_ + t);
                const int old = m.read8(at);
                if (k == t || old > 3 || from < 0 || from >= n_)
                    continue;
                const auto good = [&](int dir) { const int v = g_[from][dir]; return v >= 0 && d[v] == d[from] - 1; };
                if (good(old))
                    continue;
                for (int dir = 0; dir < 4; ++dir)
                    if (good(dir)) {
                        put(at, static_cast<std::uint32_t>(dir), 1);
                        ++out_.routes;
                        break;
                    }
            }
        }
    }

    // Pillen im selben freien Bereich verteilen.
    // Nie zwei dicht beieinander: Die zaehlte das Spiel nur einmal, und eine Tuer bliebe zu.
    bool scatter() {
        std::vector<Spot> taken = fixed_;
        const std::uint32_t figure = L + m.read32(L + 0x68);  // hier beginnt die Figur
        taken.push_back({s16(figure), s16(figure + 2), s16(figure + 4)});
        const auto room = [&](const Spot& s) {
            return std::none_of(taken.begin(), taken.end(), [&](const Spot& t) {
                return std::abs(s.x - t.x) < 100 && std::abs(s.y - t.y) < 200 && std::abs(s.z - t.z) < 100;
            });
        };
        std::vector<char> done(n_, 0);
        for (const Pellet& first : pellets_) {
            const int start = first.node;
            if (done[start] || !free_[start])
                continue;
            // Bereich im Original: entfernte Felder haengen noch mit ihren Ausgaengen daran.
            std::vector<int> q{start};
            done[start] = 1;
            for (std::size_t k = 0; k < q.size(); ++k)
                for (int d = 0; d < 4; ++d)
                    if (const int v = original_[q[k]][d]; v >= 0 && !done[v] && free_[v])
                        done[v] = 1, q.push_back(v);
            std::vector<Spot> spots;
            for (int i : q) {
                if (gone_[i])
                    continue;
                spots.push_back(pos_[i]);
            }
            std::vector<Pellet> mine;
            for (const Pellet& p : pellets_)
                if (std::find(q.begin(), q.end(), p.node) != q.end())
                    mine.push_back(p);
            shuffle(spots);
            std::size_t next = 0;
            for (std::size_t k = 0; k < mine.size(); ++k) {
                const Spot& home = pos_[mine[k].node];
                const auto lies = [&](const Spot& s) {  // Pillen sitzen nicht ganz mittig
                    return Spot{s.x + s16(mine[k].at) - home.x, s.y + s16(mine[k].at + 2) - home.y, s.z + s16(mine[k].at + 4) - home.z};
                };
                while (next < spots.size() && !room(lies(spots[next])))
                    ++next;
                if (next == spots.size())
                    return false;
                const Spot& to = spots[next];
                taken.push_back(lies(to));
                const int by[3] = {to.x - home.x, to.y - home.y, to.z - home.z};
                for (int c = 0; c < 3; ++c)
                    put(mine[k].at + 2 * c, static_cast<std::uint32_t>(s16(mine[k].at + 2 * c) + by[c]), 2);
                out_.moved += by[0] || by[2];
                ++next;
            }
        }
        return true;
    }

    Ram& m;
    std::uint32_t L, A, r_ = 1;
    int n_ = 0, kc_ = 0, shift_x_ = 0, shift_z_ = 0;
    std::vector<Spot> pos_;
    std::vector<std::array<int, 4>> g_, original_;  // jetzige und urspruengliche Nachbarn
    std::vector<char> free_, keep_, gone_;
    std::vector<Pellet> pellets_;
    std::vector<Spot> fixed_;  // Pillen, die liegen bleiben
    std::vector<Write> before_;  // Speicher vor dem Umbau, zum Zuruecknehmen
    std::vector<Face> faces_;
    RandomResult out_;
};

}  // namespace mspacman
