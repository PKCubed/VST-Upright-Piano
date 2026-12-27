// Sample bank: every recording lives inside the plugin file and is unpacked once, shared by all instances.
#pragma once
#include <cstdint>
#include <vector>
enum Noise { kLift, kPedalDown, kPedalUp, kTap, kQuietDown, kQuietUp, kNoises };   // the piano's own small sounds: region kinds 2 to 7
struct Region { int kind, root, set, group, vel, take; float cents; double rate; uint32_t frames; std::vector<int16_t> pcm; }; // stereo. vel: how hard this press was. Same group: repeats, played in turn. set: 0 normal, 1 quiet pedal from the top opening, 2 quiet pedal from behind the piano
struct Bank { std::vector<Region> notes, knocks, noises[kNoises]; uint8_t pick[3][128][128]; /* [set][key][velocity] -> group */ };
const Bank& sharedBank();
