/*
 * BodyLanguageModifier — emotion-keyed head gestures, postures, ponder glance,
 * and speaking sway adapted from cgro00/desk-robot server/brain/body.py (MIT).
 */
#include "body_language.h"
#include "../utils/random.h"
#include <hal/hal.h>
#include <algorithm>
#include <cmath>
#include <strings.h>

namespace stackchan {

namespace {

using E = avatar::DeskEmotion;

struct GestureStep {
    float dyaw;      // degrees (+ = right, - = left)
    float dpitch;    // degrees (+ = up, - = down)
    uint16_t hold_ms;
};

struct GestureTable {
    const GestureStep* steps;
    uint8_t count;
};

// Direct port of desk-robot body.py GESTURES (amplified slightly where needed
// for StackChan's neck geometry, gentle timing for SCS0009 bus servos).
constexpr GestureStep kGestureHappy[]     = {{0, 5, 220}, {0, 0, 180}, {0, 4, 200}};
constexpr GestureStep kGestureExcited[]   = {{-5, 6, 200}, {5, 1, 200}, {-4, 6, 200}, {4, 1, 200}};
constexpr GestureStep kGestureSurprised[] = {{0, 9, 600}};
constexpr GestureStep kGestureSad[]       = {{0, -8, 800}};
constexpr GestureStep kGestureCurious[]   = {{7, 4, 700}};
constexpr GestureStep kGestureSkeptical[] = {{-6, -3, 800}};
constexpr GestureStep kGestureConfused[]  = {{6, 2, 380}, {-6, 2, 380}};
constexpr GestureStep kGestureAngry[]     = {{-4, -3, 180}, {4, -3, 180}, {-4, -3, 180}, {4, -3, 180}};
constexpr GestureStep kGestureLove[]      = {{-5, 3, 450}, {5, 3, 450}};

GestureTable gestureFor(E e)
{
    switch (e) {
        case E::Happy:     return {kGestureHappy, sizeof(kGestureHappy) / sizeof(GestureStep)};
        case E::Excited:   return {kGestureExcited, sizeof(kGestureExcited) / sizeof(GestureStep)};
        case E::Surprised: return {kGestureSurprised, sizeof(kGestureSurprised) / sizeof(GestureStep)};
        case E::Sad:       return {kGestureSad, sizeof(kGestureSad) / sizeof(GestureStep)};
        case E::Curious:   return {kGestureCurious, sizeof(kGestureCurious) / sizeof(GestureStep)};
        case E::Skeptical: return {kGestureSkeptical, sizeof(kGestureSkeptical) / sizeof(GestureStep)};
        case E::Confused:  return {kGestureConfused, sizeof(kGestureConfused) / sizeof(GestureStep)};
        case E::Angry:     return {kGestureAngry, sizeof(kGestureAngry) / sizeof(GestureStep)};
        case E::Love:      return {kGestureLove, sizeof(kGestureLove) / sizeof(GestureStep)};
        default:           return {nullptr, 0};
    }
}

struct Posture {
    float dyaw;
    float dpitch;
};

Posture postureFor(E e)
{
    switch (e) {
        case E::Sad:       return {0.0f, -6.0f};
        case E::Curious:   return {5.0f, 0.0f};
        case E::Skeptical: return {-4.0f, -2.0f};
        case E::Angry:     return {0.0f, -2.0f};
        default:           return {0.0f, 0.0f};
    }
}

struct SwayStyle {
    bool enabled;
    float size;
    float pace;
};

SwayStyle styleFor(E e)
{
    switch (e) {
        case E::Excited: return {true, 1.4f, 0.6f};
        case E::Happy:   return {true, 1.2f, 0.8f};
        case E::Love:    return {true, 0.9f, 1.3f};
        case E::Sad:     return {true, 0.5f, 1.6f};
        case E::Angry:   return {true, 1.1f, 0.8f};
        case E::Sleepy:  return {false, 0.0f, 1.0f};
        default:         return {true, 1.0f, 1.0f};
    }
}

// Tunables (from desk-robot body.py, adapted for StackChan's SCS0009 limits)
constexpr float kPonderYawDeg    = 6.0f;
constexpr float kPonderPitchDeg  = 6.0f;
constexpr float kSwayNodDeg      = 3.0f;
constexpr float kSwayDriftDeg    = 3.5f;
constexpr uint32_t kSwayMinMs    = 1900;
constexpr int kSwayEveryMinMs    = 2200;
constexpr int kSwayEveryMaxMs    = 4000;
constexpr int32_t kYawMin        = -900;  // -90 deg
constexpr int32_t kYawMax        = 900;   // +90 deg
constexpr int32_t kPitchMin      = 30;    // fw-v1.3.5 safe lower limit (3 deg)
constexpr int32_t kPitchMax      = 850;   // fw-v1.3.5 safe upper limit (85 deg)
constexpr int32_t kMinWorkPitch  = 120;   // 12 deg floor so downward nods/sad droops are visible
constexpr int kSpeedGesture      = 220;
constexpr int kSpeedPosture      = 150;
constexpr int kSpeedSway         = 120;
constexpr int kSpeedRest         = 130;

inline int32_t clampI32(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

}  // namespace

void BodyLanguageModifier::setEnabled(bool enabled)
{
    _enabled = enabled;
    if (!enabled) {
        stop();
    }
}

void BodyLanguageModifier::ponder()
{
    if (!_enabled || _talking) {
        return;
    }
    _ponder_side   = Random::getInstance().getInt(0, 2) == 0 ? -1 : 1;
    _has_rest      = false;
    _phase         = Phase::PonderDelay;
    _next_step_ms  = GetHAL().millis() + 250;
}

void BodyLanguageModifier::speaking()
{
    if (!_enabled) {
        return;
    }
    _talking = true;
    startEmotionSequence(GetHAL().millis());
}

void BodyLanguageModifier::feel(avatar::DeskEmotion emotion)
{
    const bool changed = (emotion != _emotion);
    _emotion           = emotion;
    if (!_enabled || !_talking || !changed) {
        return;
    }
    startEmotionSequence(GetHAL().millis());
}

void BodyLanguageModifier::feelByName(const char* name)
{
    if (!name) {
        return;
    }
    if (strcasecmp(name, "neutral") == 0) {
        feel(E::Neutral);
    } else if (strcasecmp(name, "happy") == 0) {
        feel(E::Happy);
    } else if (strcasecmp(name, "laughing") == 0 || strcasecmp(name, "excited") == 0) {
        feel(E::Excited);
    } else if (strcasecmp(name, "sad") == 0 || strcasecmp(name, "crying") == 0) {
        feel(E::Sad);
    } else if (strcasecmp(name, "angry") == 0) {
        feel(E::Angry);
    } else if (strcasecmp(name, "surprised") == 0) {
        feel(E::Surprised);
    } else if (strcasecmp(name, "sleepy") == 0) {
        feel(E::Sleepy);
    } else if (strcasecmp(name, "thinking") == 0) {
        feel(E::Thinking);
    } else if (strcasecmp(name, "curious") == 0) {
        feel(E::Curious);
    } else if (strcasecmp(name, "doubtful") == 0 || strcasecmp(name, "skeptical") == 0) {
        feel(E::Skeptical);
    } else if (strcasecmp(name, "loving") == 0 || strcasecmp(name, "love") == 0) {
        feel(E::Love);
    } else if (strcasecmp(name, "confused") == 0) {
        feel(E::Confused);
    }
}

void BodyLanguageModifier::quiet()
{
    _talking = false;
    if (_offset_active) {
        _phase        = Phase::ReturnRest;
        _next_step_ms = GetHAL().millis();
    } else {
        _phase    = Phase::Idle;
        _has_rest = false;
    }
}

void BodyLanguageModifier::stop()
{
    _talking       = false;
    _offset_active = false;
    _has_rest      = false;
    _phase         = Phase::Idle;
}

void BodyLanguageModifier::startEmotionSequence(uint32_t now_ms)
{
    _gesture_idx  = 0;
    _drift_deg    = 0.0f;
    _phase        = Phase::Gesture;
    _next_step_ms = now_ms;
}

void BodyLanguageModifier::captureRestPose(Modifiable& stackchan)
{
    auto cur = stackchan.motion().getCurrentAngles();
    if (!_has_rest) {
        _rest_angles = cur;
        _last_sent   = cur;
        _has_rest    = true;
    } else if (!_offset_active) {
        // Sync if an external controller (face tracking, sound turn) moved the head.
        const int32_t dx = std::abs(cur.x - _last_sent.x);
        const int32_t dy = std::abs(cur.y - _last_sent.y);
        if (dx > 200 || dy > 200) {
            _rest_angles = cur;
            _last_sent   = cur;
        }
    }
}

void BodyLanguageModifier::moveOffset(Modifiable& stackchan, float dyaw_deg, float dpitch_deg, int speed, bool home)
{
    auto& motion = stackchan.motion();
    if (motion.isModifyLocked()) {
        return;
    }
    captureRestPose(stackchan);

    // Ensure enough downward pitch headroom for negative-pitch gestures/nods,
    // while returning to the exact original _rest_angles on home=true.
    const int32_t base_pitch = home ? static_cast<int32_t>(_rest_angles.y)
                                    : std::max<int32_t>(_rest_angles.y, kMinWorkPitch);
    const int32_t target_yaw = clampI32(
        _rest_angles.x + static_cast<int32_t>(std::lround(dyaw_deg * 10.0f)), kYawMin, kYawMax);
    const int32_t target_pitch = clampI32(
        base_pitch + static_cast<int32_t>(std::lround(dpitch_deg * 10.0f)), kPitchMin, kPitchMax);

    motion.moveWithSpeed(target_yaw, target_pitch, speed, "body_language");
    _last_sent     = {target_yaw, target_pitch};
    _offset_active = !home && (dyaw_deg != 0.0f || dpitch_deg != 0.0f);
}

void BodyLanguageModifier::_update(Modifiable& stackchan)
{
    if (!_enabled || _phase == Phase::Idle) {
        return;
    }

    auto& motion = stackchan.motion();
    if (motion.isModifyLocked()) {
        return;
    }

    const uint32_t now = GetHAL().millis();
    if (static_cast<int32_t>(now - _next_step_ms) < 0) {
        return;
    }

    switch (_phase) {
        case Phase::PonderDelay:
            moveOffset(stackchan, _ponder_side * kPonderYawDeg, kPonderPitchDeg, kSpeedPosture);
            _phase = Phase::PonderHold;
            break;

        case Phase::PonderHold:
            // Stay glanced up until speaking() or quiet() transitions us.
            break;

        case Phase::Gesture: {
            if (!_talking) {
                quiet();
                return;
            }
            const GestureTable g = gestureFor(_emotion);
            if (_gesture_idx < g.count) {
                const GestureStep& step = g.steps[_gesture_idx++];
                moveOffset(stackchan, step.dyaw, step.dpitch, kSpeedGesture);
                _next_step_ms = now + step.hold_ms;
            } else {
                _phase        = Phase::Posture;
                _next_step_ms = now;
            }
            break;
        }

        case Phase::Posture: {
            if (!_talking) {
                quiet();
                return;
            }
            const Posture p   = postureFor(_emotion);
            const SwayStyle s = styleFor(_emotion);
            moveOffset(stackchan, p.dyaw, p.dpitch, kSpeedPosture);
            if (!s.enabled) {
                _phase = Phase::Idle;
                return;
            }
            const uint32_t base_wait = static_cast<uint32_t>(
                Random::getInstance().getInt(kSwayEveryMinMs, kSwayEveryMaxMs) * s.pace);
            _next_step_ms = now + std::max(kSwayMinMs, base_wait);
            _phase        = Phase::SwayWait;
            break;
        }

        case Phase::SwayWait: {
            if (!_talking) {
                quiet();
                return;
            }
            if (motion.isMoving()) {
                _next_step_ms = now + 200;
                return;
            }
            const Posture p   = postureFor(_emotion);
            const SwayStyle s = styleFor(_emotion);
            if (!s.enabled) {
                _phase = Phase::Idle;
                return;
            }
            if (Random::getInstance().getInt(0, 100) < 45) {
                // Small nod down, then back up to posture
                moveOffset(stackchan, p.dyaw + _drift_deg, p.dpitch - kSwayNodDeg * s.size, kSpeedSway);
                _next_step_ms = now + 240;
                _phase        = Phase::SwayNodDown;
            } else {
                const int dir = Random::getInstance().getInt(0, 2) == 0 ? -1 : 1;
                const float mag =
                    kSwayDriftDeg * s.size * (Random::getInstance().getInt(50, 101) / 100.0f);
                _drift_deg = dir * mag;
                moveOffset(stackchan, p.dyaw + _drift_deg, p.dpitch, kSpeedSway);
                const uint32_t base_wait = static_cast<uint32_t>(
                    Random::getInstance().getInt(kSwayEveryMinMs, kSwayEveryMaxMs) * s.pace);
                _next_step_ms = now + std::max(kSwayMinMs, base_wait);
            }
            break;
        }

        case Phase::SwayNodDown: {
            if (!_talking) {
                quiet();
                return;
            }
            const Posture p   = postureFor(_emotion);
            const SwayStyle s = styleFor(_emotion);
            moveOffset(stackchan, p.dyaw + _drift_deg, p.dpitch, kSpeedSway);
            const uint32_t base_wait = static_cast<uint32_t>(
                Random::getInstance().getInt(kSwayEveryMinMs, kSwayEveryMaxMs) * s.pace);
            _next_step_ms = now + std::max(kSwayMinMs, base_wait);
            _phase        = Phase::SwayWait;
            break;
        }

        case Phase::ReturnRest:
            moveOffset(stackchan, 0.0f, 0.0f, kSpeedRest, /*home=*/true);
            _offset_active = false;
            _has_rest      = false;
            _phase         = Phase::Idle;
            break;

        case Phase::Idle:
        default:
            break;
    }
}

}  // namespace stackchan
