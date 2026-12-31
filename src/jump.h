// Ms. Pac-Man springt auf Knopfdruck (B) und kommt dabei ueber Geister, Lava, Felsen und Tiere hinweg.
// Fuer das Spiel laeuft sie auf ihrem Wegnetz einfach weiter. Nur beim Zeichnen steht sie hoeher, ihre Bewegung ist
// die vom Trampolin (3), und Beruehrungen mit dem, was am Boden ist, fallen aus, solange sie hoch genug ist.
#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iterator>

#include "dream/runtime/memory.h"

namespace mspacman {

class Jump {
public:
    // Einmal je Bild, bevor das Spiel seine Figuren bewegt. allowed: laufendes Level fuer eine Person, keine Demo.
    void step(dream::Memory& m, bool allowed) {
        lower(m);  // falls das Zeichnen nicht zu Ende kam
        const bool held = (m.read32(kButtons) & kB) != 0, pressed = held && !held_;
        held_ = held;
        const auto ticks = static_cast<std::int32_t>(m.read32(kStep));
        // Jeder andere Zustand als Stehen und Laufen (Trampolin, Treffer, Sturz, Szene) beendet den Sprung. Was an Hoehe
        // noch da war, sinkt nur im Bild ab, statt auf einen Schlag zu fehlen.
        sinking_ = std::max(0.0f, sinking_ - kSink * static_cast<float>(ticks > 0 && ticks <= 60 ? ticks : 60));
        const std::uint32_t state = m.read32(kState);
        if (!allowed || (state != kStanding && state != kWalking) || ticks <= 0 || ticks > 60) {
            sinking_ = allowed ? std::max(sinking_, height()) : 0.0f;
            time_ = rest_ = 0;
            if (!allowed)
                crossed_ = 0;
            return;
        }
        if (time_ > 0) {
            time_ += ticks;
            if (time_ >= kDuration)
                time_ = 0, rest_ = kRest;
        } else if (rest_ > 0) {
            rest_ -= ticks;
        } else if (pressed) {
            time_ = ticks;
            sinking_ = 0.0f;
        }
    }
    bool flying() const { return time_ > 0; }
    bool high() const { return height() > kSafe; }
    // from: Ruecksprungadresse der Stelle, die der Figur gerade schaden will. Was am Boden liegt, rollt oder laeuft,
    // laesst sich ueberspringen. Alles andere trifft auch in der Luft: Explosionen, Blitze von oben (0x8C09B214),
    // Giftkisten, der Endgegner und jede Stelle, die beim Durchsuchen aller Level nicht zu sehen war.
    bool clears(dream::Memory& m, std::uint32_t from) {
        static constexpr std::uint32_t kLow[] = {
            0x8C07D05C, 0x8C07CD12,  // rollende Felsen
            0x8C0CA3E4,              // herabfallende Brocken beim Yeti
            0x8C09A9FE,              // Funken, die am Boden laufen
            0x8C0D7F14,              // Feuerwerk am Boden
            0x8C0A9100,              // Schleim aus den grossen Haenden
            0x8C079600, 0x8C079FEA,  // Drache und sein Feuer
            0x8C07BEB2,              // Feuerstrahl der Loewenstatue
            0x8C0784AC, 0x8C078BAA,  // Waechter in der Pyramide
            0x8C080DE6, 0x8C081488,  // gruene Raupe
            0x8C081C26, 0x8C082288,  // chinesischer Drache
            0x8C098CEA,              // Wasserspeier
            0x8C0A29CA,              // Wesen im Schloss
            0x8C0C5068, 0x8C0C57F8,  // Hoehlenmensch mit Fackel
            0x8C0D4D04,              // Werfer mit dem Fass
            0x8C0DA492, 0x8C0DA85A,  // Raubkatze an der Kette
            0x8C0F826A,              // Spinne
        };
        // Lava: Das Spiel prueft in jedem Bild ihr Wegfeld; darin zu landen toetet also weiter. Ein Wegfeld gilt aber von
        // seiner Mitte bis zur Mitte des naechsten. Wer dahinter auf festem Boden landet, haette noch das Lavafeld.
        // Zu Fuss kommt niemand so weit.
        const std::uint32_t field = m.read32(kField);
        if (from == kLava) {
            const bool over = height() > kSole;
            if (over)
                crossed_ = field;
            return over || (field && field == crossed_ && beside(m, field));
        }
        return high() && std::ranges::find(kLow, from) != std::end(kLow);
    }
    float height() const {
        const float t = static_cast<float>(time_) / kDuration;
        return time_ > 0 ? 4.0f * kHeight * t * (1.0f - t) : 0.0f;
    }

    // Rund um das Zeichnen der Figuren.
    void raise(dream::Memory& m) {
        const float up = std::max(height(), sinking_);
        if (up <= 0.0f || raised_)
            return;
        ground_ = m.read32(kObject + 32);
        lifted_ = std::bit_cast<std::uint32_t>(std::bit_cast<float>(ground_) - up);
        m.write32(kObject + 32, lifted_);
        raised_ = true;
    }
    void lower(dream::Memory& m) {
        if (raised_ && m.read32(kObject + 32) == lifted_)
            m.write32(kObject + 32, ground_);
        raised_ = false;
    }

    // Bewegung, die das Spiel fuer das Modell part anfordert: in der Luft immer die vom Trampolin.
    std::uint32_t move(dream::Memory& m, std::uint32_t part, std::uint32_t wanted) const {
        return flying() && part == m.read32(kObject + 84) ? 3 : wanted;
    }
    void reset() { *this = {}; }

private:
    // Die Figur steht ausserhalb der Flaeche des Feldes: x, Hoehe, z als 16 Bit.
    static bool beside(dream::Memory& m, std::uint32_t field) {
        const auto away = [&](std::uint32_t at, std::uint32_t axis) {
            return std::abs(std::bit_cast<float>(m.read32(kObject + at)) -
                            static_cast<float>(static_cast<std::int16_t>(m.read16(field + axis))));
        };
        return std::max(away(28, 0), away(36, 4)) > kHalf;
    }
    static constexpr std::uint32_t kObject = 0x8C140E54;   // Spielfigur: +28 Lage (x, Hoehe nach unten, z), +84 Modell
    static constexpr std::uint32_t kState = 0x8C2404F8;    // ihr Zustand, eine Funktion
    static constexpr std::uint32_t kStanding = 0x8C0CDD40, kWalking = 0x8C0CE4C0;
    static constexpr std::uint32_t kField = 0x8C240578;    // ihr Wegfeld
    static constexpr std::uint32_t kLava = 0x8C0B3F98;
    static constexpr std::uint32_t kButtons = 0x8C240668, kB = 2;  // gehaltene Knoepfe, 1 = gedrueckt
    static constexpr std::uint32_t kStep = 0x8C23EEDC;     // Dauer eines Bildes, 300 je Sekunde
    static constexpr std::int32_t kDuration = 200, kRest = 45;
    static constexpr float kHeight = 190.0f, kSafe = 60.0f, kSole = 15.0f, kHalf = 74.0f;  // ein Feld ist 148 breit
    static constexpr float kSink = 4.0f;  // je 1/300 s

    std::int32_t time_ = 0, rest_ = 0;
    std::uint32_t ground_ = 0, lifted_ = 0, crossed_ = 0;
    float sinking_ = 0.0f;
    bool held_ = false, raised_ = false;
};

}  // namespace mspacman
