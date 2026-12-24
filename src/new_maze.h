// Neues Labyrinth: Der groesste zusammenhaengende Bereich eines Abschnitts bekommt beim Laden ganz neue
// Gaenge samt Boden, Mauern, Wegnetz und Pillen. Umriss, Ein- und Ausgaenge, Tueren und alles, woran
// Gegenstaende stehen, bleiben. Erster Schritt zu den Riesenleveln, siehe docs/FINDINGS.md.
//
// Loesbar durch Bauweise: Erst verbindet ein Weg alle festen Stellen, dann kommen nur Schleifen dazu, die
// an zwei Stellen am Vorhandenen haengen. Jedes neue Feld ist also erreichbar und hat zwei Ausgaenge.
#pragma once

#include <map>
#include <queue>
#include <set>
#include <utility>

#include "random_levels.h"

namespace mspacman {

struct NewMazeResult {
    bool built = false;
    const char* why = "";      // warum nicht gebaut
    int cells = 0, path = 0;   // umbaubare Felder, davon Weg (vorher = nachher + spare)
    int fresh = 0, spare = 0;  // Weg, wo vorher Mauer war; uebrige Nummern im Wegnetz
    int pellets = 0, junctions = 0, faces_before = 0, faces_after = 0;
};

template <class Ram>
class NewMaze : RandomLevel<Ram> {
    using Base = RandomLevel<Ram>;
    using typename Base::Face;
    using typename Base::Spot;

public:
    // extra: freier Speicher (Adresse, Groesse) fuer Eckpunkte, Flaechen und die beiden Suchraster.
    static NewMazeResult apply(Ram& m, std::uint32_t level, std::uint32_t area, std::uint32_t seed, std::uint32_t extra, std::uint32_t room) {
        NewMaze z(m, level, area);
        z.extra_ = extra, z.extra_size_ = room;
        if (!z.load())
            z.res_.why = "Abschnitt ungeeignet";
        else if (z.survey()) {
            z.seed(seed);
            for (int attempt = 0; attempt < 150; ++attempt)
                z.draw();
            if (z.best_.empty())
                z.res_.why = "kein passendes Labyrinth";
            else if (z.res_.fresh < 8)
                z.res_.why = "zu wenig Spielraum";
            else if (z.shape())
                z.res_.built = true;
            else
                z.undo();  // halb Gebautes zuruecknehmen
        }
        return z.res_;
    }

private:
    static constexpr int kStep = 148;
    static constexpr int kSide[4][2] = {{0, 1}, {-1, 0}, {0, -1}, {1, 0}};  // wie die Nachbarn eines Feldes

    enum Kind : char { kSolid, kPath, kBlock, kOther };  // fest, eigener Weg, umbaubare Mauer, fremder Weg

    NewMaze(Ram& m, std::uint32_t level, std::uint32_t area) : Base(m, level, area) {}

    using Base::A;
    using Base::faces_;
    using Base::free_;
    using Base::g_;
    using Base::kc_;
    using Base::keep_;
    using Base::L;
    using Base::load;
    using Base::m;
    using Base::n_;
    using Base::node;
    using Base::pellets_;
    using Base::pos_;
    using Base::put;
    using Base::rnd;
    using Base::s16;
    using Base::seed;
    using Base::shift_x_;
    using Base::shift_z_;

    int at(int x, int z) const { return x < 0 || z < 0 || x >= w_ || z >= h_ ? -1 : z * w_ + x; }
    int next(int c, int d) const { return at(c % w_ + kSide[d][0], c / w_ + kSide[d][1]); }
    Spot place(int c) const { return {x0_ + c % w_ * kStep, y_, z0_ + c / w_ * kStep}; }
    int cell(int x, int z) const {
        const int i = x - x0_ - shift_x_ + kStep / 2, k = z - z0_ - shift_z_ + kStep / 2;
        return i < 0 || k < 0 ? -1 : at(i / kStep, k / kStep);
    }
    bool no(const char* why) { res_.why = why; return false; }

    // Bereich, Raster und Flaechen erfassen.
    bool survey() {
        std::vector<char> seen(n_, 0);
        for (int s = 0; s < n_; ++s) {
            if (seen[s] || !free_[s])
                continue;
            std::vector<int> q{s};
            seen[s] = 1;
            for (std::size_t k = 0; k < q.size(); ++k)
                for (int v : g_[q[k]])
                    if (v >= 0 && !seen[v] && free_[v])
                        seen[v] = 1, q.push_back(v);
            if (q.size() > mine_.size())
                mine_ = q;
        }
        if (mine_.size() < 30)
            return no("Bereich zu klein");
        std::sort(mine_.begin(), mine_.end());
        y_ = pos_[mine_[0]].y;
        int x1 = -99999, z1 = -99999;
        x0_ = z0_ = 99999;
        for (int i : mine_) {
            if (pos_[i].y != y_)
                return no("Boden nicht eben");
            x0_ = std::min(x0_, pos_[i].x), z0_ = std::min(z0_, pos_[i].z);
            x1 = std::max(x1, pos_[i].x), z1 = std::max(z1, pos_[i].z);
        }
        w_ = (x1 - x0_) / kStep + 1, h_ = (z1 - z0_) / kStep + 1;
        if (w_ > 60 || h_ > 60)
            return no("Bereich zu gross");
        const std::size_t size = static_cast<std::size_t>(w_ * h_);
        kind_.assign(size, kSolid);
        forced_.assign(size, 0);
        guest_.assign(size, 0);
        this->read_faces(true);
        this->align();
        std::vector<char> own(n_, 0);
        for (int i : mine_)
            own[i] = 1;
        for (int i = 0; i < n_; ++i) {
            const int dx = pos_[i].x - x0_, dz = pos_[i].z - z0_;
            const int c = cell(pos_[i].x + shift_x_, pos_[i].z + shift_z_);
            if (own[i]) {
                if (dx % kStep || dz % kStep || kind_[c] == kPath)
                    return no("Felder nicht im Raster");
                kind_[c] = kPath;
                forced_[c] = keep_[i];
                for (int v : g_[i])
                    if (v >= 0 && !own[v])
                        forced_[c] = 1;  // hier geht es nach draussen
            }
        }
        for (int i = 0; i < n_; ++i)
            if (const int c = cell(pos_[i].x + shift_x_, pos_[i].z + shift_z_); !own[i] && c >= 0 && std::abs(pos_[i].y - y_) < 300) {
                if (kind_[c] == kPath)
                    return no("Felder uebereinander");
                kind_[c] = kOther;
            }
        const std::uint32_t start = L + m.read32(L + 0x68);  // hier beginnt die Figur
        int close = -1, gap = 400;
        for (int i : mine_)
            if (const int d = std::abs(pos_[i].x - s16(start)) + std::abs(pos_[i].z - s16(start + 4)); d < gap)
                gap = d, close = cell(pos_[i].x + shift_x_, pos_[i].z + shift_z_);
        if (close >= 0)
            forced_[close] = 1;
        return sort_faces();
    }

    // Jede Flaeche gehoert hoechstens einem Feld: Boden und Deckel dem darunter, Seiten der Mauer dahinter.
    bool sort_faces() {
        const std::size_t size = kind_.size();
        floor_.assign(size, {});
        body_.assign(size, {});
        std::vector<float> roof(size, 0.0f);
        std::vector<char> crossed(size, 0);
        int height[3] = {0, 0, 0};
        std::map<int, int> levels, tops;
        for (const Face& f : faces_)
            if (full(f) && f.size == 56 && std::abs(f.y0 - y_ - 60) < 50)
                if (const int c = middle(f); c >= 0 && kind_[c] == kPath)
                    ++levels[f.y0];
        for (const auto& [y, c] : levels)
            if (c > height[0])
                height[0] = c, ground_ = y;
        if (height[0] * 2 < static_cast<int>(mine_.size()))
            return no("Boden nicht aus ganzen Kacheln");
        for (std::size_t k = 0; k < faces_.size(); ++k) {
            const Face& f = faces_[k];
            if (f.y0 >= ground_ - 12 && f.y1 <= ground_ + 12) {
                if (const int c = middle(f); c >= 0 && inside(f, c))
                    floor_[c].push_back(static_cast<int>(k));
                continue;
            }
            if (f.y1 > ground_ + 12 || f.y0 < ground_ - 700)
                continue;
            int c = middle(f);
            if (f.x0 == f.x1 || f.z0 == f.z1) {
                const int nx = s16(f.at + 8), nz = s16(f.at + 12);
                c = cell((f.x0 + f.x1) / 2 - (nx > 2000 ? 20 : nx < -2000 ? -20 : 0), (f.z0 + f.z1) / 2 - (nz > 2000 ? 20 : nz < -2000 ? -20 : 0));
            }
            if (c >= 0 && inside(f, c)) {
                body_[c].push_back(static_cast<int>(k));
                if (f.y1 - f.y0 < 4 && f.y0 < ground_ - 40)
                    roof[c] += f.area;
                if (full(f) && f.size == 56)
                    ++tops[f.y0];
                continue;
            }
            for (int z = 0; z < h_; ++z)  // ragt ueber ein Feld hinaus: Die beruehrten bleiben, wie sie sind
                for (int x = 0; x < w_; ++x) {
                    const Spot p = place(at(x, z));
                    if (f.x0 < p.x + shift_x_ + 66 && f.x1 > p.x + shift_x_ - 66 && f.z0 < p.z + shift_z_ + 66 && f.z1 > p.z + shift_z_ - 66)
                        crossed[at(x, z)] = 1;
                }
        }
        for (const auto& [y, c] : tops)
            if (c > height[1])
                height[1] = c, top_ = y;
        if (height[1] < 4)
            return no("keine ganzen Mauerwuerfel");
        const std::uint32_t objects = L + m.read32(L + 0x60);
        for (std::uint32_t o = 0; o < m.read32(L + 0x5C); ++o)
            for (std::size_t c = 0; c < size; ++c) {
                const Spot p = place(static_cast<int>(c));
                if (std::abs(s16(objects + 24 * o) - p.x) < 90 && std::abs(s16(objects + 24 * o + 4) - p.z) < 90)
                    guest_[c] = 1;
            }
        for (std::size_t c = 0; c < size; ++c) {
            solid_.push_back(roof[c] > 0.9f * kStep * kStep);
            if (kind_[c] == kSolid && solid_[c] && !crossed[c] && !guest_[c])
                kind_[c] = kBlock;
            if (kind_[c] == kPath && (crossed[c] || floor_[c].empty()))
                forced_[c] = 1;
            res_.cells += kind_[c] == kPath || kind_[c] == kBlock;
        }
        // Eine Mauer neben fremdem Weg bleibt zu, sonst stuende eine Luecke offen, durch die niemand kann.
        for (std::size_t c = 0; c < size; ++c)
            for (int d = 0; d < 4 && kind_[c] == kBlock; ++d)
                if (const int v = next(static_cast<int>(c), d); v >= 0 && kind_[v] == kOther)
                    kind_[c] = kSolid;
        for (std::size_t k = 0; k < faces_.size(); ++k) {
            const Face& f = faces_[k];
            if (f.size != 56 || f.corners != 4 || (f.x0 != f.x1 && f.y0 != f.y1 && f.z0 != f.z1))
                continue;  // nur genau achsparallele taugen als Vorlage
            const int c = middle(f);
            if (full(f) && f.y0 == ground_ && c >= 0 && kind_[c] == kPath)
                model_[4].push_back(static_cast<int>(k));
            if (full(f) && f.y0 == top_ && c >= 0)
                model_[5].push_back(static_cast<int>(k));
            if (std::abs(f.y0 - top_) < 5 && std::abs(f.y1 - ground_) < 5)
                if (const int d = facing(f); d >= 0)
                    model_[d].push_back(static_cast<int>(k));
        }
        // Rueckseiten (nach hinten schaut die Kamera nie) haben manche Welten nicht, dann entstehen auch keine.
        for (int k : {2, 4, 5})
            if (model_[k].empty())
                return no("Baustein fehlt");
        return true;
    }

    int middle(const Face& f) const { return cell((f.x0 + f.x1) / 2, (f.z0 + f.z1) / 2); }
    bool full(const Face& f) const {
        return f.corners == 4 && f.y1 - f.y0 < 4 && std::abs(f.x1 - f.x0 - kStep) < 5 && std::abs(f.z1 - f.z0 - kStep) < 5;
    }
    bool inside(const Face& f, int c) const {
        const Spot p = place(c);
        const int x = p.x + shift_x_, z = p.z + shift_z_, r = kStep / 2 + 6;
        return f.x0 >= x - r && f.x1 <= x + r && f.z0 >= z - r && f.z1 <= z + r;
    }
    // Richtung, in die eine ganze Mauerseite schaut; -1: keine.
    int facing(const Face& f) {
        const int nx = s16(f.at + 8), nz = s16(f.at + 12);
        if (std::abs(f.z1 - f.z0 - kStep) < 5 && f.x1 - f.x0 < 4)
            return nx > 4000 ? 3 : nx < -4000 ? 1 : -1;
        if (std::abs(f.x1 - f.x0 - kStep) < 5 && f.z1 - f.z0 < 4)
            return nz > 4000 ? 0 : nz < -4000 ? 2 : -1;
        return -1;
    }

    // Guenstigster Weg von from zu einem Feld aus goal. Beruehrt er unterwegs vorhandene Wege, kostet das
    // extra oder ist verboten. Ergebnis ohne from, mit Ziel; leer: keiner.
    std::vector<int> route(const std::vector<char>& path, int from, const std::vector<char>& goal, const std::vector<char>& taboo, bool strict) {
        const int size = w_ * h_;
        std::vector<int> cost(size * 4, 1 << 29), back(size * 4, -1);
        std::vector<int> rough(size);
        for (int& r : rough)
            r = static_cast<int>(rnd() % 24);
        std::priority_queue<std::pair<int, int>, std::vector<std::pair<int, int>>, std::greater<>> q;
        for (int d = 0; d < 4; ++d)
            cost[from * 4 + d] = 0, q.push({0, from * 4 + d});
        while (!q.empty()) {
            const auto [price, state] = q.top();
            q.pop();
            const int c = state / 4, dir = state % 4;
            if (price > cost[state])
                continue;
            if (goal[c] && c != from) {
                std::vector<int> r;
                for (int s = state; s >= 0 && s / 4 != from; s = back[s])
                    r.push_back(s / 4);
                std::reverse(r.begin(), r.end());
                return r;
            }
            for (int d = 0; d < 4; ++d) {
                const int v = next(c, d);
                if (v < 0 || taboo[v] || (kind_[v] != kPath && kind_[v] != kBlock))
                    continue;
                int extra = 10 + rough[v] + (d == dir ? 0 : 16) + (kind_[v] == kPath ? 14 : 0);  // lieber neue Gaenge
                if (!goal[v]) {
                    int touch = 0;
                    for (int e = 0; e < 4; ++e)
                        if (const int u = next(v, e); u >= 0 && u != c && path[u])
                            touch += goal[u] ? 1 : 2;
                    if (path[v] || (strict && touch > 1))
                        continue;
                    if (touch > 1)
                        extra += 60 * touch;
                }
                if (price + extra < cost[v * 4 + d])
                    cost[v * 4 + d] = price + extra, back[v * 4 + d] = state, q.push({price + extra, v * 4 + d});
            }
        }
        return {};
    }

    // Kein Platz von zwei mal zwei Feldern: Das waere kein Gang mehr.
    bool wide(const std::vector<char>& path, int c) const {
        for (int dx : {-1, 1})
            for (int dz : {-1, 1}) {
                const int a = at(c % w_ + dx, c / w_), b = at(c % w_, c / w_ + dz), e = at(c % w_ + dx, c / w_ + dz);
                if (a >= 0 && b >= 0 && e >= 0 && path[a] && path[b] && path[e])
                    return true;
            }
        return false;
    }

    int crossings(const std::vector<char>& path) const {
        int k = 0;
        for (int c = 0; c < w_ * h_; ++c)
            if (path[c]) {
                int d = out_of(c);
                for (int s = 0; s < 4; ++s)
                    if (const int v = next(c, s); v >= 0 && path[v])
                        ++d;
                k += d != 2;
            }
        return k;
    }
    int out_of(int c) const {  // Verbindungen eines Feldes aus dem Bereich hinaus
        const auto it = exits_.find(c);
        return it == exits_.end() ? 0 : it->second;
    }

    bool beside_fixed(int c) const {
        const Spot p = place(c);
        return std::any_of(this->fixed_.begin(), this->fixed_.end(), [&](const Spot& f) {
            return std::abs(f.x - p.x) < 125 && std::abs(f.y - p.y) < 200 && std::abs(f.z - p.z) < 125;
        });
    }

    // Ein Versuch. Behalten wird der, der die vorhandenen Feldnummern am besten ausnutzt.
    void draw() {
        const int size = w_ * h_, room = static_cast<int>(mine_.size());
        if (exits_.empty()) {
            exits_[-1] = 0;
            std::vector<char> own(n_, 0);
            for (int i : mine_)
                own[i] = 1;
            for (int i : mine_)
                for (int v : g_[i])
                    if (v >= 0 && !own[v])
                        ++exits_[cell(pos_[i].x + shift_x_, pos_[i].z + shift_z_)];
            for (int i = 0; i < n_; ++i)
                if (!own[i] && this->degree(i) != 2)
                    ++other_crossings_;
        }
        std::vector<char> path(size, 0), none(size, 0);
        std::vector<int> fixed;
        for (int c = 0; c < size; ++c)
            if (forced_[c] && kind_[c] == kPath)
                fixed.push_back(c);
        if (fixed.empty())
            fixed.push_back(cell(pos_[mine_[rnd() % mine_.size()]].x + shift_x_, pos_[mine_[0]].z + shift_z_));
        if (kind_[fixed[0]] != kPath && kind_[fixed[0]] != kBlock)
            return;
        this->shuffle(fixed);
        int count = 1;
        path[fixed[0]] = 1;
        for (std::size_t k = 1; k < fixed.size(); ++k) {
            if (path[fixed[k]])
                continue;
            const auto way = route(path, fixed[k], path, none, false);
            if (way.empty())
                return;
            path[fixed[k]] = 1, ++count;
            for (int c : way)
                count += !path[c], path[c] = 1;
        }
        // Schleifen: Von einem unberuehrten Feld aus zwei getrennte Wege zum Vorhandenen.
        for (int misses = 0; misses < 60 && count < room;) {
            std::vector<int> empty;
            for (int c = 0; c < size; ++c) {
                if (path[c] || (kind_[c] != kPath && kind_[c] != kBlock))
                    continue;
                bool alone = true;
                for (int d = 0; d < 4; ++d)
                    if (const int v = next(c, d); v >= 0 && path[v])
                        alone = false;
                if (alone)
                    empty.push_back(c);
            }
            if (empty.empty())
                break;
            const int w = empty[rnd() % empty.size()];
            const auto one = route(path, w, path, none, true);
            if (one.empty()) {
                ++misses;
                continue;
            }
            auto taboo = none;  // der zweite Weg haelt Abstand vom ersten
            for (std::size_t k = 0; k < one.size(); ++k) {
                taboo[one[k]] = 1;
                for (int d = 0; d < 4; ++d)
                    if (const int v = next(one[k], d); v >= 0 && v != w && (k + 1 < one.size() || path[v]))
                        taboo[v] = 1;
            }
            const auto two = route(path, w, path, taboo, true);
            const int more = static_cast<int>(one.size() + two.size()) - 1;
            if (two.empty() || count + more > room) {
                ++misses;
                continue;
            }
            auto trial = path;
            trial[w] = 1;
            for (int c : one)
                trial[c] = 1;
            for (int c : two)
                trial[c] = 1;
            bool bad = wide(trial, w);
            for (const auto* r : {&one, &two})
                for (int c : *r)
                    bad = bad || wide(trial, c);
            if (bad || crossings(trial) + other_crossings_ > kc_) {
                ++misses;
                continue;
            }
            path = trial;
            count += more;
            misses = 0;
        }
        int pellets = 0;
        for (const auto& p : pellets_)
            pellets += std::binary_search(mine_.begin(), mine_.end(), p.node);
        int seats = -1;  // Plaetze fuer Pillen, der Start zaehlt nicht
        for (int c = 0; c < size; ++c)
            seats += path[c] && !beside_fixed(c);
        if (count > room || seats < pellets + 1 || crossings(path) + other_crossings_ > kc_)
            return;
        int fresh = 0;
        for (int c = 0; c < size; ++c)
            fresh += path[c] && kind_[c] == kBlock;
        // Viele neue Gaenge zaehlen, jede ungenutzte Nummer zaehlt dagegen.
        if (const int score = fresh - 2 * (room - count); best_.empty() || score > score_) {
            score_ = score;
            best_ = path;
            res_.path = count, res_.fresh = fresh, res_.spare = room - count, res_.pellets = pellets;
        }
    }

    // --- Ins Level schreiben ---

    struct Quad { std::array<std::uint8_t, 56> raw; int size, sector, list; };

    bool shape() {
        if (!build_faces())
            return false;
        const std::vector<Spot> before = pos_;
        build_net();
        return index_nodes(before);
    }

    bool build_faces() {
        const int size = w_ * h_;
        std::vector<char> drop(faces_.size(), 0);
        struct New { int model, dx, dz; bool solid = false; };
        std::vector<New> add;
        const auto nearest = [&](int kind, int c) {
            const Spot p = place(c);
            int best = -1, gap = 1 << 30;
            for (int k : model_[kind]) {
                const Face& f = faces_[k];
                const int d = std::abs((f.x0 + f.x1) / 2 - p.x) + std::abs((f.z0 + f.z1) / 2 - p.z);
                if (d < gap)
                    gap = d, best = k;
            }
            return best;
        };
        const auto lay = [&](int kind, int c) {
            const int k = nearest(kind, c);
            const Face& f = faces_[k];
            const Spot p = place(c);
            const int half = kStep / 2, sx = kind < 4 ? kSide[kind][0] * half : 0, sz = kind < 4 ? kSide[kind][1] * half : 0;
            add.push_back({k, p.x + shift_x_ + sx - (f.x0 + f.x1) / 2, p.z + shift_z_ + sz - (f.z0 + f.z1) / 2, kind == 4});  // auf Boden muss man gehen koennen
        };
        // Trittflaechen: unsichtbar, eine je Wegfeld (Listen 16 und 17), mit eigener Hoehe und eigenem Versatz zum
        // Boden. Wozu das Spiel sie braucht, ist nicht bekannt; neue Felder bekommen sie wie die alten.
        struct Mark { int face, cell, dx, dz; };
        std::vector<Mark> marks;
        for (int c = 0; c < size; ++c)
            if (kind_[c] == kPath)
                for (std::size_t k = 0; k < faces_.size(); ++k) {
                    const Face& f = faces_[k];
                    const Spot p = place(c);
                    const int dx = (f.x0 + f.x1) / 2 - p.x, dz = (f.z0 + f.z1) / 2 - p.z;
                    if (f.list >= 16 && f.corners == 4 && f.y0 == f.y1 && std::abs(f.y0 - p.y) < 110 && std::abs(dx) < 20 && std::abs(dz) < 20 &&
                        std::abs(f.x1 - f.x0 - kStep) < 5 && std::abs(f.z1 - f.z0 - kStep) < 5)
                        marks.push_back({static_cast<int>(k), c, dx, dz});
                }
        const auto wall_there = [&](int c, int d) {
            for (int k : body_[c])
                if (!drop[k] && facing(faces_[k]) == d && faces_[k].y1 > ground_ - 5)
                    return true;
            return false;
        };
        const auto is_wall = [&](int c) { return kind_[c] == kPath || kind_[c] == kBlock ? !best_[c] : solid_[c] != 0; };
        for (int c = 0; c < size; ++c) {
            const bool was = kind_[c] == kPath, now = best_[c];
            if (kind_[c] == kPath && !now) {
                for (int k : floor_[c])
                    drop[k] = 1;
                lay(5, c);
            }
            if (kind_[c] == kBlock && now) {
                for (int k : body_[c])
                    drop[k] = 1;
                for (int k : floor_[c])
                    drop[k] = 1;
                lay(4, c);
                if (!marks.empty()) {
                    const Spot p = place(c);
                    const auto far = [&](const Mark& q) { return std::abs(q.cell % w_ - c % w_) + std::abs(q.cell / w_ - c / w_); };
                    const Mark& q = *std::min_element(marks.begin(), marks.end(), [&](const Mark& a, const Mark& b) { return far(a) < far(b); });
                    const Face& f = faces_[q.face];
                    add.push_back({q.face, p.x + q.dx - (f.x0 + f.x1) / 2, p.z + q.dz - (f.z0 + f.z1) / 2});
                }
            }
            (void)was;
        }
        for (int c = 0; c < size; ++c) {
            if (!is_wall(c))
                continue;
            const bool ours = kind_[c] == kPath || kind_[c] == kBlock;
            for (int d = 0; d < 4; ++d) {
                const int v = next(c, d);
                const bool open = v >= 0 ? !is_wall(v) : ours;
                if (open && (ours || best_[v]) && !model_[d].empty() && !wall_there(c, d))
                    lay(d, c);
                if (!open && ours && v >= 0 && (kind_[v] == kPath || kind_[v] == kBlock))  // unsichtbar gewordene Seite
                    for (int k : body_[c])
                        if (facing(faces_[k]) == d)
                            drop[k] = 1;
            }
        }
        // Eckpunkte: vorhandene mitbenutzen, sonst die der entfernten Flaechen neu belegen.
        const std::uint32_t points = L + m.read32(L + 0x20);
        const int count = static_cast<int>(m.read32(L + 0x24));
        std::vector<char> used(count, 1);
        for (std::size_t k = 0; k < faces_.size(); ++k)
            if (drop[k])
                for (int j = 0; j < faces_[k].corners; ++j)
                    used[faces_[k].index[j]] = 0;
        std::vector<Quad> all;
        read_all(all, drop, used);
        res_.faces_before = static_cast<int>(all.size());
        std::vector<int> spare;
        std::map<std::array<int, 3>, int> known;
        for (int i = 0; i < count; ++i)
            if (used[i])
                known.insert({{s16(points + 8 * i), s16(points + 8 * i + 2), s16(points + 8 * i + 4)}, i});
            else
                spare.push_back(i);
        // Eckpunkte und Flaechen ziehen in den Zusatzspeicher um; die Verweise des Levels sind relativ.
        const std::uint32_t old_points = points;
        const std::uint32_t new_points = extra_;
        std::uint32_t limit = 0, bytes = 0;
        constexpr int kMostPoints = 4096;  // das groesste Level der Disc hat 4122
        for (int i = kMostPoints - 1; i >= count; --i)
            spare.insert(spare.begin(), i);
        first_ = extra_ + 8 * static_cast<std::uint32_t>(std::max(count, kMostPoints)) - L;
        limit = extra_size_ - 8 * static_cast<std::uint32_t>(std::max(count, kMostPoints));
        std::vector<Quad> keep;
        for (Quad& q : all) {
            if (q.sector >= 0)
                keep.push_back(q), bytes += static_cast<std::uint32_t>(q.size);
        }
        struct Point { int index; std::array<int, 3> at; };
        std::vector<Point> placed;
        std::vector<std::array<int, 6>> grown;  // Sektor, dazu ein Punkt
        for (const New& a : add) {
            const Face& f = faces_[a.model];
            Quad q{{}, f.size, f.sector, f.list};
            for (int b = 0; b < f.size; ++b)
                q.raw[b] = m.read8(f.at + b);
            const auto set = [&](int o, int v) { q.raw[o] = static_cast<std::uint8_t>(v), q.raw[o + 1] = static_cast<std::uint8_t>(v >> 8); };
            for (int j = 0; j < 4; ++j) {
                const std::uint32_t from = points + 8 * static_cast<std::uint32_t>(f.index[j]);
                const std::array<int, 3> to{s16(from) + a.dx, s16(from + 2), s16(from + 4) + a.dz};
                auto it = known.find(to);
                if (it == known.end()) {
                    if (spare.empty())
                        return no("zu wenige Eckpunkte");
                    it = known.insert({to, spare.back()}).first;
                    placed.push_back({spare.back(), to});
                    spare.pop_back();
                }
                set(2 * j, it->second);
                grown.push_back({f.sector, to[0], to[1], to[2]});
            }
            if (a.solid)
                q.raw[18] = 1;  // steht im Kollisionsraster
            // Ebene: Normale mal Punkt plus d ist 0 (Normale in 1/4096)
            const int shift = (s16(f.at + 8) * a.dx + s16(f.at + 12) * a.dz) / 4096;
            set(14, s16(f.at + 14) - shift);
            keep.push_back(q);
            bytes += static_cast<std::uint32_t>(q.size);
        }
        if (bytes > limit)
            return no("zu wenig Platz fuer Flaechen");
        res_.faces_after = static_cast<int>(keep.size());
        // Alles gelesen, jetzt schreiben.
        if (new_points != old_points) {
            for (std::uint32_t b = 0; b < 8 * static_cast<std::uint32_t>(count); b += 4)
                m.write32(new_points + b, m.read32(old_points + b));
            put(L + 0x20, new_points - L, 4);
            if (!placed.empty())
                put(L + 0x24, static_cast<std::uint32_t>(std::max(count, 1 + std::max_element(placed.begin(), placed.end(), [](const Point& a, const Point& b) { return a.index < b.index; })->index)), 4);
        }
        for (const Point& p : placed)
            for (int k = 0; k < 3; ++k)
                put(new_points + 8 * static_cast<std::uint32_t>(p.index) + 2 * static_cast<std::uint32_t>(k), static_cast<std::uint32_t>(p.at[k]), 2);
        for (const auto& g : grown) {
            const std::uint32_t box = L + 0x90 + 200 * static_cast<std::uint32_t>(g[0]);
            for (int k = 0; k < 3; ++k) {
                if (g[1 + k] < s16(box + 2 * k))
                    put(box + 2 * k, static_cast<std::uint32_t>(g[1 + k]), 2);
                if (g[1 + k] > s16(box + 8 + 2 * k))
                    put(box + 8 + 2 * k, static_cast<std::uint32_t>(g[1 + k]), 2);
            }
        }
        std::stable_sort(keep.begin(), keep.end(), [](const Quad& a, const Quad& b) { return std::pair(a.sector, a.list) < std::pair(b.sector, b.list); });
        std::uint32_t to = first_;
        for (const auto& [s, l] : lists_)
            put(slot(s, l), 0, 4);
        for (std::size_t k = 0; k < keep.size();) {
            std::size_t e = k;
            const std::uint32_t head = slot(keep[k].sector, keep[k].list);
            put(head + 4, to, 4);
            for (; e < keep.size() && keep[e].sector == keep[k].sector && keep[e].list == keep[k].list; ++e)
                for (int b = 0; b < keep[e].size; b += 4, to += 4)
                    put(L + to, static_cast<std::uint32_t>(keep[e].raw[b] | keep[e].raw[b + 1] << 8 | keep[e].raw[b + 2] << 16) | static_cast<std::uint32_t>(keep[e].raw[b + 3]) << 24, 4);
            put(head, static_cast<std::uint32_t>(e - k), 4);
            k = e;
        }
        vacant_ = L + to;
        return index_faces(keep, L + first_, new_points, vacant_);
    }

    // Kollisionsraster (Level +0x28): Mitte xyz, Feldgroesse xyz, 1025 Paare (Anfang, Anzahl), dann die Verweise,
    // gezaehlt ab Level + 0x329C. Darin sucht das Spiel den Boden unter dem naechsten Feld; Flaechen, die hier
    // fehlen, gibt es fuer die Figur nicht. Die Regel gilt fuer alle 54128 Verweise der Disc.
    static constexpr std::uint32_t kRefBase = 0x329C, kGridHead = 24, kGridCells = 1025;
    struct Grid { int x, z, dx, dz; };
    static int grid_cell(int p, int middle, int size, int half) { return std::clamp((p - middle) / size + half, 0, 2 * half - 1); }
    Grid grid() const {
        const std::uint32_t g = L + m.read32(L + 0x28);
        const auto at = [&](std::uint32_t o) { return static_cast<int>(m.read32(g + o)); };
        return {at(0), at(8), at(12), at(20)};
    }
    bool index_faces(const std::vector<Quad>& all, std::uint32_t faces, std::uint32_t points, std::uint32_t at) {
        const Grid g = grid();
        if (g.dx <= 0 || g.dz <= 0)
            return no("kein Kollisionsraster");
        std::vector<std::vector<std::uint32_t>> cells(kGridCells);
        std::uint32_t total = 0;
        for (const Quad& q : all) {
            if (q.raw[18]) {
                int x0 = 1 << 20, x1 = -x0, z0 = x0, z1 = -x0;
                for (int j = 0; j < 4; ++j)
                    if (const std::uint32_t i = q.raw[2 * j] | static_cast<std::uint32_t>(q.raw[2 * j + 1]) << 8; i != 0xFFFF) {
                        const int x = s16(points + 8 * i), z = s16(points + 8 * i + 4);
                        x0 = std::min(x0, x), x1 = std::max(x1, x), z0 = std::min(z0, z), z1 = std::max(z1, z);
                    }
                for (int k = grid_cell(z0, g.z, g.dz, 16); k <= grid_cell(z1, g.z, g.dz, 16); ++k)
                    for (int i = grid_cell(x0, g.x, g.dx, 16); i <= grid_cell(x1, g.x, g.dx, 16); ++i)
                        cells[32 * k + i].push_back(faces - L - kRefBase), ++total;
            }
            faces += static_cast<std::uint32_t>(q.size);
        }
        const std::uint32_t head = L + m.read32(L + 0x28);
        vacant_ = at + kGridHead + 8 * kGridCells + 4 * total;
        if (vacant_ > extra_ + extra_size_)
            return no("zu wenig Platz fuer das Raster");
        for (std::uint32_t b = 0; b < kGridHead; b += 4)
            m.write32(at + b, m.read32(head + b));
        std::uint32_t n = 0;
        for (std::uint32_t c = 0; c < kGridCells; ++c) {
            m.write32(at + kGridHead + 8 * c, n);
            m.write32(at + kGridHead + 8 * c + 4, static_cast<std::uint32_t>(cells[c].size()));
            for (std::uint32_t f : cells[c])
                m.write32(at + kGridHead + 8 * kGridCells + 4 * n++, f);
        }
        put(L + 0x28, at - L, 4);
        return true;
    }

    // Feldsuche (Level +0x18): 16x16 Zellen doppelter Groesse, je (Anfang, Anzahl), dann Paare (Netz, Feld). Jedes
    // Feld steht in den 3x3 Zellen um seine eigene. Das Netz dieses Abschnitts erkennt man an seinen alten Orten.
    bool index_nodes(const std::vector<Spot>& before) {
        const std::uint32_t old = m.read32(L + 0x18);
        if (!old)
            return true;
        const Grid g = grid();
        const auto coarse = [&](const Spot& p) { return std::pair(grid_cell(p.x, g.x, 2 * g.dx, 8), grid_cell(p.z, g.z, 2 * g.dz, 8)); };
        std::vector<std::vector<std::pair<std::uint32_t, std::uint32_t>>> cells(256);
        std::map<std::uint32_t, std::map<std::uint32_t, std::set<int>>> nets;
        for (int c = 0; c < 256; ++c) {
            const std::uint32_t first = m.read32(L + old + 8 * c), count = m.read32(L + old + 8 * c + 4);
            if (count > 4000 || first > 40000)
                return no("Feldsuche unbekannt");
            for (std::uint32_t k = first; k < first + count; ++k) {
                const std::uint32_t net = m.read32(L + old + 2048 + 8 * k), node = m.read32(L + old + 2048 + 8 * k + 4);
                cells[c].push_back({net, node});
                nets[net][node].insert(c);
            }
        }
        std::vector<std::uint32_t> ours;
        for (const auto& [net, nodes] : nets) {
            bool fits = nodes.size() == before.size();
            for (const auto& [node, in] : nodes) {
                if (!fits || node >= before.size()) {
                    fits = false;
                    break;
                }
                const auto [x, z] = coarse(before[node]);
                fits = in.count(16 * z + x) != 0;
            }
            if (fits)
                ours.push_back(net);
        }
        if (nets.empty())
            return true;
        if (ours.size() != 1)
            return no("Feldsuche nicht eindeutig");
        std::uint32_t total = 0;
        for (auto& c : cells)
            std::erase_if(c, [&](const auto& e) { return e.first == ours[0]; });
        for (std::size_t i = 0; i < pos_.size(); ++i) {
            if (this->gone_[i])
                continue;
            const auto [x, z] = coarse(pos_[i]);
            for (int k = std::max(z - 1, 0); k <= std::min(z + 1, 15); ++k)
                for (int j = std::max(x - 1, 0); j <= std::min(x + 1, 15); ++j)
                    cells[16 * k + j].push_back({ours[0], static_cast<std::uint32_t>(i)});
        }
        for (const auto& c : cells)
            total += static_cast<std::uint32_t>(c.size());
        if (vacant_ + 2048 + 8 * total > extra_ + extra_size_)
            return no("zu wenig Platz fuer die Feldsuche");
        std::uint32_t n = 0;
        for (std::uint32_t c = 0; c < 256; ++c) {
            m.write32(vacant_ + 8 * c, n);
            m.write32(vacant_ + 8 * c + 4, static_cast<std::uint32_t>(cells[c].size()));
            for (const auto& [net, node] : cells[c]) {
                m.write32(vacant_ + 2048 + 8 * n, net);
                m.write32(vacant_ + 2048 + 8 * n++ + 4, node);
            }
        }
        put(L + 0x18, vacant_ - L, 4);
        return true;
    }

    std::uint32_t slot(int sector, int list) const {
        return L + 0x90 + 200 * static_cast<std::uint32_t>(sector) + 16 + 8 * static_cast<std::uint32_t>(list);
    }

    // Alle Flaechen des Levels in Dateireihenfolge; entfernte mit Sektor -1. Merkt sich benutzte Eckpunkte.
    void read_all(std::vector<Quad>& all, const std::vector<char>& drop, std::vector<char>& used) {
        std::map<std::uint32_t, char> gone;
        for (std::size_t k = 0; k < faces_.size(); ++k)
            gone[faces_[k].at] = drop[k];
        first_ = 0xFFFFFFFF;
        const std::uint32_t end = m.read32(L + 0x20) + 8 * m.read32(L + 0x24);
        const int sectors = static_cast<int>(std::min<std::uint32_t>(m.read32(L + 0x84) + 1, 200));
        for (int s = 0; s < sectors; ++s)
            for (int l = 0; l < 18; ++l) {
                const std::uint32_t c = m.read32(slot(s, l)), offset = m.read32(slot(s, l) + 4);
                if (!c || c > 4000 || offset < end || offset > 0x60000)
                    continue;
                lists_.push_back({s, l});
                first_ = std::min(first_, offset);
                const int size = l % 4 < 2 ? 44 : 56;
                for (std::uint32_t k = 0; k < c; ++k) {
                    const std::uint32_t from = L + offset + static_cast<std::uint32_t>(size) * k;
                    const auto it = gone.find(from);
                    const bool out = it != gone.end() && it->second;
                    Quad q{{}, size, out ? -1 : s, l};
                    for (int b = 0; b < size; ++b)
                        q.raw[b] = m.read8(from + b);
                    if (!out)
                        for (int j = 0; j < 4; ++j)
                        {
                            const int i = q.raw[2 * j] | q.raw[2 * j + 1] << 8;
                            if (i >= static_cast<int>(used.size()))
                                break;
                            used[i] = 1;
                        }
                    all.push_back(q);
                }
            }
    }

    void build_net() {
        const int size = w_ * h_;
        std::vector<int> number(size, -1), idle;
        std::vector<Spot> before = pos_;
        std::vector<char> own(n_, 0);
        for (int i : mine_) {
            own[i] = 1;
            if (const int c = cell(pos_[i].x + shift_x_, pos_[i].z + shift_z_); best_[c])
                number[c] = i;
            else
                idle.push_back(i);
        }
        auto old = g_;
        for (int i : idle) {  // ein Feld weniger hier, eins mehr dort
            const auto it = std::find_if(number.begin(), number.end(), [&, c = 0](int v) mutable { return best_[c++] && v < 0; });
            if (it == number.end())
                pos_[i] = {pos_[i].x, y_ + 2000, pos_[i].z}, g_[i] = {-1, -1, -1, -1}, this->gone_[i] = 1;
            else {
                *it = i;
                pos_[i] = place(static_cast<int>(it - number.begin()));
                old[i] = {-1, -1, -1, -1};
            }
        }
        for (int c = 0; c < size; ++c)
            for (int d = 0, i = number[c]; i >= 0 && d < 4; ++d) {
                const int v = next(c, d), out = old[i][d];
                g_[i][d] = out >= 0 && !own[out] ? out : v >= 0 ? number[v] : -1;
            }
        // Wegnetz und Kreuzungen neu nummerieren (Kreuzung: alles ausser genau zwei Ausgaengen).
        std::vector<int> joints;
        for (int i = 0; i < n_; ++i) {
            const bool joint = !this->gone_[i] && this->degree(i) != 2;
            put(node(i), static_cast<std::uint32_t>(pos_[i].x), 2);
            put(node(i) + 2, static_cast<std::uint32_t>(pos_[i].y), 2);
            put(node(i) + 4, static_cast<std::uint32_t>(pos_[i].z), 2);
            for (int d = 0; d < 4; ++d)
                put(node(i) + 8 + 2 * d, static_cast<std::uint32_t>(g_[i][d]), 2);
            put(node(i) + 16, static_cast<std::uint32_t>((s16(node(i) + 16) & ~8) | (joint ? 8 : 0)), 2);
            put(node(i) + 18, static_cast<std::uint32_t>(joint ? static_cast<int>(joints.size()) : -1), 2);
            if (joint)
                joints.push_back(i);
        }
        const int kc = static_cast<int>(joints.size());
        put(A + 0xC4, static_cast<std::uint32_t>(kc), 4);
        const std::uint32_t table = node(n_), rows = table + 8 * static_cast<std::uint32_t>(kc);
        for (int k = 0; k < kc; ++k)
            put(table + 8 * k, static_cast<std::uint32_t>(joints[k]), 4), put(table + 8 * k + 4, 0, 4);
        for (int t = 0; t < kc; ++t) {
            std::vector<int> d(n_, 99999), q{joints[t]};
            d[joints[t]] = 0;
            for (std::size_t k = 0; k < q.size(); ++k)
                for (int w : g_[q[k]])
                    if (w >= 0 && d[w] == 99999)
                        d[w] = d[q[k]] + 1, q.push_back(w);
            for (int k = 0; k < kc; ++k) {
                int dir = 255;
                for (int e = 0; e < 4 && k != t; ++e)
                    if (const int v = g_[joints[k]][e]; v >= 0 && d[v] == d[joints[k]] - 1) {
                        dir = e;
                        break;
                    }
                put(rows + static_cast<std::uint32_t>(k * kc + t), static_cast<std::uint32_t>(dir), 1);
            }
        }
        res_.junctions = kc;
        // Pillen dieses Bereichs auf die neuen Felder, nie an den Startplatz.
        const std::uint32_t start = L + m.read32(L + 0x68);
        std::vector<int> spots, last;
        for (int c = 0; c < size; ++c)
            if (number[c] >= 0) {
                const Spot p = place(c);
                (std::abs(p.x - s16(start)) < 100 && std::abs(p.z - s16(start + 4)) < 100 ? last : spots).push_back(c);
            }
        // Nie dicht an eine Pille, die liegen bleibt: Das Spiel zaehlte beide nur einmal.
        std::erase_if(spots, [&](int c) { return beside_fixed(c); });
        this->shuffle(spots);
        spots.insert(spots.end(), last.begin(), last.end());
        std::size_t k = 0;
        for (const auto& p : pellets_) {
            if (!own[p.node])
                continue;
            const Spot to = place(spots[k++]), home = before[p.node];
            const int by[3] = {to.x - home.x, to.y - home.y, to.z - home.z};
            for (int c = 0; c < 3; ++c)
                put(p.at + 2 * c, static_cast<std::uint32_t>(s16(p.at + 2 * c) + by[c]), 2);
        }
    }

    NewMazeResult res_;
    int w_ = 0, h_ = 0, x0_ = 0, y_ = 0, z0_ = 0, ground_ = 0, top_ = 0, score_ = 0, other_crossings_ = 0;
    std::uint32_t first_ = 0, extra_ = 0, extra_size_ = 0, vacant_ = 0;
    std::vector<int> mine_;                            // Felder des Bereichs
    std::vector<char> kind_, forced_, guest_, solid_;  // je Rasterfeld
    std::vector<char> best_;                           // neuer Weg
    std::vector<std::vector<int>> floor_, body_;       // Flaechen je Rasterfeld
    std::array<std::vector<int>, 6> model_;            // Vorlagen: vier Seiten, Boden, Deckel
    std::map<int, int> exits_;
    std::vector<std::pair<int, int>> lists_;
};

}  // namespace mspacman
