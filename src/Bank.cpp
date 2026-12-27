#include "Bank.hpp"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <thread>
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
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
        const std::vector<uint8_t> file = bankData(); if (file.empty()) return b; const uint8_t* d = file.data();
#else
        const uint8_t* d = tf_bank;
#endif
        uint32_t n; std::memcpy(&n, d + 4, 4); std::vector<Region> all(n);
        // Unpacking is shared between a few threads, so the plugin opens quickly
        std::atomic<uint32_t> next{0};
        auto work = [&] {
            for (uint32_t i; (i = next.fetch_add(1)) < n;) {
                const uint8_t* e = d + 8 + 24 * i; Region& r = all[i]; uint32_t off, len;
                r.kind = e[0]; r.root = e[1]; r.set = e[2]; r.group = e[16]; r.vel = e[17]; r.take = e[18];
                std::memcpy(&r.cents, e + 4, 4); std::memcpy(&off, e + 8, 4); std::memcpy(&len, e + 12, 4);
                unsigned ch = 0, sr = 0; drflac_uint64 fr = 0;
                drflac_int16* p = drflac_open_memory_and_read_pcm_frames_s16(d + off, len, &ch, &sr, &fr, nullptr);
                if (p == nullptr || ch != 2) { drflac_free(p, nullptr); r.frames = 0; continue; }
                r.rate = sr; r.frames = (uint32_t)fr; r.pcm.reserve((fr + 4) * 2); r.pcm.assign(p, p + fr * 2); r.pcm.resize((fr + 4) * 2, 0);
                drflac_free(p, nullptr);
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
