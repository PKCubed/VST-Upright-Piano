#include "DistrhoUI.hpp"
#include "Window.hpp"
#include "Plugin.hpp"
#include "Assets.hpp"
#include <cstdio>
#include <ctime>
#include <chrono>
#include "Canvas.hpp"
#include "NativeWindow.hpp"
START_NAMESPACE_DISTRHO

static constexpr float W = 900, H = 540, kHorizon = 236, kKnobY = 408, kKeysY = 484;
static const char* const kLinks[2] = { "https://www.pkcubed.net/plugins/upright-piano", "https://www.pkcubed.net/plugins" };   // www: the site's certificate only covers that name
static constexpr int kKnobs = 9, kRow[kKnobs] = { kKnock, kMechanics, kTone, kSoften, kRelease, kDrift, kTuning, kRoom, kVolume };   // the knobs from left to right
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static Col rgb(int hex, float a = 1) { return { ((hex >> 16) & 255) / 255.f, ((hex >> 8) & 255) / 255.f, (hex & 255) / 255.f, a }; }
static bool isBlack(int k) { const int n = k % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }

enum { kWall = 0x8FA9A4, kWallDark = 0x6E8984, kFloor = 0x5A322C, kFloorDark = 0x44241F, kPiano = 0x2A1517, kPianoLit = 0x4A2627, kIvory = 0xF5E9D2, kLamp = 0xF6CC62 };

class UprightPianoUI : public UI {
    float val[kParamCount]; Engine& engine; Canvas cv, dim, lit, strip; plutovg_font_face_t *title, *label; float k = 1, ox = 0, oy = 0; double lastPaint = 0; NativeWindow native; int hot = -1, drag = -1, mouseKey = -1, shownKnob = -1; double lastY = 0, lastClick = 0; int lastKnob = -1; float glow = 0; bool dirty = true;
    std::vector<uint32_t> light; float litFor = 99; int link = -1, hotLink = -1; int hotPedal = -1; bool sustained = false; float lv[128] = {};
    // Fit the 900 x 540 picture into whatever size the window really is
    void clientSize(int& w, int& h) const { w = (int)getWidth(); h = (int)getHeight(); native.clientSize(w, h); }
    static float knobX(int param) { int at = 0; while (at < kKnobs - 1 && kRow[at] != param) ++at; return 66 + at * 96.f; }
    static float norm(int i, float v) { float n = (v - kParams[i].min) / (kParams[i].max - kParams[i].min); return (i == kRelease || i == kSoften) ? std::sqrt(n) : n; }
    static float denorm(int i, float n) { n = std::min(1.f, std::max(0.f, n)); if (i == kRelease || i == kSoften) n *= n; return kParams[i].min + n * (kParams[i].max - kParams[i].min); }
    static void format(int i, float v, char* b, size_t n) {
        if (i == kTone) { if (std::fabs(v) < 1) snprintf(b, n, "Flat"); else snprintf(b, n, "%s %.0f", v < 0 ? "Darker" : "Brighter", std::fabs(v)); }
        else if (i == kRelease) snprintf(b, n, "%.1f s", v); else if (i == kVolume) { if (v <= -36) snprintf(b, n, "Off"); else snprintf(b, n, "%+.1f dB", v); }
        else if (i == kTuning) { if (v < 1) snprintf(b, n, "In tune"); else if (v > 99) snprintf(b, n, "As recorded"); else snprintf(b, n, "%.0f%% natural", v); }
        else snprintf(b, n, i == kSoften ? "%.0f ms" : "%.0f%%", v);
    }
    // 88 keys
    static float whiteX(int key) { int w = 0; for (int k = 21; k < key; ++k) w += !isBlack(k); return w * (W / 52); }
    static int keyAt(float x, float y) {
        if (y < kKeysY || y >= H || x < 0 || x >= W) return -1; const float w = W / 52;
        if (y < kKeysY + 34) for (int k = 21; k <= 108; ++k) if (isBlack(k)) { const float c = whiteX(k); if (x >= c - w * .3f && x < c + w * .3f) return k; }
        for (int k = 21; k <= 108; ++k) if (!isBlack(k) && x >= whiteX(k) && x < whiteX(k) + w) return k; return -1;
    }
    int knobAt(float x, float y) const { for (int i : kRow) if (std::fabs(x - knobX(i)) < 44 && y > kKnobY - 40 && y < kKnobY + 58) return i; return -1; }
    void change(int i, float v) { val[i] = v; setParameterValue(i, v); dirty = true; }
    void releaseKey() { if (mouseKey >= 0) { sendNote(0, mouseKey, 0); mouseKey = -1; } }
    void pressKey(int k, float y) { if (k == mouseKey) return; releaseKey(); if (k >= 0) { sendNote(0, k, (uint8_t)(45 + 75 * std::min(1.f, (y - kKeysY) / 50))); mouseKey = k; } }
public:
    UprightPianoUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT), engine(static_cast<UprightPiano*>(getPluginInstancePointer())->engine), native(getWindow().getNativeWindowHandle()) {
        for (int i = 0; i < kParamCount; ++i) val[i] = kParams[i].def;
        title = plutovg_font_face_load_from_data(tf_font_title, (unsigned)(tf_font_title_end - tf_font_title), 0, nullptr, nullptr); label = plutovg_font_face_load_from_data(tf_font_label, (unsigned)(tf_font_label_end - tf_font_label), 0, nullptr, nullptr);
        setGeometryConstraints(450, 270, false);
    }
    ~UprightPianoUI() override { plutovg_font_face_destroy(title); plutovg_font_face_destroy(label); }
protected:
    void parameterChanged(uint32_t i, float v) override { if (i < kParamCount) { val[i] = v; dirty = true; } }
    void uiIdle() override {
        const double t = now(); float sum = 0; bool move = false;
        for (int i = 0; i < 128; ++i) {
            const float l = engine.level[i]; if (std::fabs(l - lv[i]) > .004f || (l == 0) != (lv[i] == 0)) move = true; lv[i] = l; sum += l;
        }
        const float g = 1 - std::exp(-sum * .9f), d = g - glow; glow += d * (d > 0 ? .4f : .08f); if (std::fabs(d) > .003f) move = true;
        if (move) dirty = true;
        const bool foot = engine.sustained || val[kSustain] > .5f; if (foot != sustained) { sustained = foot; dirty = true; }
        int w, h; clientSize(w, h); if (w != cv.w || h != cv.h) dirty = true;
        if (dirty && t - lastPaint > .012) { lastPaint = t; dirty = false; paint(); if (NativeWindow::kDrawsOnRequest) repaint(); else show(); }
    }
    bool onMouse(const MouseEvent& e) override {
        if (e.button != 1) return false; const float x = (e.pos.getX() - ox) / k, y = (e.pos.getY() - oy) / k;
        if (!e.press) { if (drag >= 0) { editParameter(drag, false); drag = -1; } releaseKey(); if (link >= 0 && link == linkAt(x, y)) NativeWindow::openLink(kLinks[link]); link = -1; dirty = true; return true; }
        link = linkAt(x, y); if (link >= 0) return true;
        const int q = pedalAt(x, y); const auto flip = [&](int i, float to) { if (val[i] == to) return; editParameter(i, true); change(i, to); editParameter(i, false); };
        if (q == kTop || q == kBehind) { flip(kBehind, q == kBehind ? 1.f : 0.f); flip(kFelt, 1.f); return true; }     // choosing a place also puts the pedal down
        if (q >= 0) { flip(q, val[q] > .5f ? 0.f : 1.f); return true; }
        const int k = knobAt(x, y); if (k >= 0) {
            const double t = now(); editParameter(k, true); if ((k == lastKnob && t - lastClick < .35) || (e.mod & kModifierControl)) { change(k, kParams[k].def); editParameter(k, false); lastKnob = -1; return true; }
            lastKnob = k; lastClick = t; drag = k; lastY = e.pos.getY(); dirty = true; return true;
        }
        const int key = keyAt(x, y); if (key >= 0) { pressKey(key, y); return true; } return false;
    }
    bool onMotion(const MotionEvent& e) override {
        const float x = (e.pos.getX() - ox) / k, y = (e.pos.getY() - oy) / k;
        if (drag >= 0) { const double dy = lastY - e.pos.getY(); lastY = e.pos.getY(); change(drag, denorm(drag, norm(drag, val[drag]) + (float)dy / k / ((e.mod & kModifierShift) ? 900.f : 180.f))); return true; }
        if (mouseKey >= 0) { const int k = keyAt(x, y); if (k >= 0) pressKey(k, y); return true; }
        const int l = linkAt(x, y); const int q = pedalAt(x, y); if (l != hotLink || q != hotPedal) { hotLink = l; hotPedal = q; dirty = true; getWindow().setCursor(l >= 0 || q >= 0 ? kMouseCursorHand : kMouseCursorArrow); }
        const int h = knobAt(x, y); if (h != hot) { hot = h; dirty = true; } return false;
    }
    bool onScroll(const ScrollEvent& e) override {
        const int k = knobAt((float)(e.pos.getX() - ox) / this->k, (float)(e.pos.getY() - oy) / this->k); if (k < 0) return false; editParameter(k, true); change(k, denorm(k, norm(k, val[k]) + (float)e.delta.getY() * .03f)); editParameter(k, false); return true;
    }
    void onDisplay() override { int w, h; clientSize(w, h); if (w != cv.w || h != cv.h) paint(); show(); }
    void show() { if (cv.w) native.show(cv.px.data(), cv.w, cv.h); }
    void box(Canvas& c, float x, float y, float w, float h, const Col& q) { c.beginPath(); c.rect(x, y, w, h); c.fillColor(q); c.fill(); }
    void room(Canvas& c, float glow) {
        const float cx = 450, lampX = cx + 50, lampY = 92, gl = (.34f + .5f * glow) * .55f;
        c.beginPath(); c.rect(0, 0, W, kHorizon + 1); c.fillPaint(c.linearGradient(0, 0, 0, kHorizon, rgb(kWallDark), rgb(kWall))); c.fill();
        c.beginPath(); c.rect(0, 0, W, kHorizon); c.fillPaint(c.radialGradient(lampX, lampY, 0, 420, rgb(0xFBE2A0, gl), rgb(0xFBE2A0, 0))); c.fill(); c.fillPaint(c.radialGradient(lampX, lampY, 0, 190, rgb(0xFBE2A0, gl), rgb(0xFBE2A0, 0))); c.fill();
        box(c, 0, kHorizon - 13, W, 13, rgb(0xB9C8BF)); box(c, 0, kHorizon - 13, W, 1.5f, rgb(0xD5DED4));
        c.beginPath(); c.rect(0, kHorizon, W, H - kHorizon); c.fillPaint(c.linearGradient(0, kHorizon, 0, H, rgb(0x7A463A), rgb(kFloorDark))); c.fill();
        c.save(); c.clip(0, kHorizon, W, H - kHorizon); c.strokeWidth(1.3f); c.strokeColor(rgb(0x3A1C18, .55f)); c.beginPath(); for (int i = -16; i <= 16; ++i) { const float a = i + .5f; c.moveTo(cx + a * 27, kHorizon); c.lineTo(cx + a * 98, H); } c.stroke();
        c.translate(cx, kHorizon + 16); c.scale(1, .27f); c.beginPath(); c.circle(0, 0, 340); c.fillPaint(c.radialGradient(0, 0, 10, 335, rgb(0xFBD98A, .14f + .28f * glow), rgb(0xFBD98A, 0))); c.fill(); c.restore();
    }
    // PK Cubed: PK with a raised 3, right edge at x, sitting on the line y
    void logo(Canvas& c, float x, float y, float size) {
        c.font(title, size * .62f, false); const float w3 = c.width("3"); c.text(x - w3, y - size * .40f, "3");
        c.font(title, size, false); c.text(x - w3 - size * .03f - c.width("PK"), y, "PK");
    }
    // The two signs on the wall are links: 0 = the name, 1 = the logo
    static int linkAt(float x, float y) { if (y < 38 || y > 88) return -1; return x >= 32 && x <= 252 ? 0 : x >= W - 112 && x <= W - 30 ? 1 : -1; }
    // Two small switches on the floor, in the order of the real pedals. The sustain switch also lights up while the host sends the pedal.
    static constexpr float kQuietX = 232, kPlaceX = 366, kSustainX = 541, kTopW = 46, kBehindW = 66, kPedalY = 327;
    static int pedalAt(float x, float y) { if (y < kPedalY - 7 || y > kPedalY + 25) return -1; return x >= kQuietX - 7 && x < kQuietX + 122 ? (int)kFelt : x >= kPlaceX && x < kPlaceX + kTopW ? kTop : x >= kPlaceX + kTopW && x < kPlaceX + kTopW + kBehindW ? (int)kBehind : x >= kSustainX - 7 && x < kSustainX + 134 ? (int)kSustain : -1; }
    // Which quiet pedal recording: through the top opening or from behind the piano. Dim while the pedal is up.
    static constexpr int kTop = 100;      // not a parameter: the left half of the kBehind choice
    void placeChoice(Canvas& c) {
        const float y = kPedalY - 1, h = 20; const bool on = val[kFelt] > .5f, behind = val[kBehind] > .5f;
        c.beginPath(); c.roundedRect(kPlaceX, y, kTopW + kBehindW, h, h / 2); c.fillColor(rgb(0x1C0B0A, .8f)); c.fill(); c.strokeWidth(1.2f); c.strokeColor(rgb(kIvory, on ? .5f : .28f)); c.stroke();
        c.beginPath(); c.roundedRect((behind ? kPlaceX + kTopW : kPlaceX) + 2, y + 2, (behind ? kBehindW : kTopW) - 4, h - 4, h / 2 - 2); c.fillColor(on ? rgb(kLamp) : rgb(kIvory, .22f)); c.fill();
        c.font(label, 12.f, false);
        for (int i = 0; i < 2; ++i) { const bool mine = behind == (i == 1), hot = hotPedal == (i ? (int)kBehind : kTop); c.fillColor(mine && on ? rgb(kPiano) : hot ? rgb(kLamp) : rgb(kIvory, on || mine ? .95f : .6f)); c.text(kPlaceX + (i ? kTopW + 13 : 13), y + 14.2f, i ? "Behind" : "Top"); }
    }
    void pedalSwitch(Canvas& c, float x, int param, bool on) {
        const float y = kPedalY, w = 34, h = 18; const bool warm = on || hotPedal == param;
        c.beginPath(); c.roundedRect(x, y, w, h, h / 2); c.fillColor(on ? rgb(kLamp) : rgb(0x1C0B0A, .8f)); c.fill(); c.strokeWidth(1.4f); c.strokeColor(warm ? rgb(kLamp) : rgb(kIvory, .55f)); c.stroke();
        c.beginPath(); c.circle(on ? x + w - h / 2 : x + h / 2, y + h / 2, h / 2 - 3.5f); c.fillColor(on ? rgb(kPiano) : rgb(kIvory)); c.fill();
        c.font(label, 12.5f, false); c.fillColor(warm ? rgb(kLamp) : rgb(kIvory)); c.text(x + w + 9, y + 13.5f, kParams[param].name);
    }
    void signs(Canvas& c) {
        c.fillColor(rgb(hotLink == 0 ? kLamp : kIvory)); c.font(title, 34, false); c.text(38, 74, "Upright Piano");
        c.fillColor(rgb(hotLink == 1 ? kLamp : kIvory)); logo(c, W - 38, 74, 40);
    }
    // How much light falls on a spot. tone -1: only the lamp on the piano. 0: the piano is lit, the corners are dark. 1: the whole room.
    static Col lightAt(float x, float y, float tone) {
        const float lx = (x - 500) / 1.15f, ly = y - 100, lamp = std::exp(-std::pow(std::sqrt(lx * lx + ly * ly) / 135, 1.35f));
        const Col dark { .055f + .95f * lamp, .050f + .86f * lamp, .060f + .62f * lamp, 1 };
        const float px = (x - 450) / 430, py = (y - 200) / 300, d = std::min(1.f, std::max(0.f, (std::sqrt(px * px + py * py) - .28f) / .95f)), v = 1 - .74f * d * d * (3 - 2 * d);
        const Col half { v, v * (.97f + .03f * v), v * (.95f + .05f * v), 1 }; const Col full { 1, 1, 1, 1 };
        const Col& a = tone < 0 ? dark : half; const Col& b = tone < 0 ? half : full; const float t = tone < 0 ? tone + 1 : tone;
        return { std::min(1.f, a.r + (b.r - a.r) * t), std::min(1.f, a.g + (b.g - a.g) * t), std::min(1.f, a.b + (b.b - a.b) * t), 1 };
    }
    int rows() const { return std::min(cv.h, std::max(0, (int)(oy + (kKeysY - 5) * k))); }      // the room ends where the keyboard begins
    void relight(float tone) {                                   // the light changes slowly over the picture: work it out every 8 pixels and fill in between
        litFor = tone; const int w = cv.w, h = rows(), gw = w / 8 + 2; std::vector<Col> up(gw), lo(gw); light.resize((size_t)w * cv.h);
        const auto line = [&](std::vector<Col>& g, int y) { for (int i = 0; i < gw; ++i) g[i] = lightAt((i * 8 - ox) / k, (y - oy) / k, tone); };
        line(lo, 0);
        for (int y0 = 0; y0 < h; y0 += 8) {
            std::swap(up, lo); line(lo, y0 + 8);
            for (int y = y0; y < std::min(h, y0 + 8); ++y) {
                const float v = (y - y0) / 8.f; uint32_t* o = &light[(size_t)y * w];
                for (int i = 0; i * 8 < w; ++i) {
                    const auto mix = [&](float Col::*m, int q) { return (up[q].*m) + ((lo[q].*m) - (up[q].*m)) * v; };
                    const float r0 = mix(&Col::r, i) * 256, g0 = mix(&Col::g, i) * 256, b0 = mix(&Col::b, i) * 256, dr = (mix(&Col::r, i + 1) * 256 - r0) / 8, dg = (mix(&Col::g, i + 1) * 256 - g0) / 8, db = (mix(&Col::b, i + 1) * 256 - b0) / 8;
                    for (int x = 0; x < 8 && i * 8 + x < w; ++x) o[i * 8 + x] = ((uint32_t)std::min(255.f, r0 + dr * x) << 16) | ((uint32_t)std::min(255.f, g0 + dg * x) << 8) | (uint32_t)std::min(255.f, b0 + db * x);
                }
            }
        }
    }
    void paint() {
        int w, h; clientSize(w, h); if (w < 2 || h < 2) return;
        if (w != cv.w || h != cv.h) {
            k = std::min(w / W, h / H); ox = (w - W * k) / 2; oy = (h - H * k) / 2; native.note("size", w, h, getScaleFactor());
            for (Canvas* c : { &cv, &dim, &lit, &strip }) { c->resize(w, h); c->begin(0, 0, 1); box(*c, 0, 0, (float)w, (float)h, rgb(0x1C0D0F)); c->begin(ox, oy, k); }
            room(dim, 0); room(lit, 1); keys(strip); litFor = 99;
        }
        const float tone = val[kTone] / 100; if (tone != litFor) relight(tone);
        // the room, blended between lamp low and lamp bright
        const uint32_t g = (uint32_t)(std::min(1.f, std::max(0.f, glow)) * 256), n = 256 - g; const uint32_t *a = dim.px.data(), *b = lit.px.data(); uint32_t* o = cv.px.data();
        for (size_t i = 0, e = cv.px.size(); i < e; ++i) { const uint32_t p = a[i], q = b[i]; o[i] = ((((p & 0xFF00FF) * n + (q & 0xFF00FF) * g) >> 8) & 0xFF00FF) | ((((p >> 8) & 0xFF00FF) * n + ((q >> 8) & 0xFF00FF) * g) & 0xFF00FF00); }
        cv.begin(ox, oy, k); upright(cv, 450, kHorizon + 22, 500, 92);
        // the light on it, set by Tone. What shines by itself comes after: the signs, the knobs
        const uint32_t* s = light.data(); if (tone < 1) for (size_t i = 0, e = (size_t)rows() * w; i < e; ++i) { const uint32_t p = o[i], q = s[i]; o[i] = 0xFF000000u | ((((p >> 16) & 255) * (((q >> 16) & 255) + 1) >> 8) << 16) | ((((p >> 8) & 255) * (((q >> 8) & 255) + 1) >> 8) << 8) | ((p & 255) * ((q & 255) + 1) >> 8); }
        signs(cv); pedalSwitch(cv, kQuietX, kFelt, val[kFelt] > .5f); placeChoice(cv); pedalSwitch(cv, kSustainX, kSustain, sustained); for (int i : kRow) knob(cv, i);
        const int y0 = std::max(0, (int)(oy + (kKeysY - 5) * k)); std::copy(strip.px.begin() + (size_t)y0 * w, strip.px.end(), cv.px.begin() + (size_t)y0 * w); litKeys(cv);
    }
    void upright(Canvas& c, float cx, float base, float lampX, float lampY) {
        const float w = 184, h = 122, l = cx - w / 2, top = base - h;
        c.beginPath(); c.ellipse(cx, base + 1, w * .60f, 9); c.fillPaint(c.radialGradient(cx, base, w * .2f, w * .6f, rgb(0x1C0B0A, .6f), rgb(0x1C0B0A, 0))); c.fill();
        // case
        c.beginPath(); c.roundedRect(l, top, w, h - 3, 2.5f); c.fillColor(rgb(kPiano)); c.fill(); box(c, l - 4, top - 4, w + 8, 6, rgb(kPianoLit));
        c.beginPath(); c.roundedRect(l + 11, top + 10, w - 22, 39, 2); c.strokeWidth(1.2f); c.strokeColor(rgb(0x6B3B38)); c.stroke();   // music desk panel
        box(c, l + 46, top + 44, w - 92, 2.5f, rgb(0x6B3B38)); c.beginPath(); c.moveTo(cx - 26, top + 44); c.lineTo(cx - 24, top + 19); c.lineTo(cx - 1, top + 21); c.lineTo(cx - 1, top + 44); c.closePath(); c.fillColor(rgb(0xF2E8D3)); c.fill(); c.beginPath(); c.moveTo(cx + 1, top + 44); c.lineTo(cx + 1, top + 21); c.lineTo(cx + 24, top + 19); c.lineTo(cx + 26, top + 44); c.closePath(); c.fillColor(rgb(0xE2D6BE)); c.fill();
        // keybed with the keys that are sounding
        box(c, l - 7, top + 56, w + 14, 5, rgb(0x1C0D0F)); box(c, l, top + 59, w, 5.5f, rgb(kIvory)); const float kw = w / 88;
        for (int k = 21; k <= 108; ++k) { if (isBlack(k)) box(c, l + (k - 21) * kw, top + 59, kw * .95f, 3.4f, rgb(0x1C0D0F)); if (lv[k] > .01f) box(c, l + (k - 21) * kw - .4f, top + 59, kw + .8f, 5.5f, rgb(0xE9A02C, std::min(1.f, .35f + lv[k]))); }
        box(c, l - 7, top + 64.5f, w + 14, 7, rgb(kPianoLit)); box(c, l - 5, top + 71, 9, h - 71, rgb(0x371C1D)); box(c, l + w - 4, top + 71, 9, h - 71, rgb(0x371C1D));
        c.beginPath(); c.roundedRect(l + 14, top + 78, w - 28, 26, 2); c.strokeColor(rgb(0x4F2A2A)); c.stroke();
        for (int i = -1; i <= 1; ++i) { const bool down = i == 0 ? val[kFelt] > .5f : i == 1 && sustained; box(c, cx + i * 9 - 2, base - (down ? 8 : 11), 4, 9, rgb(down ? kLamp : 0xC79A4B)); }
        // stool
        box(c, cx - 23, base - 24, 46, 6, rgb(0x8C3F33)); box(c, cx - 20, base - 18, 4, 25, rgb(0x1F0F10)); box(c, cx + 16, base - 18, 4, 25, rgb(0x1F0F10));
        // lamp
        const float ly = top - 4; box(c, lampX - 9, ly - 3, 18, 3, rgb(0xC79A4B)); box(c, lampX - 1.2f, ly - 26, 2.4f, 24, rgb(0xC79A4B));
        c.beginPath(); c.moveTo(lampX - 8, lampY + 1); c.lineTo(lampX + 8, lampY + 1); c.lineTo(lampX + 17, ly - 21); c.lineTo(lampX - 17, ly - 21); c.closePath(); c.fillColor(rgb(0xF7D98C)); c.fill();
        c.beginPath(); c.rect(lampX - 60, lampY - 50, 120, 120); c.fillPaint(c.radialGradient(lampX, lampY + 12, 4, 46, rgb(0xFFF3CC, .25f + .45f * glow), rgb(0xFFF3CC, 0))); c.fill();
    }
    void knob(Canvas& c, int i) {
        const float x = knobX(i), y = kKnobY, r = 25, n = norm(i, val[i]), a0 = (float)M_PI * .75f, a = a0 + n * (float)M_PI * 1.5f; const bool on = hot == i || drag == i;
        c.beginPath(); c.circle(x, y + 5, r + 5); c.fillPaint(c.radialGradient(x, y + 5, r * .7f, r + 6, rgb(0x1C0B0A, .55f), rgb(0x1C0B0A, 0))); c.fill();
        c.roundCaps(true); c.strokeWidth(3); c.beginPath(); c.arc(x, y, r + 7, a0, a0 + (float)M_PI * 1.5f); c.strokeColor(rgb(0x2B1210, .75f)); c.stroke();
        const float from = kParams[i].min < 0 && i == kTone ? a0 + (float)M_PI * .75f : a0;
        if (std::fabs(a - from) > .02f) { c.beginPath(); c.arc(x, y, r + 7, std::min(a, from), std::max(a, from)); c.strokeColor(rgb(kLamp)); c.stroke(); }
        c.beginPath(); c.circle(x, y, r); c.fillPaint(c.linearGradient(x, y - r, x, y + r, rgb(0xFFF8E8), rgb(0xDCCBAC))); c.fill(); c.beginPath(); c.circle(x, y, r - 5); c.fillPaint(c.linearGradient(x, y - r, x, y + r, rgb(0xE6D8BD), rgb(0xFAF0DC))); c.fill();
        c.beginPath(); c.moveTo(x + std::cos(a) * 9, y + std::sin(a) * 9); c.lineTo(x + std::cos(a) * (r - 4), y + std::sin(a) * (r - 4)); c.strokeWidth(3.2f); c.strokeColor(rgb(kPiano)); c.stroke(); c.roundCaps(false);
        char b[40]; if (on) format(i, val[i], b, sizeof b); c.font(label, 12.5f, true); c.fillColor(on ? rgb(kLamp) : rgb(kIvory)); c.text(x, y + 53, on ? b : kParams[i].name);
    }
    void keys(Canvas& c) {
        const float w = W / 52, h = H - kKeysY; box(c, 0, kKeysY - 5, W, h + 5, rgb(0x1C0D0F));
        for (int q = 21; q <= 108; ++q) if (!isBlack(q)) { c.beginPath(); c.roundedRect(whiteX(q) + .6f, kKeysY - 4, w - 1.2f, h + 1, 2.5f); c.fillColor(rgb(kIvory)); c.fill(); }
        box(c, 0, kKeysY - 5, W, 5, rgb(0x1C0D0F));
        for (int q = 21; q <= 108; ++q) if (isBlack(q)) { c.beginPath(); c.roundedRect(whiteX(q) - w * .3f, kKeysY - 3, w * .6f, 37, 2); c.fillColor(rgb(0x241416)); c.fill(); }
    }
    void litKeys(Canvas& c) {
        const float w = W / 52, h = H - kKeysY; auto black = [&](int q) { c.beginPath(); c.roundedRect(whiteX(q) - w * .3f, kKeysY - 3, w * .6f, 37, 2); c.fillColor(rgb(0x241416)); c.fill(); if (lv[q] > .01f) { c.fillColor(rgb(0xD98A1F, std::min(1.f, .3f + lv[q]))); c.fill(); } };
        for (int q = 21; q <= 108; ++q) if (!isBlack(q) && lv[q] > .01f) { c.beginPath(); c.roundedRect(whiteX(q) + .6f, kKeysY, w - 1.2f, h - 3, 2.5f); c.fillColor(rgb(0xEFA93A, std::min(1.f, .3f + lv[q]))); c.fill(); if (q > 21 && isBlack(q - 1)) black(q - 1); if (q < 108 && isBlack(q + 1)) black(q + 1); }
        for (int q = 21; q <= 108; ++q) if (isBlack(q) && lv[q] > .01f) black(q);
    }
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UprightPianoUI)
};
UI* createUI() { return new UprightPianoUI(); }
END_NAMESPACE_DISTRHO
