// Host-side test of the preset store (on a pretend flash chip) and of the presets page: checks
// saving, replacing, renaming and deleting, that every button is where it is drawn, and writes a
// picture of each screen to the folder given (PPM), so the layout can be looked at without flashing.
#include "daisy_seed.h"
#include <map>
#include <string>
#include <vector>

#define DSY_SDRAM_BSS
static void SCB_InvalidateDCache_by_Addr(uint32_t *, int) {}
namespace daisy {
struct System {
    static uint32_t GetNow() { static uint32_t now = 0; return now += 200; }
};
class QSPIHandle { // erased bytes read 0xFF, and writing can only clear bits, as on the real chip
  public:
    std::vector<uint8_t> mem = std::vector<uint8_t>(8 << 20, 0xFF);
    void Erase(uint32_t a, uint32_t b) { std::fill(mem.begin() + a, mem.begin() + b, 0xFF); }
    void Write(uint32_t a, uint32_t n, uint8_t *p) {
        for (uint32_t i = 0; i < n; i++) {
            mem[a + i] &= p[i];
        }
    }
    void *GetData(uint32_t a) { return &mem[a]; }
};
} // namespace daisy

#include "../pedal_view.cpp"
#include "../preset_store.cpp"
#include "../set_store.cpp"
#include "../settings_store.cpp"
#include "../last_preset.cpp"
#include "../screen_text.cpp"
#include "../inflate.cpp"
#include "../build_date.cpp"
#include "../splash.cpp"
#include "../preset_switches.h"

// ---- a screen in memory (the text itself is the real screen_text.cpp)
namespace screen {
static std::vector<uint16_t> s_page[kPages];
static int s_to = 0;
static int s_outside = 0; // pixels drawn off the edge
bool Ready() { return true; }
static uint16_t &At(int page, int x, int y) {
    if (s_page[page].empty()) {
        s_page[page].resize(kWidth * kHeight);
    }
    return s_page[page][y * kWidth + x];
}
void Fill(int x0, int y0, int x1, int y1, uint16_t c) {
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) {
                s_outside++;
            } else {
                At(s_to, x, y) = c;
            }
        }
    }
}
void Frame(int x0, int y0, int x1, int y1, int t, uint16_t c) {
    Fill(x0, y0, x1, y0 + t - 1, c);
    Fill(x0, y1 - t + 1, x1, y1, c);
    Fill(x0, y0, x0 + t - 1, y1, c);
    Fill(x1 - t + 1, y0, x1, y1, c);
}
void DrawToPage(int p) { s_to = p; }
void BeginOffscreen() { s_to = 1; }
void EndOffscreen(int x0, int y0, int x1, int y1) {
    s_to = 0;
    CopyRect(1, x0, y0, x1, y1, 0, x0, y0);
}
void CopyRect(int a, int x0, int y0, int x1, int y1, int b, int dx, int dy) {
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            At(b, dx + x - x0, dy + y - y0) = At(a, x, y);
        }
    }
}
static bool s_circlesWrap = false; // pretend the controller doesn't cut circles off at the edge
uint16_t ReadPixel(int page, int x, int y) {
    s_to = 0;
    return At(page, x, y);
}
void WritePixels(int x0, int y0, int w, int h, const uint16_t *p) {
    if (x0 < 0 || y0 < 0 || x0 + w > kWidth || y0 + h > kHeight) {
        s_outside += w * h; // the real one refuses these
        return;
    }
    for (int i = 0; i < w * h; i++) {
        At(s_to, x0 + i % w, y0 + i / w) = p[i];
    }
}
void FillCircle(int cx, int cy, int r, uint16_t c) {
    if (s_circlesWrap) {
        c = 0x1234;
    }
    for (int y = -r; y <= r; y++) {
        for (int x = -r; x <= r; x++) {
            // Big ones (the start-up picture) are cut off at the edges, as the real one does.
            const bool off = cx + x < 0 || cy + y < 0 || cx + x >= kWidth || cy + y >= kHeight;
            if (x * x + y * y <= r * r && !(off && r > 100)) {
                Fill(cx + x, cy + y, cx + x, cy + y, c);
            }
        }
    }
}
} // namespace screen

// ---- a small effect menu
using namespace bkshepherd;
class NamedEffect : public BaseEffectModule {
  public:
    NamedEffect(const char *name) {
        m_name = name;
        static const char *modes[] = {"Normal", "Triplet", "Dotted"};
        static const char *names[] = {"Delay Time", "D Feedback", "Delay Mix", "Delay Mode", "Delay Type", "Delay LPF", "D Spread",
                                      "Mod Amt",    "Mod Rate",   "Mod Param", "Mod Wave",   "Sync Mod F", "Head Config"};
        static ParameterMetaData data[13];
        for (int i = 0; i < 13; i++) {
            data[i].name = names[i];
            data[i].valueType = i == 3 ? ParameterValueType::Binned : (i == 11 ? ParameterValueType::Bool : ParameterValueType::Float);
            data[i].valueBinCount = 3;
            data[i].valueBinNames = modes;
            data[i].defaultValue.float_value = 0.08f * i;
            if (i == 3) {
                data[i].defaultValue.uint_value = 2;
            }
        }
        const int count = strcmp(name, "Delay") == 0 ? 13 : (strcmp(name, "Comp") == 0 ? 5 : (strcmp(name, "Overdrive") == 0 ? 2 : 0));
        m_paramMetaData = data;
        if (count > 0) {
            InitParams(count);
        }
    }
};
static NamedEffect s_fx[] = {"Comp", "Overdrive", "Chorus", "Delay", "Reverb"};
static bool s_compHasFoot = false; // pretend the first one is the wah
namespace bkshepherd::effect_menu {
int Count() { return 5; }
BaseEffectModule *Get(int i) { return &s_fx[i]; }
bool UsesFootPedal(const BaseEffectModule *e) { return s_compHasFoot && e == &s_fx[0]; }
const char *Group(int) { return "Drive"; }
int IndexOf(const BaseEffectModule *e) {
    for (int i = 0; i < 5; i++) {
        if (e == &s_fx[i]) {
            return i;
        }
    }
    return -1;
}
BaseEffectModule *Find(const char *name) {
    for (NamedEffect &e : s_fx) {
        if (strcmp(e.GetName(), name) == 0) {
            return &e;
        }
    }
    return nullptr;
}
} // namespace bkshepherd::effect_menu

static int g_failures = 0;
#define CHECK(cond, msg)                                                                                                                 \
    do {                                                                                                                                 \
        if (!(cond)) {                                                                                                                   \
            std::printf("FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__);                                                                \
            g_failures++;                                                                                                                \
        }                                                                                                                                \
    } while (0)

static const char *g_out = nullptr;
static void Shot(const char *name) {
    if (g_out == nullptr) {
        return;
    }
    FILE *f = std::fopen((std::string(g_out) + "/" + name + ".ppm").c_str(), "wb");
    std::fprintf(f, "P6 1280 400 255\n");
    for (int i = 0; i < 1280 * 400; i++) {
        const uint16_t p = screen::At(0, i % 1280, i / 1280);
        const unsigned char rgb[3] = {(unsigned char)((p >> 11) << 3), (unsigned char)((p >> 5 & 63) << 2), (unsigned char)((p & 31) << 3)};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
}

static std::string Songs(int set) { // the presets in a set list, as letters
    std::string s;
    for (int i = 0; i < set_store::Get(set)->count; i++) {
        const int preset = set_store::PresetOf(set, i);
        s += preset < 0 ? '?' : preset_store::Get(preset)->name[0];
    }
    return s;
}

static bool SameAsFresh(PedalView &view) { // what's on screen matches drawing it all again
    const std::vector<uint16_t> now = screen::s_page[0];
    view.DrawPresets();
    return now == screen::s_page[0];
}

static void TestSets(PedalView &view, SlotBoard &board, daisy::QSPIHandle &flash) {
    while (preset_store::Count() > 0) {
        preset_store::Delete(0);
    }
    const char *names[] = {"ACOUSTIC", "BIG SOLO", "CLEAN", "DIRTY VERSE", "ECHO", "FUNK", "GRUNGE WALL OF SOUND", "HEAVY", "INTRO", "JAZZ"};
    for (const char *name : names) {
        preset_store::Add(board, name);
    }
    set_store::Init(&flash);
    CHECK(set_store::Count() == 0 && !set_store::Start(0) && set_store::Running() == -1, "no set lists yet");
    view.ShowSets(true);
    Shot("sets_empty");
    CHECK(view.PresetsHitAt(900, 30) == PedalView::kPresetSaveNew && view.PresetsHitAt(100, 30) == PedalView::kTabPresets &&
              view.PresetsHitAt(270, 30) == PedalView::kTabSets && view.PresetsHitAt(480, 30) == PedalView::kPresetNone,
          "set list tab buttons");
    CHECK(set_store::Add("SCHOOL GIG") == 0 && set_store::Add("GARAGE") == 1, "set lists are added");
    CHECK(!set_store::Start(0), "an empty one can't start");
    view.EditPreset(0);
    CHECK(view.PresetsHitAt(100, 100) == PedalView::kSetAdd && view.PresetsHitAt(400, 100) == PedalView::kSetAdd + 1 &&
              view.PresetsHitAt(100, 170) == PedalView::kSetAdd + 2 && view.PresetsHitAt(700, 100) == PedalView::kPresetNone &&
              view.PresetsHitAt(100, 360) == PedalView::kSetPresetPage && view.PresetsHitAt(400, 360) == PedalView::kPresetSearch,
          "presets to add");
    const int order[] = {8, 2, 1, 5, 2, 6, 0, 9, 4};
    for (int i = 0; i < 9; i++) {
        CHECK(set_store::InsertSong(0, i, order[i]), "song added");
        view.SongsChanged(i);
    }
    CHECK(Songs(0) == "ICBFCGAJE" && SameAsFresh(view), "songs in the order tapped, the same preset twice");
    CHECK(view.PresetsHitAt(700, 100) == PedalView::kSetSong + 8 && view.PresetsHitAt(700, 170) == PedalView::kPresetNone, "second page of songs");
    view.NextSongPage();
    CHECK(SameAsFresh(view) && view.PresetsHitAt(700, 170) == PedalView::kSetSong + 1 && view.PresetsHitAt(1000, 100) == PedalView::kSetSong + 4,
          "songs read down");
    view.ChooseSong(2);
    Shot("set_edit");
    CHECK(SameAsFresh(view), "choosing a song redraws it");
    CHECK(view.PresetsHitAt(700, 360) == PedalView::kSetEarlier && view.PresetsHitAt(860, 360) == PedalView::kSetLater &&
              view.PresetsHitAt(1020, 360) == PedalView::kSetRemove && view.PresetsHitAt(1180, 360) == PedalView::kSetSongPage &&
              view.PresetsHitAt(840, 30) == PedalView::kPresetRename && view.PresetsHitAt(1000, 30) == PedalView::kPresetDelete,
          "set page buttons");
    CHECK(set_store::MoveSong(0, 2, -1) && Songs(0) == "IBCFCGAJE" && !set_store::MoveSong(0, 0, -1) && !set_store::MoveSong(0, 8, 1), "move");
    view.ChooseSong(1);
    CHECK(SameAsFresh(view), "moving redraws both");

    CHECK(set_store::Start(0) && set_store::Running() == 0 && set_store::Song() == 0, "started");
    set_store::SetSong(3); // on the F
    set_store::InsertSong(0, 1, 3);
    CHECK(Songs(0) == "IDBCFCGAJE" && set_store::Song() == 4, "adding before the song playing keeps its place");
    set_store::RemoveSong(0, 1);
    set_store::MoveSong(0, 3, 1);
    CHECK(Songs(0) == "IBCCFGAJE" && set_store::Song() == 4, "so do removing and moving");
    set_store::DropPreset(2);
    preset_store::Delete(2);
    CHECK(Songs(0) == "IBFGAJE" && set_store::Song() == 2, "deleting a preset takes it out, and the rest still match");
    preset_store::Rename(1, "ZED");
    CHECK(Songs(0) == "IZFGAJE", "a renamed preset shows its new name");
    set_store::SetSong(6);
    set_store::RemoveSong(0, 6);
    CHECK(set_store::Song() == 5, "removing the last song while on it goes back one");
    view.ShowSets(true);
    Shot("sets");
    CHECK(view.PresetsHitAt(480, 30) == PedalView::kSetStop && view.PresetsHitAt(100, 100) == 0 && view.PresetsHitAt(500, 100) == 1 &&
              view.PresetsHitAt(900, 100) == PedalView::kPresetNone && view.PresetsHitAt(800, 100) == PedalView::kPresetEdit + 1,
          "set list tiles");
    view.SetPresetName(0, "GRUNGE WALL OF SOUND");
    view.ClosePresets(board);
    Shot("board");
    CHECK(view.SetEndHitAt(300, 300) == PedalView::kPresetNone, "no end page yet");
    view.ShowSetEnd();
    Shot("set_end");
    CHECK(view.SetEndHitAt(300, 300) == PedalView::kSetRestart && view.SetEndHitAt(900, 300) == PedalView::kSetExit &&
              view.SetEndHitAt(900, 100) == PedalView::kPresetNone,
          "end page buttons");
    view.HidePresetName(board);
    CHECK(!view.SetEndShown(), "end page closes");
    view.OpenPresets(board, 0);
    CHECK(view.SetsShown(), "opens on set lists during a gig");
    CHECK(set_store::InsertSong(1, 0, 0) && set_store::Start(1) && set_store::Delete(0) && set_store::Running() == 0, "still running after another is deleted");
    set_store::RemoveSong(0, 0);
    CHECK(set_store::Running() == -1, "stops when its last song goes");
    while (set_store::InsertSong(0, 0, 0)) {
    }
    CHECK(set_store::Get(0)->count == set_store::kMaxSongs, "40 songs at most");
    set_store::Init(&flash);
    CHECK(set_store::Count() == 1 && Songs(0) == std::string(40, 'A') && !strcmp(set_store::Get(0)->name, "GARAGE"), "remembered after a restart");
    while (set_store::Add("X") >= 0) {
    }
    CHECK(set_store::Count() == set_store::kMaxSets, "12 set lists at most");
    CHECK(preset_store::Count() == 9, "presets untouched");
}

// Letters stay in their cells, are solid inside and soft at the edges, at every size.
static void TestText() {
    for (int scale = 1; scale <= 5; scale++) {
        screen::Fill(0, 0, 1279, 399, screen::kBlack);
        screen::Text(100, 50, "O", scale, screen::kWhite, screen::kBlack);
        int solid = 0, soft = 0, stray = 0;
        for (int y = 0; y < 400; y++) {
            for (int x = 0; x < 1280; x++) {
                const uint16_t p = screen::At(0, x, y);
                solid += p == screen::kWhite;
                soft += p != screen::kWhite && p != screen::kBlack;
                stray += p != screen::kBlack && (x < 100 || y < 50 || x >= 100 + 12 * scale || y >= 50 + 20 * scale);
            }
        }
        CHECK(solid > 0 && soft > 0 && stray == 0, "smooth letters");
        CHECK(screen::At(0, 100 + 6 * scale, 50 + 10 * scale) == screen::kBlack, "the hole in an O is a hole");
    }
    screen::Text(1200, 390, "OFF THE EDGE", 1, screen::kWhite, screen::kBlack);
    screen::Text(-30, -5, "OFF THE EDGE", 1, screen::kWhite, screen::kBlack);
    screen::Text(0, 0, "  ", 1, screen::kWhite, screen::kBlack);
    screen::Text(0, 0, "", 1, screen::kWhite, screen::kBlack);
    CHECK(screen::s_outside == 0, "text is cut off at the edges");
    screen::Fill(0, 0, 1279, 399, screen::kBlack);
}

// The callback watches the switches; the main loop only looks now and then.
static void TestSwitches() {
    PresetSwitches sw(3000);
    std::string seen;
    uint32_t at = 0;
    auto run = [&](bool back, bool forward, uint32_t from, uint32_t to) {
        for (uint32_t t = from; t < to; t++) {
            sw.Update(back, forward, t);
        }
    };
    auto collect = [&]() {
        seen.clear();
        PresetSwitches::Event e;
        while (sw.Next(e, at)) {
            seen += e == PresetSwitches::Event::Back ? '<' : (e == PresetSwitches::Event::Forward ? '>' : 'H');
        }
        return seen;
    };
    run(false, false, 0, 100);
    CHECK(collect().empty(), "nothing pressed");
    run(false, true, 100, 180);
    run(false, false, 180, 900);
    CHECK(collect() == ">" && at == 180, "a quick tap while the main loop is busy is kept, with its time");
    run(true, false, 1000, 3999);
    CHECK(collect().empty(), "not a hold yet");
    run(false, false, 3999, 4100);
    CHECK(collect() == "<", "just short of a hold is a tap");
    run(true, false, 5000, 9000);
    run(false, false, 9000, 9100);
    CHECK(collect() == "H" && at == 8000, "one hold at 3 s, and no tap after it");
    run(false, true, 10000, 13500);
    run(false, false, 13500, 13600);
    CHECK(collect() == "H", "the other one too");
    run(false, true, 14000, 14100);
    run(true, false, 14100, 14200);
    run(false, false, 14200, 14300);
    CHECK(collect() == "><", "in the order tapped");
    for (uint32_t i = 0; i < 100; i++) {
        run(false, true, 20000 + i * 2, 20001 + i * 2);
        run(false, false, 20001 + i * 2, 20002 + i * 2);
    }
    CHECK(collect() == std::string(32, '>'), "far too many: the extra ones are dropped");
}

// The Startup preset, and the last preset used.
static void TestStartup(SlotBoard &board) {
    static daisy::QSPIHandle chip;
    preset_store::Init(&chip);
    last_preset::Init(&chip);
    CHECK(preset_store::Startup() == -1 && last_preset::Id() == -1, "a new chip has neither");
    preset_store::Add(board, "FIRST");
    CHECK(preset_store::Add(board, preset_store::kStartupName) == 1 && preset_store::Startup() == 1, "found after the older presets");
    CHECK(preset_store::Delete(0) && preset_store::Startup() == 0, "and when they go");
    preset_store::Add(board, "SONG");

    const int id = preset_store::IdOf(0);
    preset_store::Rename(0, "STARTUP"); // as v0.14 left it
    const preset_store::Preset old = *preset_store::Get(0);
    preset_store::Init(&chip);
    CHECK(preset_store::Startup() == 0 && preset_store::Count() == 2 && preset_store::IdOf(0) == id, "v0.14's is renamed");
    CHECK(strcmp(preset_store::Get(0)->name, "STANDARD") == 0 && preset_store::Get(0)->enabledMask == old.enabledMask &&
              memcmp(preset_store::Get(0)->raw, old.raw, sizeof(old.raw)) == 0,
          "and keeps its settings");
    preset_store::Rename(1, "STARTUP");
    preset_store::Init(&chip);
    CHECK(strcmp(preset_store::Get(1)->name, "STARTUP") == 0, "a later preset may be called STARTUP");
    preset_store::Rename(1, "SONG");

    PedalView view;
    view.OpenPresets(board, 0);
    view.EditPreset(0);
    Shot("edit_startup");
    CHECK(view.PresetsHitAt(200, 200) == PedalView::kPresetNone && view.PresetsHitAt(1100, 200) == PedalView::kPresetNone &&
              view.PresetsHitAt(640, 200) == PedalView::kPresetReplace,
          "Startup can only be replaced");
    view.EditPreset(1);
    CHECK(view.PresetsHitAt(1100, 200) == PedalView::kPresetDelete, "the others as before");
    view.ClosePresets(board);

    const std::vector<uint8_t> before = chip.mem;
    for (int i = 0; i < 3000; i++) { // the sector fills up and is erased more than once
        const int id = i % 7 == 0 ? 255 : i % 200;
        last_preset::Remember(id);
        last_preset::Remember(id);
        if (i % 97 == 0) {
            last_preset::Init(&chip); // switched off and on
        }
        CHECK(last_preset::Id() == id, "remembered");
    }
    int changed = 0;
    for (uint32_t a = 0; a < chip.mem.size(); a++) {
        changed += chip.mem[a] != before[a] && (a < 0x7B1000 || a >= 0x7B2000);
    }
    CHECK(changed == 0, "nothing else in the chip is touched");
    last_preset::Remember(5);
    const uint32_t half = 0x4C50FFFF; // the power went while this was being written
    for (uint32_t a = 0x7B1000; a < 0x7B2000; a += 4) {
        if (*(uint32_t *)&chip.mem[a] == 0xFFFFFFFF) {
            memcpy(&chip.mem[a], &half, 4);
            break;
        }
    }
    last_preset::Init(&chip);
    CHECK(last_preset::Id() == 5, "half an entry is passed over");
    last_preset::Remember(6);
    last_preset::Init(&chip);
    CHECK(last_preset::Id() == 6, "and the next one goes after it");
}

// 200 songs saved: finding one by typing part of its name.
static void TestSearch(SlotBoard &board) {
    static daisy::QSPIHandle chip;
    preset_store::Init(&chip);
    const char *songs[] = {"LITTLE WING", "WISH YOU WERE HERE", "Winging it", "COME AS YOU ARE", "SWING LOW", "LENNY", "PARISIENNE WALKWAYS"};
    for (const char *song : songs) {
        preset_store::Add(board, song);
    }
    char name[24];
    while (preset_store::Count() < 200) {
        snprintf(name, sizeof(name), "SONG %03d", 206 - preset_store::Count());
        preset_store::Add(board, name);
    }
    for (uint32_t a = 0; a < chip.mem.size(); a += 4096) { // kept clear of the program, pictures and set lists
        const bool ours = (a >= 0x7C0000) || (a >= 0x100000 && a < 0x1C0000);
        CHECK(ours || chip.mem[a] == 0xFF, "presets stay in their own flash");
    }
    preset_store::Init(&chip);
    CHECK(preset_store::Count() == 200 && !strcmp(preset_store::Get(199)->name, "SONG 007") && preset_store::IdOf(199) == 199, "200 are remembered");
    PedalView view;
    view.OpenPresets(board, -1);
    Shot("list_200");
    CHECK(view.PresetsHitAt(480, 30) == PedalView::kPresetSearch, "SEARCH button");
    view.OpenSearch();
    auto settle = [&]() {
        for (int i = 0; i < 6; i++) {
            view.Update(board);
        }
    };
    auto type = [&](const char *text) {
        for (; *text; text++) {
            int hits = 0;
            for (int y = 60; y < 400 && hits == 0; y += 8) { // press the key where it is drawn
                for (int x = 630; x < 1280 && hits == 0; x += 8) {
                    if (view.SearchHitAt(x, y) == *text) {
                        hits++;
                        view.SearchPress(view.SearchHitAt(x, y));
                    }
                }
            }
            CHECK(hits == 1, "every key can be pressed");
        }
        settle();
    };
    auto found = [&](int row) { // name of the preset in a row
        const int hit = view.SearchHitAt(100, 100 + 64 * row);
        return hit >= PedalView::kSearchFound ? std::string(preset_store::Get(hit - PedalView::kSearchFound)->name) : std::string();
    };
    settle();
    Shot("search_all");
    CHECK(found(0) == "COME AS YOU ARE" && found(1) == "LENNY" && view.SearchHitAt(100, 360) == PedalView::kSearchMore, "all of them, A to Z");
    for (int page = 0; page < 49; page++) {
        view.SearchPress(PedalView::kSearchMore);
    }
    settle();
    CHECK(found(2) == "Winging it" && found(3) == "WISH YOU WERE HERE", "Z is on the last page");
    view.SearchPress(PedalView::kSearchMore);
    CHECK(found(0) == "COME AS YOU ARE", "then round to the start");
    type("WING");
    Shot("search_wing");
    CHECK(found(0) == "Winging it" && found(1) == "LITTLE WING" && found(2) == "SWING LOW" && found(3).empty() &&
              view.SearchHitAt(100, 300) == PedalView::kSearchNone,
          "starting with it, then a word starting with it, then anywhere");
    CHECK(view.SearchHitAt(570, 170) == PedalView::kPresetEdit + 0 && view.SearchHitAt(1200, 30) == PedalView::kSearchBack &&
              view.SearchHitAt(1000, 30) == PedalView::kSearchClear && view.SearchHitAt(1200, 360) == PedalView::kKeyDelete,
          "buttons");
    type("X");
    Shot("search_none");
    CHECK(found(0).empty() && view.SearchHitAt(100, 100) == PedalView::kSearchNone, "no match");
    view.SearchPress(PedalView::kSearchClear);
    type("YOU ");
    CHECK(found(0) == "COME AS YOU ARE" && found(1) == "WISH YOU WERE HERE" && found(2).empty(), "with a space");
    view.SearchPress(PedalView::kSearchClear);
    type("SONG 12");
    CHECK(found(0) == "SONG 120" && found(3) == "SONG 123" && view.SearchHitAt(100, 360) == PedalView::kSearchMore, "numbers, over several pages");
    view.SearchPress(PedalView::kKeyDelete);
    settle();
    const std::vector<uint16_t> now = screen::s_page[0];
    view.OpenSearch();
    type("SONG 1");
    CHECK(now == screen::s_page[0], "only drawing what changed gives the same picture");

    // Adding to a set list.
    set_store::Init(&chip);
    view.CloseSearch();
    view.ShowSets(true);
    view.EditPreset(set_store::Add("GIG"));
    Shot("set_edit_200");
    view.OpenSearch();
    type("LEN");
    Shot("search_set");
    CHECK(view.SearchHitAt(570, 100) == PedalView::kSearchFound + 5, "no EDIT there, the whole row adds it");
    CHECK(set_store::InsertSong(0, 0, 199) && set_store::PresetOf(0, 0) == 199, "a song past the first 64");
    view.ClosePresets(board);
    CHECK(!view.SearchOpen() && screen::s_outside == 0, "closed with the page");
}

// The foot pedal's button on the wah's page, its set-up page, and remembering it.
static void TestFootSetup(PedalView &view, SlotBoard &board) {
    using Step = PedalView::FootStep;
    s_compHasFoot = true;
    view.OpenKnobPage(board, 0);
    Shot("knobs_foot");
    CHECK(view.KnobPageHitAt(100, 300) == 3 && view.KnobPageHitAt(1200, 300) == PedalView::kKnobPageFoot && view.KnobPageHitAt(1200, 100) == 2,
          "SET UP FOOT PEDAL after the knobs");
    view.CloseKnobPage(board);
    s_compHasFoot = false;
    const std::vector<uint16_t> before = screen::s_page[0];
    CHECK(view.FootSetup() == Step::None && view.FootSetupHitAt(900, 300) == PedalView::kPresetNone, "not open");
    view.ShowFootSetup(Step::Heel);
    for (float reading : {0.0f, 0.8f, 0.3f, 0.301f, 0.9f, 0.62f}) {
        view.UpdateFootSetup(reading);
    }
    Shot("foot_heel");
    const std::vector<uint16_t> now = screen::s_page[0];
    view.ShowFootSetup(Step::Heel);
    view.UpdateFootSetup(0.62f);
    CHECK(now == screen::s_page[0], "the bar follows");
    CHECK(view.FootSetupHitAt(300, 300) == PedalView::kFootCancel && view.FootSetupHitAt(900, 300) == PedalView::kFootNext, "buttons");
    view.ShowFootSetup(Step::NoPedal);
    view.UpdateFootSetup(0.5f);
    Shot("foot_none");
    view.ShowFootSetup(Step::Done);
    CHECK(view.FootSetupHitAt(300, 300) == PedalView::kPresetNone && view.FootSetupHitAt(900, 300) == PedalView::kFootNext, "only DONE");
    view.HidePresetName(board);
    CHECK(view.FootSetup() == Step::None && screen::s_page[0] == before, "and back to the board");

    static daisy::QSPIHandle chip;
    settings_store::Init(&chip);
    CHECK(settings_store::Get().footHeel == settings_store::Get().footToe, "not set up on a new chip");
    settings_store::Settings settings;
    settings.footToe = 0.5f;
    settings_store::Save(settings);
    settings.footHeel = 0.9f;
    settings_store::Save(settings);
    settings_store::Init(&chip);
    CHECK(settings_store::Get().footHeel == 0.9f && settings_store::Get().footToe == 0.5f, "remembered");
    for (uint32_t a = 0; a < chip.mem.size(); a += 4096) {
        CHECK(a == 0x7B0000 || chip.mem[a] == 0xFF, "in its own place");
    }
    CHECK(screen::s_outside == 0, "nothing off the edge");
}

// The page for new firmware.
static void TestFlashPage(PedalView &view, SlotBoard &board) {
    CHECK(splash::UpdateAt(1160, 28) && splash::UpdateAt(1270, 5) && !splash::UpdateAt(1160, 200) && !splash::UpdateAt(400, 28),
          "opened from the start-up picture");
    view.OpenSlider(board, 1, 0);
    view.CloseSlider();
    view.Update(board);
    const std::vector<uint16_t> before = screen::s_page[0];
    CHECK(view.FlashPageHitAt(900, 300) == PedalView::kPresetNone, "not open");
    view.ShowFlashPage(false);
    Shot("flash_page");
    CHECK(view.FlashPageShown() && !view.SetEndShown() && !view.TunerShown(), "open");
    CHECK(view.FlashPageHitAt(300, 300) == PedalView::kFlashCancel && view.FlashPageHitAt(900, 300) == PedalView::kFlashStart &&
              view.FlashPageHitAt(900, 120) == PedalView::kPresetNone,
          "its buttons");
    view.HidePresetName(board);
    CHECK(!view.FlashPageShown() && screen::s_page[0] == before, "CANCEL puts the board back");
    view.ShowFlashPage(true);
    Shot("flash_ready");
    view.ShowPresetName(nullptr, "X");
    CHECK(!view.FlashPageShown(), "a preset switch leaves it too");
    view.HidePresetName(board);
    CHECK(screen::s_outside == 0, "nothing off the edge");
}

// Every knob of a pedal: opened from the slider, one knob after another adjusted, and the board put back.
static void TestKnobPage(PedalView &view, SlotBoard &board) {
    view.CloseSlider();
    view.Update(board);
    CHECK(view.ExpandAt(board, 268 + 210, 96) == -1, "two knobs: no expand button");
    view.OpenKnobPage(board, 1);
    CHECK(!view.KnobPageOpen(), "and no page");
    CHECK(view.ExpandAt(board, 772 + 210, 96) == 3 && view.ExpandAt(board, 772 + 210, 70) == 3 && view.ExpandAt(board, 16 + 180, 100) == 0 &&
              view.ExpandAt(board, 772 + 118, 96) == -1 && view.ExpandAt(board, 772 + 205, 125) == -1 && view.ExpandAt(board, 772 + 210, 60) == -1,
          "the expand button, clear of the LED, the knob under it and the slider");
    const std::vector<uint16_t> before = screen::s_page[0];
    Shot("expand_buttons");

    view.OpenSlider(board, 3, 1);
    view.Update(board);
    view.OpenKnobPage(board, 3);
    CHECK(view.SliderParam() == 1, "carries on with the knob the slider was on");
    CHECK(view.KnobPageOpen() && view.SliderOpen(), "page open, slider with it");
    Shot("knobs_13");
    CHECK(view.SliderHitAt(1030, 30) == PedalView::SliderHit::Plus && view.SliderHitAt(1200, 30) == PedalView::SliderHit::Done &&
              std::fabs(view.TrackValueAt(980) - 1.0f) < 0.001f,
          "the full-length slider");
    CHECK(view.KnobPageHitAt(50, 100) == 0 && view.KnobPageHitAt(1200, 100) == 6 && view.KnobPageHitAt(50, 300) == 7 &&
              view.KnobPageHitAt(1050, 300) == 12 && view.KnobPageHitAt(1200, 300) == -1 && view.KnobPageHitAt(50, 30) == -1,
          "where the knobs are");
    auto fresh = [&]() { // the page as it is now against drawing it all again
        view.Update(board);
        const std::vector<uint16_t> now = screen::s_page[0];
        const int param = view.SliderParam();
        view.CloseKnobPage(board);
        view.OpenKnobPage(board, 3);
        view.ChooseKnob(param);
        view.Update(board);
        return now == screen::s_page[0];
    };
    view.ChooseKnob(12);
    CHECK(view.SliderParam() == 12 && fresh(), "another knob, not one of the first four");
    BaseEffectModule *delay = view.SliderEffect();
    delay->SetParameterAsMagnitude(12, view.SetSliderValue(0.25f));
    CHECK(fresh(), "turned");
    view.ChooseKnob(3);
    delay->SetParameterAsMagnitude(3, view.StepSlider(-1));
    CHECK(delay->GetParameterAsBinnedValue(3) == 2 && fresh(), "a choice");
    delay->SetParameterAsMagnitude(3, view.StepSlider(1));
    delay->SetParameterAsMagnitude(12, 0.96f);
    view.ChooseKnob(-1);
    CHECK(view.SliderParam() == 3, "a tap on nothing changes nothing");
    view.CloseKnobPage(board);
    CHECK(!view.SliderOpen() && screen::s_page[0] == before, "the board comes back as it was");

    view.OpenKnobPage(board, 0);
    CHECK(view.SliderParam() == 0, "straight from the board: the first knob");
    Shot("knobs_5");
    BaseEffectModule *none[5] = {};
    BaseEffectModule *old[5];
    for (int i = 0; i < 5; i++) {
        old[i] = board.GetEffectAt(i);
    }
    float l, r;
    board.RequestPreset(none, 0);
    for (int i = 0; i < 48000; i++) {
        board.Process(0, 0, l, r);
    }
    view.Update(board);
    CHECK(!view.KnobPageOpen() && !view.SliderOpen(), "closes when its pedal leaves the board");
    board.RequestPreset(old, 0b00010);
    for (int i = 0; i < 48000; i++) {
        board.Process(0, 0, l, r);
    }
    view.Update(board);
    CHECK(screen::s_outside == 0, "nothing off the edge");
}

static void TestSplash() {
    std::vector<uint8_t> out(splash_data::kUnpackedBytes);
    const uint32_t packed = sizeof(splash_data::kPacked);
    CHECK(Inflate(splash_data::kPacked, packed, out.data(), out.size()), "the start-up picture unpacks");
    CHECK(!Inflate(splash_data::kPacked, packed, out.data(), out.size() - 2) && !Inflate(splash_data::kPacked, packed - 9, out.data(), out.size()),
          "too little room, or cut short, is noticed");
    std::vector<uint8_t> broken(splash_data::kPacked, splash_data::kPacked + packed);
    for (uint32_t i = 0; i < packed; i += 501) { // must not write past the end or hang, whatever it reads
        broken[i] ^= 0x5A;
        Inflate(broken.data(), packed, out.data(), out.size());
    }
    screen::s_circlesWrap = true;
    splash::Show();
    CHECK(screen::At(0, 640, 380) == screen::kBlack && screen::At(0, 100, 130) != 0x1234, "plain black behind it if the glow fails");
    screen::s_circlesWrap = false;
    splash::Show();
    CHECK(screen::At(0, 0, 0) == splash_data::kBands[0].color && screen::At(0, 860, 20) != screen::kBlack, "the glow");
    Shot("splash");
    CHECK(screen::s_outside == 0, "nothing off the edge");
    screen::Fill(0, 0, 1279, 399, screen::kBlack);
}

// The tuner page draws only what changed: after any run of readings it must look freshly drawn.
static void TestTuner(PedalView &view, SlotBoard &board) {
    auto fresh = [&](const char *note, float cents) {
        const std::vector<uint16_t> now = screen::s_page[0];
        view.ShowTuner();
        view.UpdateTuner(note, cents);
        return now == screen::s_page[0];
    };
    view.ShowTuner();
    CHECK(view.TunerShown() && view.PresetNameShown() && !view.SetEndShown(), "tuner open");
    Shot("tuner_empty");
    for (float c = -60; c <= 60; c += 1.7f) {
        view.UpdateTuner("F#", c);
    }
    view.UpdateTuner("F#", -22);
    Shot("tuner_flat");
    CHECK(fresh("F#", -22), "flat");
    view.UpdateTuner("A", 31);
    CHECK(fresh("A", 31), "a new note, sharp");
    view.UpdateTuner("A", 1);
    Shot("tuner_in_tune");
    CHECK(fresh("A", 1), "in tune");
    view.UpdateTuner(nullptr, 1);
    CHECK(fresh(nullptr, 0), "nothing heard");
    view.HidePresetName(board);
    CHECK(!view.TunerShown() && !view.PresetNameShown(), "tuner closed");
    view.ShowSetEnd();
    view.ShowTuner();
    CHECK(view.TunerShown() && !view.SetEndShown(), "tuner over the end page");
    view.ShowSetEnd();
    CHECK(!view.TunerShown() && view.SetEndShown(), "and back to it");
    view.HidePresetName(board);
}

int main(int argc, char **argv) {
    g_out = argc > 1 ? argv[1] : nullptr;
    TestText();
    TestSwitches();
    TestSplash();
    using namespace preset_store;
    static daisy::QSPIHandle flash;
    SlotBoard board;
    BaseEffectModule *fx[5] = {&s_fx[0], &s_fx[1], &s_fx[2], &s_fx[3], &s_fx[4]};
    board.Init(48000, false, fx, 0b00010);
    preset_store::Init(&flash);
    CHECK(Count() == 0, "an erased chip has no presets");

    PedalView view;
    view.DrawAll(board, 0.1f);
    TestKnobPage(view, board);
    TestFlashPage(view, board);
    TestFootSetup(view, board);
    view.OpenPresets(board, -1);
    Shot("empty");
    CHECK(view.PresetsHitAt(900, 30) == PedalView::kPresetSaveNew && view.PresetsHitAt(1200, 30) == PedalView::kPresetBack, "top buttons");
    CHECK(view.PresetsHitAt(100, 100) == PedalView::kPresetNone, "nothing to load yet");
    view.ClosePresets(board);

    CHECK(Add(board, "CLEAN") == 0 && Add(board, "BIG SOLO") == 1 && Add(board, "WWWWWWWWWWWWWWWWWWWW") == 2, "presets are added in order");
    view.OpenPresets(board, 1);
    Shot("list");
    CHECK(view.PresetsHitAt(100, 100) == 0 && view.PresetsHitAt(500, 100) == 1, "tap a tile: load it");
    CHECK(view.PresetsHitAt(380, 100) == PedalView::kPresetEdit && view.PresetsHitAt(800, 100) == PedalView::kPresetEdit + 1, "EDIT buttons");
    CHECK(view.PresetsHitAt(680, 30) == PedalView::kPresetNone, "no page button with one page");
    view.EditPreset(0);
    Shot("edit");
    CHECK(view.PresetsHitAt(200, 200) == PedalView::kPresetRename && view.PresetsHitAt(640, 200) == PedalView::kPresetReplace &&
              view.PresetsHitAt(1100, 200) == PedalView::kPresetDelete && view.PresetsHitAt(1200, 30) == PedalView::kPresetBack,
          "edit page buttons");
    CHECK(!view.ConfirmPresetAction(PedalView::kPresetDelete), "the first tap only asks");
    Shot("confirm");
    CHECK(!view.ConfirmPresetAction(PedalView::kPresetReplace), "a different button asks again");
    CHECK(view.ConfirmPresetAction(PedalView::kPresetReplace), "the second tap does it");
    view.OpenKeyboard("");
    Shot("keyboard");
    view.EditPreset(-1);
    CHECK(!view.KeyboardOpen(), "going back to the list closes the keyboard");

    board.ToggleSlot(0);
    float l, r;
    for (int i = 0; i < 48000; i++) {
        board.Process(0, 0, l, r);
    }
    CHECK(Replace(0, board) && Get(0)->enabledMask == 0b00011 && !strcmp(Get(0)->name, "CLEAN"), "replace takes the board, keeps the name");
    CHECK(Get(1)->enabledMask == 0b00010, "the others are untouched");
    CHECK(Rename(0, "FUNK") && !strcmp(Get(0)->name, "FUNK") && Get(0)->enabledMask == 0b00011, "rename keeps the rest");
    CHECK(Delete(1) && Count() == 2 && !strcmp(Get(0)->name, "FUNK") && Get(1)->name[0] == 'W', "delete closes up the list");
    preset_store::Init(&flash);
    CHECK(Count() == 2 && Get(1)->name[0] == 'W', "and is remembered after a restart");
    CHECK(Add(board, "NEW") == 2, "a new one comes last");
    while (Add(board, "MORE") >= 0) {
    }
    CHECK(Count() == kMaxPresets, "every place gets used, gaps too");
    CHECK(Add(board, "X") == -1 && !Delete(-1) && !Rename(256, "X") && Get(256) == nullptr, "full, and out of range");
    view.ClosePresets(board);
    view.OpenPresets(board, 13);
    Shot("page2");
    CHECK(view.PresetsHitAt(100, 100) == 12, "opens on the loaded preset's page");
    CHECK(view.PresetsHitAt(680, 30) == PedalView::kPresetNextPage && view.PresetsHitAt(900, 30) == PedalView::kPresetNone, "page button; no save when full");
    for (int i = 0; i < 20; i++) {
        view.NextPresetPage();
    }
    CHECK(view.PresetsHitAt(100, 100) == 252 && view.PresetsHitAt(900, 200) == PedalView::kPresetNone, "last page is part full");
    TestTuner(view, board);
    TestSets(view, board, flash);
    TestStartup(board);
    TestSearch(board);
    CHECK(screen::s_outside == 0, "nothing is drawn off the screen");
    if (g_failures == 0) {
        std::printf("All preset tests passed\n");
    }
    return g_failures != 0;
}
