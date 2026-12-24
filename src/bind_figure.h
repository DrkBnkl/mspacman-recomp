// Wie 0x8C076060: Texturnummer und Groesse ins Material eines Modells. Das Spiel macht das nur beim Laden
// eines Levels und nur fuer das Modell, das dann in der Figurentabelle steht. Wer es spaeter tauscht, muss
// es nachholen, sonst zeigt die Figur fremde Bilder oder gar nichts.
#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>

namespace mspacman {

// Name im Texturverzeichnis -> Nummer
template <class Memory>
std::map<std::string, std::uint32_t> texture_names(Memory& m) {
    std::map<std::string, std::uint32_t> names;
    const std::uint32_t directory = m.read32(0x8C23ECFC);  // Zeiger: +4 Anzahl, ab +16 je 24 Bytes
    if (directory >> 24 != 0x8C)
        return names;
    for (std::uint32_t i = 0; i < std::min(m.read32(directory + 4), 576u); ++i) {
        std::string name;
        for (std::uint32_t k = 0; k < 12; ++k) {
            const char c = static_cast<char>(m.read8(directory + 16 + 24 * i + k));
            if (!c)
                break;
            name += c;
        }
        names.emplace(name, i);
    }
    return names;
}

// entry: Tabelleneintrag, darin das Modell und dahinter die Bewegungen. shared: Mehrere Figuren teilen sich
// eine Bewegung, dann gelten nur die Bildnamen im Modell selbst.
template <class Memory>
void bind_figure(Memory& m, const std::map<std::string, std::uint32_t>& names, std::uint32_t entry, std::uint32_t moves, bool shared) {
    const auto there = [](std::uint32_t p) { return p >> 24 == 0x8C || p >> 24 == 0x94; };
    const std::uint32_t model = m.read32(entry), directory = m.read32(0x8C23ECFC);
    if (!there(model) || m.read32(model) != 3)
        return;
    const std::uint32_t materials = model + m.read32(model + 0x60);
    // list: Bildnamen zu 16 Byte
    const auto bind = [&](std::uint32_t list, std::uint32_t count) {
        for (std::uint32_t i = 0; i < count && i < 16; ++i) {
            std::string name;
            for (std::uint32_t k = 0; k < 12; ++k) {
                const char c = static_cast<char>(m.read8(list + 16 * i + k));
                if (!c)
                    break;
                name += c;
            }
            const auto it = names.find(name);
            if (it == names.end())
                continue;
            const std::uint32_t from = directory + 16 + 24 * it->second;
            m.write16(materials + 12 * i + 2, static_cast<std::uint16_t>(it->second));
            m.write16(materials + 12 * i + 4, m.read16(from + 18));
            m.write16(materials + 12 * i + 6, m.read16(from + 20));
        }
    };
    // Die Namen im Modell gelten einmal (0x8C0761A0), danach steht dort -1.
    if (const std::uint32_t list = m.read32(model + 0x5C); list != 0xFFFFFFFF) {
        m.write32(model + 0x5C, 0xFFFFFFFF);
        bind(model + list, m.read32(model + 16));
    }
    for (std::uint32_t slot = 0; slot < moves; ++slot) {
        const std::uint32_t move = m.read32(entry + 4 + 4 * slot);
        if (!there(move))
            continue;
        if (!shared)
            bind(move + m.read32(move + 28), m.read32(move + 16));
        // Bilder der Bewegung: Versaetze werden Adressen (0x8C076140).
        for (std::uint32_t i = 0; i < std::min(m.read32(move + 12), 1000u); ++i)
            for (const std::uint32_t at = move + m.read32(move + 24) + 44 * i; const std::uint32_t o : {4u, 8u})
                if (const std::uint32_t pose = m.read32(at + o); !(pose >> 31))
                    m.write32(at + o, move + pose);
    }
}

}  // namespace mspacman
