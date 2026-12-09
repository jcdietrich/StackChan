/*
 * DeskRobotAvatar — swappable StackChan Avatar skin adapted from
 * cgro00/desk-robot (MIT License) for M5Stack CoreS3 320x240 RGB565 LVGL.
 */
#include "desk_robot.h"
#include "../default/default.h"
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <strings.h>

using namespace uitk::lvgl_cpp;
using namespace stackchan::avatar;

namespace {

// Logical grid: 128x80 (desk-robot's 128x64 centered vertically with +8 px
// breathing room top/bottom so tall flourishes and mouth never clip).
// Rendered 2x to a 256x160 RGB565 LVGL canvas centered on the 320x240 screen.
constexpr int kLogicalW   = 128;
constexpr int kLogicalH   = 80;
constexpr int kFaceH      = 64;
constexpr int kYOffset    = (kLogicalH - kFaceH) / 2;  // 8
constexpr int kScale      = 2;
constexpr int kCanvasW    = kLogicalW * kScale;        // 256
constexpr int kCanvasH    = kLogicalH * kScale;        // 160
constexpr uint32_t kFrameIntervalMs = 33;              // ~30 FPS

inline uint16_t rgb565(uint32_t hex)
{
    return lv_color_to_u16(lv_color_hex(hex));
}

// Color-accented palette
constexpr uint32_t kHexBg       = 0x000000;
constexpr uint32_t kHexEye      = 0xEEF9FF;  // crisp ice-white
constexpr uint32_t kHexPupil    = 0x090D14;  // deep dark pupil
constexpr uint32_t kHexGlint    = 0xFFFFFF;  // bright highlight
constexpr uint32_t kHexMouth    = 0xDCEEF8;  // soft white mouth
constexpr uint32_t kHexBlush    = 0xFF7AA8;  // rosy pink
constexpr uint32_t kHexHeart    = 0xFF4D79;  // bright heart pink-red
constexpr uint32_t kHexTear     = 0x4CC9F0;  // sky blue
constexpr uint32_t kHexSteam    = 0xFF7B33;  // fiery orange
constexpr uint32_t kHexPop      = 0xFFD166;  // amber gold
constexpr uint32_t kHexSparkle  = 0xFFE066;  // golden yellow
constexpr uint32_t kHexQuestion = 0x72EFDD;  // mint cyan
constexpr uint32_t kHexDots     = 0xA0C4FF;  // soft periwinkle
constexpr uint32_t kHexZed      = 0x90A4AE;  // sleepy blue-grey

const char* const kBang[] = {
    "###", "###", "###", "###", "###", "###", "###", "...", "###", "###",
};
const char* const kQuestion[] = {
    ".#####.", "##...##", "##...##", ".....##", "....##.", "...##..",
    "..##...", "..##...", ".......", "..##...", "..##...",
};
const char* const kHeart[] = {
    ".##.##.", "#######", "#######", ".#####.", "..###..", "...#...",
};

inline uint32_t nowMs()
{
    return static_cast<uint32_t>(esp_timer_get_time() / 1000ULL);
}

inline int randRange(int lo, int hi_exclusive)
{
    if (hi_exclusive <= lo) {
        return lo;
    }
    return lo + static_cast<int>(esp_random() % static_cast<uint32_t>(hi_exclusive - lo));
}

inline float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

inline float approach(float cur, float target, float factor)
{
    return cur + (target - cur) * factor;
}

void morphShape(DeskEyeShape& c, const DeskEyeShape& t, float f)
{
    c.w     = approach(c.w, t.w, f);
    c.h     = approach(c.h, t.h, f);
    c.rt    = approach(c.rt, t.rt, f);
    c.rb    = approach(c.rb, t.rb, f);
    c.st    = approach(c.st, t.st, f);
    c.sb    = approach(c.sb, t.sb, f);
    c.lid   = approach(c.lid, t.lid, f);
    c.cheek = approach(c.cheek, t.cheek, f);
    c.dx    = approach(c.dx, t.dx, f);
    c.dy    = approach(c.dy, t.dy, f);
}

DeskEyeShape makeEye(float w, float h, float rt, float rb, float st = 0.0f, float sb = 0.0f,
                     float lid = 0.0f, float cheek = 0.0f, float dx = 0.0f, float dy = 0.0f)
{
    DeskEyeShape e;
    e.w     = w;
    e.h     = h;
    e.rt    = rt;
    e.rb    = rb;
    e.st    = st;
    e.sb    = sb;
    e.lid   = lid;
    e.cheek = cheek;
    e.dx    = dx;
    e.dy    = dy;
    return e;
}

DeskEmotionLook makeLook(const DeskEyeShape& e, uint16_t fx = 0, float pop = 0.12f,
                         float gx = 0.0f, float gy = 0.0f, float smile = 0.0f)
{
    DeskEmotionLook l;
    l.l     = e;
    l.r     = e;
    l.fx    = fx;
    l.pop   = pop;
    l.gazeX = gx;
    l.gazeY = gy;
    l.smile = smile;
    return l;
}

void buildRockyPack(DeskFacePack& p)
{
    p         = DeskFacePack();
    p.name    = "rocky";
    p.gap     = 16.0f;
    p.y       = 0.0f;
    p.cyclops = false;
    p.outline = false;
    p.glint   = true;
    p.mouth   = 0;

    using E = DeskEmotion;
    auto& L = p.looks;
    L[(int)E::Neutral]     = makeLook(makeEye(34, 34, 12, 12));
    L[(int)E::Happy]       = makeLook(makeEye(36, 36, 12, 12, 0, 0, 0, 16), DESK_FX_BLUSH);
    L[(int)E::Sad]         = makeLook(makeEye(32, 26, 10, 10, -9, 0, 4), DESK_FX_TEAR);
    L[(int)E::Angry]       = makeLook(makeEye(34, 24, 8, 8, 10), DESK_FX_STEAM | DESK_FX_SHAKE);
    L[(int)E::Surprised]   = makeLook(makeEye(38, 44, 19, 19), DESK_FX_POP, 0.30f);
    L[(int)E::Sleepy]      = makeLook(makeEye(34, 26, 10, 10, 0, 0, 14));
    L[(int)E::Thinking]    = makeLook(makeEye(30, 30, 11, 11, 0, 0, 5), DESK_FX_DOTS, 0.12f, 7, -5);
    L[(int)E::Curious]     = makeLook(makeEye(30, 30, 11, 11), 0, 0.15f, -5, -3);
    L[(int)E::Curious].r   = makeEye(38, 40, 15, 15, 0, 0, 0, 0, 0, -2);
    L[(int)E::Skeptical]   = makeLook(makeEye(34, 38, 13, 12, -3), 0, 0.12f, 4, 0);
    L[(int)E::Skeptical].r = makeEye(34, 34, 12, 12, 0, 0, 17);
    L[(int)E::Excited]     = makeLook(makeEye(38, 40, 16, 16, 0, 0, 0, 10), DESK_FX_SPARKLE | DESK_FX_BOUNCE, 0.25f);
    L[(int)E::Love]        = makeLook(makeEye(36, 34, 14, 14, 0, 0, 0, 12), DESK_FX_HEARTS | DESK_FX_BLUSH, 0.20f);
    L[(int)E::Confused]    = makeLook(makeEye(32, 36, 13, 12, -5), DESK_FX_QUESTION | DESK_FX_WOBBLE);
    L[(int)E::Confused].r  = makeEye(28, 24, 10, 10, 4, 0, 0, 0, 0, 4);
    p.asleep               = makeEye(30, 3, 1, 1);
}

void buildBeanPack(DeskFacePack& p)
{
    p         = DeskFacePack();
    p.name    = "bean";
    p.gap     = 36.0f;
    p.y       = -4.0f;
    p.cyclops = false;
    p.outline = false;
    p.glint   = true;
    p.mouth   = 1;  // always

    using E = DeskEmotion;
    auto& L = p.looks;
    L[(int)E::Neutral]     = makeLook(makeEye(18, 22, 9, 9), 0, 0.12f, 0, 0, 2);
    L[(int)E::Happy]       = makeLook(makeEye(20, 20, 10, 10, 0, 0, 0, 10), DESK_FX_BLUSH, 0.12f, 0, 0, 4);
    L[(int)E::Sad]         = makeLook(makeEye(18, 18, 9, 9, -5), DESK_FX_TEAR, 0.12f, 0, 0, -3);
    L[(int)E::Angry]       = makeLook(makeEye(18, 16, 6, 8, 7), DESK_FX_STEAM, 0.12f, 0, 0, -2);
    L[(int)E::Surprised]   = makeLook(makeEye(22, 26, 11, 11), DESK_FX_POP, 0.35f, 0, 0, 0);
    L[(int)E::Sleepy]      = makeLook(makeEye(18, 22, 9, 9, 0, 0, 12), 0, 0.12f, 0, 0, 1);
    L[(int)E::Thinking]    = makeLook(makeEye(16, 20, 8, 8, 0, 0, 4), DESK_FX_DOTS, 0.12f, 6, -4, 0);
    L[(int)E::Curious]     = makeLook(makeEye(16, 20, 8, 8), 0, 0.12f, -5, -3, 1);
    L[(int)E::Curious].r   = makeEye(22, 26, 11, 11, 0, 0, 0, 0, 0, -2);
    L[(int)E::Skeptical]   = makeLook(makeEye(18, 24, 9, 9, -3), 0, 0.12f, 4, 0, -1);
    L[(int)E::Skeptical].r = makeEye(18, 22, 9, 9, 0, 0, 11);
    L[(int)E::Excited]     = makeLook(makeEye(22, 24, 11, 11, 0, 0, 0, 8), DESK_FX_SPARKLE | DESK_FX_BOUNCE, 0.25f, 0, 0, 5);
    L[(int)E::Love]        = makeLook(makeEye(20, 20, 10, 10, 0, 0, 0, 9), DESK_FX_HEARTS | DESK_FX_BLUSH, 0.20f, 0, 0, 4);
    L[(int)E::Confused]    = makeLook(makeEye(18, 24, 9, 9, -4), DESK_FX_QUESTION | DESK_FX_WOBBLE, 0.12f, 0, 0, -2);
    L[(int)E::Confused].r  = makeEye(16, 16, 8, 8, 0, 0, 0, 0, 0, 4);
    p.asleep               = makeEye(18, 3, 1, 1);
}

void buildBlockyPack(DeskFacePack& p)
{
    p         = DeskFacePack();
    p.name    = "blocky";
    p.gap     = 12.0f;
    p.y       = -2.0f;
    p.cyclops = false;
    p.outline = false;
    p.glint   = false;
    p.mouth   = 0;

    using E = DeskEmotion;
    auto& L = p.looks;
    L[(int)E::Neutral]     = makeLook(makeEye(40, 40, 8, 8));
    L[(int)E::Happy]       = makeLook(makeEye(42, 40, 10, 10, 0, 0, 0, 22));
    L[(int)E::Sad]         = makeLook(makeEye(38, 30, 8, 8, -10, 0, 2), DESK_FX_TEAR);
    L[(int)E::Angry]       = makeLook(makeEye(40, 28, 5, 8, 14), DESK_FX_SHAKE);
    L[(int)E::Surprised]   = makeLook(makeEye(44, 48, 12, 12), DESK_FX_POP, 0.30f);
    L[(int)E::Sleepy]      = makeLook(makeEye(40, 34, 8, 8, 0, 0, 20));
    L[(int)E::Thinking]    = makeLook(makeEye(36, 36, 8, 8, 0, 0, 8), DESK_FX_DOTS, 0.12f, 8, -5);
    L[(int)E::Curious]     = makeLook(makeEye(36, 36, 8, 8), 0, 0.12f, -6, -3);
    L[(int)E::Curious].r   = makeEye(44, 44, 10, 10, 0, 0, 0, 0, 0, -3);
    L[(int)E::Skeptical]   = makeLook(makeEye(40, 42, 8, 8, -4), 0, 0.12f, 5, 0);
    L[(int)E::Skeptical].r = makeEye(40, 40, 8, 8, 0, 0, 20);
    L[(int)E::Excited]     = makeLook(makeEye(44, 44, 12, 12, 0, 0, 0, 12), DESK_FX_SPARKLE | DESK_FX_BOUNCE, 0.25f);
    L[(int)E::Love]        = makeLook(makeEye(42, 38, 12, 12, 0, 0, 0, 14), DESK_FX_HEARTS, 0.20f);
    L[(int)E::Confused]    = makeLook(makeEye(38, 42, 8, 8, -6), DESK_FX_QUESTION | DESK_FX_WOBBLE);
    L[(int)E::Confused].r  = makeEye(34, 28, 8, 8, 5, 0, 0, 0, 0, 5);
    p.asleep               = makeEye(40, 4, 2, 2);
}

void buildVisorPack(DeskFacePack& p)
{
    p         = DeskFacePack();
    p.name    = "visor";
    p.gap     = 0.0f;
    p.y       = -2.0f;
    p.cyclops = true;
    p.outline = false;
    p.glint   = false;
    p.mouth   = 0;

    using E = DeskEmotion;
    auto& L = p.looks;
    L[(int)E::Neutral]   = makeLook(makeEye(84, 18, 9, 9));
    L[(int)E::Happy]     = makeLook(makeEye(84, 22, 11, 11, 0, 0, 0, 12));
    L[(int)E::Sad]       = makeLook(makeEye(76, 16, 8, 8, -6), DESK_FX_TEAR);
    L[(int)E::Angry]     = makeLook(makeEye(84, 14, 6, 7, 8), DESK_FX_STEAM | DESK_FX_SHAKE);
    L[(int)E::Surprised] = makeLook(makeEye(88, 28, 14, 14), DESK_FX_POP, 0.30f);
    L[(int)E::Sleepy]    = makeLook(makeEye(84, 18, 9, 9, 0, 0, 9));
    L[(int)E::Thinking]  = makeLook(makeEye(70, 14, 7, 7), DESK_FX_DOTS, 0.12f, 10, -4);
    L[(int)E::Curious]   = makeLook(makeEye(74, 22, 11, 11, -3), 0, 0.12f, -8, -3);
    L[(int)E::Skeptical] = makeLook(makeEye(84, 18, 9, 9, 6, 0, 4), 0, 0.12f, 6, 0);
    L[(int)E::Excited]   = makeLook(makeEye(90, 24, 12, 12, 0, 0, 0, 8), DESK_FX_SPARKLE | DESK_FX_BOUNCE, 0.25f);
    L[(int)E::Love]      = makeLook(makeEye(80, 22, 11, 11, 0, 0, 0, 10), DESK_FX_HEARTS, 0.20f);
    L[(int)E::Confused]  = makeLook(makeEye(80, 18, 9, 9, -5), DESK_FX_QUESTION | DESK_FX_WOBBLE);
    p.asleep             = makeEye(80, 3, 1, 1);
}

struct Geo {
    float cx, w, left, right, top, bot, rt, rb, st, sb, lid, cheek;
    int inner;
};

bool inEye(const Geo& g, float x, float y)
{
    if (x < g.left || x >= g.right || y < g.top || y >= g.bot) {
        return false;
    }
    float u      = (x - g.cx) / (g.w * 0.5f) * g.inner;
    float topCut = g.st >= 0.0f ? g.st * (u + 1.0f) * 0.5f : -g.st * (1.0f - u) * 0.5f;
    float botCut = g.sb >= 0.0f ? g.sb * (u + 1.0f) * 0.5f : -g.sb * (1.0f - u) * 0.5f;
    float hh     = g.bot - g.top;
    float yy     = y - topCut * (g.bot - y) / hh + botCut * (y - g.top) / hh;
    if (yy < g.top + g.lid || yy >= g.bot) {
        return false;
    }
    if (yy < g.top + g.rt) {
        float qx = clampf(x, g.left + g.rt, g.right - g.rt);
        float dx = x - qx;
        float dy = yy - (g.top + g.rt);
        if (dx * dx + dy * dy > g.rt * g.rt) {
            return false;
        }
    }
    if (yy > g.bot - g.rb) {
        float qx = clampf(x, g.left + g.rb, g.right - g.rb);
        float dx = x - qx;
        float dy = yy - (g.bot - g.rb);
        if (dx * dx + dy * dy > g.rb * g.rb) {
            return false;
        }
    }
    if (g.cheek > 0.5f) {
        float rr  = g.w;
        float ccy = g.bot + rr - g.cheek;
        float dx  = x - g.cx;
        float dy  = y - ccy;
        if (dx * dx + dy * dy < rr * rr) {
            return false;
        }
    }
    return true;
}

// Thin Feature shims so existing modifiers (SpeakingModifier, BlinkModifier,
// BreathModifier) work cleanly without crashing or fighting DeskRobotAvatar.
class DeskEyeShim : public Feature {
public:
    DeskEyeShim() { _weight = 100; }
};

class DeskMouthShim : public Feature {
public:
    explicit DeskMouthShim(DeskRobotAvatar* owner) : _owner(owner) {}

    void setWeight(int weight) override
    {
        Feature::setWeight(weight);
        if (_owner) {
            _owner->setTalkingLevel(static_cast<float>(_weight) / 100.0f);
        }
    }

private:
    DeskRobotAvatar* _owner;
};

}  // namespace

DeskRobotAvatar::~DeskRobotAvatar()
{
    // Destroy child elements and LVGL canvas before freeing the pixel buffer.
    _key_elements.leftEye.reset();
    _key_elements.rightEye.reset();
    _key_elements.mouth.reset();
    _key_elements.speechBubble.reset();
    _panel.reset();
    _canvas = nullptr;
    if (_canvas_buf) {
        heap_caps_free(_canvas_buf);
        _canvas_buf = nullptr;
    }
}

void DeskRobotAvatar::init(lv_obj_t* parent, const char* pack_name, const lv_font_t* font)
{
    _panel = std::make_unique<Container>(parent);
    _panel->align(LV_ALIGN_CENTER, 0, 0);
    _panel->setSize(320, 240);
    _panel->setRadius(0);
    _panel->setBorderWidth(0);
    _panel->setBgColor(lv_color_black());
    _panel->removeFlag(LV_OBJ_FLAG_SCROLLABLE);

    const size_t buf_bytes = static_cast<size_t>(kCanvasW) * kCanvasH * sizeof(uint16_t);
    _canvas_buf = static_cast<uint16_t*>(heap_caps_malloc(buf_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!_canvas_buf) {
        _canvas_buf = static_cast<uint16_t*>(heap_caps_malloc(buf_bytes, MALLOC_CAP_DEFAULT));
    }

    if (_canvas_buf) {
        std::memset(_canvas_buf, 0, buf_bytes);
        _canvas = lv_canvas_create(_panel->get());
        lv_canvas_set_buffer(_canvas, _canvas_buf, kCanvasW, kCanvasH, LV_COLOR_FORMAT_RGB565);
        lv_obj_align(_canvas, LV_ALIGN_CENTER, 0, 0);
        lv_obj_clear_flag(_canvas, LV_OBJ_FLAG_CLICKABLE);
    }

    _key_elements.leftEye  = std::make_unique<DeskEyeShim>();
    _key_elements.rightEye = std::make_unique<DeskEyeShim>();
    _key_elements.mouth    = std::make_unique<DeskMouthShim>(this);
    _key_elements.speechBubble =
        std::make_unique<DefaultSpeechBubble>(_panel->get(), lv_color_white(), lv_color_black(), font);

    if (!setPack(pack_name)) {
        buildRockyPack(_pack);
    }
    _cur_l = _pack.looks[0].l;
    _cur_r = _pack.looks[0].r;

    const uint32_t t = nowMs();
    _blink_amount    = 1.0f;  // eyes open smoothly on boot
    _blink_closing   = false;
    _next_blink      = t + 2600;
    _next_saccade    = t + 1400;
    _next_pupil      = t + 900;
    _next_squint     = t + 9000;
    _last_step_ms    = 0;

    render(t);
}

Container* DeskRobotAvatar::getPanel() const
{
    return _panel ? _panel.get() : nullptr;
}

bool DeskRobotAvatar::setPack(const char* pack_name)
{
    if (!pack_name || strcasecmp(pack_name, "rocky") == 0) {
        buildRockyPack(_pack);
    } else if (strcasecmp(pack_name, "bean") == 0) {
        buildBeanPack(_pack);
    } else if (strcasecmp(pack_name, "blocky") == 0) {
        buildBlockyPack(_pack);
    } else if (strcasecmp(pack_name, "visor") == 0) {
        buildVisorPack(_pack);
    } else {
        return false;
    }

    const DeskEmotion cur = _desk_emotion;
    _desk_emotion         = DeskEmotion::COUNT;
    setDeskEmotion(cur);
    return true;
}

void DeskRobotAvatar::setEmotion(const Emotion& emotion)
{
    Avatar::setEmotion(emotion);
    switch (emotion) {
        case Emotion::Neutral:  setDeskEmotion(DeskEmotion::Neutral); break;
        case Emotion::Happy:    setDeskEmotion(DeskEmotion::Happy); break;
        case Emotion::Angry:    setDeskEmotion(DeskEmotion::Angry); break;
        case Emotion::Sad:      setDeskEmotion(DeskEmotion::Sad); break;
        case Emotion::Doubt:    setDeskEmotion(DeskEmotion::Thinking); break;
        case Emotion::Sleepy:   setDeskEmotion(DeskEmotion::Sleepy); break;
        case Emotion::Surprise: setDeskEmotion(DeskEmotion::Surprised); break;
        case Emotion::Love:     setDeskEmotion(DeskEmotion::Love); break;
        default:                setDeskEmotion(DeskEmotion::Neutral); break;
    }
}

bool DeskRobotAvatar::setEmotionByName(const char* name)
{
    if (!name) {
        return false;
    }
    if (strcasecmp(name, "neutral") == 0) {
        Avatar::setEmotion(Emotion::Neutral);
        setDeskEmotion(DeskEmotion::Neutral);
    } else if (strcasecmp(name, "happy") == 0) {
        Avatar::setEmotion(Emotion::Happy);
        setDeskEmotion(DeskEmotion::Happy);
    } else if (strcasecmp(name, "laughing") == 0 || strcasecmp(name, "excited") == 0) {
        Avatar::setEmotion(Emotion::Happy);
        setDeskEmotion(DeskEmotion::Excited);
    } else if (strcasecmp(name, "sad") == 0 || strcasecmp(name, "crying") == 0) {
        Avatar::setEmotion(Emotion::Sad);
        setDeskEmotion(DeskEmotion::Sad);
    } else if (strcasecmp(name, "angry") == 0) {
        Avatar::setEmotion(Emotion::Angry);
        setDeskEmotion(DeskEmotion::Angry);
    } else if (strcasecmp(name, "surprised") == 0) {
        Avatar::setEmotion(Emotion::Surprise);
        setDeskEmotion(DeskEmotion::Surprised);
    } else if (strcasecmp(name, "sleepy") == 0) {
        Avatar::setEmotion(Emotion::Sleepy);
        setDeskEmotion(DeskEmotion::Sleepy);
    } else if (strcasecmp(name, "thinking") == 0) {
        Avatar::setEmotion(Emotion::Doubt);
        setDeskEmotion(DeskEmotion::Thinking);
    } else if (strcasecmp(name, "curious") == 0) {
        Avatar::setEmotion(Emotion::Doubt);
        setDeskEmotion(DeskEmotion::Curious);
    } else if (strcasecmp(name, "doubtful") == 0 || strcasecmp(name, "skeptical") == 0) {
        Avatar::setEmotion(Emotion::Doubt);
        setDeskEmotion(DeskEmotion::Skeptical);
    } else if (strcasecmp(name, "loving") == 0 || strcasecmp(name, "love") == 0) {
        Avatar::setEmotion(Emotion::Love);
        setDeskEmotion(DeskEmotion::Love);
    } else if (strcasecmp(name, "confused") == 0) {
        Avatar::setEmotion(Emotion::Doubt);
        setDeskEmotion(DeskEmotion::Confused);
    } else {
        return false;
    }
    return true;
}

void DeskRobotAvatar::setDeskEmotion(DeskEmotion e)
{
    if (e >= DeskEmotion::COUNT) {
        return;
    }
    const uint32_t t = nowMs();
    const bool want_sleep = (e == DeskEmotion::Sleepy);
    if (want_sleep != _asleep) {
        _asleep = want_sleep;
        if (_asleep) {
            for (auto& z : _zeds) z.alive = false;
            _next_zed      = t + 800;
            _next_twitch   = t + static_cast<uint32_t>(randRange(5000, 9000));
            _gaze_target_x = 0.0f;
            _gaze_target_y = 0.0f;
        } else {
            _pop          = 1.0f;
            _blink_amount = 0.0f;
        }
    }

    if (e != _desk_emotion) {
        _pop              = 1.0f;
        _emotion_since_ms = t;
        _tear_y           = -1.0f;
        _next_tear        = t + 1400;
        _think_dots       = 0;
        _next_dot         = t + 350;
        for (auto& h : _hearts) h.alive = false;
        _next_heart = t + 200;
    }
    _desk_emotion = e;

    const DeskEmotionLook& look = _pack.looks[static_cast<int>(e)];
    _gaze_target_x              = look.gazeX;
    _gaze_target_y              = look.gazeY;
}

void DeskRobotAvatar::setTalkingLevel(float level)
{
    _mouth_level = clampf(level, 0.0f, 1.0f);
    _talking     = (_mouth_level > 0.04f);
}

void DeskRobotAvatar::triggerBlink()
{
    _blink_closing = true;
}

void DeskRobotAvatar::update()
{
    Avatar::update();
    if (!_canvas || !_canvas_buf) {
        return;
    }
    const uint32_t t = nowMs();
    if (_last_step_ms != 0 && (t - _last_step_ms) < kFrameIntervalMs) {
        return;
    }
    _last_step_ms = t;
    stepAnimation(t);
    render(t);
}

void DeskRobotAvatar::stepAnimation(uint32_t t)
{
    _frame++;
    const DeskEmotionLook& look = _pack.looks[static_cast<int>(_desk_emotion)];

    const float f = _asleep ? 0.12f : 0.25f;
    morphShape(_cur_l, _asleep ? _pack.asleep : look.l, f);
    morphShape(_cur_r, _asleep ? _pack.asleep : look.r, f);
    _smile = approach(_smile, _asleep ? 0.0f : look.smile, f);

    _pop *= 0.82f;
    _squint *= 0.85f;

    if (_asleep) {
        _breath += 0.035f;
        _blink_amount  = 0.0f;
        _blink_closing = false;
        _twitch *= 0.80f;
        if (t >= _next_twitch) {
            _twitch      = 1.0f;
            _next_twitch = t + static_cast<uint32_t>(randRange(6000, 12000));
        }
        if (t >= _next_zed) {
            for (auto& z : _zeds) {
                if (!z.alive) {
                    z.alive = true;
                    z.age   = 0.0f;
                    z.x     = std::fmin(_pack.cyclops
                                            ? kLogicalW * 0.5f + _cur_l.w * 0.5f + 2.0f
                                            : kLogicalW * 0.5f + _pack.gap * 0.5f + _cur_l.w + 2.0f,
                                        108.0f);
                    z.y     = kFaceH * 0.5f - 6.0f;
                    break;
                }
            }
            _next_zed = t + static_cast<uint32_t>(randRange(1100, 1700));
        }
        for (auto& z : _zeds) {
            if (!z.alive) continue;
            z.age += 0.012f;
            z.y -= 0.32f;
            z.x += 0.22f;
            if (z.age >= 1.0f || z.y < -8.0f) z.alive = false;
        }
        _gaze_x = approach(_gaze_x, 0.0f, 0.2f);
        _gaze_y = approach(_gaze_y, 0.0f, 0.2f);
        _mouth  = approach(_mouth, 0.0f, 0.3f);
        return;
    }

    // Blink
    if (_blink_closing) {
        _blink_amount += 0.45f;
        if (_blink_amount >= 1.0f) {
            _blink_amount  = 1.0f;
            _blink_closing = false;
        }
    } else if (_blink_amount > 0.0f) {
        _blink_amount = std::max(0.0f, _blink_amount - 0.28f);
    }

    // Idle life
    if (t >= _next_blink) {
        _blink_closing = true;
        _next_blink    = t + static_cast<uint32_t>(randRange(2200, 6000));
        if (randRange(0, 100) < 20) {
            _next_blink = t + 400;  // occasional double blink
        }
    }
    const bool looks_somewhere = (look.gazeX != 0.0f || look.gazeY != 0.0f);
    if (t >= _next_saccade && !looks_somewhere) {
        _gaze_target_x = static_cast<float>(randRange(-8, 9));
        _gaze_target_y = static_cast<float>(randRange(-4, 5));
        if (randRange(0, 100) < 40) {
            _gaze_target_x = 0.0f;
            _gaze_target_y = 0.0f;
        }
        _next_saccade = t + static_cast<uint32_t>(randRange(1200, 4000));
    }
    if (t >= _next_pupil) {
        if (randRange(0, 100) < 35) {
            _pupil_target_x = randRange(-25, 26) / 100.0f;
            _pupil_target_y = randRange(-20, 21) / 100.0f;
        } else {
            _pupil_target_x = randRange(-90, 91) / 100.0f;
            _pupil_target_y = randRange(-60, 61) / 100.0f;
        }
        _next_pupil = t + static_cast<uint32_t>(randRange(600, 2600));
    }
    if (t >= _next_squint && _desk_emotion == DeskEmotion::Neutral) {
        _squint      = 1.0f;
        _next_squint = t + static_cast<uint32_t>(randRange(8000, 16000));
    }

    // Flourishes
    if (look.fx & DESK_FX_TEAR) {
        if (_tear_y < 0.0f && t >= _next_tear) _tear_y = 0.0f;
        if (_tear_y >= 0.0f) {
            _tear_y += 0.7f;
            if (_tear_y > kFaceH + 6) {
                _tear_y    = -1.0f;
                _next_tear = t + static_cast<uint32_t>(randRange(2500, 5000));
            }
        }
    }
    if ((look.fx & DESK_FX_DOTS) && t >= _next_dot) {
        _think_dots = static_cast<uint8_t>((_think_dots + 1) % 4);
        _next_dot   = t + 420;
    }
    if ((look.fx & DESK_FX_HEARTS) && t >= _next_heart) {
        for (auto& h : _hearts) {
            if (!h.alive) {
                h.alive     = true;
                h.age       = 0.0f;
                _heart_side = !_heart_side;
                h.x         = _heart_side ? kLogicalW * 0.5f + _pack.gap * 0.5f + _cur_r.w + 2.0f
                                          : kLogicalW * 0.5f - _pack.gap * 0.5f - _cur_l.w - 9.0f;
                if (_pack.cyclops) {
                    h.x = _heart_side ? kLogicalW * 0.5f + _cur_l.w * 0.5f + 3.0f
                                      : kLogicalW * 0.5f - _cur_l.w * 0.5f - 10.0f;
                }
                h.y = kFaceH * 0.5f + 6.0f;
                break;
            }
        }
        _next_heart = t + static_cast<uint32_t>(randRange(600, 1000));
    }
    for (auto& h : _hearts) {
        if (!h.alive) continue;
        h.age += 0.015f;
        h.y -= 0.45f;
        if (h.age >= 1.0f || h.y < -6.0f) h.alive = false;
    }
    _jitter_x = ((look.fx & DESK_FX_SHAKE) && (_frame % 3 == 0)) ? randRange(-1, 2) : 0;

    // Mouth follows SpeakingModifier weight
    const float mouth_goal = _talking ? clampf(0.15f + _mouth_level * 0.85f, 0.15f, 1.0f) : 0.0f;
    _mouth                 = approach(_mouth, mouth_goal, _talking ? 0.5f : 0.3f);

    _gaze_x  = approach(_gaze_x, _gaze_target_x, 0.35f);
    _gaze_y  = approach(_gaze_y, _gaze_target_y, 0.35f);
    _pupil_x = approach(_pupil_x, _pupil_target_x, 0.50f);
    _pupil_y = approach(_pupil_y, _pupil_target_y, 0.50f);
}

void DeskRobotAvatar::clearCanvas()
{
    std::memset(_canvas_buf, 0, static_cast<size_t>(kCanvasW) * kCanvasH * sizeof(uint16_t));
}

void DeskRobotAvatar::dot(int x, int y, uint16_t color)
{
    const int ly = y + kYOffset;
    if (x < 0 || ly < 0 || x >= kLogicalW || ly >= kLogicalH) {
        return;
    }
    const int px = x * kScale;
    const int py = ly * kScale;
    uint16_t* r0 = _canvas_buf + py * kCanvasW + px;
    uint16_t* r1 = r0 + kCanvasW;
    r0[0]        = color;
    r0[1]        = color;
    r1[0]        = color;
    r1[1]        = color;
}

void DeskRobotAvatar::rect(int x, int y, int w, int h, uint16_t color)
{
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            dot(x + i, y + j, color);
        }
    }
}

void DeskRobotAvatar::roundBox(int x, int y, int w, int h, float r, uint16_t color)
{
    r = std::fmin(r, std::fmin(static_cast<float>(w), static_cast<float>(h)) * 0.5f);
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const float px = i + 0.5f;
            const float py = j + 0.5f;
            const float qx = clampf(px, r, w - r);
            const float qy = clampf(py, r, h - r);
            if ((px - qx) * (px - qx) + (py - qy) * (py - qy) <= r * r) {
                dot(x + i, y + j, color);
            }
        }
    }
}

void DeskRobotAvatar::line(int x0, int y0, int x1, int y1, uint16_t color)
{
    int dx  = std::abs(x1 - x0);
    int sx  = x0 < x1 ? 1 : -1;
    int dy  = -std::abs(y1 - y0);
    int sy  = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        dot(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void DeskRobotAvatar::disc(int cx, int cy, int r, uint16_t color)
{
    for (int j = -r; j <= r; ++j) {
        for (int i = -r; i <= r; ++i) {
            if (i * i + j * j <= r * r + r) {
                dot(cx + i, cy + j, color);
            }
        }
    }
}

void DeskRobotAvatar::glyph(const char* const* rows, int n, int x, int y, uint16_t color)
{
    for (int j = 0; j < n; ++j) {
        for (int i = 0; rows[j][i]; ++i) {
            if (rows[j][i] == '#') {
                dot(x + i, y + j, color);
            }
        }
    }
}

void DeskRobotAvatar::drawEye(const DeskEyeShape& e, float cx, float cy, int inner, float h_scale)
{
    float w = e.w;
    float h = e.h * h_scale * (1.0f - _blink_amount);
    if (h < 2.0f) h = 2.0f;

    Geo g;
    g.cx            = cx - inner * e.dx;
    const float ecy = cy + e.dy;
    g.w             = w;
    g.left          = g.cx - w * 0.5f;
    g.right         = g.cx + w * 0.5f;
    g.top           = ecy - h * 0.5f;
    g.bot           = ecy + h * 0.5f;
    g.rt            = std::fmax(0.0f, std::fmin(e.rt, std::fmin(w, h) * 0.5f));
    g.rb            = std::fmax(0.0f, std::fmin(e.rb, std::fmin(w, h) * 0.5f));
    g.st            = e.st;
    g.sb            = e.sb;
    g.lid           = e.lid;
    g.cheek         = e.cheek;
    g.inner         = inner;

    const uint16_t c_eye   = rgb565(kHexEye);
    const uint16_t c_pupil = rgb565(kHexPupil);
    const uint16_t c_glint = rgb565(kHexGlint);

    const int x0 = static_cast<int>(std::floor(g.left));
    const int x1 = static_cast<int>(std::ceil(g.right));
    const int y0 = static_cast<int>(std::floor(g.top));
    const int y1 = static_cast<int>(std::ceil(g.bot));
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const float px = x + 0.5f;
            const float py = y + 0.5f;
            bool on        = inEye(g, px, py);
            if (on && _pack.outline) {
                on = !(inEye(g, px - 2, py) && inEye(g, px + 2, py) && inEye(g, px, py - 2) && inEye(g, px, py + 2));
            }
            if (on) {
                dot(x, y, c_eye);
            }
        }
    }

    if (_pack.glint && h > 12.0f && !_asleep) {
        const float r = clampf(g.w * 0.14f, 3.0f, 6.0f);
        int top = -1, bot = -1;
        for (int y = y0; y < y1; ++y) {
            if (inEye(g, g.cx, y + 0.5f)) {
                if (top < 0) top = y;
                bot = y;
            }
        }
        if (top < 0) return;
        const float vcy = (top + bot + 1) * 0.5f;
        int left = -1, right = -1;
        for (int x = x0; x < x1; ++x) {
            if (inEye(g, x + 0.5f, vcy)) {
                if (left < 0) left = x;
                right = x;
            }
        }
        if (left < 0) return;
        const float vcx   = (left + right + 1) * 0.5f;
        const float roomX = std::fmax(0.0f, (right - left + 1) * 0.5f - r - 2.0f);
        const float roomY = std::fmax(0.0f, (bot - top + 1) * 0.5f - r - 1.5f);
        const float px    = clampf(_pupil_x + _gaze_x / 12.0f, -1.0f, 1.0f);
        const float py    = clampf(_pupil_y + _gaze_y / 8.0f, -1.0f, 1.0f);
        const float pcx   = vcx + px * roomX;
        const float pcy   = vcy + py * roomY;
        const uint16_t ink = _pack.outline ? c_eye : c_pupil;
        const int ri       = static_cast<int>(std::ceil(r));
        for (int y = static_cast<int>(std::floor(pcy)) - ri; y <= static_cast<int>(std::floor(pcy)) + ri; ++y) {
            for (int x = static_cast<int>(std::floor(pcx)) - ri; x <= static_cast<int>(std::floor(pcx)) + ri; ++x) {
                const float dx = x + 0.5f - pcx;
                const float dy = y + 0.5f - pcy;
                if (dx * dx + dy * dy <= r * r && inEye(g, x + 0.5f, y + 0.5f)) {
                    dot(x, y, ink);
                }
            }
        }
        if (!_pack.outline && r >= 4.0f) {
            const int hx = static_cast<int>(std::floor(pcx - r * 0.5f));
            const int hy = static_cast<int>(std::floor(pcy - r * 0.55f));
            if (inEye(g, hx + 0.5f, hy + 0.5f)) {
                rect(hx, hy, 2, 2, c_glint);
            }
        }
    }
}

void DeskRobotAvatar::drawMouth(int cx, int cy)
{
    const uint16_t c_mouth = rgb565(kHexMouth);
    const uint16_t c_bg    = rgb565(kHexBg);
    const int my0          = static_cast<int>(std::floor(cy + _cur_l.h * 0.5f));

    if (_mouth >= 0.05f && _pack.mouth != 2) {
        const int mh = 2 + static_cast<int>(std::floor(_mouth * 9.0f));
        const int mw = 20 + static_cast<int>(std::floor(_mouth * 8.0f));
        int my       = my0 + 4;
        if (my + mh > kFaceH + 4) my = kFaceH + 4 - mh;
        roundBox(cx - mw / 2, my, mw, mh, std::fmin(mh * 0.5f, 4.0f), c_mouth);
        if (mh > 6) {
            roundBox(cx - mw / 2 + 3, my + 2, mw - 6, mh - 4, 2.0f, c_bg);
        }
    } else if (_pack.mouth == 1) {
        const int mw = 14;
        const int my = std::min(my0 + 6, kFaceH);
        for (int i = 0; i <= mw; ++i) {
            const float t = (i - mw * 0.5f) / (mw * 0.5f);
            const int yy  = static_cast<int>(std::floor(my + _smile * (1.0f - t * t) + 0.5f));
            dot(cx - mw / 2 + i, yy, c_mouth);
            dot(cx - mw / 2 + i, yy + 1, c_mouth);
        }
    }
}

void DeskRobotAvatar::drawFlourishes(float left_outer, float right_outer, int eye_top, int eye_bottom, uint32_t t)
{
    const DeskEmotionLook& look = _pack.looks[static_cast<int>(_desk_emotion)];
    const uint16_t fx           = look.fx;
    const uint32_t since        = t - _emotion_since_ms;
    const int lo                = static_cast<int>(std::floor(left_outer));
    const int ro                = static_cast<int>(std::floor(right_outer));

    if ((fx & DESK_FX_POP) && since < 900) {
        glyph(kBang, 10, 116, 4, rgb565(kHexPop));
    }
    if (fx & DESK_FX_BLUSH) {
        const uint16_t c = rgb565(kHexBlush);
        for (int i = 0; i < 2; ++i) {
            const int lx = lo - 8 + i * 3;
            const int rx = ro + 3 + i * 3;
            line(lx, eye_bottom + 1, lx + 3, eye_bottom - 3, c);
            line(rx, eye_bottom + 1, rx + 3, eye_bottom - 3, c);
        }
    }
    if ((fx & DESK_FX_TEAR) && _tear_y >= 0.0f) {
        const uint16_t c = rgb565(kHexTear);
        const int tx     = ro - 3;
        const int ty     = eye_bottom + static_cast<int>(std::floor(_tear_y));
        disc(tx, ty, 2, c);
        line(tx, ty - 5, tx, ty - 2, c);
    }
    if (fx & DESK_FX_DOTS) {
        const uint16_t c = rgb565(kHexDots);
        for (int i = 0; i < _think_dots; ++i) {
            disc(kLogicalW - 26 + i * 8, 9, 2, c);
        }
    }
    if ((fx & DESK_FX_STEAM) && (_frame / 6) % 2 == 0) {
        const uint16_t c = rgb565(kHexSteam);
        line(lo - 4, eye_top - 4, lo - 2, eye_top - 9, c);
        line(ro + 4, eye_top - 4, ro + 2, eye_top - 9, c);
    }
    if (fx & DESK_FX_HEARTS) {
        const uint16_t c = rgb565(kHexHeart);
        for (const auto& h : _hearts) {
            if (!h.alive || (h.age > 0.8f && _frame % 2 == 0)) continue;
            glyph(kHeart, 6, static_cast<int>(std::floor(h.x)), static_cast<int>(std::floor(h.y)), c);
        }
    }
    if (fx & DESK_FX_QUESTION) {
        glyph(kQuestion, 11, 112, 3 + static_cast<int>(std::floor(std::sin(_frame * 0.15f) * 2.0f)),
              rgb565(kHexQuestion));
    }
    if (fx & DESK_FX_SPARKLE) {
        const uint16_t c = rgb565(kHexSparkle);
        const bool a     = (_frame / 5) % 2 == 0;
        const int pts[4] = {
            a ? lo - 6 : lo - 5,
            a ? eye_top + 3 : eye_bottom - 5,
            a ? ro + 6 : ro + 5,
            a ? eye_bottom - 4 : eye_top + 2,
        };
        for (int k = 0; k < 2; ++k) {
            const int x = pts[k * 2];
            const int y = pts[k * 2 + 1];
            line(x - 2, y, x + 2, y, c);
            line(x, y - 2, x, y + 2, c);
        }
    }
}

void DeskRobotAvatar::drawZeds()
{
    const uint16_t c = rgb565(kHexZed);
    for (const auto& z : _zeds) {
        if (!z.alive) continue;
        if (z.age > 0.8f && (_frame % 2 == 0)) continue;
        const int s = z.age < 0.33f ? 4 : (z.age < 0.66f ? 6 : 8);
        const int x = static_cast<int>(std::floor(z.x));
        const int y = static_cast<int>(std::floor(z.y)) - s;
        if (x < 0 || x >= kLogicalW - 4 || y < -kYOffset) continue;
        for (int b = 0; b < (s >= 8 ? 2 : 1); ++b) {
            line(x + b, y, x + s + b, y, c);
            line(x + s + b, y, x + b, y + s, c);
            line(x + b, y + s, x + s + b, y + s, c);
        }
    }
}

void DeskRobotAvatar::render(uint32_t t)
{
    if (!_canvas || !_canvas_buf) {
        return;
    }
    clearCanvas();

    const DeskEmotionLook& look = _pack.looks[static_cast<int>(_desk_emotion)];
    const bool lively           = !_asleep;

    float bob = _asleep ? std::sin(_breath) * 2.0f : -_mouth * 2.0f;
    if (lively && (look.fx & DESK_FX_BOUNCE)) {
        bob -= std::fabs(std::sin(_frame * 0.18f)) * 3.0f;
    }
    const float sway = (lively && (look.fx & DESK_FX_WOBBLE)) ? std::sin(_frame * 0.08f) * 3.0f : 0.0f;
    float cy         = kFaceH * 0.5f + _pack.y + _gaze_y + bob;
    if (_talking) cy -= 2.0f;
    const float gx = _gaze_x + _jitter_x + sway;

    float h_scale = 1.0f + _pop * look.pop;
    h_scale *= 1.0f - _squint * 0.4f;
    if (_asleep) h_scale += _twitch * 2.5f;

    float left_outer = 0.0f, right_outer = 0.0f;
    if (_pack.cyclops) {
        const float cx = kLogicalW * 0.5f + gx;
        drawEye(_cur_l, cx, cy, 1, h_scale);
        left_outer  = cx - _cur_l.dx - _cur_l.w * 0.5f;
        right_outer = cx - _cur_l.dx + _cur_l.w * 0.5f;
    } else {
        const float lcx = kLogicalW * 0.5f - _pack.gap * 0.5f - _cur_l.w * 0.5f + gx;
        const float rcx = kLogicalW * 0.5f + _pack.gap * 0.5f + _cur_r.w * 0.5f + gx;
        drawEye(_cur_l, lcx, cy, 1, h_scale);
        drawEye(_cur_r, rcx, cy, -1, h_scale);
        left_outer  = lcx - _cur_l.dx - _cur_l.w * 0.5f;
        right_outer = rcx + _cur_r.dx + _cur_r.w * 0.5f;
    }

    const int eye_top    = static_cast<int>(std::floor(cy - _cur_l.h * h_scale * 0.5f));
    const int eye_bottom = static_cast<int>(std::floor(cy + _cur_l.h * h_scale * 0.5f));
    if (_asleep) {
        drawZeds();
    } else {
        drawFlourishes(left_outer, right_outer, eye_top, eye_bottom, t);
        drawMouth(kLogicalW / 2 + static_cast<int>(std::floor(_gaze_x * 0.5f)), static_cast<int>(std::floor(cy)));
    }

    lv_obj_invalidate(_canvas);
}
