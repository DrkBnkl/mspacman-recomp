// Figuren und bewegliche Teile eines Bereichs, den das Spiel gerade aufgegeben hat. Das Spiel kann neben dem
// eigenen nur einen Bereich am Leben halten (docs/FINDINGS.md, "Neighboring areas"). Darum hebt der Port den
// Arbeitsbereich des Spiels auf, wie er vor dem Laden war, und legt ihn je Bild kurz wieder an seine Stelle:
// Die Routinen des Spiels bewegen und zeichnen den alten Nachbarn darin selbst. Danach ist alles wie vorher.
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include "dream/runtime/mem/dc_memory.h"
#include "dream/runtime/state.h"

namespace mspacman {

class Figures {
public:
    // Darin liegt alles Veraenderliche einer Welt: Objekte, Animationen, die beiden Plaetze und ihr Zustand.
    // Davor stehen Programm und Tabellen, dahinter Texturen, Klaenge und die Ausgabe an die Grafik.
    static constexpr std::uint32_t kFrom = 0x140000, kTo = 0x260000;
    // Dazu die Bildausschnitte der Flaechen beider Plaetze. Sie liegen weiter hinten, hier stehen ihre Adressen,
    // und das naechste Laden ueberschreibt sie.
    static constexpr std::uint32_t kPieces = 0x17AE80, kPiecesSize = 0x20000;

    // Der Bereich id steht lebendig auf dem Platz neben dem eigenen. fresh: Der Port hat ihn eben erst
    // aufgestellt. Dann bleiben die Figuren auf ihrem Anfang stehen, denn dort beginnen sie beim echten Laden.
    void keep(const std::uint8_t* ram, std::uint32_t id, bool fresh = false) {
        state_.assign(ram + kFrom, ram + kTo), fresh_ = fresh, placed_ = false;
        for (std::uint32_t k = 0; k < 2; ++k) {
            std::memcpy(&pieces_[k], ram + kPieces + 4 * k, 4);
            pieces_[k] &= 0xFFFFFF;
            if (pieces_[k] < kTo || pieces_[k] + kPiecesSize > 0x1000000) {
                forget();
                return;
            }
            state_.insert(state_.end(), ram + pieces_[k], ram + pieces_[k] + kPiecesSize);
        }
        id_ = id;
    }
    void forget() { id_ = 0; }
    void state(dream::StateIo& io) {
        if (io.saving() && !id_)
            state_.clear();  // gilt nicht mehr, soll den Spielstand nicht aufblaehen
        io(state_, pieces_, id_, fresh_, placed_);
    }
    std::uint32_t id() const { return id_; }

    // Zeichnet den Bereich mit allem, was darin lebt. away: Lage gegenueber dem eigenen; move: Das Spiel hat
    // seine Figuren seit dem letzten Mal bewegt. call(Adresse, r4, r5, r6) ruft das Spiel. Wirft call, ist der
    // Bereich vergessen und der Speicher wieder der des Spiels.
    template <class Call>
    void draw(std::uint8_t* ram, dream::Memory& m, const std::array<float, 3>& away, bool move, Call&& call) {
        swap(ram);  // jetzt steht in state_, was gerade im Spiel gilt
        try {
            // Kamera, Spielfigur und Bilduhr sind die von jetzt. Die Verkettung der Objekte (+0 bis +7) bleibt.
            const auto now = [&](std::uint32_t at, std::uint32_t size) {
                std::memcpy(ram + (at & 0xFFFFFF), state_.data() + (at & 0xFFFFFF) - kFrom, size);
            };
            for (std::uint32_t k = 0; k < 3; ++k)
                now(kObjects + kSize * k + 8, kSize - 8);
            now(0x8C18B39C, 0x194), now(0x8C240448, 0x200);                    // Kamera, Werte der Spielfigur
            now(0x8C152644, 20), now(0x8C15FC14, 4), now(kStep, 4);            // Bilduhr, Dauer eines Bildes
            now(0x8C156700, 8);                                                // pulsierende Farbe
            // Ab hier wie 0x8C0767A0 und 0x8C0B5900, nur mit dem alten Nachbarn.
            for (std::uint32_t object : {0u, 1u})
                for (std::uint32_t k = 0; k < 3; ++k) {
                    const std::uint32_t at = kObjects + kSize * object + 28 + 4 * k;
                    m.write32(at, std::bit_cast<std::uint32_t>(std::bit_cast<float>(m.read32(at)) - away[k]));
                }
            m.write32(kObjects + kSize + 96, id_);
            call(0x8C0B6560, 0, 0, 0);  // der Nachbar gilt als eigener Bereich
            // Eben aufgestellte brauchen vor dem ersten Zeichnen genau einen Schritt, sonst fehlt ihnen ihre Haltung.
            move = fresh_ ? !std::exchange(placed_, true) : move;
            if (move)
                errands(m, call);
            std::uint32_t object = m.read16(kObjects + 3 * kSize + 6);  // erst jetzt: Auch das erste kann eben geloescht sein.
            for (std::uint32_t count = 0; move && object != 3 && object < 1000 && count < 1000; ++count) {
                const std::uint32_t at = kObjects + kSize * object;
                if (m.read32(at + 96) == id_ && !(m.read16(at + 58) & 0x1000)) {
                    call(m.read32(at + 8), at, 0, 0);
                    if (const std::uint32_t part = m.read16(at + 2))
                        call(0x8C076620, part, 0, 0);
                }
                object = m.read16(at + 6);
            }
            call(0x8C07F7C0, 0, 0, 0);  // Kamera
            call(0x8C0B4620, 1, 0, 0);  // Flaechen und Punkte
            call(0x8C0766C0, 3, 0, 0);  // Figuren
        } catch (...) {
            forget();
        }
        swap(ram);
    }

private:
    // Objekte loeschen sich ueber die Auftragsliste des Spiels, sonst fuellten zum Beispiel Geschosse den Vorrat.
    // Das Spiel arbeitet sie mit 0x8C0E27A0 ab. Dort stehen auch Skripte, die Bereiche laden: Die ruhen hier.
    template <class Call>
    static void errands(dream::Memory& m, Call& call) {
        const auto step = static_cast<std::int32_t>(m.read32(kStep));
        for (std::uint32_t k = 0; k < 99; ++k) {
            const std::uint32_t at = 0x8C241CF8 + 36 * k, what = m.read32(at + 16);
            const auto left = static_cast<std::int32_t>(m.read32(at + 28));
            if (left <= 0 || m.read32(at + 8) != ~0u || (what != kDelete && what != kWake))
                continue;
            m.write32(at + 28, static_cast<std::uint32_t>(left - step));
            if (left <= step)
                call(what, m.read32(at), 0, 0);
        }
    }

    void swap(std::uint8_t* ram) {
        std::uint8_t* s = state_.data();
        s = std::swap_ranges(ram + kFrom, ram + kTo, s);
        for (const std::uint32_t at : pieces_)
            s = std::swap_ranges(ram + at, ram + at + kPiecesSize, s);
    }

    static constexpr std::uint32_t kStep = 0x8C23EEDC, kDelete = 0x8C0E2E20, kWake = 0x8C076D60;
    static constexpr std::uint32_t kObjects = 0x8C140DD4, kSize = 128;  // 0 Kamera, 1 Spielfigur, 3 Kopf der Liste
    std::vector<std::uint8_t> state_;
    std::array<std::uint32_t, 2> pieces_{};
    std::uint32_t id_ = 0;
    bool fresh_ = false, placed_ = false;
};

}  // namespace mspacman
