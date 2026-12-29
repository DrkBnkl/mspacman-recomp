// Die Bereiche nebenan, ohne Luecken im Breitbild. Das Spiel hat neben dem eigenen Bereich nur einen Platz
// fuer den naechsten oder den vorigen und tauscht sie an Stellen, die fuer 4:3 gewaehlt sind
// (docs/FINDINGS.md, "Neighboring areas"). Im breiten Bild sind oft beide zu sehen; der eine tauchte dann
// ploetzlich auf, der andere verschwand. Darum behaelt der Port eine Kopie von dem Bereich, den das Spiel
// gerade aufgibt, und zeichnet sie mit. Von einem noch nie geladenen Bereich holt er rechtzeitig eine.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

#include "dream/runtime/mem/dc_memory.h"
#include "figures.h"
#include "pacman_player.h"

namespace mspacman {

class Neighbours {
public:
    static constexpr float kFar = 1e9f;
    using Matrix = std::array<float, 16>;
    struct Box { std::array<float, 3> lo, hi; };
    struct Area { std::array<float, 3> at{}; std::vector<Box> boxes; std::vector<std::uint8_t> file; };  // file: die ganze Datei von der Disc

    void camera(const Matrix& matrix) { matrix_ = matrix, seen_ = true; }

    // Speicher fuer die Kopien, kRoom gross.
    static constexpr std::uint32_t kCopies = 4, kSlot = 0x57828, kStride = 0x80000, kRoom = kCopies * kStride;

    // Bei 4:3 bleibt es bei dem, was das Spiel selbst laedt. Nur ein begonnener Tausch wird noch beendet.
    bool rest() {
        if (back_)
            return false;
        ready_ = 0, seen_ = false;
        return true;
    }

    // Einmal je Bild. Ergebnis: Nummer des Bereichs, der jetzt geladen werden soll, sonst 0.
    // build(Kennung, Datei, Figuren): legt den Bereich als Kopie ab, ohne dass der andere seinen Platz
    // raeumt; mit Figuren ist es ein zweiter Durchgang im naechsten Bild, damit keines zu lange dauert.
    template <class Build>
    std::uint32_t step(dream::Memory& m, dream::gdrom::Disc* disc, Build build) {
        const bool fresh = seen_;
        seen_ = false;
        measure(m, disc);
        const std::uint32_t at = slot(m), state = m.read32(at + kState), now = m.read32(at + 8);
        ready_ = state == 0 && now == last_ ? ready_ + 1 : 0;
        last_ = now;
        if (state == 0 && (now == cover_ || (!back_ && ready_ >= 3)))
            cover_ = 0;  // wieder da, oder das Spiel ist bei dem geblieben, den der Port geholt hatte
        if (!fresh || !valid_)
            return 0;
        if (state == kNone) {  // Levelanfang oder gerade uebergetreten: noch kein Bereich nebenan
            back_ = 0;
            const int side = from_ >= 0 && gap_[from_] < kReach ? from_ : gap_[1] <= gap_[0];
            if (overlap_[side] || gap_[side] >= kReach)
                return 0;
            m.write32(kShow, ~0u);
            return number(side);
        }
        if (ready_ < 3)
            return 0;
        if (back_ && ready_ < 90 && !converted(m, m.read32(kActive) == kFirst ? kFirst + kSlot : kFirst))
            return 0;
        if (back_) {  // Die Kopie entsteht beim Wegladen, danach steht wieder der alte Bereich auf dem Platz.
            const std::uint32_t sub = back_;
            back_ = 0;
            return now == id_ + 1 || now + 1 == id_ ? sub : 0;
        }
        if (m.read32(kShow) == 0 || (now != id_ + 1 && now + 1 != id_))
            return 0;  // mit Absicht ausgeblendet, oder ein Bereich, den das Spiel selbst gewaehlt hat
        if (const std::uint32_t id = std::exchange(bare_, 0); id && id != now && (id == id_ + 1 || id + 1 == id_) && copy_[place(id)].id == id) {
            build(id, side_[id > id_]->file, true);
            return 0;
        }
        const int other = now < id_;
        if (overlap_[other] || gap_[other] >= kReach || copy_[place(id_ + (other ? 1 : -1))].id == id_ + (other ? 1 : -1))
            return 0;
        // Der Platz bleibt, wie er ist: Die Figuren und beweglichen Teile nebenan laufen weiter.
        if (const std::uint32_t id = id_ + (other ? 1 : -1); build(id, side_[other]->file, false)) {
            figures_[place(id)].forget(), bare_ = id;
            return 0;
        }
        back_ = now & 0xFFFF, cover_ = now;
        return number(other);
    }

    // Legt die Datei eines Bereichs auf den Platz des Nachbarn, wie der Bereichslader 0x8C0B6F80. Vorn steht ihr
    // Verzeichnis, bei +32 der Anfang des Level-Objekts. Ergebnis: das Level-Objekt, 0: passt nicht.
    std::uint32_t put(dream::mem::DcMemory& memory, dream::Memory& m, std::uint32_t id, const std::vector<std::uint8_t>& file) {
        const std::uint32_t at = slot(m), from = m.read32(kActive) == kFirst ? kFirst + kSlot : kFirst;
        const std::uint32_t size = (static_cast<std::uint32_t>(file.size()) + 3) & ~3u, skip = Archive::u32(file, 32);
        if (size > kSlot || skip < 40 || skip > size || size - skip < 12956)
            return 0;
        std::memcpy(memory.ram() + (from & 0xFFFFFF), file.data(), file.size());
        m.write32(at + 8, id), m.write32(at + kState, 0);
        m.write32(at + 188, 0);                                                // Bildfolgen
        m.write32(at + 1664, from + size), m.write32(at + 1668, kSlot - size);  // Rest des Platzes
        m.write32(0x8C17AE7C, 0);                                              // Bildausschnitte
        return from + skip;
    }

    // Stellt den Bereich id aus seiner Datei her, mit den Routinen des Spiels und auf dem Platz des
    // Nachbarn. Der Aufrufer sichert vorher den ganzen Arbeitsspeicher und stellt ihn danach zurueck.
    // call(Adresse, r4) ruft das Spiel, Ergebnis r0.
    template <class Call>
    bool build(dream::mem::DcMemory& memory, dream::Memory& m, std::uint32_t id, const std::vector<std::uint8_t>& file, std::uint32_t room, Call&& call) {
        const std::uint32_t at = slot(m), from = m.read32(kActive) == kFirst ? kFirst + kSlot : kFirst, level = put(memory, m, id, file);
        const std::uint32_t skip = level - from, size = static_cast<std::uint32_t>(file.size()) - skip;
        const auto u32 = [&](std::uint32_t a) { return Archive::u32(file, std::size_t{skip} + a); };
        const std::uint32_t names = u32(0x44), name = u32(0x48), dots = u32(0x58), dot = u32(0x54);
        if (!level || size > kSlot || dots > 4000 || skip + size + 20 * dots > kSlot || dot + 20 * dots > size || names > 1000 || name + 12 * names > size)
            return false;
        m.write32(level, 0);
        m.write32(kActive, from), m.write32(kOwn, at), m.write32(0x8C23C248, level);
        call(0x8C0B6100, 0);  // Bilder nach Namen
        for (std::uint32_t k = 0; k < names; ++k)
            if (m.read32(level + name + 12 * k + 8) >> 24 != 0x8C)
                return false;  // nicht geladen
        call(0x8C0B63E0, 0);  // alle Flaechen
        // Punkte wie 0x8C0ED5C0, aber ohne die Objekte anzusprechen, an denen manche haengen (+12). Haengen alle
        // an einem und ist eines von der Art 7, bringen erst die Objekte die Punkte zum Vorschein.
        bool hidden = false, loose = false;
        for (std::uint32_t k = 0; k < dots; ++k)
            if (const std::uint32_t object = u32(dot + 20 * k + 12) & 0xFFFFFF; object != 0xFFFFFF)
                hidden |= u32(u32(0x30) + object) == 7;
            else
                loose = true;
        hidden = hidden && !loose;
        for (std::uint32_t k = 0; k < dots; ++k) {
            const std::uint32_t p = level + dot + 20 * k, type = m.read16(p + 16);
            if (type <= 2)
                m.write16(p + 6, m.read16(0x8C156C84 + 16 * type + 4));
            if (hidden || call(0x8C0B43E0, p) || (type == 0 && m.read16(0x8C240648)))
                m.write16(p + 6, 0);  // schon gefressen, oder dieser Modus kennt keine
            else if (m.read16(p + 6) && !m.read32(p + 8))
                call(0x8C0ED920, p);  // Schatten
        }
        keep(memory, from, id, room);
        return copy_[place(id)].id == id && copy_[place(id)].level;
    }

    // Danach, wieder von vorn: stellt den Bereich samt seinen Figuren auf, wie es das Spiel nach dem Laden tut
    // (0x8C0B65C0 meldet auch seine Modelle an), und hebt das fuer src/figures.h auf.
    template <class Call>
    void settle(dream::mem::DcMemory& memory, dream::Memory& m, std::uint32_t id, const std::vector<std::uint8_t>& file, Call&& call) {
        call(0x8C077060, m.read32(m.read32(kOwn) + 8));  // Der bisherige Nachbar gibt seine Figuren ab.
        call(0x8C075EA0, 0);  // Modelle und Bewegungen: die Liste leeren, die eigenen wieder anmelden
        if (const std::uint32_t own = m.read32(0x8C151FEC))
            call(0x8C075F00, own), call(0x8C076260, own);
        if (!put(memory, m, id, file))
            return;
        m.write32(kShow, ~0u);
        call(0x8C0B6560, 0);  // baut auf, denn das erste Wort des Levels ist noch gesetzt
        call(0x8C0B6CC0, 0);
        figures_[place(id)].keep(memory.ram(), id, true);
    }

    // Vor jedem Laden. Ergebnis: Dieser Aufruf entfaellt, weil step den Bereich gleich selbst zuruecklaedt.
    bool loading(dream::mem::DcMemory& memory, dream::Memory& m, std::uint32_t area, std::uint32_t sub, std::uint32_t room, bool path) {
        const std::uint32_t at = slot(m), now = m.read32(at + 8);
        if (!path)
            forget();  // Neustart oder Sprung in einen anderen Bereich
        rescue(memory, m.read32(kActive) == kFirst ? kFirst + kSlot : kFirst);
        if (path && back_ && sub == back_)
            return true;
        // Nach einem Sprung im Level kann ein ferner Bereich auf dem Platz liegen. Er verdraengt keinen von nebenan.
        const auto beside = [&](std::uint32_t id) { return id == id_ + 1 || id + 1 == id_; };
        if (path && ready_ >= 2 && now != (area << 16 | sub) && (beside(now) || !beside(copy_[place(now)].id))) {
            keep(memory, m.read32(kActive) == kFirst ? kFirst + kSlot : kFirst, now, room);
            // Seine Figuren leben weiter, solange die Kopie zu sehen ist (src/figures.h). Zu sehen war er, wenn das
            // Spiel ihn zeigte und der Port ihn nicht nur zum Kopieren geholt hatte.
            figures_[place(now)].forget();
            if (Copy& c = copy_[place(now)]; c.id == now && m.read32(kShow) != 0) {
                const bool fetched = cover_ && now != cover_;
                if (!fetched)
                    c.seen = id_;
                if (c.level)
                    figures_[place(now)].keep(memory.ram(), now, fetched);
            }
            // Ohne brauchbare Kopie fehlte der Bereich, bis er zurueckgeladen ist. Dann lieber nicht tauschen.
            if (back_ && now == cover_ && !copy_[place(now)].level) {
                const std::uint32_t wanted = area << 16 | sub;
                copy_[place(wanted)] = {wanted, 0, 0}, back_ = 0, cover_ = 0;  // nicht in jedem Bild neu versuchen
                return true;
            }
        }
        return false;
    }
    void forget() {
        copy_ = {}, back_ = 0, cover_ = 0, bare_ = 0;
        for (Figures& f : figures_)
            f.forget();
    }

    // Kopien, die jetzt fehlen wuerden: draw(Level-Objekt, Lage gegenueber dem eigenen Bereich, Figuren dazu
    // oder nullptr).
    template <class Draw>
    void draw(dream::Memory& m, Draw draw) {
        if (!valid_ || m.read32(kOwn) >> 24 != 0x8C || m.read32(m.read32(kOwn) + 8) != id_ || m.read32(kShow) == 0)
            return;
        const std::uint32_t at = slot(m);
        for (int side = 0; side < 2; ++side) {
            const std::uint32_t id = side ? id_ + 1 : id_ - 1;
            Copy& c = copy_[place(id)];
            if (c.id == id && gap_[side] > 40)
                c.seen = 0;
            // Was eben noch zu sehen war, bleibt es bis zum Bildrand, auch wenn die Bereiche ineinander liegen.
            if (c.id != id || !c.level || (overlap_[side] && c.seen != id_) || gap_[side] > 40 || (m.read32(at + 8) == id && m.read32(at + kState) == 0))
                continue;
            std::array<float, 3> away;
            for (int k = 0; k < 3; ++k)
                away[k] = side_[side]->at[k] - here_->at[k];
            Figures& alive = figures_[place(id)];
            draw(c.level, away, alive.id() == id ? &alive : nullptr);
        }
    }

    // Abstand zum Bild 640 x 480 in Bildpunkten, 0 heisst zu sehen. Was hinter der Kamera anfaengt, zaehlt nicht.
    static float gap(const Matrix& m, const Area& area, const std::array<float, 3>& own) {
        float best = kFar;
        for (const Box& b : area.boxes) {
            float x0 = kFar, x1 = -kFar, y0 = kFar, y1 = -kFar;
            bool front = true;
            for (int c = 0; c < 8 && front; ++c) {
                std::array<float, 3> p;
                for (int k = 0; k < 3; ++k)
                    p[k] = (c >> k & 1 ? b.hi[k] : b.lo[k]) + area.at[k] - own[k];
                const auto out = [&](int j) { return p[0] * m[j] + p[1] * m[4 + j] + p[2] * m[8 + j] + m[12 + j]; };
                const float w = out(3);
                front = w > 1.0f;
                if (front) {
                    const float x = 320 + 320 * out(0) / w, y = 260 + 320 * out(1) / w;  // wie 0x8C0758C0
                    x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
                }
            }
            if (front)
                best = std::min(best, std::max({x0 - 640.0f, -x1, y0 - 480.0f, -y1, 0.0f}));
        }
        return best;
    }

    // Leveldaten ab dem Level-Objekt: 64 Abschnitte zu 200 Bytes mit ihrem Quader, dann die Lage in der Welt.
    static Area parse(const std::uint8_t* d, std::size_t size) {
        Area a;
        if (size < 12924 + 32)
            return a;
        for (int k = 0; k < 3; ++k) {
            std::int32_t v;
            std::memcpy(&v, d + 12924 + 20 + 4 * k, 4);
            a.at[k] = static_cast<float>(v);
        }
        for (int s = 0; s < 64; ++s) {
            std::array<std::int16_t, 8> h;
            std::memcpy(h.data(), d + 144 + 200 * s, 16);
            Box b;
            float extent = 0;
            for (int k = 0; k < 3; ++k) {
                b.lo[k] = std::min(h[k], h[4 + k]), b.hi[k] = std::max(h[k], h[4 + k]);
                extent += b.hi[k] - b.lo[k];
            }
            if (extent > 0)
                a.boxes.push_back(b);
        }
        return a;
    }

    // Liegen zwei Bereiche ineinander, blendet das Spiel einen davon mit Absicht aus.
    static bool overlapping(const Area& a, const Area& b) {
        const auto bounds = [](const Area& r) {
            Box o{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}};
            for (const Box& q : r.boxes)
                for (int k = 0; k < 3; ++k)
                    o.lo[k] = std::min(o.lo[k], q.lo[k] + r.at[k]), o.hi[k] = std::max(o.hi[k], q.hi[k] + r.at[k]);
            return o;
        };
        const Box p = bounds(a), q = bounds(b);
        float common = 1, small = 1, other = 1;
        for (int k = 0; k < 3; k += 2) {
            common *= std::max(0.0f, std::min(p.hi[k], q.hi[k]) - std::max(p.lo[k], q.lo[k]));
            small *= p.hi[k] - p.lo[k], other *= q.hi[k] - q.lo[k];
        }
        return common > 0.6f * std::min(small, other);
    }

    // Liegt dort gerade ein Bereich, den der Port nur zum Kopieren geholt hat? Das Spiel soll ihn nicht zeigen.
    bool fetched(dream::Memory& m, std::uint32_t level) const {
        const std::uint32_t at = m.read32(kActive) == kFirst ? kFirst + kSlot : kFirst;
        return back_ && m.read32(slot(m) + 8) != cover_ && level == at + m.read32(at + 32);
    }

    // Fuer das Weiterspielen. Was aus den Dateien der Disc stammt, wird beim Laden wieder daraus gelesen.
    void state(dream::StateIo& io, dream::gdrom::Disc* disc) {
        std::uint32_t here = file_of(here_);
        std::array<std::uint32_t, 2> side{file_of(side_[0]), file_of(side_[1])};
        io(matrix_, here, side, overlap_, gap_, copy_, id_, own_, last_, back_, cover_, bare_, ready_, from_, valid_, seen_);
        for (Figures& f : figures_)
            f.state(io);
        if (io.saving())
            return;
        known_.clear();
        const auto again = [&](std::uint32_t file) { return disc && file != ~0u ? load(*disc, file) : nullptr; };
        here_ = again(here), side_ = {again(side[0]), again(side[1])};
        if (valid_ && !here_)
            valid_ = false;
    }

    float next() const { return gap_[1]; }
    float previous() const { return gap_[0]; }

private:
    friend struct NeighboursTest;  // tests/neighbours_test.cpp
    struct Copy {
        std::uint32_t id = 0, level = 0;  // level 0: unbrauchbar
        std::uint32_t seen = 0;  // neben diesem eigenen Bereich im Bild, als der Platz neu vergeben wurde
        std::uint32_t end = 0;   // so weit ist die Ablage belegt
    };
    static constexpr float kReach = 500.0f;
    static constexpr std::uint32_t kFirst = 0x8C18B9EC;  // die beiden Plaetze liegen hintereinander
    static constexpr std::uint32_t kShow = 0x8C242B0C, kActive = 0x8C151FF0, kOwn = 0x8C151FFC, kState = 1224, kNone = ~0u;
    static constexpr std::uint32_t kEntries = 0x8C15FC00;  // Zeiger: je Bereich 4 Bytes, vorn die Archivkennung

    static std::uint32_t slot(dream::Memory& m) { return m.read32(kActive) == kFirst ? 0x8C23BB9C : 0x8C23B514; }

    static std::uint32_t place(std::uint32_t id) { return id % kCopies; }
    std::uint32_t number(int side) const { return side ? own_ + 1 : own_ - 1; }

    // Kopiert den Platz from. Alles im Level zaehlt ab dem Level-Objekt; anzupassen ist nur, was nach
    // draussen zeigt (neue Labyrinthe, src/new_maze.h) oder als Zeiger in den Platz selbst.
    void keep(dream::mem::DcMemory& memory, std::uint32_t from, std::uint32_t id, std::uint32_t room) {
        const std::uint32_t to = room + kStride * place(id), start = to - dream::mem::DcMemory::kExpansionBase;
        if (memory.expansion.size() < start + kStride)
            return;
        std::uint8_t* d = memory.expansion.data() + start;
        std::memcpy(d, memory.ram() + (from & 0xFFFFFF), kSlot);
        const auto get = [&](std::uint32_t a) { std::uint32_t v; std::memcpy(&v, d + a, 4); return v; };
        const auto put = [&](std::uint32_t a, std::uint32_t v) { std::memcpy(d + a, &v, 4); };
        const std::uint32_t skip = get(32);
        if (skip + 144 + 64 * 200 > kSlot)
            return;
        const std::uint32_t moved = from - to;
        bool whole = true;
        // Hinter den Platz kommt, was das Spiel fuer beide Plaetze an festen Stellen ablegt und beim naechsten
        // Laden ueberschreibt: die Bildausschnitte (8 Gleitkommazahlen) und die Bildfolgen (Anzahl, dann Zeiger).
        std::map<std::uint32_t, std::uint32_t> taken;
        std::uint32_t end = kSlot;
        const auto take = [&](std::uint32_t a, bool series) {
            const std::uint32_t v = get(a), at = v & 0xFFFFFF;
            if (v >> 24 == dream::mem::DcMemory::kExpansionBase >> 24)
                return;  // neues Labyrinth, bleibt stehen
            const auto [it, added] = taken.try_emplace(v);
            if (added) {
                std::uint32_t size = 32;
                if (series && v >> 24 == 0x8C && at + 4 <= 0x1000000)
                    std::memcpy(&size, memory.ram() + at, 4), size = size && size <= 256 ? 4 + 4 * size : kStride;
                if (v >> 24 != 0x8C || at + size > 0x1000000 || end + size > kStride) {
                    whole = false;
                    return;
                }
                std::memcpy(d + end, memory.ram() + at, size);
                it->second = to + end, end += size;
            }
            put(a, it->second);
        };
        const auto outside = [&](std::uint32_t a) { if (const std::uint32_t v = get(a); v >= 0x1000000) put(a, v + moved); };
        outside(skip + 0x20);
        for (std::uint32_t s = 0; s < 64; ++s)
            for (std::uint32_t list = 0; list < 18; ++list) {
                const std::uint32_t head = skip + 144 + 200 * s + 16 + 8 * list, count = get(head), offset = get(head + 4);
                if (!count || count > 4000)
                    continue;
                outside(head + 4);
                if (list % 4 >= 2 && offset < kSlot && skip + offset + 56 * count <= kSlot)
                    for (std::uint32_t k = 0; k < count && whole; ++k) {
                        if (get(skip + offset + 56 * k + 24) & 0x04000000)
                            take(skip + offset + 56 * k + 44, true);
                        if (const std::uint32_t a = skip + offset + 56 * k + 48, v = get(a); v - from < kSlot)
                            put(a, v - moved);
                        else
                            take(a, false);
                    }
            }
        // Liste der Punkte: bei +8 ein Zeiger auf die Lage ihres Schattens, die im selben Platz liegt. Bliebe er
        // stehen, laese die Kopie nach dem naechsten Laden fremde Daten: riesige Schatten ueber dem ganzen Bild.
        if (const std::uint32_t offset = get(skip + 0x54), count = get(skip + 0x58); count <= 4000 && offset < kSlot && skip + offset + 20 * count <= kSlot)
            for (std::uint32_t k = 0; k < count; ++k)
                if (const std::uint32_t a = skip + offset + 20 * k + 8, v = get(a); v - from < kSlot)
                    put(a, v - moved);
        copy_[place(id)] = {id, whole ? to + skip : 0, 0, end};
    }

    // Den Schatten eines Punktes legt das Spiel erst beim ersten Zeichnen an, auf dem Platz des eigenen
    // Bereichs, auch fuer eine Kopie. Bevor dort neu geladen wird, zieht er in die Ablage der Kopie um.
    void rescue(dream::mem::DcMemory& memory, std::uint32_t from) {
        for (Copy& c : copy_) {
            if (!c.level)
                continue;
            const std::uint32_t to = c.level & ~(kStride - 1);
            std::uint8_t* d = memory.expansion.data() + (to - dream::mem::DcMemory::kExpansionBase);
            const auto get = [&](std::uint32_t a) { std::uint32_t v; std::memcpy(&v, d + a, 4); return v; };
            const std::uint32_t skip = c.level - to, offset = get(skip + 0x54), count = get(skip + 0x58);
            if (count > 4000 || offset >= kSlot || skip + offset + 20 * count > kSlot)
                continue;
            for (std::uint32_t k = 0; k < count; ++k) {
                const std::uint32_t a = skip + offset + 20 * k + 8, v = get(a);
                if (v - from >= kSlot)
                    continue;
                std::uint32_t now = 1;  // kein Platz mehr: ohne Schatten, so merkt es sich auch das Spiel
                if (c.end + 20 <= kStride) {
                    std::memcpy(d + c.end, memory.ram() + (v & 0xFFFFFF), 20);
                    now = to + c.end, c.end += 20;
                }
                std::memcpy(d + a, &now, 4);
            }
        }
    }

    // Nach dem Laden rechnet das Spiel jede Flaeche mit Bild um; danach steht bei +48 ein Zeiger.
    static bool converted(dream::Memory& m, std::uint32_t at) {
        const std::uint32_t level = at + m.read32(at + 32);
        for (std::uint32_t s = 0; s < 64; ++s)
            for (std::uint32_t list = 2; list < 16; list += list % 4 == 2 ? 1 : 3) {
                const std::uint32_t head = level + 144 + 200 * s + 16 + 8 * list, count = m.read32(head);
                if (!count || count > 4000)
                    continue;
                const std::uint32_t last = m.read32(level + m.read32(head + 4) + 56 * (count - 1) + 48) >> 24;
                if (last != 0x8C && last != dream::mem::DcMemory::kExpansionBase >> 24)
                    return false;
            }
        return true;
    }

    void measure(dream::Memory& m, dream::gdrom::Disc* disc) {
        const std::uint32_t own = m.read32(kOwn), entries = m.read32(kEntries);
        if (!disc || own >> 24 != 0x8C || entries >> 24 != 0x8C) {
            valid_ = false;
            return;
        }
        if (const std::uint32_t id = m.read32(own + 8); id != id_) {
            if (id >> 16 != id_ >> 16)
                forget(), known_.clear();
            from_ = id == id_ + 1 ? 0 : id + 1 == id_ ? 1 : -1;
            id_ = id, own_ = id & 0xFFFF, valid_ = false;
            if (own_ == 0 || own_ > 60)
                return;
            const std::uint32_t file = m.read16(entries + 4 * (own_ - 1));
            here_ = load(*disc, file);
            for (int side = 0; side < 2; ++side) {
                const std::uint32_t sub = side ? own_ + 1 : own_ - 1;
                const std::uint32_t other = sub ? m.read16(entries + 4 * (sub - 1)) : 0;
                side_[side] = other >> 8 == file >> 8 && other != file ? load(*disc, other) : nullptr;
                overlap_[side] = !here_ || !side_[side] || overlapping(*here_, *side_[side]);
            }
            valid_ = here_ != nullptr;
        }
        for (int side = 0; side < 2 && valid_; ++side)
            gap_[side] = side_[side] ? gap(matrix_, *side_[side], here_->at) : kFar;
    }

    std::uint32_t file_of(const Area* area) const {
        for (const auto& [file, a] : known_)
            if (&a == area)
                return file;
        return ~0u;
    }
    const Area* load(dream::gdrom::Disc& disc, std::uint32_t file) {
        auto [it, added] = known_.try_emplace(file);
        if (added) {
            const auto d = Archive(disc).load(file);
            const std::uint32_t skip = Archive::u32(d, 32);
            if (Archive::u32(d, 0) == 0x10003 && skip && skip < d.size())
                it->second = parse(d.data() + skip, d.size() - skip), it->second.file = d;
        }
        return it->second.boxes.empty() ? nullptr : &it->second;
    }

    Matrix matrix_{};
    std::map<std::uint32_t, Area> known_;
    const Area* here_ = nullptr;
    std::array<const Area*, 2> side_{};     // voriger, naechster
    std::array<bool, 2> overlap_{true, true};
    std::array<float, 2> gap_{kFar, kFar};
    std::array<Copy, kCopies> copy_{};
    std::array<Figures, kCopies> figures_{};  // zu den Kopien, soweit sie auf dem Platz gelebt haben
    std::uint32_t id_ = 0, own_ = 0, last_ = 0, back_ = 0;  // back_: gehoert nach dem Kopieren wieder geladen
    std::uint32_t cover_ = 0;  // Kennung dazu, bis der Bereich wieder ganz auf dem Platz steht
    std::uint32_t bare_ = 0;   // Kopie, der noch die Figuren fehlen
    int ready_ = 0, from_ = -1;  // from_: Seite, von der die Figur kam
    bool valid_ = false, seen_ = false;
};

}  // namespace mspacman
