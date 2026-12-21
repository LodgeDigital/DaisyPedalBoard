#include "effect_menu.h"
#include <string.h>

#include "../Effect-Modules/autopan_module.h"
#include "../Effect-Modules/boost_module.h"
#include "../Effect-Modules/chopper_module.h"
#include "../Effect-Modules/chorus_module.h"
#include "../Effect-Modules/cloudseed_module.h"
#include "../Effect-Modules/compressor_module.h"
#include "../Effect-Modules/crusher_module.h"
#include "../Effect-Modules/delay_module.h"
#include "../Effect-Modules/distortion_module.h"
#include "../Effect-Modules/dual_echo_module.h"
#include "../Effect-Modules/flanger_module.h"
#include "../Effect-Modules/geq_module.h"
#include "../Effect-Modules/granulardelay_module.h"
#include "../Effect-Modules/harmonic_tremolo_module.h"
#include "../Effect-Modules/ir_module.h"
#include "../Effect-Modules/looper_module.h"
#include "../Effect-Modules/metal_module.h"
#include "../Effect-Modules/metro_module.h"
#include "../Effect-Modules/modulated_tremolo_module.h"
#include "../Effect-Modules/multi_delay_module.h"
#include "../Effect-Modules/noise_gate_module.h"
#include "../Effect-Modules/overdrive_module.h"
#include "../Effect-Modules/peq_module.h"
#include "../Effect-Modules/phaser_module.h"
#include "../Effect-Modules/pitch_shifter_module.h"
#include "../Effect-Modules/polyoctave_module.h"
#include "../Effect-Modules/reverb_module.h"
#include "../Effect-Modules/scifi_module.h"
#include "../Effect-Modules/spectral_delay_module.h"
#include "../Effect-Modules/tape_delay_module.h"
#include "../Effect-Modules/tuner_module.h"

namespace bkshepherd {
namespace effect_menu {

namespace {

struct Entry {
    const char *group;
    BaseEffectModule *effect;
};

constexpr int kMaxEntries = 40;
Entry s_entries[kMaxEntries];
int s_count = 0;
BaseEffectModule *s_cloudSeed = nullptr;

void Add(const char *group, BaseEffectModule *effect) {
    if (s_count < kMaxEntries) {
        s_entries[s_count++] = {group, effect};
    }
}

} // namespace

void Init(float sampleRate) {
    if (s_count > 0) {
        return;
    }
    // Drive
    Add("Drive", new BoostModule());
    Add("Drive", new OverdriveModule());
    Add("Drive", new DistortionModule());
    Add("Drive", new MetalModule());
    Add("Drive", new CrusherModule());
    // Dynamics and tone
    Add("Tone", new CompressorModule());
    Add("Tone", new NoiseGateModule());
    Add("Tone", new GraphicEQModule());
    Add("Tone", new ParametricEQModule());
    Add("Tone", new IrModule());
    // Modulation
    Add("Modulation", new ChorusModule());
    Add("Modulation", new PhaserModule());
    Add("Modulation", new FlangerModule());
    Add("Modulation", new ModulatedTremoloModule());
    Add("Modulation", new HarmonicTremoloModule());
    Add("Modulation", new AutoPanModule());
    Add("Modulation", new ChopperModule());
    // Time
    Add("Time", new DelayModule());
    Add("Time", new MultiDelayModule());
    Add("Time", new TapeDelayModule());
    Add("Time", new DualEchoModule());
    Add("Time", new GranularDelayModule());
    Add("Time", new SpectralDelayModule());
    Add("Time", new ReverbModule());
    s_cloudSeed = new CloudSeedModule();
    Add("Time", s_cloudSeed);
    // Pitch
    Add("Pitch", new PitchShifterModule());
    Add("Pitch", new PolyOctaveModule());
    Add("Pitch", new SciFiModule());
    // Tools
    Add("Tools", new LooperModule());
    Add("Tools", new TunerModule());
    Add("Tools", new MetroModule());

    for (int i = 0; i < s_count; i++) {
        s_entries[i].effect->Init(sampleRate);
    }
}

int Count() { return s_count; }

BaseEffectModule *Get(int index) { return (index >= 0 && index < s_count) ? s_entries[index].effect : nullptr; }

const char *Group(int index) { return (index >= 0 && index < s_count) ? s_entries[index].group : ""; }

int IndexOf(const BaseEffectModule *effect) {
    for (int i = 0; i < s_count; i++) {
        if (s_entries[i].effect == effect) {
            return i;
        }
    }
    return -1;
}

BaseEffectModule *Find(const char *name) {
    for (int i = 0; i < s_count; i++) {
        if (strcmp(s_entries[i].effect->GetName(), name) == 0) {
            return s_entries[i].effect;
        }
    }
    return nullptr;
}

bool IsStandalone(const BaseEffectModule *effect) { return effect != nullptr && effect == s_cloudSeed; }

} // namespace effect_menu
} // namespace bkshepherd
