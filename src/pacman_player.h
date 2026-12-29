// Pac-Man statt Ms. Pac-Man im Abenteuer. Die Disc enthaelt ihn als Mehrspielerfigur: Modell PM mit
// zwei Bewegungen und drei Texturen (docs/FINDINGS.md, "Pac-Man as the player character"). Im Level kommt sein
// Modell an die Stelle von Ms. Pac-Mans (MC), das immer im Speicher liegt und mehr Platz hat, und seine
// Bilder ersetzen im Bildspeicher drei ihrer Texturen. Alles wird zur Laufzeit von der Disc gelesen.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

#include "bind_figure.h"
#include "dream/runtime/state.h"
#include "dream/runtime/gdrom/disc.h"
#include "dream/runtime/memory.h"

namespace mspacman {

// DATA0.BLT, das Archiv des Spiels. Kennung: Gruppe << 8 | Eintrag.
class Archive {
public:
    explicit Archive(dream::gdrom::Disc& disc) : disc_(disc) { find("DATA0.BLT"); }

    std::vector<std::uint8_t> load(std::uint32_t id) {
        const auto group = bytes(16 + 16 * (id >> 8), 16);
        if (group.empty())
            return {};
        const auto entry = bytes(u32(group, 8) + 16 * (id & 255), 16);
        if (entry.empty() || u32(entry, 4) > 0x100000)
            return {};
        const std::uint32_t size = u32(entry, 4), at = u32(entry, 8);
        if (at >= size_)
            return {};
        if (entry[0] & 8)
            return bytes(at, size);
        return unpack(bytes(at, std::min(size + size / 8 + 64, size_ - at)), size);
    }

    static std::uint32_t u32(const std::vector<std::uint8_t>& d, std::size_t at) {
        std::uint32_t v = 0;
        if (at + 4 <= d.size())
            std::memcpy(&v, d.data() + at, 4);
        return v;
    }

private:
    void find(std::string_view name) {
        const auto* track = disc_.hd_track();
        std::uint8_t s[2048];
        if (!track || !disc_.read_user(track->lba + 16, s))
            return;
        std::uint32_t lba, length;
        std::memcpy(&lba, s + 158, 4);
        std::memcpy(&length, s + 166, 4);
        for (std::uint32_t done = 0; done < length && disc_.read_user(lba + done / 2048, s); done += 2048)
            for (std::uint32_t p = 0; p + 33 < 2048 && s[p]; p += s[p]) {
                if (s[p + 32] < name.size() || p + 33 + name.size() > 2048 ||
                    std::memcmp(s + p + 33, name.data(), name.size()))
                    continue;
                std::memcpy(&lba_, s + p + 2, 4);
                std::memcpy(&size_, s + p + 10, 4);
                return;
            }
    }

    std::vector<std::uint8_t> bytes(std::uint32_t at, std::uint32_t count) {
        if (at > size_ || count > size_ - at)
            return {};
        std::vector<std::uint8_t> out(count);
        std::uint8_t s[2048];
        for (std::uint32_t done = 0; done < count;) {
            const std::uint32_t skip = (at + done) % 2048, part = std::min(count - done, 2048 - skip);
            if (!disc_.read_user(lba_ + (at + done) / 2048, s))
                return {};
            std::memcpy(out.data() + done, s + skip, part);
            done += part;
        }
        return out;
    }

    static std::vector<std::uint8_t> unpack(const std::vector<std::uint8_t>& in, std::uint32_t size) {
        std::vector<std::uint8_t> out;
        out.reserve(size);
        std::uint32_t length = 0, back = 0, more = 0;
        for (std::size_t p = 0; out.size() < size;) {
            if (p >= in.size())
                return {};
            const std::uint32_t c = in[p++];
            if (c < 0x80) {  // Rueckgriff
                length = (length << 3) + (c >> 4 & 7) + more + 2;
                back = (back << 4) + (c & 15) + 1;
                if (back > out.size() || length > size)
                    return {};
                for (const std::size_t from = out.size() - back, n = out.size(); out.size() < n + length;)
                    out.push_back(out[from + (out.size() - n)]);
                length = back = more = 0;
            } else if (c < 0x90) {  // unveraenderte Bytes
                length = (length << 4) + (c & 15) + 1;
                if (length > in.size() - p)
                    return {};
                out.insert(out.end(), in.begin() + p, in.begin() + p + length);
                p += length;
                length = more = 0;
            } else if (c < 0xA0) {
                back = c >> 2 & 3, length = c & 3, ++more;
            } else if (c < 0xC0) {
                length = (length << 5) + (c & 31), ++more;
            } else {
                back = (back << 6) + (c & 63), ++more;
            }
        }
        out.resize(size);
        return out;
    }

    dream::gdrom::Disc& disc_;
    std::uint32_t lba_ = 0, size_ = 0;
};

class PacManPlayer {
public:
    // Vor dem Laden der Texturen eines Levels (0x8C067040): Geladen wird immer Ms. Pac-Man.
    void level(dream::Memory& m) {
        ready_ = false;
        restore(m);
    }
    void level_done() { ready_ = true; }
    // Fuer das Weiterspielen. Was von der Disc kommt (parts_, images_), wird bei Bedarf wieder gelesen.
    void state(dream::StateIo& io) { io(ready_, home_, hers_, moves_, her_images_[0], her_images_[1], her_images_[2]); }

    // Je Bild im Level: tauscht Modell und Bilder, sobald die Einstellung nicht mehr passt.
    void change(dream::Memory& m, dream::gdrom::Disc* disc, bool wanted) {
        if (!ready_ || wanted == (home_ != 0))
            return;
        ready_ = false;  // Geht es jetzt nicht, dann erst wieder nach dem naechsten Laden.
        const std::uint32_t directory = m.read32(kDirectory);
        // Im Mehrspieler gibt es beide Figuren nebeneinander, dort bleibt jede sie selbst.
        if (!in_ram(directory) || find(m, directory, kHis[0]) >= 0)
            return;
        std::array<std::uint32_t, 3> to;
        for (std::size_t i = 0; i < 3; ++i) {
            const int at = find(m, directory, kHers[i]);
            const std::uint32_t surface = kSurfaces + 32 * static_cast<std::uint32_t>(std::max(at, 0));
            if (at < 0 || m.read32(surface + 12) != 64 || m.read32(surface + 16) != 64 || m.read32(surface + 20) != kImage)
                return;
            to[i] = 0xA4000000 + (m.read32(surface + 28) & 0x7FFFFF);
        }
        if (wanted) {
            if (!disc || !load(*disc))
                return;
            for (std::size_t i = 0; i < 3; ++i) {
                her_images_[i].resize(kImage / 2);
                for (std::uint32_t k = 0; k < kImage / 2; ++k) her_images_[i][k] = m.read16(to[i] + 2 * k);
            }
            if (!apply(m))
                return;
        } else {
            restore(m);
        }
        for (std::size_t i = 0; i < 3; ++i)
            for (std::uint32_t k = 0; k < kImage / 2; ++k) m.write16(to[i] + 2 * k, wanted ? images_[i][k] : her_images_[i][k]);
        bind_figure(m, texture_names(m), kModel, 12, false);
        ready_ = true;
    }

private:
    static constexpr std::uint32_t kDirectory = 0x8C23ECFC;  // Zeiger: +4 Anzahl, ab +16 je 24 Bytes
    static constexpr std::uint32_t kSurfaces = 0x8C175B94;
    static constexpr std::uint32_t kModel = 0x8C17B074;  // MC: Grundmodell, dann 12 Bewegungen
    static constexpr std::uint32_t kMove1 = 0x2000, kMove2 = 0x3200, kRoom = 0x4220;
    static constexpr std::array<std::string_view, 3> kHers = {"MSP_BW", "MSPEYEA", "MSP_SML"};
    static constexpr std::array<std::string_view, 3> kHis = {"PM_BRW", "PM_EYE", "PM_MTH"};
    static constexpr std::array<std::uint32_t, 3> kImages = {0x4CC3, 0x4CC4, 0x4CC5};  // kHis im Archiv

    static constexpr std::uint32_t kImage = 0x2000;  // 64 x 64 zu 16 Bit

    static bool in_ram(std::uint32_t p) { return p >> 24 == 0x8C; }
    static int find(dream::Memory& m, std::uint32_t directory, std::string_view name) {
        const std::uint32_t count = m.read32(directory + 4);
        for (std::uint32_t i = 0; i < count && i < 576; ++i) {
            std::uint32_t k = 0;
            const std::uint32_t entry = directory + 16 + 24 * i;
            while (k < name.size() && m.read8(entry + k) == static_cast<std::uint8_t>(name[k])) ++k;
            if (k == name.size() && m.read8(entry + k) == 0)
                return static_cast<int>(i);
        }
        return -1;
    }

    // Einmal von der Disc: Modell und Bewegungen (umbenannt auf ihre Texturen) und die drei Bilder.
    bool load(dream::gdrom::Disc& disc) {
        if (tried_)
            return !parts_[0].empty();
        tried_ = true;
        Archive archive(disc);
        const auto pack = archive.load(0x4B01);  // Figuren einer Mehrspielerkarte
        std::array<std::vector<std::uint8_t>, 3> parts;
        for (std::uint32_t i = 0; i < Archive::u32(pack, 4) && i < 64; ++i) {
            const std::uint32_t at = 8 + 32 * i, number = Archive::u32(pack, at + 4);
            const std::uint32_t from = Archive::u32(pack, at + 24), size = Archive::u32(pack, at + 28);
            if (Archive::u32(pack, at) == 0x4D50 && number < 3 && from < pack.size() && size <= pack.size() - from)
                parts[number].assign(pack.begin() + from, pack.begin() + from + size);
        }
        if (parts[0].empty() || parts[0].size() > kMove1 || parts[1].empty() || parts[1].size() > kMove2 - kMove1 ||
            parts[2].empty() || parts[2].size() > kRoom - 32 - kMove2)
            return false;
        for (std::size_t i = 0; i < 3; ++i) {
            for (auto& part : parts) rename(part, kHis[i], kHers[i]);
            // 64 x 64 wie ihre, kleinere vergroessert: verschraenkt liegen die vier Punkte eines Feldes hintereinander.
            const auto image = archive.load(kImages[i]);
            const std::uint32_t side = Archive::u32(image, 12) & 0xFFFF;
            if ((side != 16 && side != 32 && side != 64) || image.size() != 16 + 2 * side * side)
                return false;
            const std::uint32_t each = 64 * 64 / (side * side);
            images_[i].resize(kImage / 2);
            for (std::uint32_t k = 0; k < kImage / 2; ++k)
                images_[i][k] = static_cast<std::uint16_t>(image[16 + 2 * (k / each)] | image[17 + 2 * (k / each)] << 8);
        }
        parts_ = std::move(parts);
        return true;
    }

    static void rename(std::vector<std::uint8_t>& part, std::string_view from, std::string_view to) {
        for (std::size_t p = 0; p + 16 <= part.size(); p += 4)
            if (!std::memcmp(part.data() + p, from.data(), from.size()) && !part[p + from.size()]) {
                std::memset(part.data() + p, 0, 12);
                std::memcpy(part.data() + p, to.data(), to.size());
            }
    }

    bool apply(dream::Memory& m) {
        if (!home_) {
            const std::uint32_t home = m.read32(kModel);
            if (!in_ram(home))
                return false;
            home_ = home;
            hers_.resize(kRoom);
            for (std::uint32_t i = 0; i < kRoom; ++i) hers_[i] = m.read8(home_ + i);
            for (std::uint32_t i = 0; i < 12; ++i) moves_[i] = m.read32(kModel + 4 + 4 * i);
        }
        put(m, home_, parts_[0]);
        put(m, home_ + kMove1, parts_[1]);
        put(m, home_ + kMove2, parts_[2]);
        // Ihre zwoelf Bewegungen auf seine zwei: 2 ist Laufen, alles andere wird Stehen.
        for (std::uint32_t i = 0; i < 12; ++i)
            if (in_ram(moves_[i]))
                m.write32(kModel + 4 + 4 * i, home_ + (i == 1 ? kMove1 : kMove2));
        return true;
    }

    bool restore(dream::Memory& m) {
        if (!home_)
            return false;
        put(m, home_, hers_);
        for (std::uint32_t i = 0; i < 12; ++i) m.write32(kModel + 4 + 4 * i, moves_[i]);
        home_ = 0;
        return true;
    }

    static void put(dream::Memory& m, std::uint32_t to, const std::vector<std::uint8_t>& from) {
        for (std::size_t i = 0; i < from.size(); ++i) m.write8(to + static_cast<std::uint32_t>(i), from[i]);
    }

    bool tried_ = false, ready_ = false;
    std::uint32_t home_ = 0;           // Ms. Pac-Mans Modell, solange er an seiner Stelle steht
    std::vector<std::uint8_t> hers_;   // das Original dazu
    std::array<std::uint32_t, 12> moves_{};
    std::array<std::vector<std::uint8_t>, 3> parts_;
    std::array<std::vector<std::uint16_t>, 3> images_, her_images_;
};

}  // namespace mspacman
