// Rechenteil von src/neighbours.h: Leveldaten lesen, Abstand zum Bild, ineinander liegende Abschnitte.
//   c++ -std=c++20 -O2 -Isrc -Idreamcomp/engine/runtime/include tests/neighbours_test.cpp -o work/neighbours-test && work/neighbours-test
#include <cstdio>

#include "neighbours.h"

using mspacman::Neighbours;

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
    std::printf("%d Fehler\n", bad);
    return bad != 0;
}
