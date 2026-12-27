#include "Bank.hpp"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <thread>
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_CRC
#include "dr_flac.h"
#include "Assets.hpp"
#ifdef _WIN32
# define RO ".section .rdata,\"dr\"\n"
#else
# define RO ".section .rodata\n"
#endif
#ifdef __APPLE__      // names get an underscore there, and .alt_entry keeps the end mark attached to its data
# undef RO
# define RO ".section __DATA,__const\n"
# define SYM(sym) "_" #sym
# define END_MARK(sym) ".alt_entry " SYM(sym) "\n"
#else
# define SYM(sym) #sym
# define END_MARK(sym) ""
#endif
#define EMBED(sym,file) __asm__(RO ".balign 16\n.globl " SYM(sym) "\n" SYM(sym) ":\n.incbin \"" ASSET_DIR "/" file "\"\n.globl " SYM(sym##_end) "\n" END_MARK(sym##_end) SYM(sym##_end) ":\n.byte 0\n.text\n")
#ifdef BANK_IN_BUNDLE  // Mac: the plugin holds the code twice (Intel and Apple chips), so the sounds sit beside it once, in Contents/Resources
# include <cstdio>
# include <dlfcn.h>
# include <string>
static std::vector<uint8_t> bankData() {
    std::vector<uint8_t> d; Dl_info me; if (!dladdr((const void*)&bankData, &me) || !me.dli_fname) return d;
    std::string p = me.dli_fname; for (int i = 0; i < 2; ++i) { const size_t s = p.rfind('/'); p = s == std::string::npos ? "." : p.substr(0, s); }
    if (FILE* f = std::fopen((p + "/Resources/bank.bin").c_str(), "rb")) { std::fseek(f, 0, SEEK_END); const long n = std::ftell(f); std::rewind(f); if (n > 8) { d.resize((size_t)n); if (std::fread(d.data(), 1, d.size(), f) != d.size()) d.clear(); } std::fclose(f); }
    return d;
}
#else
EMBED(tf_bank,"bank.bin");
#endif
EMBED(tf_font_title,"Cardo-Regular.ttf"); EMBED(tf_font_label,"FiraSans-Medium.ttf");

const Bank& sharedBank()
{
    static const Bank bank = [] {
        Bank b; std::memset(b.pick, 0, sizeof(b.pick));
#ifdef BANK_IN_BUNDLE
        static const std::vector<uint8_t> file = bankData(); if (file.empty()) return b; const uint8_t* d = file.data();
#else
        const uint8_t* d = tf_bank;
#endif
        uint32_t n; std::memcpy(&n, d + 4, 4); std::vector<Region> all(n);
        // The work is shared between a few threads, so the plugin opens quickly
        std::atomic<uint32_t> next{0};
        auto work = [&] {
            for (uint32_t i; (i = next.fetch_add(1)) < n;) {
                const uint8_t* e = d + 8 + 24 * i; Region& r = all[i]; uint32_t off, len;
                r.kind = e[0]; r.root = e[1]; r.set = e[2]; r.group = e[16]; r.vel = e[17]; r.take = e[18];
                std::memcpy(&r.cents, e + 4, 4); std::memcpy(&off, e + 8, 4); std::memcpy(&len, e + 12, 4);
                r.frames = 0; r.data = d + off; r.size = len; drflac* f = drflac_open_memory(r.data, len, nullptr); if (!f) continue;
                if (f->channels == 2 && f->totalPCMFrameCount > 0) {
                    r.rate = f->sampleRate; r.frames = (uint32_t)f->totalPCMFrameCount; const uint32_t h = std::min(r.frames, Stream::kBlock);
                    r.head.assign((size_t)(h + 4) * 2, 0); if (drflac_read_pcm_frames_s16(f, h, r.head.data()) != h) r.frames = 0;
                    r.second = (uint32_t)(f->memoryStream.currentReadPos - f->bs.unalignedByteCount - DRFLAC_CACHE_L2_LINES_REMAINING(&f->bs) * sizeof(drflac_cache_t) - DRFLAC_CACHE_L1_BITS_REMAINING(&f->bs) / 8);
                    if (r.frames > h && (r.second + 2 > len || r.data[r.second] != 0xFF || (r.data[r.second + 1] & 0xFE) != 0xF8)) r.frames = 0;   // every block starts with this mark
                }
                drflac_close(f); uint8_t sum = 0; for (uint32_t k = 0; k < len; k += 1024) sum ^= *(const volatile uint8_t*)(r.data + k); (void)sum;   // have it all read from disk now, not in the middle of a note
            }
        };
        std::vector<std::thread> crew; const unsigned extra = std::min(7u, std::max(1u, std::thread::hardware_concurrency()) - 1);
        for (unsigned i = 0; i < extra; ++i) { try { crew.emplace_back(work); } catch (...) { break; } }   // no thread to be had: this one does it all
        work(); for (auto& t : crew) t.join();
        for (auto& r : all) if (r.frames) (r.kind == 0 ? b.notes : r.kind == 1 ? b.knocks : b.noises[std::min(r.kind - 2, kNoises - 1)]).push_back(std::move(r));
        // For every key and strength: the recording closest in pitch and in how hard it was hit. Turning a firmer press down is better than
        // turning a softer one up (that also raises its noise), so upward counts more.
        for (int set = 0; set < 3; ++set) for (int key = 0; key < 128; ++key) for (int vel = 0; vel < 128; ++vel) {
            float best = 1e9f; for (auto& r : b.notes) if (r.set == set) { const float d = (float)(vel - r.vel), c = std::abs(key - r.root) + (d > 0 ? .25f * d : -.09f * d); if (c < best) { best = c; b.pick[set][key][vel] = (uint8_t)r.group; } }
        }
        return b;
    }();
    return bank;
}

// The unpacker's memory comes out of the Stream itself, and all of it is given back at once by the next start()
struct Room {
    static void* take(size_t n, void* u) { Stream* s = (Stream*)u; n = (n + 63) & ~(size_t)63; if (s->used + n > sizeof(s->room)) return nullptr; void* p = s->room + s->used; s->used += n; return p; }
    static void* more(void*, size_t, void*) { return nullptr; }
    static void drop(void*, void*) {}
};
void Stream::start(const Region* q) {
    r = q; f = nullptr; used = 0; base = 0; from = std::min(r->frames, kBlock); done = from == r->frames; have = from + (done ? 4 : 0);
    std::memcpy(pcm, r->head.data(), (size_t)have * 4);
}
void Stream::step(uint32_t k) {
    if (done) return;
    if (!f) { const drflac_allocation_callbacks c = { this, Room::take, Room::more, Room::drop }; f = drflac_open_memory(r->data, r->size, &c); if (drflac* d = (drflac*)f) { drflac__seek_to_byte(&d->bs, r->second); DRFLAC_ZERO_MEMORY(&d->currentFLACFrame, sizeof(d->currentFLACFrame)); d->currentPCMFrame = from; } }   // the first block is there already
    const uint32_t cut = std::min(have, (k ? k - 1 : 0) - base); if (cut) { have -= cut; base += cut; std::memmove(pcm, pcm + (size_t)cut * 2, (size_t)have * 4); }
    const uint32_t want = std::min(kBlock, r->frames - from); const uint32_t got = f ? (uint32_t)drflac_read_pcm_frames_s16((drflac*)f, want, pcm + (size_t)have * 2) : 0;
    if (got < want) std::memset(pcm + (size_t)(have + got) * 2, 0, (size_t)(want - got) * 4);   // cannot happen with a sound file; silence then
    have += want; from += want; if (from == r->frames) { std::memset(pcm + (size_t)have * 2, 0, 16); have += 4; done = true; }
}
