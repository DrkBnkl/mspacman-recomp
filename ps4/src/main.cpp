// Der Start auf der PS4: Protokoll, Ordner und die Kommandozeile, die das Programm sonst vom Spieler bekaeme.
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ps4_kit.h"
#include "ps4_kit_diag.h"

#define DATA PS4_DATA_DIR
PS4_DIAG_DATA_DIR(DATA);

extern "C" int sceSystemServiceHideSplashScreen();
// Ein Treiber mit den Aenderungen mancher Portierungen fragt hier, ob das Programm Speicher zurueckgeben kann. Es haelt keinen in Reserve.
extern "C" int ac_ps4_app_give() { return 0; }
int game_main(int argc, char** argv);  // engine/runtime/boot/boot_main.cpp

namespace {

bool exists(const char* path) {
    const int f = open(path, O_RDONLY);
    if (f >= 0)
        close(f);
    return f >= 0;
}

void open_log() {
    rename(DATA "/log.txt", DATA "/log-vorher.txt");
    const int f = open(DATA "/log.txt", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (f >= 0) {
        dup2(f, 1);
        dup2(f, 2);
        close(f);
    }
    setvbuf(stdout, nullptr, _IOLBF, 4096);
    setvbuf(stderr, nullptr, _IOLBF, 4096);
}

}  // namespace

int main() {
    mkdir(DATA, 0777);
    open_log();
    std::printf("%s %s, PS4, %u MHz\n", PS4_TITLE, PS4_VERSION, ps4_kit_cpu_mhz());
    sceSystemServiceHideSplashScreen();
    ps4_kit_set_min_thread_stack(8u << 20);  // das Spiel laeuft auf einem eigenen Thread, seine Aufrufe auf dessen Stapel

    setenv("HOME", DATA, 1);
    setenv("RECOMPLAUNCHER_DATA", DATA, 1);  // Einstellungen, Tastenbelegung, Speicherkarte, Spielstaende
    setenv("DREAMCOMP_NO_LAUNCHER", "1", 1);

    // Ein Image unter /data geht vor; sonst das im Paket.
    const char* disc = DATA "/disc.chd";
    if (!exists(disc))
        disc = "/app0/disc.chd";
    std::printf("disc: %s%s\n", disc, exists(disc) ? "" : " (fehlt)");

    const char* args[] = {"/app0/eboot.bin", "--window", "--fullscreen", "--config", "/app0/" PS4_PORT ".toml", "--disc", disc, nullptr};
    const int code = game_main(static_cast<int>(sizeof args / sizeof *args) - 1, const_cast<char**>(args));
    std::printf("Ende, Code %d\n", code);
    std::fflush(nullptr);
    ps4_kit_exit(code);
}
