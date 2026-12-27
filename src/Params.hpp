#pragma once
enum Param { kKnock, kTone, kSoften, kRelease, kDrift, kTuning, kRoom, kVolume, kFelt, kMechanics, kSustain, kBehind, kParamCount };
struct ParamInfo { const char *name, *symbol, *unit; float min, max, def; };
// Defaults since 0.4.0: in tune, half room, everything else off or centred.
static const ParamInfo kParams[kParamCount] = {
    { "Knock",   "knock",   "%",  0.f,   100.f, 0.f  },
    { "Tone",    "tone",    "",  -100.f, 100.f, 0.f  },
    { "Soften",  "soften",  "ms", 0.f,   600.f, 0.f  },
    { "Release", "release", "s",  0.1f,  6.f,   0.7f },
    { "Drift",   "drift",   "%",  0.f,   100.f, 0.f  },
    { "Tuning",  "tuning",  "%",  0.f,   100.f, 0.f  },  // 0 = in tune with everything else, 100 = the piano as it really is
    { "Room",    "room",    "%",  0.f,   100.f, 50.f },
    { "Volume",  "volume",  "dB", -36.f, 12.f,  0.f  },
    { "Quiet pedal", "felt", "",  0.f,   1.f,   0.f  },  // a switch: 1 plays the recordings made with the quiet pedal (felt) down
    { "Mechanics", "mechanics", "%", 0.f, 100.f,  0.f  },  // the piano's own small noises, from real recordings: keys landing and coming back up, the pedal
    { "Sustain pedal", "sustain", "", 0.f, 1.f,    0.f  },  // a switch: holds the sustain pedal down, for hosts that do not pass the real one on
    { "Quiet pedal from behind", "felt_behind", "", 0.f, 1.f, 0.f },  // which quiet pedal recording: 0 = through the top opening, 1 = from behind the piano
};
