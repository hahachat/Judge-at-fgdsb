#pragma once
// Stamina wheel. Drains while sprinting/climbing/gliding/swimming,
// regenerates when grounded and idle. Hitting zero mid-climb means
// falling; mid-swim means drowning damage. Upgrades extend the wheel.

#include "../core/Math.h"

namespace ow {

class Stamina {
public:
    static constexpr float kBaseMax = 1.0f; // one full wheel

    float current() const { return current_; }
    float max() const { return max_; }
    bool exhausted() const { return exhausted_; }

    // Returns false if there wasn't enough stamina (action fails / interrupts).
    bool drain(float amount) {
        if (exhausted_) return false;
        current_ -= amount;
        if (current_ <= 0.f) {
            current_ = 0.f;
            exhausted_ = true; // can't sprint/climb again until refilled a bit
            return false;
        }
        return true;
    }

    void regenerate(float dt, bool resting) {
        float rate = resting ? 0.35f : 0.15f;
        current_ = clampf(current_ + rate * dt, 0.f, max_);
        if (exhausted_ && current_ > max_ * 0.25f) exhausted_ = false;
    }

    void restore(float fraction) {
        current_ = clampf(current_ + fraction * max_, 0.f, max_);
        if (current_ > 0.f) exhausted_ = false;
    }

    void upgrade() { max_ += kBaseMax / 5.f; current_ = max_; } // +1/5 wheel
    void setMax(float m) { max_ = m; current_ = clampf(current_, 0.f, max_); }
    void setCurrent(float c) { current_ = clampf(c, 0.f, max_); }

private:
    float max_ = kBaseMax;
    float current_ = kBaseMax;
    bool exhausted_ = false;
};

} // namespace ow
