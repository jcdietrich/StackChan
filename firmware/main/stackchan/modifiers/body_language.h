/*
 * BodyLanguageModifier — emotion-keyed head gestures, postures, ponder glance,
 * and speaking sway adapted from cgro00/desk-robot server/brain/body.py (MIT)
 * for StackChan's SCS0009 servos (tenths of a degree, pitch 30..870).
 */
#pragma once

#include "../modifiable.h"
#include "../avatar/skins/desk_robot/desk_robot.h"
#include <smooth_ui_toolkit.hpp>
#include <cstdint>

namespace stackchan {

class BodyLanguageModifier : public Modifier {
public:
    static constexpr const char* kName = "body_language";

    BodyLanguageModifier() = default;
    const char* name() const override { return kName; }

    void setEnabled(bool enabled);
    bool isEnabled() const { return _enabled; }

    // Lifecycle hooks matching desk-robot's Body class:
    //  - ponder():   glances up and to the side while working out a reply
    //  - speaking(): plays current emotion's gesture, settles into posture, sways
    //  - feel(e):    updates emotion; if already speaking, plays new gesture/posture
    //  - quiet():    done speaking -> return smoothly to rest pose
    //  - stop():     external owner (sleep / manual) -> halt immediately, send nothing
    void ponder();
    void speaking();
    void feel(avatar::DeskEmotion emotion);
    void feelByName(const char* emotion_name);
    void quiet();
    void stop();

    void _update(Modifiable& stackchan) override;

private:
    enum class Phase : uint8_t {
        Idle = 0,
        PonderDelay,
        PonderHold,
        Gesture,
        Posture,
        SwayWait,
        SwayNodDown,
        ReturnRest,
    };

    void moveOffset(Modifiable& stackchan, float dyaw_deg, float dpitch_deg, int speed, bool home = false);
    void captureRestPose(Modifiable& stackchan);
    void startEmotionSequence(uint32_t now_ms);

    bool _enabled                  = true;
    bool _talking                  = false;
    bool _has_rest                 = false;
    bool _offset_active            = false;
    avatar::DeskEmotion _emotion   = avatar::DeskEmotion::Neutral;
    Phase _phase                   = Phase::Idle;

    uitk::Vector2i _rest_angles{0, 120};  // tenths of a degree
    uitk::Vector2i _last_sent{0, 120};
    int _ponder_side               = 1;
    uint8_t _gesture_idx           = 0;
    float _drift_deg               = 0.0f;
    uint32_t _next_step_ms         = 0;
};

}  // namespace stackchan
