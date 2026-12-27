#pragma once
#include "DistrhoPlugin.hpp"
#include "Engine.hpp"
START_NAMESPACE_DISTRHO
class UprightPiano : public Plugin {
public:
    Engine engine;
    UprightPiano() : Plugin(kParamCount, 0, 0) { engine.prepare(getSampleRate()); }
protected:
    const char* getLabel() const override { return "UprightPiano"; }
    const char* getDescription() const override { return "A real upright piano, recorded up close."; }
    const char* getMaker() const override { return "PK Cubed"; }
    const char* getLicense() const override { return "Proprietary"; }
    uint32_t getVersion() const override { return d_version(1, 0, 0); }
    void initParameter(uint32_t i, Parameter& q) override {
        const ParamInfo& k = kParams[i]; q.hints = kParameterIsAutomatable | (i == kFelt ? kParameterIsBoolean | kParameterIsInteger : 0); q.name = k.name; q.symbol = k.symbol; q.unit = k.unit;
        q.ranges.def = k.def; q.ranges.min = k.min; q.ranges.max = k.max;
    }
    float getParameterValue(uint32_t i) const override { return engine.get(i); }
    void setParameterValue(uint32_t i, float x) override { engine.set(i, x); }
    void activate() override { engine.prepare(getSampleRate()); }
    void sampleRateChanged(double s) override { engine.prepare(s); }
    void run(const float**, float** out, uint32_t n, const MidiEvent* ev, uint32_t count) override {
        uint32_t at = 0;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t f = std::min(ev[i].frame, n); if (f > at) { engine.render(out[0] + at, out[1] + at, f - at); at = f; }
            if (ev[i].size <= MidiEvent::kDataSize) engine.midi(ev[i].data, ev[i].size);
        }
        if (at < n) engine.render(out[0] + at, out[1] + at, n - at);
    }
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UprightPiano)
};
END_NAMESPACE_DISTRHO
