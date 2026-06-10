#pragma once
// Dynamic weather with direct gameplay hooks:
//  - Rain: climbable surfaces become slippery (climb drains 2x stamina,
//    periodic slips), open flames go out, fire doesn't spread.
//  - Thunderstorm: lightning strikes; metal equipment attracts strikes.
//  - Heat (desert day) / cold (snow, night) damage without protection.

#include "../core/Clock.h"
#include "../core/Rng.h"
#include "Terrain.h"

namespace ow {

enum class WeatherKind { Clear, Cloudy, Rain, Thunderstorm, Snow };

inline const char* weatherName(WeatherKind w) {
    switch (w) {
        case WeatherKind::Clear: return "Clear";
        case WeatherKind::Cloudy: return "Cloudy";
        case WeatherKind::Rain: return "Rain";
        case WeatherKind::Thunderstorm: return "Thunderstorm";
        case WeatherKind::Snow: return "Snow";
    }
    return "?";
}

class WeatherSystem {
public:
    WeatherSystem(EventBus& bus, Rng& rng) : bus_(bus), rng_(rng) {}

    void tick(float dt) {
        nextChange_ -= dt;
        if (nextChange_ <= 0.f) {
            roll();
            nextChange_ = rng_.rollFloat(90.f, 240.f); // 1.5-4 min per front
        }
        if (current_ == WeatherKind::Thunderstorm) {
            strikeTimer_ -= dt;
            if (strikeTimer_ <= 0.f) {
                strikeTimer_ = rng_.rollFloat(8.f, 20.f);
                pendingStrike_ = true; // WorldManager aims it (metal bias)
            }
        }
    }

    bool consumePendingStrike() {
        bool s = pendingStrike_;
        pendingStrike_ = false;
        return s;
    }

    WeatherKind current() const { return current_; }
    bool isRaining() const {
        return current_ == WeatherKind::Rain || current_ == WeatherKind::Thunderstorm;
    }

    void force(WeatherKind w) { current_ = w; announce(); }

    void setRaw(int w, float t) { current_ = static_cast<WeatherKind>(w); nextChange_ = t; }
    int rawKind() const { return static_cast<int>(current_); }
    float rawTimer() const { return nextChange_; }

private:
    void roll() {
        float r = rng_.rollFloat();
        WeatherKind next = r < 0.45f ? WeatherKind::Clear
                         : r < 0.70f ? WeatherKind::Cloudy
                         : r < 0.90f ? WeatherKind::Rain
                                     : WeatherKind::Thunderstorm;
        if (next != current_) { current_ = next; announce(); }
    }

    void announce() {
        bus_.publish({EventType::WeatherChanged, -1, -1,
                      static_cast<float>(current_), {}, weatherName(current_)});
    }

    EventBus& bus_;
    Rng& rng_;
    WeatherKind current_ = WeatherKind::Clear;
    float nextChange_ = 120.f;
    float strikeTimer_ = 10.f;
    bool pendingStrike_ = false;
};

} // namespace ow
