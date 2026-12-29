// src/neighbours.h: Leveldaten lesen, Abstand zum Bild, ineinander liegende Abschnitte, Kopie eines Platzes.
// src/figures.h: Figuren eines alten Nachbarn.
//   c++ -std=c++20 -O2 -Isrc -Idreamcomp/engine/runtime/include tests/neighbours_test.cpp dreamcomp/engine/runtime/src/mem/dc_memory.cpp -o work/neighbours-test && work/neighbours-test
#include <cstdio>
#include <memory>

#include "neighbours.h"

using mspacman::Figures;
using mspacman::Neighbours;
using dream::mem::DcMemory;

struct mspacman::NeighboursTest {
    static constexpr std::uint32_t kFrom = Neighbours::kFirst + Neighbours::kSlot, kSkip = 0x168, kLevel = kFrom + kSkip;
    static constexpr std::uint32_t kPoints = 0x29474, kShadow = 0x34474, kSurface = 0x4000;

    // Ein Platz mit einer Flaeche und zwei Punkten; der erste hat einen Schatten, der zweite keinen Zeiger.
    template <class Check>
    static void run(Check check) {
        auto memory = std::make_unique<DcMemory>();
        memory->expansion.resize(Neighbours::kRoom);
        const auto put = [&](std::uint32_t a, std::uint32_t v) { std::memcpy(memory->ram() + (a & 0xFFFFFF), &v, 4); };
        const std::uint32_t window = 0x8CD3DEE0;
        put(kFrom + 32, kSkip);
        put(kLevel + 0x54, kPoints), put(kLevel + 0x58, 2);
        put(kLevel + kPoints + 8, kLevel + kShadow), put(kLevel + kShadow, 0x1234);
        put(kLevel + 144 + 16 + 8 * 2, 1), put(kLevel + 144 + 16 + 8 * 2 + 4, kSurface);
        put(kLevel + kSurface + 48, window), put(window, 0x5678);

        Neighbours n;
        const std::uint32_t id = 0xb0006;
        n.keep(*memory, kFrom, id, DcMemory::kExpansionBase);
        std::memset(memory->ram() + (kFrom & 0xFFFFFF), 0x41, Neighbours::kSlot);  // der naechste Bereich wird geladen
        put(window, 0);
        const auto get = [&](std::uint32_t a) {
            std::uint32_t v = 0;
            if (a - DcMemory::kExpansionBase < Neighbours::kRoom) std::memcpy(&v, memory->expansion.data() + (a - DcMemory::kExpansionBase), 4);
            return v;
        };
        const std::uint32_t copy = n.copy_[Neighbours::place(id)].level;
        check(copy != 0, "Kopie brauchbar");
        check(get(get(copy + kPoints + 8)) == 0x1234, "Schatten der Punkte liegen in der Kopie");
        check(get(copy + kPoints + 20 + 8) == 0, "Punkt ohne Schatten bleibt ohne");
        check(get(get(copy + kSurface + 48)) == 0x5678, "Bildausschnitt liegt in der Kopie");

        // Ein Schatten, den das Spiel fuer die Kopie auf dem eigenen Platz anlegte, zieht vor dem Laden dort um.
        const std::uint32_t mine = Neighbours::kFirst + 0x50000, pointer = copy + kPoints + 20 + 8 - DcMemory::kExpansionBase;
        put(mine, 0x4321);
        std::memcpy(memory->expansion.data() + pointer, &mine, 4);
        n.rescue(*memory, Neighbours::kFirst);
        put(mine, 0);
        check(get(get(copy + kPoints + 20 + 8)) == 0x4321, "Schatten zieht in die Ablage der Kopie um");

        // Abschnitt 6 ist neben 7 zu sehen, beide liegen ineinander. Das Spiel laedt 8 auf den Platz von 6.
        dream::Memory& m = *memory;
        const std::uint32_t own = 0x8C23B514, other = 0x8C23BB9C, area = 0xb0000;
        const Neighbours::Area here{{0, 0, 0}, {}}, side{{100, 0, 0}, {}};
        put(Neighbours::kActive, Neighbours::kFirst), put(Neighbours::kOwn, own), put(Neighbours::kShow, ~0u);
        put(own + 8, area | 7), put(other + 8, area | 6), put(other + Neighbours::kState, 0);
        put(kFrom + 32, kSkip);
        n.id_ = area | 7, n.own_ = 7, n.valid_ = true, n.here_ = &here, n.side_ = {&side, &side};
        n.overlap_ = {true, false}, n.gap_ = {0, 200}, n.ready_ = 5, n.copy_ = {};
        int alive = 0;  // mit Figuren
        const auto drawn = [&] { int count = alive = 0; n.draw(m, [&](std::uint32_t, const auto&, const Figures* f) { ++count, alive += f != nullptr; }); return count; };
        put(0x8C000000 + Figures::kPieces, 0x8CD59C40), put(0x8C000000 + Figures::kPieces + 4, 0x8CD39C20);
        check(drawn() == 0, "steht selbst auf dem Platz, keine Kopie noetig");
        check(!n.loading(*memory, m, 0xb, 8, DcMemory::kExpansionBase, true), "das Spiel darf laden");
        put(other + 8, area | 8), put(other + Neighbours::kState, 0x7FFF);
        check(drawn() == 1 && alive == 1, "bleibt samt Figuren zu sehen, obwohl ineinander");
        n.gap_[0] = 100, drawn(), n.gap_[0] = 0;
        check(drawn() == 0, "aus dem Bild gelaufen, kommt nicht wieder");
        // Nach einem Sprung liegt 10 auf dem Platz; 6 und 10 teilen sich eine Ablage.
        n.copy_[Neighbours::place(area | 6)] = {area | 6, copy, 0};
        put(other + 8, area | 10), put(other + Neighbours::kState, 0);
        n.loading(*memory, m, 0xb, 8, DcMemory::kExpansionBase, true);
        check(n.copy_[Neighbours::place(area | 6)].id == (area | 6), "ferner Bereich verdraengt keinen von nebenan");

        // Einen Bereich aus seinen Leveldaten bauen: ein Bild, ein Punkt.
        std::vector<std::uint8_t> level(kSkip + 0x8000);
        const auto set = [&](std::uint32_t a, std::uint32_t v) { std::memcpy(level.data() + kSkip + a, &v, 4); };
        std::memcpy(level.data() + 32, &kSkip, 4);
        set(0x44, 1), set(0x48, 0x4000), set(0x54, 0x5000), set(0x58, 2), set(0x5000 + 16, 2), set(0x5000 + 12, 0x2FFFFFF);
        set(0x5014 + 4, 0x1000000), set(0x5014 + 12, 0x80), set(0x5014 + 16, 2);  // der zweite haengt an einem Objekt
        set(0x30, 0x6000), set(0x6080, 9);
        put(0x8C156C84 + 32 + 4, 0x7D);
        std::uint32_t picture = 0x8CBEB790;
        std::vector<std::uint32_t> calls;
        const auto game = [&](std::uint32_t at, std::uint32_t r4) -> std::uint32_t {
            calls.push_back(at);
            if (at == 0x8C0B6100) put(m.read32(0x8C23C248) + 0x4000 + 8, picture);
            if (at == 0x8C0ED920) put(r4 + 8, m.read32(0x8C23BB9C + 1664)), put(m.read32(r4 + 8), 0x77);
            return 0;
        };
        n.copy_ = {}, put(Neighbours::kActive, Neighbours::kFirst);
        check(n.build(*memory, m, area | 8, level, DcMemory::kExpansionBase, game), "Bereich gebaut");
        const std::uint32_t built = n.copy_[Neighbours::place(area | 8)].level;
        check(built && get(get(built + 0x5000 + 8)) == 0x77 && get(built + 0x5000 + 4) >> 16 == 0x7D, "Punkt mit Hoehe und Schatten");
        check(get(built + 0x5014 + 4) >> 16 == 0x7D, "Punkt an einem Objekt der Art 9 ist zu sehen");
        check(calls.size() == 6, "Aufrufe des Spiels");
        set(0x6080, 7), put(Neighbours::kActive, Neighbours::kFirst), n.copy_ = {};
        check(n.build(*memory, m, area | 8, level, DcMemory::kExpansionBase, game) && get(built + 0x5000 + 4) >> 16 == 0x7D, "Art 7, aber ein freier Punkt: zu sehen");
        set(0x5000 + 12, 0x80), put(Neighbours::kActive, Neighbours::kFirst), n.copy_ = {};
        check(n.build(*memory, m, area | 8, level, DcMemory::kExpansionBase, game) && get(built + 0x5000 + 4) >> 16 == 0 &&
              get(built + 0x5014 + 4) >> 16 == 0, "alle an Objekten, eines der Art 7: verborgen");
        put(Neighbours::kActive, Neighbours::kFirst), picture = 0, n.copy_ = {};
        check(!n.build(*memory, m, area | 8, level, DcMemory::kExpansionBase, game), "fehlendes Bild: alter Weg");
        level.resize(Neighbours::kSlot), picture = 0x8CBEB790, put(Neighbours::kActive, Neighbours::kFirst);
        check(!n.build(*memory, m, area | 8, level, DcMemory::kExpansionBase, game), "passt nicht auf den Platz: alter Weg");

        // Dasselbe mit Figuren: Der alte Nachbar geht, die Modelle des eigenen Bereichs werden neu angemeldet.
        level.resize(kSkip + 0x8000), calls.clear();
        put(Neighbours::kActive, Neighbours::kFirst), put(Neighbours::kOwn, own), put(0x8C151FEC, Neighbours::kFirst);
        n.settle(*memory, m, area | 8, level, game);
        check(calls == std::vector<std::uint32_t>{0x8C077060, 0x8C075EA0, 0x8C075F00, 0x8C076260, 0x8C0B6560, 0x8C0B6CC0}, "Reihenfolge beim Aufstellen");
        check(n.figures_[Neighbours::place(area | 8)].id() == (area | 8) && m.read32(kFrom + 32) == kSkip, "aufgestellt");
        n.forget();
        check(n.figures_[Neighbours::place(area | 8)].id() == 0, "Neustart vergisst auch die Figuren");
        figures(*memory, check);
    }

    // Objekt 5 gehoert zum alten Nachbarn, 6 zum eigenen Bereich.
    template <class Check>
    static void figures(DcMemory& memory, Check check) {
        dream::Memory& m = memory;
        constexpr std::uint32_t objects = 0x8C140DD4, id = 0xb0006, piece = 0x8CD59C40;
        const auto object = [](std::uint32_t k) { return objects + 128 * k; };
        m.write16(object(3) + 6, 5), m.write16(object(5) + 6, 6), m.write16(object(6) + 6, 3);
        m.write16(object(5) + 58, 0), m.write16(object(6) + 58, 0), m.write16(object(5) + 2, 0);
        m.write32(object(5) + 96, id), m.write32(object(6) + 96, id + 1);
        m.write32(object(5) + 8, 0x8C0D4340), m.write32(object(5) + 28, 100), m.write32(piece, 7);
        // Auftragsliste: ein Objekt loeschen (faellig), eines spaeter, und ein Skript, das ruhen muss.
        m.write32(0x8C23EEDC, 4);
        const auto order = [&](std::uint32_t k, std::uint32_t kind, std::uint32_t what, std::uint32_t left) {
            const std::uint32_t e = 0x8C241CF8 + 36 * k;
            m.write32(e, object(7 + k)), m.write32(e + 8, kind), m.write32(e + 16, what), m.write32(e + 28, left);
        };
        order(0, ~0u, 0x8C0E2E20, 1), order(1, ~0u, 0x8C0E2E20, 6), order(2, ~0u, 0x8C0B6F80, 1), order(3, 0, 0x8C0E2E20, 1);
        Figures f;
        f.keep(memory.ram(), id);
        // Das Spiel laedt den naechsten: andere Figur, andere Ausschnitte, Kamera weitergezogen.
        m.write32(object(5) + 96, id + 2), m.write32(object(5) + 28, 1), m.write32(piece, 8);
        m.write32(object(0) + 28, std::bit_cast<std::uint32_t>(50.0f));
        const std::vector<std::uint8_t> before(memory.ram(), memory.ram() + 0x1000000);
        const auto same = [&] { return std::memcmp(before.data(), memory.ram(), before.size()) == 0; };
        int moved = 0, drawn = 0;
        std::vector<std::uint32_t> orders;
        std::uint32_t at = 0;
        float camera = 0;
        const auto game = [&](std::uint32_t what, std::uint32_t r4, std::uint32_t, std::uint32_t) -> std::uint32_t {
            if (what == 0x8C0E2E20 || what == 0x8C0B6F80) orders.push_back(r4);
            if (what == 0x8C0D4340) ++moved, m.write32(r4 + 28, m.read32(r4 + 28) + 1);
            if (what == 0x8C0766C0) ++drawn, at = m.read32(object(5) + 28), camera = std::bit_cast<float>(m.read32(object(0) + 28));
            if (what == 0x8C0766C0 && m.read32(piece) != 7) at = 0;
            return 0;
        };
        f.draw(memory.ram(), m, {20, 0, 0}, true, game);
        check(moved == 1 && drawn == 1 && at == 101 && camera == 30, "alte Figur bewegt sich, Kamera von jetzt");
        check(same(), "Speicher des Spiels unveraendert");
        f.draw(memory.ram(), m, {20, 0, 0}, false, game);
        check(moved == 1 && drawn == 2 && at == 101, "in der Pause steht sie, bleibt aber zu sehen");
        f.draw(memory.ram(), m, {20, 0, 0}, true, game);
        check(at == 102, "und laeuft von dort weiter");
        check(orders == std::vector<std::uint32_t>{object(7), object(8)}, "Loeschen zur rechten Zeit und nur einmal, Skripte ruhen");
        f.draw(memory.ram(), m, {}, true, [](std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) -> std::uint32_t { throw 1; });
        check(f.id() == 0 && same(), "Abbruch: vergessen, Speicher unveraendert");
        // Ein Auftrag loescht das erste Objekt der Liste: Es darf sich danach nicht mehr bewegen.
        m.write32(object(5) + 96, id), moved = 0;
        const std::uint32_t due = m.read32(0x8C241CF8 + 28);
        order(0, ~0u, 0x8C0E2E20, 1);
        f.keep(memory.ram(), id);
        f.draw(memory.ram(), m, {}, true, [&](std::uint32_t what, std::uint32_t r4, std::uint32_t r5, std::uint32_t r6) {
            if (what == 0x8C0E2E20 && r4 == object(7)) m.write16(object(3) + 6, 6);
            return game(what, r4, r5, r6);
        });
        check(moved == 0, "geloeschtes Objekt bewegt sich nicht mehr");
        m.write32(0x8C241CF8 + 28, due);
        m.write32(object(5) + 96, id), moved = 0;
        f.keep(memory.ram(), id, true);
        f.draw(memory.ram(), m, {}, false, game), f.draw(memory.ram(), m, {}, true, game);
        check(moved == 1, "eben aufgestellt: ein Schritt vor dem ersten Zeichnen, dann warten sie");
        m.write32(0x8C000000 + Figures::kPieces, 0);
        f.keep(memory.ram(), id);
        check(f.id() == 0, "ohne Bildausschnitte keine Figuren");
    }
};

int main() {
    int bad = 0;
    const auto check = [&](bool ok, const char* what) { if (!ok) ++bad, std::printf("FEHLER: %s\n", what); };

    std::vector<std::uint8_t> d(12924 + 32);
    const std::int32_t at[3] = {1000, -20, 300};
    std::memcpy(d.data() + 12924 + 20, at, 12);
    const std::int16_t box[8] = {50, 0, -10, 0, -50, 5, 10, 0};  // Ecken vertauscht
    std::memcpy(d.data() + 144 + 200 * 3, box, 16);
    const auto area = Neighbours::parse(d.data(), d.size());
    check(area.boxes.size() == 1 && area.at[0] == 1000 && area.at[1] == -20, "Leveldaten");
    check(area.boxes.size() == 1 && area.boxes[0].lo[0] == -50 && area.boxes[0].hi[0] == 50, "Ecken sortiert");
    check(Neighbours::parse(d.data(), 100).boxes.empty(), "zu kurze Daten");

    // Kamera 1000 vor dem Ursprung, Blick entlang z: Bildpunkt = 320 + 320 x / (z + 1000)
    const Neighbours::Matrix view{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 1000, 1000};
    const auto flat = [](float x) { return Neighbours::Area{{x, 0, 0}, {{{-10, -10, 0}, {10, 10, 0}}}}; };
    check(Neighbours::gap(view, flat(0), {}) == 0, "in der Bildmitte");
    const float out = Neighbours::gap(view, flat(2010), {});
    check(out > 319 && out < 321, "320 Bildpunkte rechts vom Rand");
    check(Neighbours::gap(view, flat(2010), {2010, 0, 0}) == 0, "Lage zaehlt ab dem eigenen Bereich");
    check(Neighbours::gap(view, {{0, 0, -5000}, flat(0).boxes}, {}) == Neighbours::kFar, "hinter der Kamera");

    const Neighbours::Area a{{0, 0, 0}, {{{0, 0, 0}, {100, 10, 100}}}}, b{{90, 0, 0}, a.boxes}, c{{10, 500, 10}, a.boxes};
    check(!Neighbours::overlapping(a, b), "nebeneinander");
    check(Neighbours::overlapping(a, c), "uebereinander");
    mspacman::NeighboursTest::run(check);
    std::printf("%d Fehler\n", bad);
    return bad != 0;
}
