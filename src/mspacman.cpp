// Ms. Pac-Man Maze Madness (USA, T1404N): was dieser Port dreamcomp ueber das Spiel mitteilt.
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstdlib>
#include <iterator>
#include <utility>

#include "dreamcomp/hook.h"
#include "dreamcomp/port.h"
#include "dreamcomp/settings.h"
#include "dream/runtime/sh4/abi.h"
#include "dream/runtime/state.h"
#include "dream/runtime/system.h"
#include "aside.h"
#include "glow.h"
#include "signs.h"
#include "new_maze.h"
#include "neighbours.h"
#include "jump.h"
#include "pacman_player.h"
#include "random_levels.h"
#include "read_ahead.h"
#include "snow.h"

namespace {

// Breitbild: Verhaeltnis 4:3 zum Bildformat. 1 heisst unveraendert.
float g_squeeze = 1.0f;
std::uint32_t g_matrix = 0;
float g_subject = 0.0f;     // Entfernung der Figur von der Kamera; darauf stellt der Miniatur-Look scharf
bool g_level_view = false;  // gerade wird die Kamera fuer den eigenen Bereich eingerichtet

// Bei 4:3 genau 1: Die Division allein ergab 0,9999998, und das Spiel rechnete nicht mehr bitgleich.
void set_aspect(dream::System&, float aspect) { g_squeeze = aspect < 4.0f / 3.0f + 0.01f ? 1.0f : (4.0f / 3.0f) / aspect; }

mspacman::GlowCamera g_glow_camera;  // aus der Kameramatrix des Levels

// Soundeffekte: siehe die Hooks am Ende der Datei. Aus heisst: wie auf der Disc.
bool g_fix_effects = true;

constexpr dreamcomp::PortInfo::Cheat kCheats[] = {
    {"play_pacman", "Play as Pac-Man",
     "Pac-Man himself runs through the adventure instead of Ms. Pac-Man. Films, voices and pictures in "
     "the menus still show her.<br/><br/>Takes effect at once.", 0, true},
    {"assist_damage", "Half damage",
     "A help: hits cost only half as much energy. Falls and other instant losses stay as they are."},
    {"assist_recover", "Energy recovers",
     "A help: lost energy comes back slowly while you play, one point about every second and a half."},
    {"jump", "Jump (B)",
     "Experimental: press B to jump over ghosts, animals, rolling rocks and lava tiles. Explosions still hurt, and in the air she cannot eat ghosts. One player only."},
    {"cheat_energy", "Endless energy",
     "A cheat: hits no longer cost energy. Your score still counts and is saved as usual."},
    {"cheat_lives", "Endless lives",
     "A cheat: losing a life no longer costs one. The number of lives is part of the saved game."},
    {"all_levels", "All levels open",
     "A cheat: on the screen with the planets and in the tab Save, every level can be chosen at once, without "
     "finishing the ones before it or collecting stars. What you play still counts for its own level."},
    {"random_levels", "Random levels",
     "Rebuilds the mazes of the adventure: dots lie elsewhere and some paths are closed, but every dot "
     "can still be reached. Each number is a different set of mazes; the same number always gives the "
     "same ones.<br/><br/>Takes effect when a level is loaded the next time.", 12},
    {"new_mazes", "New mazes",
     "Experimental: where a world is built from plain blocks, its main maze is replaced by a completely "
     "new one of the same size. Every dot can be reached. Other sections stay as they are, or follow "
     "Random levels.<br/><br/>Takes effect when a level is loaded the next time.", 12},
};

// Speicherstellen in docs/FINDINGS.md.
constexpr std::uint32_t kDemo = 0x8C156C04;       // ungleich 0: Selbstlauf-Demo
constexpr std::uint32_t kPlayer = 0x8C156770;     // Zeiger; Energie bei +376 (16 Bit)
constexpr std::uint32_t kGame = 0x8C23EEE8;       // Zeiger; volle Energie bei +22 (16 Bit)
constexpr std::uint32_t kEnergyBar = 0x8C23B134;  // angezeigte Energie
constexpr std::uint32_t kTicks = 0x8C152648;      // Uhr, 300 je Sekunde; laeuft auch in der Pause
constexpr std::uint32_t kTask = 0x8C15265C;       // laufende Hauptaufgabe
constexpr std::uint32_t kLevelTask = 0x8C0B5B20;  // das Level; Pausenmenue und Optionen sind andere

bool in_ram(std::uint32_t pointer) { return pointer >> 24 == 0x8C; }

std::int32_t full_energy(dream::Memory& m) {
    const std::uint32_t game = m.read32(kGame);
    return in_ram(game) ? static_cast<std::int16_t>(m.read16(game + 22)) : 0;
}

// Was sich der Port von einem Bild zum naechsten merkt, ausser g_neighbours und g_pacman. Steht im gesicherten
// Zustand (keep_state): Neues gehoert hier hinein, nicht in eine static-Variable.
struct Kept {
    std::uint32_t recovered = 0;               // Uhr, als zuletzt Energie zurueckkam
    std::uint32_t lives = 0;
    unsigned away = 0;                         // Bilder, seit die Figur nicht mehr im Level ist
    std::array<std::uint32_t, 16> owner{};     // Plaetze der neuen Labyrinthe
    std::uint32_t turn = 0;
    bool moved = false;                        // Das Spiel hat seine Figuren seit dem letzten Zeichnen bewegt.
    bool entering = false, busy = false, inside = false;  // draw_level
    std::uint32_t own = 0, copy = 0;
    std::array<std::uint32_t, 3> view{}, shifted{};
} g_kept;

// Langsam zurueckkehrende Energie, nur im laufenden Level (nicht in der Pause).
void recover_energy(dream::Memory& m, bool playing, bool on) {
    constexpr std::uint32_t kEvery = 450;
    std::uint32_t& last = g_kept.recovered;
    const std::uint32_t now = m.read32(kTicks), player = m.read32(kPlayer);
    const std::int32_t full = full_energy(m);
    const std::int32_t energy = in_ram(player) ? static_cast<std::int16_t>(m.read16(player + 376)) : 0;
    if (!on || !playing || m.read32(kTask) != kLevelTask || m.read32(kDemo) || energy <= 0 || energy >= full || now < last) {
        last = now;
        return;
    }
    if (now - last < kEvery)
        return;
    last = now;
    m.write16(player + 376, static_cast<std::uint16_t>(energy + 1));
    m.write32(kEnergyBar, static_cast<std::uint32_t>(energy + 1));
}

bool g_half_damage = false, g_no_damage = false;
bool g_all_levels = false;  // alle Level im Auswahlbildschirm offen
constexpr std::uint32_t kLevels = 0x8C156940;  // Tabelle der Auswahl, 28 Byte je Level; +16 noetige Sterne
constexpr std::uint32_t kLastLevel = 21;       // danach kommen nur noch Abspann und Mehrspieler
int g_random = 0;  // Zufallslevel: 0 aus, sonst der Startwert
int g_new = 0;     // neue Labyrinthe, ebenso
dream::mem::DcMemory* g_memory = nullptr;

// Platz fuer die Geometrie eines neuen Labyrinths, ausserhalb des Speichers der Konsole. Jeder
// Bereich hat seinen Teil, denn src/neighbours.h zeichnet auch schon ersetzte. 0: kein Platz.
constexpr std::uint32_t kMazeRoom = 0x40000;
constexpr std::uint32_t kCopyRoom = 16 * kMazeRoom;  // dahinter: src/neighbours.h
mspacman::Neighbours g_neighbours;
bool expansion() {
    if (g_memory && g_memory->expansion.empty())
        g_memory->expansion.resize(kCopyRoom + mspacman::Neighbours::kRoom);
    return g_memory != nullptr;
}
std::uint32_t maze_room(dream::Memory& m, std::uint32_t at) {
    const std::uint32_t level = m.read32(at > 0x8C1E3214 ? 0x8C23BBA4 : 0x8C23B51C);  // Kennung des Bereichs auf diesem Platz
    auto& owner = g_kept.owner;
    std::uint32_t& turn = g_kept.turn;
    if (!expansion())
        return 0;
    auto it = std::find(owner.begin(), owner.end(), level);
    if (it == owner.end())
        it = owner.begin() + static_cast<std::ptrdiff_t>(turn++ % owner.size()), *it = level;
    return dream::mem::DcMemory::kExpansionBase + kMazeRoom * static_cast<std::uint32_t>(it - owner.begin());
}

mspacman::PacManPlayer g_pacman;
mspacman::Jump g_jump;  // nicht im gesicherten Zustand: Nach dem Laden steht die Figur wieder.
bool g_can_jump = false;
bool g_play_pacman = false;
dream::gdrom::Disc* g_disc = nullptr;

void watch_level(dream::Memory& m);

// Bei den Leben wird nur ein Verlust zurueckgenommen, damit ein anderer Spielstand oder ein neues
// Spiel seine eigenen Werte behaelt. Einzige Ausnahme: Ohne Reserve waere der naechste Tod das
// Spielende, darum wird aus 0 Leben 1.
void on_vblank(dream::System& sys, dreamcomp::Settings& settings) {
    g_fix_effects = dreamcomp::soft_effects();
    std::uint32_t& lives = g_kept.lives;
    unsigned& away = g_kept.away;
    auto& m = sys.memory;
    // Nur im Level zeigt der Bereichskopf der Figur in den Speicher.
    const bool playing = (m.read32(0x8C240574) >> 24) == 0x8C;
    if (!playing)
        g_subject = 0.0f;
    const std::uint32_t lives_now = m.read32(0x8C23ED08);
    g_no_damage = settings.get_bool("cheat_energy", false);
    g_all_levels = settings.get_bool("all_levels", false);
    // Das letzte Hauptlevel verlangt statt Sternen vier Edelsteine (-1); das steht nur in dieser Tabelle.
    if (const std::uint32_t at = kLevels + 17 * 28 + 16, now = m.read32(at); now == (g_all_levels ? ~0u : 0x0A11u))
        m.write32(at, g_all_levels ? 0x0A11u : ~0u);
    g_random = settings.get_int("random_levels", 0);
    g_new = settings.get_int("new_mazes", 0);
    g_memory = &sys.memory;
    g_play_pacman = settings.get_bool("play_pacman", false);
    g_disc = sys.disc;
    if (static bool started = false; !started && g_disc) {
        started = true;
        mspacman::read_ahead(g_disc->path());
    }
    if (playing)
        g_pacman.change(m, g_disc, g_play_pacman);
    g_can_jump = settings.get_bool("jump", false);
    g_half_damage = settings.get_bool("assist_damage", false);
    recover_energy(m, playing, settings.get_bool("assist_recover", false));
    // Das Leben wird erst abgezogen, wenn die Figur nach dem Tod aus dem Level genommen ist.
    away = playing ? 0 : away + 1;
    if (settings.get_bool("cheat_lives", false) && away < 300) {
        if (lives && lives_now == lives - 1)
            m.write32(0x8C23ED08, lives);
        else if (playing && lives_now == 0)
            m.write32(0x8C23ED08, 1);
    }
    lives = m.read32(0x8C23ED08);
    watch_level(m);
}

// Level neu beginnen oder waehlen (Menue, Reiter Save). Beides geht den Weg des Spiels: "Exit Stage" des Pausenmenues
// fuehrt zur Weltkugel, und die startet das Level, das im Spielstand als laufendes steht (+20).
constexpr std::uint32_t kPauseTask = 0x8C0B4940, kGlobeTask = 0x8C0D0A40;
constexpr std::uint32_t kPlayers = 0x8C23EEE0;   // 16 Bit
constexpr std::uint32_t kLeave = 0x8C15F09C;     // ungleich 0: Das laufende Level endet
constexpr std::uint32_t kTimeTrial = 0x8C240648;  // 16 Bit
constexpr std::uint32_t kEnding = 0x00470001;    // Abspann; "Exit Stage" fuehrt dort zum Titel
// Das Ziel eines Sprungs, solange das alte Level abgebaut wird: im Kopf der Disc, den nach dem Start niemand mehr liest.
// Im Speicher des Spiels, damit auch ein Stand aus diesem Augenblick dort ankommt.
constexpr std::uint32_t kTravelMark = 0x8C0082FC, kTravelMagic = 0x54560000;
constexpr unsigned kPatience = 1800;             // Bilder, die auf das Ende einer Szene gewartet wird
struct Travel {
    std::atomic<int> to{-1};     // gewuenschtes Level, -1: keins
    std::atomic<int> now{-1};    // laufendes Level, wenn eine Wahl gerade geht
    std::array<std::atomic<std::uint32_t>, 24> record{};  // drei Sterne und "geschafft" je Level
    std::atomic<std::uint32_t> open{0};  // ein Bit je Level: wie weit der Spieler gekommen ist
    std::atomic<int> shown{0};   // siehe PortInfo::level_shown
    std::atomic<bool> tour{false};  // nur fuer die Levelbilder: shown wird gefuehrt, Filme vor den Leveln fallen aus
    unsigned waited = 0;
    bool again = false;          // dasselbe Level: ohne die Filme davor
} g_travel;

// Nummern der Tabelle kLevels, Namen wie auf der Weltkugel. Die letzten ein bis zwei je Welt sind Bonusrunden.
constexpr dreamcomp::PortInfo::Level kLevelList[] = {
    {2, "World 1", "Cleopactra"},
    {3, "World 1", "Mummy Dearest"},
    {4, "World 1", "Temple of Dots"},
    {18, "World 1", "Sand Witch"},
    {5, "World 2", "Crystal Caves"},
    {7, "World 2", "Pacfooticus Stompicus"},
    {8, "World 2", "Freezer Burn"},
    {6, "World 2", "Slip Sliding Away"},
    {19, "World 2", "Boulder Over"},
    {9, "World 3", "Pac Ping Harbor"},
    {10, "World 3", "Year of the Pac"},
    {12, "World 3", "Pac Crackle Pop"},
    {11, "World 3", "Pier Pressure"},
    {20, "World 3", "Out to Launch"},
    {13, "World 4", "Haunted Halloween"},
    {15, "World 4", "Creature Feature"},
    {16, "World 4", "Watch Your Pac"},
    {14, "World 4", "Shock Therapy"},
    {21, "World 4", "Bats a Wrap"},
    {17, "Finale", "Gobblin", 800},
    {22, "Finale", "Mesmerelda", 800},
};

// Ein Spiel fuer eine Person, weder Demo noch Abspann.
bool can_travel(dream::Memory& m) {
    const std::uint32_t area = m.read32(0x8C151FFC);
    return m.read16(kPlayers) == 1 && !m.read32(kDemo) && in_ram(m.read32(kGame)) && !(in_ram(area) && m.read32(area + 8) == kEnding);
}
// Die Regel der Weltkugel (0x8C0D0A40): Sie blaettert vom ersten Level an der Reihe nach weiter, ueber eines hinweg nur,
// wenn es geschafft ist oder hoechstens 19 Sterne verlangt, also eine Bonusrunde ist. Starten laesst sich ein Level mit
// genug Sternen; das vorletzte (-1) mit allen vier Edelsteinen.
std::uint32_t open_levels(dream::Memory& m, std::uint32_t game, int now) {
    const auto done = [&](std::uint32_t id) { return m.read8(game + 24 + 16 * id + 3) != 0; };
    int stars = 0, gems = 0;
    for (std::uint32_t i = 0; i < 27 * 3; ++i)
        stars += m.read8(game + 24 + 16 * (i / 3) + i % 3) != 0;
    for (std::uint32_t i = 0; i < 4; ++i)
        gems += static_cast<std::int8_t>(m.read8(game + 460 + i)) > 0;
    std::uint32_t open = now >= 0 && now < 32 ? 1u << now : 0;
    bool shown = true;
    for (std::uint32_t id = 2; id <= 22; ++id) {
        // Nicht aus der Tabelle: Der Cheat aendert dort die -1.
        const int needed = id == 17 ? -1 : static_cast<int>(m.read32(kLevels + 28 * id + 16));
        if (done(id) || (shown && (needed < 0 ? gems > 3 : stars >= needed)))
            open |= 1u << id;
        shown = shown && (done(id) || (needed > 0 && needed < 20));
    }
    return open;
}
void watch_level(dream::Memory& m) {
    if (const std::uint32_t mark = m.read32(kTravelMark); (mark & 0xFFFF0000) == kTravelMagic && g_travel.to < 0)
        g_travel.to = static_cast<int>(mark & 0xFF);
    const std::uint32_t task = m.read32(kTask);
    int now = -1;
    if ((task == kLevelTask || task == kPauseTask || task == kGlobeTask) && can_travel(m)) {
        const std::uint32_t game = m.read32(kGame);
        now = m.read8(game + 20);
        for (std::uint32_t i = 0; i < g_travel.record.size(); ++i)
            g_travel.record[i] = m.read32(game + 24 + 16 * i);
        g_travel.open = open_levels(m, game, now);
    }
    g_travel.now = now;
}
std::string level_note(int id) {
    const std::uint32_t record = g_travel.record[static_cast<std::size_t>(id)];
    int stars = 0;
    for (int i = 0; i < 3; ++i)
        stars += (record >> (8 * i) & 0xFF) != 0;
    return !(record >> 24) ? std::string() : stars ? std::to_string(stars) + (stars == 1 ? " star" : " stars") : std::string("Done");
}
int level_shown() {
    g_travel.tour = true;
    return g_travel.to < 0 ? g_travel.shown.load() : 0;
}
void go_to_level(int id) {
    g_travel.shown = 0;
    g_travel.to = id;
}

void keep_state(dream::System& sys, dream::StateIo& io) {
    io.section("mspacman");
    io(g_kept, g_matrix, g_subject, g_level_view);
    // Einstellungen: gelten bis zum naechsten on_vblank, das die jetzigen setzt.
    io(g_squeeze, g_fix_effects, g_half_damage, g_no_damage, g_all_levels, g_random, g_new, g_play_pacman);
    if (!io.saving()) {
        g_jump.reset();
        g_travel.to = -1;
        g_travel.again = false;
        g_memory = &sys.memory;
        g_disc = sys.disc;
    }
    g_pacman.state(io);
    g_neighbours.state(io, sys.disc);
}

const dreamcomp::PortInfo kInfo = [] {
    dreamcomp::PortInfo p;
    p.id = "mspacman";
    p.title = "Ms. Pac-Man Maze Madness";
    p.players = 4;
    p.widescreen = &set_aspect;
    // Gemessen (docs/FINDINGS.md): Anzeigen liegen bei 1/w >= 0,9, die 3D-Welt unter 0,004.
    p.hud.enabled = true;
    p.hud.polygons = true;
    p.hud.overlay_z = 0.5f;
    p.hud.min_shared = ~0u;          // gleiche Tiefe allein macht hier noch keine Anzeige
    p.hud.backdrop_cover = 1000.0f;  // Dialogfelder liegen auf der Ebene der Abdunklung
    p.hud.group_gap = 24.0f;         // Schrift besteht aus einzelnen Dreiecken
    p.hud.fit_pictures = true;
    p.hud.tiled_fades = true;        // Blenden bestehen aus vier Kacheln 320x240
    p.look.enabled = true;           // Kamera schaut ueberall gleich steil: Vorgaben passen
    p.look.subject = [] { return g_subject; };
    p.look.flat_text = true;         // Die Schrift der Menues steht als Dreiecke in der 3D-Szene
    p.music_folder = "music";
    p.music_name = "Soft";
    p.effects_stream = 2048;  // der Effektstrom; Videos nutzen einen mit 8192
    p.cheats = kCheats;
    p.cheat_count = std::size(kCheats);
    p.levels = kLevelList;
    p.level_count = std::size(kLevelList);
    p.level_now = [] { return g_travel.now.load(); };
    p.level_note = &level_note;
    p.go_to_level = &go_to_level;
    p.level_shown = &level_shown;
    p.level_open = [](int id) { return (g_travel.open >> id & 1) != 0; };
    p.open_levels = "all_levels";
    p.on_vblank = &on_vblank;
    p.on_frame = [](dream::render::Frame& frame) {
        if (dreamcomp::original_picture())
            return;
        mspacman::upright_glows(frame, g_glow_camera);
        mspacman::lift_signs(frame);
        mspacman::square_flakes(frame, g_squeeze);
    };
    p.rest_lo = 0x8C03B81A;  // wartet auf das naechste Bild, siehe wait_frame
    p.rest_hi = 0x8C03B840;
    p.state = &keep_state;
    return p;
}();
dreamcomp::RegisterPort g_register(kInfo);

}  // namespace

// 0x8C075580 rechnet die Perspektive in eine Kameramatrix (r4) ein. Jede 3D-Darstellung geht
// hindurch, und die Sichtpruefungen vergleichen danach mit 0..640. Wird die X-Zeile gestaucht,
// sieht das Spiel also seitlich mehr und zeichnet es auch; das breitere Renderziel entzerrt es.
DC_HOOK_ENTRY(perspective) {
    g_matrix = c.r[4];
    const std::uint32_t area = m.read32(0x8C151FF0);
    g_level_view = c.pr == 0x8C06C980 && in_ram(area) && m.read32(0x8C23C248) == area + m.read32(area + 32);
    return false;
}
DC_HOOK_EXIT(perspective) {
    for (std::uint32_t row = 0; g_squeeze != 1.0f && row < 4; ++row) {
        const std::uint32_t at = g_matrix + 16 * row;
        dreamcomp::write_f32(m, at, dreamcomp::read_f32(m, at) * g_squeeze);
    }
    if (!g_level_view)
        return;
    g_level_view = false;
    mspacman::Neighbours::Matrix view;
    for (std::uint32_t i = 0; i < 16; ++i)
        view[i] = dreamcomp::read_f32(m, g_matrix + 4 * i);
    g_neighbours.camera(view);
    // Waagerecht von der Kamera weg: die Richtung in der Ebene, die auf dem Bild nicht zur Seite geht.
    g_glow_camera = {view[5], view[7], view[8] * view[1] - view[0] * view[9], view[8] * view[3] - view[0] * view[11]};
    // Das Feld, auf dem die Figur steht: x, Hoehe, z als 16 Bit. Ausserhalb des Bildes gilt es nicht.
    g_subject = 0.0f;
    if (const std::uint32_t field = m.read32(0x8C240578); in_ram(field)) {
        std::array<float, 4> at{};
        for (std::uint32_t k = 0; k < 4; ++k) {
            at[k] = view[12 + k];
            for (std::uint32_t i = 0; i < 3; ++i)
                at[k] += static_cast<std::int16_t>(m.read16(field + 2 * i)) * view[4 * i + k];
        }
        if (at[3] > 0.0f && std::abs(at[0]) < 0.46f * at[3] && std::abs(at[1]) < 0.36f * at[3])
            g_subject = at[3];
    }
}

// Der Bereich nebenan: src/neighbours.h. Die Levelschleife laesst in jedem Bild weiterladen (0x8C065B40);
// ist etwas Neues zu laden, tritt der Bereichslader des Spiels an die Stelle dieses Aufrufs. Er endet
// selbst mit demselben Aufruf.
bool build_area(dream::sh4::Ctx& c, dream::Memory& m, std::uint32_t id, const std::vector<std::uint8_t>& file, bool figures) {
    if (g_random > 0 || g_new > 0 || !expansion())  // Diese Level baut area_setup erst beim echten Laden um.
        return false;
    // Das Spiel rechnet in seinem eigenen Speicher. Danach ist alles wieder wie vorher; auch keine Zeit vergeht.
    static std::vector<std::uint8_t> before;
    constexpr std::size_t kRam = 0x1000000;
    before.assign(g_memory->ram(), g_memory->ram() + kRam);
    bool done = false;
    try {
        mspacman::Aside call(c, *g_memory);
        if (figures)
            g_neighbours.settle(*g_memory, m, id, file, call), done = true;
        else
            done = g_neighbours.build(*g_memory, m, id, file, dream::mem::DcMemory::kExpansionBase + kCopyRoom, call);
    } catch (...) {  // Dann eben auf dem alten Weg.
    }
    std::memcpy(g_memory->ram(), before.data(), kRam);
    return done;
}
DC_HOOK_ENTRY(load_on) {
    if (c.pr != 0x8C0B5C06 || m.read32(kDemo) || (g_squeeze == 1.0f && g_neighbours.rest()))
        return false;
    const std::uint32_t sub = g_neighbours.step(m, g_disc, [&](std::uint32_t id, const std::vector<std::uint8_t>& file, bool figures) {
        return build_area(c, m, id, file, figures);
    });
    if (!sub)
        return false;
    c.r[4] = m.read32(m.read32(0x8C151FFC) + 8) >> 16;
    c.r[5] = sub;
    dream::sh4::call_indirect(c, m, 0x8c0b6f80);
    return true;
}
DC_HOOK_ENTRY(load_area) {
    // Schalter im Weg, Skript und load_on; alles andere sind Neustarts und Spruenge.
    const bool path = c.pr == 0x8C0E1694 || c.pr == 0x8C0E16DA || c.pr == 0x8C0E2AB6 || c.pr == 0x8C0B5C06;
    return !m.read32(kDemo) && expansion() &&
           g_neighbours.loading(*g_memory, m, c.r[4], c.r[5], dream::mem::DcMemory::kExpansionBase + kCopyRoom, path);
}
// Bewegt alle Figuren, einmal je Bild und nicht in der Pause.
DC_HOOK_ENTRY(move_objects) {
    g_kept.moved = true;
    if (!g_kept.inside)
        g_jump.step(m, g_can_jump && m.read32(kTask) == kLevelTask && !m.read32(kDemo) && m.read16(kPlayers) == 1);
    return false;
}
// Springen: src/jump.h.
DC_HOOK_ENTRY(player_object) {
    if (!g_kept.inside && c.r[5] == 9)  // Zeichnen
        g_jump.raise(m);
    return false;
}
// Kommt in 0x8C076B20 gleich nach dem Zeichnen der Spielfigur. (Ein Hook am Ende von player_object wird nicht gerufen.)
DC_HOOK_ENTRY(draw_objects) {
    if (!g_kept.inside)
        g_jump.lower(m);
    return false;
}
DC_HOOK_ENTRY(ghost_touch) {
    return !g_kept.inside && g_jump.high();
}
// Jeder andere Schaden: ohne Richtung, mit Richtung, kurzer Treffer, Lava. Die Richtung ruft selbst den ersten auf.
DC_HOOK_ENTRY(hurt) { return !g_kept.inside && g_jump.clears(m, c.pr); }
DC_HOOK_ENTRY(hurt_from) { return !g_kept.inside && g_jump.clears(m, c.pr); }
DC_HOOK_ENTRY(hurt_short) { return !g_kept.inside && g_jump.clears(m, c.pr); }
DC_HOOK_ENTRY(hurt_lava) { return !g_kept.inside && g_jump.clears(m, c.pr); }
DC_HOOK_ENTRY(play_move) {
    c.r[6] = g_jump.move(m, c.r[4], c.r[6]);
    return false;
}
DC_HOOK_ENTRY(play_move_too) {
    c.r[6] = g_jump.move(m, c.r[4], c.r[6]);
    return false;
}
// Zeichnet den eigenen Bereich. Vorher kommen auf demselben Weg die Kopien der Nachbarn.
DC_HOOK_ENTRY(draw_level) {
    constexpr std::uint32_t kLevel = 0x8C23C248, kView = 0x8C18B418;  // Level-Objekt, Kameramatrix
    auto& entering = g_kept.entering;
    auto& busy = g_kept.busy;
    auto& inside = g_kept.inside;
    auto& own = g_kept.own;
    auto& copy = g_kept.copy;
    auto& view = g_kept.view;
    auto& moved = g_kept.shifted;
    // Nur zuruecknehmen, was noch von hier stammt: Nach einem Aufgabenwechsel kann das Spiel laengst einen
    // anderen Bereich oder eine neue Kamera eingetragen haben.
    const auto restore = [&] {
        if (m.read32(kLevel) == copy)
            m.write32(kLevel, own);
        for (std::uint32_t k = 0; k < 3; ++k)
            if (const std::uint32_t at = kView + 48 + 4 * k; m.read32(at) == moved[k])
                m.write32(at, view[k]);
        busy = false;
    };
    if (inside)  // die Figuren eines alten Nachbarn, src/figures.h
        return false;
    if (entering) {  // der Aufruf weiter unten
        entering = false;
        return false;
    }
    if (busy)  // Das Spiel hat beim Zeichnen einer Kopie die Aufgabe gewechselt und kam nicht hierher zurueck.
        restore();
    if (g_neighbours.fetched(m, m.read32(kLevel))) {
        c.r[0] = 0;  // "nichts gezeichnet": Dann laesst das Spiel auch Punkte und Schatten dieses Bereichs weg.
        return true;
    }
    const std::uint32_t area = m.read32(0x8C151FF0);
    if (g_squeeze == 1.0f || m.read32(kTask) != kLevelTask || m.read32(kDemo) || !in_ram(area) || m.read32(kLevel) != area + m.read32(area + 32))
        return false;
    const bool move = std::exchange(g_kept.moved, false);
    g_neighbours.draw(m, [&](std::uint32_t level, const std::array<float, 3>& away, mspacman::Figures* alive) {
        if (alive) {  // Bereich samt Figuren. Fuer das Spiel vergeht dabei keine Zeit.
            inside = true;
            {
                mspacman::Aside call(c, *g_memory);
                alive->draw(g_memory->ram(), m, away, move, call);
            }
            inside = false;
            return;
        }
        own = m.read32(kLevel);
        for (std::uint32_t k = 0; k < 3; ++k) view[k] = m.read32(kView + 48 + 4 * k);
        for (std::uint32_t k = 0; k < 3; ++k) {
            float v = std::bit_cast<float>(view[k]);
            for (std::uint32_t i = 0; i < 3; ++i) v += away[i] * dreamcomp::read_f32(m, kView + 16 * i + 4 * k);
            moved[k] = std::bit_cast<std::uint32_t>(v);
            m.write32(kView + 48 + 4 * k, moved[k]);
        }
        copy = level;
        m.write32(kLevel, level);
        entering = busy = true;
        const std::uint32_t pr = c.pr;
        dream::sh4::call_indirect(c, m, 0x8c06c940);
        c.pr = pr;
        restore();
    });
    return false;
}

// Energieverlust: r4 = Schaden, das Spiel zieht 5/4 davon ab. Was die volle Energie kostet (Sturz,
// sofortiger Verlust), bleibt; der zweite Vergleich erkennt den Aufruf, der genau alles abzieht.
DC_HOOK_ENTRY(lose_energy) {
    const std::int32_t damage = std::abs(static_cast<std::int32_t>(c.r[4]));
    if ((!g_half_damage && !g_no_damage) || m.read32(kDemo) || damage * 5 / 4 >= full_energy(m) ||
        c.pr == 0x8C0CB2AC)
        return false;
    c.r[4] = g_no_damage ? 0 : static_cast<std::uint32_t>((damage + 1) / 2);
    return false;
}

// Ein Wegnetz (r4) wird eingerichtet: Die Leveldaten sind geladen, Figuren und Pillen noch nicht
// gesetzt. Der Zeiger bei +0xE0 ist nur in frisch geladenen Daten 0; so wird nie zweimal umgebaut.
DC_HOOK_ENTRY(area_setup) {
    g_pacman.level_done();  // Die Bilder sind geladen. level_textures selbst laeuft ueber mehrere Bilder.
    const std::uint32_t area = c.r[4];
    if (!in_ram(area) || m.read32(area + 0xE0) || m.read32(kDemo))
        return false;
    using Random = mspacman::RandomLevel<dream::Memory>;
    const std::uint32_t level = Random::find(m, area);
    if (!level)
        return false;
    // Mehrspielerkarten bestehen aus einem einzigen Abschnitt mit fast allen moeglichen Pillen.
    const bool versus = m.read32(level + 0x58) >= 140 && m.read32(level + 0x1C) == m.read32(level + 0x58);
    bool built = false;
    if (g_new > 0 && !versus)
        if (const std::uint32_t room = maze_room(m, level))
            built = mspacman::NewMaze<dream::Memory>::apply(m, level, area, static_cast<std::uint32_t>(g_new), room, kMazeRoom).built;
    if (g_random > 0 && !built && !versus)
        Random::apply(m, level, area, static_cast<std::uint32_t>(g_random));
    return false;
}

// Auswahlbildschirm (0x8C0D0A40): Weiterblaettern geht nur, wenn das gezeigte Level geschafft ist (Byte +3
// seines Eintrags im Spielstand), Starten nur mit genug Sternen. Der Spielstand selbst bleibt unberuehrt:
// Nur diese Abfragen bekommen eine andere Antwort.
DC_HOOK_ENTRY(level_record) {
    if (c.pr == 0x8C0F1774 && std::exchange(g_travel.again, false)) {  // Ein geschafftes Level beginnt ohne Film.
        c.r[0] = kLevels + 2 * 28 + 20 - 3;
        return true;
    }
    if (!g_all_levels || c.pr != 0x8C0D0AB2)
        return false;
    if (m.read8(m.read32(kGame) + 20) >= kLastLevel)
        return false;
    c.r[0] = kLevels + 2 * 28 + 20 - 3;  // dort steht bei +3 eine 1
    return true;
}
// Verlaesst das laufende Level wie "Exit Stage": Musik aus, Figuren und Bereiche weg, die Hauptschleife endet.
// Der zweite Aufruf laedt nach und wartet dabei auf Bilder. Er kehrt dann nicht hierher zurueck, sondern gleich zum
// Aufrufer der Aufgabe, darum steht er zuletzt; im naechsten Bild beendet leaving() die Schleife.
static bool leave_level(dream::sh4::Ctx& c, dream::Memory& m) {
    if (!can_travel(m)) {
        g_travel.to = -1;
        return false;
    }
    m.write32(kTravelMark, kTravelMagic | static_cast<std::uint32_t>(g_travel.to));
    dream::sh4::call_indirect(c, m, 0x8c0b5180);
    dream::sh4::call_indirect(c, m, 0x8c0f23c0);
    c.r[0] = 1;
    return true;
}
static bool leaving(dream::sh4::Ctx& c, dream::Memory& m) {
    if (!m.read32(kLeave))
        return false;
    c.r[0] = 1;
    return true;
}
// Laesst das Spiel gerade eine Pause zu? In Szenen und Dialogen nicht.
static bool may_pause(dream::sh4::Ctx& c, dream::Memory& m) {
    const std::uint32_t pr = c.pr;
    dream::sh4::call_indirect(c, m, 0x8c0b5600);
    c.pr = pr;
    return c.r[0] != 0;
}
DC_HOOK_ENTRY(level_task) {
    if (g_travel.to < 0) {
        if (g_travel.tour)
            g_travel.shown = may_pause(c, m) ? 2 : 1;
        return false;
    }
    if (leaving(c, m))
        return true;
    if (!may_pause(c, m)) {
        if (++g_travel.waited > kPatience)
            g_travel.to = -1, g_travel.waited = 0;
        return false;
    }
    return leave_level(c, m);
}
DC_HOOK_ENTRY(pause_task) {
    if (g_travel.to < 0)
        return false;
    if (leaving(c, m))
        return true;
    dream::sh4::call_indirect(c, m, 0x8c0a2360);
    return leave_level(c, m);
}
// Waehlt auf der Weltkugel sofort, ohne sie zu zeigen: dieselben Werte, die 0x8C0D0B84 beim Start eintraegt.
DC_HOOK_ENTRY(globe_task) {
    const int to = g_travel.to;
    if (to < 0 || m.read32(0x8C1752B4) || !can_travel(m))
        return false;
    g_travel.to = -1;
    g_travel.waited = 0;
    m.write32(kTravelMark, 0);
    const std::uint32_t at = kLevels + 28 * static_cast<std::uint32_t>(to), game = m.read32(kGame);
    g_travel.again = m.read8(game + 20) == to;
    if (!g_travel.again)
        m.write16(kTimeTrial, 0);
    g_travel.again = g_travel.again || g_travel.tour;
    g_travel.shown = 0;
    m.write8(game + 20, static_cast<std::uint8_t>(to));
    m.write32(0x8C240624, m.read32(at + 8));
    m.write32(0x8C243300, m.read32(at + 8));
    m.write32(0x8C24333C, static_cast<std::uint32_t>(m.read16(at + 4)) << 16 | m.read16(at + 6));
    m.write32(kTask, kLevelTask);
    c.r[0] = 1;
    return true;
}
DC_HOOK_ENTRY(count_stars) {
    if (!g_all_levels || (c.pr != 0x8C0D0AE0 && c.pr != 0x8C0CFC4A))  // Starten; Farbe der Anzeige
        return false;
    c.r[0] = 0x7FFF;
    return true;
}

// Pac-Man als Spielfigur: src/pacman_player.h.
DC_HOOK_ENTRY(level_textures) {
    g_pacman.level(m);
    return false;
}

// Soundeffekte. Das Spiel mischt sie selbst (11025 Hz, 8 Stimmen, Bloecke zu 512). Zu vielen gibt
// es eine Tonhoehe mit, z. B. zufaellig je Pille und steigend je Treffer. Die Dreamcast-Fassung hat
// dafuer nur eine leere Funktion (0x8C0E8F40), denn ihr ADPCM-Mischer kennt keine Tonhoehe. So laeuft
// immer derselbe, zu lange Klang, bis zu viermal uebereinander; die Sperre gegen doppelte Starts in
// 0x8C0FDD00 vergleicht Rate mit Schrittweite und greift nie. Die Hooks holen beides nach.
namespace {

constexpr std::uint32_t kMixer = 0x8C25BA10;     // Zeiger: +4 Rate, +12 Stimmen, +16 Tabelle
constexpr std::uint32_t kIndexStep = 0x8C15F2E4;  // IMA-ADPCM: 16 und 89 Worte
constexpr std::uint32_t kStepSize = 0x8C15F324;
constexpr std::uint32_t kVoiceSize = 84;
// Felder einer Stimme
enum : std::uint32_t {
    kFlags = 0, kData = 8, kLength = 12, kVolume = 20, kFraction = 28, kPosition = 32,
    kStep = 36, kHandle = 44, kRate = 48, kSample = 68, kIndex = 72,
    kRest = 76,  // vom Spiel nicht benutzt: Rest des laufenden Samples, 1/65536
    kFade = 80,  // nur zwischen zwei ADPCM-Samples beschrieben, hier Merker fuers Ausblenden
};
constexpr std::uint32_t kLoops = 2, kActive = 16;
constexpr std::uint32_t kFading = 0x46414445;
constexpr int kFadeFrames = 128;  // 12 ms

int fade_gain(int i) { return std::max(0, kFadeFrames - i); }

void add(dream::Memory& m, std::uint32_t out, std::uint32_t voice, int sample) {
    for (std::uint32_t side = 0; side < 8; side += 4) {
        const auto volume = static_cast<std::int32_t>(m.read32(voice + kVolume + side));
        const auto v = static_cast<std::int16_t>((static_cast<std::int64_t>(sample) * volume) >> 16);
        m.write32(out + side, m.read32(out + side) + static_cast<std::uint32_t>(v));
    }
}

int next_adpcm(dream::Memory& m, std::uint32_t voice, std::uint32_t position) {
    const std::uint8_t byte = m.read8(m.read32(voice + kData) + position / 2);
    const unsigned code = position & 1 ? byte & 15 : byte >> 4;
    const auto index = static_cast<std::int32_t>(m.read32(voice + kIndex));
    const auto size = static_cast<std::int32_t>(m.read32(kStepSize + 4 * index));
    const int diff = (size >> 3) + (code & 4 ? size : 0) + (code & 2 ? size >> 1 : 0) +
                     (code & 1 ? size >> 2 : 0);
    const int sample = std::clamp(
        static_cast<std::int32_t>(m.read32(voice + kSample)) + (code & 8 ? -diff : diff), -32768, 32767);
    m.write32(voice + kSample, static_cast<std::uint32_t>(sample));
    m.write32(voice + kIndex, static_cast<std::uint32_t>(std::clamp(
        index + static_cast<std::int32_t>(m.read32(kIndexStep + 4 * code)), 0, 88)));
    return sample;
}

// Ob 0x8C0FDD00 eine Stimme bekommt: eine freie oder eine, die es verdraengen darf. Schalter: oberstes
// Byte Vorrang; +2 einer Stimme ist ihr Vorrang, 0x100 schuetzt sie vor gleichrangigen Klaengen.
bool voice_available(dream::Memory& m, std::uint32_t mixer, std::uint32_t start_flags) {
    const std::int32_t priority = static_cast<std::int32_t>(start_flags) >> 24;
    const bool replace_equal = !(m.read32(mixer) & 2);
    const std::uint32_t voices = m.read32(mixer + 12);
    for (std::uint32_t i = 0; i < voices; ++i) {
        const std::uint32_t voice = m.read32(mixer + 16) + kVoiceSize * i;
        const std::uint32_t flags = m.read16(voice);
        if (!flags)
            return true;
        const auto other = static_cast<std::int8_t>(m.read8(voice + 2));
        if ((flags & kActive) &&
            (other < priority || (other == priority && replace_equal && !(flags & 0x100))))
            return true;
    }
    return false;
}

}  // namespace

// r4 = Griff, r5 = Tonhoehe, 0x1000 ist normal.
DC_HOOK_ENTRY(sound_pitch) {
    const auto handle = static_cast<std::int32_t>(c.r[4]);
    const auto pitch = static_cast<std::int32_t>(c.r[5]);
    const std::uint32_t mixer = m.read32(kMixer);
    if (!g_fix_effects || handle <= 0 || pitch <= 0 || !mixer || (c.r[4] & 0xFF) >= m.read32(mixer + 12))
        return false;
    const std::uint32_t voice = m.read32(mixer + 16) + kVoiceSize * (c.r[4] & 0xFF);
    const std::uint32_t rate = m.read32(mixer + 4);
    if (m.read32(voice + kHandle) != c.r[4] || !(m.read16(voice) & kActive) || !rate)
        return false;
    const std::uint64_t step = (static_cast<std::uint64_t>(std::clamp(pitch, 0x400, 0x4000)) *
                                m.read32(voice + kRate) << 20) / rate;
    m.write32(voice + kStep, static_cast<std::uint32_t>(step));
    m.write32(voice + kStep + 4, static_cast<std::uint32_t>(step >> 32));
    return false;
}

// r4 = Daten, auf dem Stapel Lautstaerke links, rechts, Schalter. Derselbe Klang laeuft nur einmal:
// die aeltere Stimme blendet aus, sofern der neue eine Stimme bekommt; von zwei Starts vor demselben
// Mischblock bleibt der lautere.
DC_HOOK_ENTRY(sound_start) {
    const std::uint32_t mixer = m.read32(kMixer);
    if (!g_fix_effects || !mixer || (m.read32(c.r[15] + 8) & kLoops))
        return false;
    const std::uint32_t loudness = std::max(m.read32(c.r[15]), m.read32(c.r[15] + 4));
    const std::uint32_t voices = m.read32(mixer + 12);
    const bool starts = voice_available(m, mixer, m.read32(c.r[15] + 8));
    for (std::uint32_t i = 0; i < voices; ++i) {
        const std::uint32_t voice = m.read32(mixer + 16) + kVoiceSize * i;
        const std::uint32_t flags = m.read16(voice);
        const std::uint32_t mix = m.read32(voice + 4);
        if (!(flags & kActive) || (flags & kLoops) || m.read32(voice + kData) != c.r[4] ||
            (mix != 0x8C0FE520 && mix != 0x8C0FE740))
            continue;
        if (m.read32(voice + kPosition)) {
            if (starts)
                m.write32(voice + kFade, kFading);
        } else if (loudness > std::max(m.read32(voice + kVolume), m.read32(voice + kVolume + 4))) {
            for (std::uint32_t at = 0; at < kVoiceSize; at += 4)
                m.write32(voice + at, 0);
        } else {
            c.r[0] = ~0u;
            return true;
        }
    }
    return false;
}

// Mischer: r4 = Stimme, r5 = Ausgabe (links, rechts je 32 Bit), r6 = Anzahl; Ergebnis: was fehlte.
DC_HOOK_ENTRY(mix_adpcm) {
    const std::uint32_t voice = c.r[4];
    const bool fading = m.read32(voice + kFade) == kFading;
    const std::uint64_t step = m.read32(voice + kStep) | static_cast<std::uint64_t>(m.read32(voice + kStep + 4)) << 32;
    if (!fading && step == 1ull << 32)
        return false;
    const auto stride = static_cast<std::uint32_t>(step >> 16);
    const std::uint32_t end = 2 * m.read32(voice + kLength);  // zwei Samples je Byte
    std::uint32_t position = m.read32(voice + kPosition), rest = m.read32(voice + kRest), out = c.r[5];
    const int frames = static_cast<std::int32_t>(c.r[6]);
    int i = 0;
    for (; i < frames && stride && (!fading || fade_gain(i)); ++i, out += 8) {
        // Mittel ueber die uebersprungenen Samples, sonst klirrt es bei hoher Tonhoehe.
        std::int64_t sum = 0;
        std::uint32_t need = stride;
        while (need) {
            if (!rest) {
                if (position >= end)
                    break;
                next_adpcm(m, voice, position++);
                rest = 0x10000;
            }
            const std::uint32_t take = std::min(need, rest);
            sum += static_cast<std::int64_t>(static_cast<std::int32_t>(m.read32(voice + kSample))) * take;
            need -= take;
            rest -= take;
        }
        if (need)
            break;
        const int sample = static_cast<int>(sum / stride);
        add(m, out, voice, fading ? sample * fade_gain(i) / kFadeFrames : sample);
    }
    m.write32(voice + kPosition, position);
    m.write32(voice + kRest, rest);
    c.r[0] = static_cast<std::uint32_t>(fading ? std::max(1, frames - i) : frames - i);
    return true;
}

// 16 Bit: Tonhoehe kann das Original, nur das Ausblenden fehlt.
DC_HOOK_ENTRY(mix_pcm) {
    const std::uint32_t voice = c.r[4];
    if (m.read32(voice + kFade) != kFading)
        return false;
    const std::uint64_t step = m.read32(voice + kStep) | static_cast<std::uint64_t>(m.read32(voice + kStep + 4)) << 32;
    std::uint64_t at = m.read32(voice + kFraction) | static_cast<std::uint64_t>(m.read32(voice + kPosition)) << 32;
    const int frames = static_cast<std::int32_t>(c.r[6]);
    for (int i = 0; i < frames && fade_gain(i); ++i, at += step) {
        const auto offset = 2 * static_cast<std::uint32_t>(at >> 32);
        if (offset >= m.read32(voice + kLength))
            break;
        const auto sample = static_cast<std::int16_t>(m.read16(m.read32(voice + kData) + offset));
        add(m, c.r[5] + 8 * static_cast<std::uint32_t>(i), voice, sample * fade_gain(i) / kFadeFrames);
    }
    c.r[0] = 1;  // zu Ende: der Aufrufer raeumt die Stimme ab
    return true;
}

// Warteschleifen. Das Spiel fragt je Bild zehntausendmal, ob das naechste Bild oder der CD-Befehl fertig ist. Aendern
// kann das nur ein Geraet, und Geraete melden sich fruehestens beim Takt next_event. Eine Runde kostet immer gleich viele
// Takte, also werden alle Runden bis dahin auf einmal gerechnet; die letzte laeuft normal und setzt die Register.
// Die letzte Abfrage der letzten uebersprungenen Runde liegt zwei Takte vor ihrem Ende und muss vor next_event liegen.
// Zaehlt die Engine jeden Schreibzugriff mit (--write-hash), laeuft jede Runde einzeln.
static std::uint32_t idleRounds(const dream::sh4::Ctx& c, const dream::Memory& m, std::uint32_t period) {
    if (!m.fast_stores || c.cycles >= c.next_event)
        return 0;
    return static_cast<std::uint32_t>(std::min<std::uint64_t>((c.next_event - c.cycles + 1) / period, 1u << 24));
}
DC_HOOK_ENTRY(wait_frame) {
    if (c.pr != 0x8C03B81E || c.r[4] != 7 || m.read32(0x8C2DD420 + 7 * 8) != 0x8C03E7E0 || m.read32(m.read32(c.r[15] + 4)) != c.r[14])
        return false;
    const std::uint32_t counter = m.read32(c.r[15]), left = m.read32(counter);
    if (left < 2)
        return false;
    const std::uint32_t n = std::min(idleRounds(c, m, 34), left - 1);
    if (n) {
        m.write32(counter, left - n);
        c.cycles += std::uint64_t{34} * n;
    }
    return false;
}
DC_HOOK_ENTRY(wait_status) {  // Schleifen 0x8C0FAA84 und 0x8C0FAD0E: bis der Zustand 1 oder 5 ist
    if ((c.pr != 0x8C0FAA88 && c.pr != 0x8C0FAD12) || !c.r[4])
        return false;
    const bool busy = m.read16(c.r[4] + 76) != 0;
    const std::uint32_t state = busy ? m.read16(c.r[4] + 80) : 0;
    if (state != 1 && state != 5) {
        const std::uint32_t period = busy ? 20 : 17;
        c.cycles += std::uint64_t{period} * idleRounds(c, m, period);
    }
    return false;
}
