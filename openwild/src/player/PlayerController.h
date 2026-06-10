#pragma once
// Third-person player controller as a movement state machine:
// Grounded (walk/sprint/jump) -> Climbing -> Gliding -> Swimming -> Riding.
// All transitions are stamina-gated and weather-aware (rain = slippery
// climbs). Rendering/camera are presentation-layer concerns and live
// outside this module.

#include "../core/Event.h"
#include "../entities/Entity.h"
#include "../physics/PhysicsInteractionSystem.h"
#include "../world/Terrain.h"
#include "../world/Weather.h"
#include "Stamina.h"

namespace ow {

enum class MoveState { Grounded, Climbing, Gliding, Swimming, Riding };

inline const char* moveStateName(MoveState s) {
    switch (s) {
        case MoveState::Grounded: return "on foot";
        case MoveState::Climbing: return "climbing";
        case MoveState::Gliding: return "gliding";
        case MoveState::Swimming: return "swimming";
        case MoveState::Riding: return "riding";
    }
    return "?";
}

struct MoveInput {
    Vec3 direction{};     // normalized intent on the XZ plane
    bool sprint = false;
    bool jump = false;
    bool glide = false;   // hold to deploy paraglider while airborne
};

class PlayerController {
public:
    static constexpr float kWalkSpeed = 4.f;
    static constexpr float kSprintSpeed = 8.f;
    static constexpr float kClimbSpeed = 1.5f;
    static constexpr float kSwimSpeed = 2.5f;
    static constexpr float kGlideSpeed = 6.f;
    static constexpr float kJumpVelocity = 5.f;

    PlayerController(Entity& body, Stamina& stamina, Terrain& terrain,
                     WeatherSystem& weather, PhysicsInteractionSystem& physics,
                     EventBus& bus)
        : body_(body), stamina_(stamina), terrain_(terrain), weather_(weather),
          physics_(physics), bus_(bus) {}

    void setHasParaglider(bool v) { hasParaglider_ = v; }
    MoveState state() const { return state_; }
    void setState(MoveState s) { state_ = s; }

    void tick(float dt, const MoveInput& in) {
        if (body_.incapacitated()) { applyGravity(dt); return; }
        if (in.direction.lengthSq() > 0.f) body_.facing = in.direction.normalized();

        switch (state_) {
            case MoveState::Grounded: tickGrounded(dt, in); break;
            case MoveState::Climbing: tickClimbing(dt, in); break;
            case MoveState::Gliding:  tickGliding(dt, in); break;
            case MoveState::Swimming: tickSwimming(dt, in); break;
            case MoveState::Riding:   /* HorseSystem drives position */ break;
        }

        bool resting = state_ == MoveState::Grounded && in.direction.lengthSq() == 0.f;
        bool draining = state_ == MoveState::Climbing || state_ == MoveState::Gliding ||
                        state_ == MoveState::Swimming || (in.sprint && !resting);
        if (!draining) stamina_.regenerate(dt, resting);
    }

    // Start climbing the wall/cliff the player is facing (if climbable here).
    bool tryStartClimb() {
        if (!terrain_.isClimbable(body_.position) || stamina_.exhausted()) return false;
        state_ = MoveState::Climbing;
        return true;
    }

private:
    void tickGrounded(float dt, const MoveInput& in) {
        float speed = kWalkSpeed;
        if (in.sprint && in.direction.lengthSq() > 0.f) {
            if (stamina_.drain(0.10f * dt)) speed = kSprintSpeed;
        }
        body_.position += in.direction * (speed * dt);

        float ground = terrain_.groundHeight(body_.position);

        if (in.jump && body_.position.y <= ground + 0.05f) {
            body_.velocity.y = kJumpVelocity;
        }
        applyGravity(dt);

        // Transition checks.
        if (terrain_.isWater(body_.position) && body_.position.y <= 0.f) {
            state_ = MoveState::Swimming;
            return;
        }
        bool airborne = body_.position.y > ground + 2.f;
        if (airborne && in.glide && hasParaglider_ && !stamina_.exhausted()) {
            state_ = MoveState::Gliding;
        }
    }

    void tickClimbing(float dt, const MoveInput& in) {
        // Rain doubles drain and risks slips.
        float drainRate = weather_.isRaining() ? 0.16f : 0.08f;
        if (!stamina_.drain(drainRate * dt)) {
            state_ = MoveState::Grounded; // fingers gave out — fall
            return;
        }
        body_.position.y += kClimbSpeed * dt;
        body_.position += in.direction * (kClimbSpeed * 0.5f * dt);

        if (weather_.isRaining()) {
            slipAccumulator_ += dt;
            if (slipAccumulator_ > 3.f) { // slide back periodically
                slipAccumulator_ = 0.f;
                body_.position.y = std::max(terrain_.groundHeight(body_.position),
                                            body_.position.y - 2.f);
            }
        }

        // Topping out: reached or passed the local summit height.
        float summit = terrain_.groundHeight(body_.position);
        if (body_.position.y >= summit + 40.f || !terrain_.isClimbable(body_.position)) {
            body_.position.y = std::max(body_.position.y, summit);
            state_ = MoveState::Grounded;
        }
    }

    void tickGliding(float dt, const MoveInput& in) {
        if (!stamina_.drain(0.05f * dt)) { state_ = MoveState::Grounded; return; }
        body_.position += in.direction * (kGlideSpeed * dt);

        // Updrafts (big fires below) push the glider up — bomb+grass fire
        // is a legitimate way to gain altitude.
        if (physics_.updraftAt(body_.position)) body_.position.y += 8.f * dt;
        else body_.position.y -= 1.5f * dt; // gentle descent

        float ground = terrain_.groundHeight(body_.position);
        if (body_.position.y <= ground) {
            body_.position.y = ground;
            state_ = terrain_.isWater(body_.position) ? MoveState::Swimming
                                                      : MoveState::Grounded;
        }
    }

    void tickSwimming(float dt, const MoveInput& in) {
        if (!stamina_.drain(0.06f * dt)) {
            body_.damage(1); // gulping water
            stamina_.restore(0.3f); // brief recovery so it's not a death loop
        }
        body_.position += in.direction * (kSwimSpeed * dt);
        body_.position.y = 0.f; // surface swim

        if (!terrain_.isWater(body_.position)) {
            body_.position.y = terrain_.groundHeight(body_.position);
            state_ = MoveState::Grounded;
        }
    }

    void applyGravity(float dt) {
        float ground = terrain_.groundHeight(body_.position);
        if (body_.position.y > ground) {
            body_.velocity.y += PhysicsInteractionSystem::kGravity * dt;
            body_.position.y += body_.velocity.y * dt;
            if (body_.position.y <= ground) {
                // Fall damage past a threshold drop.
                if (body_.velocity.y < -12.f)
                    body_.damage(static_cast<int>((-body_.velocity.y - 12.f) / 2.f));
                body_.position.y = ground;
                body_.velocity.y = 0.f;
            }
        } else {
            body_.position.y = ground;
            body_.velocity.y = 0.f;
        }
    }

    Entity& body_;
    Stamina& stamina_;
    Terrain& terrain_;
    WeatherSystem& weather_;
    PhysicsInteractionSystem& physics_;
    EventBus& bus_;

    MoveState state_ = MoveState::Grounded;
    bool hasParaglider_ = false;
    float slipAccumulator_ = 0.f;
};

} // namespace ow
