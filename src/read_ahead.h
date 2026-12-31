// Liegt das Disc-Image auf einem Netzlaufwerk, wartet das Spiel bei jedem Nachladen auf das Netz: gemessen ueber WLAN 20 ms
// im Mittel und bis 290 ms, ein Bild hat 16,7 ms. Darum liest ein eigener Faden die Datei beim Start einmal durch. Danach
// liegt sie im Zwischenspeicher des Systems. Nur unter macOS; anderswo und bei lokalen Dateien geschieht nichts.
#pragma once
#include <string>

#ifdef __APPLE__
#include <fcntl.h>
#include <sys/mount.h>
#include <unistd.h>

#include <cstddef>
#include <thread>
#include <vector>
#endif

namespace mspacman {

inline void read_ahead([[maybe_unused]] const std::string& path) {
#ifdef __APPLE__
    struct statfs fs {};
    if (path.empty() || statfs(path.c_str(), &fs) != 0 || (fs.f_flags & MNT_LOCAL))
        return;
    // Der Faden haelt nichts fest, was beim Beenden fehlen koennte.
    std::thread([path] {
        const int file = open(path.c_str(), O_RDONLY | O_CLOEXEC);
        if (file < 0)
            return;
        std::vector<char> part(std::size_t{1} << 18);
        while (read(file, part.data(), part.size()) > 0) {
        }
        close(file);
    }).detach();
#endif
}

}  // namespace mspacman
