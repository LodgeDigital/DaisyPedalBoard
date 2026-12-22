#include "set_store.h"
#include "flash_list.h"
#include "preset_store.h"
#include <stdio.h>

namespace bkshepherd {
namespace set_store {
namespace {

// Between the pedal pictures (which end at 0x784000) and the presets (from 0x7C0000).
FlashList<SetList, 0x7A0000, kMaxSets, 0x53455453 /* "SETS" */, 1> s_list;
SetList s_buffer;
int s_running = -1, s_song = 0;

bool Load(int set) {
    const SetList *p = s_list.Get(set);
    if (p == nullptr) {
        return false;
    }
    memcpy(&s_buffer, p, sizeof(s_buffer));
    if (s_buffer.count > kMaxSongs) {
        s_buffer.count = kMaxSongs;
    }
    return true;
}

// Take a song out of s_buffer, keeping the running set's place.
void TakeOut(int set, int song) {
    memmove(&s_buffer.song[song], &s_buffer.song[song + 1], s_buffer.count - song - 1);
    s_buffer.count--;
    if (set == s_running) {
        if (song < s_song || (song == s_song && song == s_buffer.count && s_song > 0)) {
            s_song--;
        }
        if (s_buffer.count == 0) {
            Stop();
        }
    }
}

} // namespace

void Init(daisy::QSPIHandle *flash) {
    s_list.Init(flash);
    Stop();
}

int Count() { return s_list.Count(); }
const SetList *Get(int index) { return s_list.Get(index); }

int PresetOf(int set, int song) {
    const SetList *p = Get(set);
    return p != nullptr && song >= 0 && song < p->count ? preset_store::IndexOf(p->song[song]) : -1;
}

int Add(const char *name) {
    memset(&s_buffer, 0, sizeof(s_buffer));
    snprintf(s_buffer.name, sizeof(s_buffer.name), "%s", name);
    const int added = s_list.Add(s_buffer);
    if (added >= 0 && added <= s_running) {
        s_running++; // it went into a gap before the one running
    }
    return added;
}

bool Rename(int set, const char *name) {
    if (!Load(set)) {
        return false;
    }
    snprintf(s_buffer.name, sizeof(s_buffer.name), "%s", name);
    return s_list.Replace(set, s_buffer);
}

bool Delete(int set) {
    if (!s_list.Delete(set)) {
        return false;
    }
    if (set == s_running) {
        Stop();
    } else if (set < s_running) {
        s_running--;
    }
    return true;
}

bool InsertSong(int set, int at, int preset) {
    const int id = preset_store::IdOf(preset);
    if (id < 0 || !Load(set) || at < 0 || at > s_buffer.count || s_buffer.count >= kMaxSongs) {
        return false;
    }
    memmove(&s_buffer.song[at + 1], &s_buffer.song[at], s_buffer.count - at);
    s_buffer.song[at] = (uint8_t)id;
    s_buffer.count++;
    if (set == s_running && at <= s_song) {
        s_song++;
    }
    return s_list.Replace(set, s_buffer);
}

bool RemoveSong(int set, int song) {
    if (!Load(set) || song < 0 || song >= s_buffer.count) {
        return false;
    }
    TakeOut(set, song);
    return s_list.Replace(set, s_buffer);
}

bool MoveSong(int set, int song, int direction) {
    const int to = song + direction;
    if (!Load(set) || song < 0 || song >= s_buffer.count || to < 0 || to >= s_buffer.count) {
        return false;
    }
    const uint8_t id = s_buffer.song[song];
    s_buffer.song[song] = s_buffer.song[to];
    s_buffer.song[to] = id;
    if (set == s_running) {
        s_song = s_song == song ? to : (s_song == to ? song : s_song);
    }
    return s_list.Replace(set, s_buffer);
}

void DropPreset(int preset) {
    const int id = preset_store::IdOf(preset);
    for (int set = 0; id >= 0 && set < Count(); set++) {
        Load(set);
        bool changed = false;
        for (int song = s_buffer.count - 1; song >= 0; song--) {
            if (s_buffer.song[song] == id) {
                TakeOut(set, song);
                changed = true;
            }
        }
        if (changed) {
            s_list.Replace(set, s_buffer);
        }
    }
}

bool Start(int set) {
    const SetList *p = Get(set);
    if (p == nullptr || p->count == 0) {
        return false;
    }
    s_running = set;
    s_song = 0;
    return true;
}

void Stop() {
    s_running = -1;
    s_song = 0;
}

int Running() { return s_running; }
int Song() { return s_song; }
void SetSong(int song) { s_song = song; }

} // namespace set_store
} // namespace bkshepherd
