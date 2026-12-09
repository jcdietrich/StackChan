/*
 * DeskRobotAvatar — swappable StackChan Avatar skin adapted from
 * cgro00/desk-robot (MIT License) for M5Stack CoreS3 320x240 RGB565 LVGL.
 */
#pragma once

#include "../../avatar/avatar.h"
#include "../../avatar/elements/feature.h"
#include <lvgl.h>
#include <smooth_lvgl.hpp>
#include <cstdint>
#include <memory>

namespace stackchan::avatar {

enum class DeskEmotion : uint8_t {
    Neutral = 0,
    Happy,
    Sad,
    Angry,
    Surprised,
    Sleepy,
    Thinking,
    Curious,
    Skeptical,
    Excited,
    Love,
    Confused,
    COUNT,
};

struct DeskEyeShape {
    float w     = 34.0f;
    float h     = 34.0f;
    float rt    = 12.0f;
    float rb    = 12.0f;
    float st    = 0.0f;
    float sb    = 0.0f;
    float lid   = 0.0f;
    float cheek = 0.0f;
    float dx    = 0.0f;
    float dy    = 0.0f;
};

enum : uint16_t {
    DESK_FX_BLUSH    = 1 << 0,
    DESK_FX_TEAR     = 1 << 1,
    DESK_FX_DOTS     = 1 << 2,
    DESK_FX_POP      = 1 << 3,
    DESK_FX_STEAM    = 1 << 4,
    DESK_FX_SHAKE    = 1 << 5,
    DESK_FX_HEARTS   = 1 << 6,
    DESK_FX_QUESTION = 1 << 7,
    DESK_FX_SPARKLE  = 1 << 8,
    DESK_FX_BOUNCE   = 1 << 9,
    DESK_FX_WOBBLE   = 1 << 10,
};

struct DeskEmotionLook {
    DeskEyeShape l;
    DeskEyeShape r;
    float gazeX = 0.0f;
    float gazeY = 0.0f;
    float pop   = 0.12f;
    float smile = 0.0f;
    uint16_t fx = 0;
};

struct DeskFacePack {
    const char* name = "rocky";
    float gap        = 16.0f;
    float y          = 0.0f;
    bool cyclops     = false;
    bool outline     = false;
    bool glint       = true;
    uint8_t mouth    = 0;  // 0 = talk, 1 = always, 2 = never
    DeskEmotionLook looks[static_cast<int>(DeskEmotion::COUNT)];
    DeskEyeShape asleep;
};

class DeskRobotAvatar : public Avatar {
public:
    DeskRobotAvatar() = default;
    ~DeskRobotAvatar() override;

    void init(lv_obj_t* parent, const char* pack_name = "rocky", const lv_font_t* font = &lv_font_montserrat_16);
    uitk::lvgl_cpp::Container* getPanel() const;

    bool setPack(const char* pack_name);
    const char* packName() const { return _pack.name; }

    void update() override;
    void setEmotion(const Emotion& emotion) override;
    bool setEmotionByName(const char* name) override;

    void setDeskEmotion(DeskEmotion e);
    void setTalkingLevel(float level);
    void triggerBlink();

private:
    struct Zed {
        bool alive = false;
        float x    = 0.0f;
        float y    = 0.0f;
        float age  = 0.0f;
    };
    struct Heart {
        bool alive = false;
        float x    = 0.0f;
        float y    = 0.0f;
        float age  = 0.0f;
    };

    void stepAnimation(uint32_t now_ms);
    void render(uint32_t now_ms);
    void drawEye(const DeskEyeShape& e, float cx, float cy, int inner, float h_scale);
    void drawMouth(int cx, int cy);
    void drawFlourishes(float left_outer, float right_outer, int eye_top, int eye_bottom, uint32_t now_ms);
    void drawZeds();

    void clearCanvas();
    void dot(int x, int y, uint16_t color);
    void rect(int x, int y, int w, int h, uint16_t color);
    void roundBox(int x, int y, int w, int h, float r, uint16_t color);
    void line(int x0, int y0, int x1, int y1, uint16_t color);
    void disc(int cx, int cy, int r, uint16_t color);
    void glyph(const char* const* rows, int n, int x, int y, uint16_t color);

    std::unique_ptr<uitk::lvgl_cpp::Container> _panel;
    lv_obj_t* _canvas     = nullptr;
    uint16_t* _canvas_buf = nullptr;

    DeskFacePack _pack;
    DeskEmotion _desk_emotion = DeskEmotion::Neutral;
    DeskEyeShape _cur_l;
    DeskEyeShape _cur_r;
    uint32_t _emotion_since_ms = 0;
    uint32_t _last_step_ms     = 0;
    uint32_t _frame            = 0;

    bool _asleep = false;

    // Blink
    float _blink_amount    = 0.0f;
    bool _blink_closing    = false;
    uint32_t _next_blink   = 0;

    // Gaze & pupils
    float _gaze_x          = 0.0f;
    float _gaze_y          = 0.0f;
    float _gaze_target_x   = 0.0f;
    float _gaze_target_y   = 0.0f;
    uint32_t _next_saccade = 0;

    float _pupil_x         = 0.0f;
    float _pupil_y         = 0.0f;
    float _pupil_target_x  = 0.0f;
    float _pupil_target_y  = 0.0f;
    uint32_t _next_pupil   = 0;

    // Flourish & sleep state
    float _pop             = 0.0f;
    float _squint          = 0.0f;
    uint32_t _next_squint  = 0;
    float _tear_y          = -1.0f;
    uint32_t _next_tear    = 0;
    uint8_t _think_dots    = 0;
    uint32_t _next_dot     = 0;
    int _jitter_x          = 0;
    Heart _hearts[3];
    uint32_t _next_heart   = 0;
    bool _heart_side       = false;

    float _breath          = 0.0f;
    Zed _zeds[3];
    uint32_t _next_zed     = 0;
    uint32_t _next_twitch  = 0;
    float _twitch          = 0.0f;

    // Mouth
    bool _talking          = false;
    float _mouth_level     = 0.0f;
    float _mouth           = 0.0f;
    float _smile           = 0.0f;
};

}  // namespace stackchan::avatar
