#pragma once
// Day/night cycle. One in-game day lasts `kDayLengthSeconds` of real time.
// Gameplay reads `hour()` (0-24): shops close at night, Stalfos-style
// enemies spawn after dark, NPC schedules key off it, etc.

#include "Event.h"

namespace ow {

class GameClock {
public:
    static constexpr float kDayLengthSeconds = 720.f; // 12 real minutes / day

    explicit GameClock(EventBus& bus, float startHour = 9.f)
        : bus_(bus), timeSeconds_(startHour / 24.f * kDayLengthSeconds) {}

    void tick(float dt) {
        int prevHour = static_cast<int>(hour());
        timeSeconds_ += dt;
        if (static_cast<int>(hour()) != prevHour) {
            bus_.publish({EventType::TimeOfDayTick, -1, -1, hour()});
        }
    }

    float hour() const { // 0.0 .. 24.0
        float dayFrac = std::fmod(timeSeconds_, kDayLengthSeconds) / kDayLengthSeconds;
        return dayFrac * 24.f;
    }
    int day() const { return static_cast<int>(timeSeconds_ / kDayLengthSeconds); }
    bool isNight() const { float h = hour(); return h < 5.f || h >= 21.f; }

    // Camp fires / beds skip time forward.
    void skipTo(float targetHour) {
        float cur = hour();
        float delta = targetHour - cur;
        if (delta <= 0.f) delta += 24.f;
        timeSeconds_ += delta / 24.f * kDayLengthSeconds;
    }

    float raw() const { return timeSeconds_; }
    void setRaw(float t) { timeSeconds_ = t; }

private:
    EventBus& bus_;
    float timeSeconds_;
};

} // namespace ow
