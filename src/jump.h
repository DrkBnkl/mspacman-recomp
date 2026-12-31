// Ms. Pac-Man springt auf Knopfdruck (B) und kommt dabei ueber die Geister hinweg.
// Fuer das Spiel laeuft sie auf ihrem Wegnetz einfach weiter. Nur beim Zeichnen steht sie hoeher, ihre Bewegung ist
// die vom Trampolin (3), und die Beruehrung mit einem Geist faellt aus, solange sie hoch genug ist.
#pragma once

#include <algorithm>
#include <bit>
#include <cstdint>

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
    bool above_ghosts() const { return height() > kSafe; }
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
    static constexpr std::uint32_t kObject = 0x8C140E54;   // Spielfigur: +28 Lage (x, Hoehe nach unten, z), +84 Modell
    static constexpr std::uint32_t kState = 0x8C2404F8;    // ihr Zustand, eine Funktion
    static constexpr std::uint32_t kStanding = 0x8C0CDD40, kWalking = 0x8C0CE4C0;
    static constexpr std::uint32_t kButtons = 0x8C240668, kB = 2;  // gehaltene Knoepfe, 1 = gedrueckt
    static constexpr std::uint32_t kStep = 0x8C23EEDC;     // Dauer eines Bildes, 300 je Sekunde
    static constexpr std::int32_t kDuration = 200, kRest = 45;
    static constexpr float kHeight = 190.0f, kSafe = 60.0f;  // ein Feld ist 148 breit
    static constexpr float kSink = 4.0f;  // je 1/300 s

    std::int32_t time_ = 0, rest_ = 0;
    std::uint32_t ground_ = 0, lifted_ = 0;
    float sinking_ = 0.0f;
    bool held_ = false, raised_ = false;
};

}  // namespace mspacman
