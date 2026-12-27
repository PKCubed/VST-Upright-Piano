// Sample bank: every recording lives inside the plugin file, packed (FLAC), shared by all instances. Only the first moment of each is kept
// unpacked, so a note can start at once; the rest is unpacked while it plays (Stream), which needs about a sixth of the memory.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>
enum Noise { kLift, kPedalDown, kPedalUp, kTap, kQuietDown, kQuietUp, kNoises };   // the piano's own small sounds: region kinds 2 to 7
struct Region { int kind, root, set, group, vel, take; float cents; double rate; uint32_t frames; const uint8_t* data; uint32_t size, second; std::vector<int16_t> head; /* its first block; second: where the next one begins in data */ }; // stereo. vel: how hard this press was. Same group: repeats, played in turn. set: 0 normal, 1 quiet pedal from the top opening, 2 quiet pedal from behind the piano
struct Bank { std::vector<Region> notes, knocks, noises[kNoises]; uint8_t pick[3][128][128]; /* [set][key][velocity] -> group */ };
const Bank& sharedBank();

// One sounding note's window onto its recording. It only moves forward. No system memory is asked for while playing: the unpacker lives in `room`.
// Left uninitialised on purpose, so places never used cost no memory; start() sets everything.
struct Stream {
    static constexpr uint32_t kBlock = 4096, kCap = 2 * kBlock + 16;      // kBlock: how the FLAC files are cut, so one step unpacks one block
    void start(const Region* r);
    bool ends() const { return done; }
    uint32_t left(uint32_t k) const { return base + have - std::min(base + have, k); }   // frames ready from k on
    bool ready(uint32_t k) const { return k + 2 < base + have; }
    const int16_t* at(uint32_t k) const { return pcm + (size_t)(k - base) * 2; }
    void step(uint32_t k);                                                // unpack one more block; what lies before k - 1 is no longer needed
    bool space(uint32_t k) const { return !done && left(k) + 1 <= kBlock; }
private:
    friend struct Room; const Region* r; void* f; uint32_t base, have, from; bool done; size_t used; alignas(64) uint8_t room[48 * 1024]; int16_t pcm[kCap * 2];
};
