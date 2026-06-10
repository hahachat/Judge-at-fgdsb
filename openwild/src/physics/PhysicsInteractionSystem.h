#pragma once
// Physics-based interaction layer — the heart of "multiple solutions".
// World props are simple rigid bodies with material flags. Elements
// propagate by proximity each tick:
//   fire    -> spreads to wooden/flammable props & grass, burns entities
//   ice     -> freezes water surface into climbable pillars, freezes entities
//   electric-> conducts through metal props & wet entities, chains in rain
//   wind/updraft from large fires -> glider lift (used by PlayerController)
// Player abilities (telekinesis, stasis, bombs, ice pillar) operate on the
// same prop pool, so puzzle solutions compose naturally.

#include <vector>

#include "../core/Event.h"
#include "../core/Rng.h"
#include "../entities/Entity.h"
#include "../items/Item.h"
#include "../world/Terrain.h"
#include "../world/Weather.h"

namespace ow {

enum class PropKind { WoodCrate, MetalBox, Boulder, Campfire, IcePillar, Bomb, Barrel };

inline const char* propName(PropKind k) {
    switch (k) {
        case PropKind::WoodCrate: return "wooden crate";
        case PropKind::MetalBox: return "metal box";
        case PropKind::Boulder: return "boulder";
        case PropKind::Campfire: return "campfire";
        case PropKind::IcePillar: return "ice pillar";
        case PropKind::Bomb: return "bomb";
        case PropKind::Barrel: return "explosive barrel";
    }
    return "?";
}

struct Prop {
    int id = -1;
    PropKind kind = PropKind::WoodCrate;
    Vec3 position{};
    Vec3 velocity{};
    float mass = 20.f;
    bool onFire = false;
    float burnRemaining = 3.f;    // flammable props burn up after this long
    bool frozen = false;          // held by Stasis
    Vec3 storedImpulse{};         // momentum accumulated while in stasis
    float stasisSeconds = 0.f;
    float fuseSeconds = -1.f;     // bombs
    bool destroyed = false;

    bool isMetal() const { return kind == PropKind::MetalBox; }
    bool isFlammable() const {
        return kind == PropKind::WoodCrate || kind == PropKind::Barrel;
    }
};

class PhysicsInteractionSystem {
public:
    static constexpr float kGravity = -9.8f;
    static constexpr float kPropagationRadius = 4.f;
    static constexpr float kExplosionRadius = 6.f;
    static constexpr int kExplosionDamage = 12;

    PhysicsInteractionSystem(EventBus& bus, Terrain& terrain, WeatherSystem& weather, Rng& rng)
        : bus_(bus), terrain_(terrain), weather_(weather), rng_(rng) {}

    int spawnProp(PropKind kind, const Vec3& pos, float mass = 20.f) {
        Prop p;
        p.id = nextId_++;
        p.kind = kind;
        p.position = pos;
        p.mass = mass;
        if (kind == PropKind::Campfire) p.onFire = true;
        props_.push_back(p);
        return p.id;
    }

    Prop* find(int id) {
        for (auto& p : props_)
            if (p.id == id && !p.destroyed) return &p;
        return nullptr;
    }

    // ---- Player ability hooks ----------------------------------------------

    // Telekinesis: grab and reposition a (metal-biased) prop within range.
    bool telekinesisMove(int propId, const Vec3& playerPos, const Vec3& target,
                         float range = 20.f) {
        Prop* p = find(propId);
        if (!p) return false;
        if (Vec3::distance(p->position, playerPos) > range) return false;
        if (Vec3::distance(target, playerPos) > range) return false;
        p->position = target;
        p->velocity = {};
        return true;
    }

    // Stasis: lock a prop for `seconds`; hits while frozen store impulse,
    // all of it released at once when time resumes.
    bool stasisFreeze(int propId, float seconds = 5.f) {
        Prop* p = find(propId);
        if (!p) return false;
        p->frozen = true;
        p->stasisSeconds = seconds;
        p->storedImpulse = {};
        bus_.publish({EventType::ObjectFrozen, p->id, -1, seconds, p->position});
        return true;
    }

    void applyImpulse(int propId, const Vec3& impulse) {
        Prop* p = find(propId);
        if (!p) return;
        if (p->frozen) p->storedImpulse += impulse;       // banked for release
        else p->velocity += impulse / p->mass;
    }

    int dropBomb(const Vec3& pos, float fuse = 3.f) {
        int id = spawnProp(PropKind::Bomb, pos, 5.f);
        find(id)->fuseSeconds = fuse;
        return id;
    }

    // Cryonis-style pillar: only forms on water; becomes climbable platform.
    int createIcePillar(const Vec3& pos) {
        if (!terrain_.isWater(pos)) return -1;
        Vec3 top = pos;
        top.y = 3.f; // pillar rises above the surface
        return spawnProp(PropKind::IcePillar, top, 500.f);
    }

    // Elemental application from weapons/arrows (also used by lightning).
    void applyElement(Element e, const Vec3& at, std::vector<Entity*>& entities,
                      float radius = kPropagationRadius) {
        for (auto& p : props_) {
            if (p.destroyed || Vec3::distance(p.position, at) > radius) continue;
            igniteOrAffectProp(p, e);
        }
        for (Entity* ent : entities) {
            if (!ent->alive || Vec3::distance(ent->position, at) > radius) continue;
            affectEntity(*ent, e);
        }
    }

    // ---- Simulation -----------------------------------------------------------

    void tick(float dt, std::vector<Entity*>& entities) {
        bool raining = weather_.isRaining();

        for (auto& p : props_) {
            if (p.destroyed) continue;

            // Stasis countdown; release banks the stored impulse all at once.
            if (p.frozen) {
                p.stasisSeconds -= dt;
                if (p.stasisSeconds <= 0.f) {
                    p.frozen = false;
                    p.velocity += p.storedImpulse / p.mass;
                    p.storedImpulse = {};
                }
                continue; // frozen props don't integrate
            }

            // Integrate: gravity until resting on ground.
            float ground = terrain_.groundHeight(p.position);
            if (p.position.y > ground) p.velocity.y += kGravity * dt;
            p.position += p.velocity * dt;
            if (p.position.y <= ground) {
                p.position.y = ground;
                p.velocity.y = 0.f;
                p.velocity = p.velocity * 0.85f; // ground friction
            }

            // Rain extinguishes fire (campfires included).
            if (raining && p.onFire) {
                p.onFire = false;
            }

            // Flammable props burn to ash.
            if (p.onFire && p.isFlammable()) {
                p.burnRemaining -= dt;
                if (p.burnRemaining <= 0.f && p.kind != PropKind::Barrel) p.destroyed = true;
            }

            // Bomb fuses.
            if (p.fuseSeconds > 0.f) {
                p.fuseSeconds -= dt;
                if (p.fuseSeconds <= 0.f || p.onFire) explode(p, entities);
            } else if (p.kind == PropKind::Barrel && p.onFire) {
                explode(p, entities);
            }
        }

        if (!raining) propagateFire(dt, entities);
        tickEntityStatus(dt, entities, raining);
        resolveLightning(entities);
        sweepDestroyed();
    }

    // Is there a strong updraft here (large fire below)? Glider hook.
    bool updraftAt(const Vec3& pos) const {
        for (auto& p : props_) {
            if (p.destroyed || !p.onFire) continue;
            if (Vec3::distance2D(p.position, pos) < 3.f && pos.y >= p.position.y)
                return true;
        }
        return false;
    }

    const std::vector<Prop>& props() const { return props_; }
    std::vector<Prop>& propsMutable() { return props_; }
    void clearProps() { props_.clear(); }
    void setNextId(int id) { nextId_ = id; }
    int nextId() const { return nextId_; }

private:
    void igniteOrAffectProp(Prop& p, Element e) {
        switch (e) {
            case Element::Fire:
                if (p.isFlammable() && !p.onFire) {
                    p.onFire = true;
                    bus_.publish({EventType::ObjectIgnited, p.id, -1, 0.f, p.position,
                                  propName(p.kind)});
                }
                if (p.kind == PropKind::IcePillar) p.destroyed = true; // melts
                break;
            case Element::Ice:
                if (p.onFire) p.onFire = false;
                break;
            case Element::Electric:
                // Conduction: metal props re-emit the shock around themselves.
                if (p.isMetal()) {
                    bus_.publish({EventType::ObjectShocked, p.id, -1, 0.f, p.position});
                }
                break;
            default: break;
        }
    }

    void affectEntity(Entity& ent, Element e) {
        switch (e) {
            case Element::Fire: ent.status.burnSeconds = 3.f; break;
            case Element::Ice: ent.status.frozenSeconds = 4.f; break;
            case Element::Electric: ent.status.shockSeconds = 2.f; break;
            default: break;
        }
    }

    void propagateFire(float dt, std::vector<Entity*>& entities) {
        fireSpreadTimer_ -= dt;
        if (fireSpreadTimer_ > 0.f) return;
        fireSpreadTimer_ = 1.0f; // spread check every second

        for (auto& src : props_) {
            if (src.destroyed || !src.onFire) continue;
            for (auto& dst : props_) {
                if (dst.destroyed || dst.onFire || !dst.isFlammable()) continue;
                if (Vec3::distance(src.position, dst.position) < kPropagationRadius) {
                    dst.onFire = true;
                    bus_.publish({EventType::ObjectIgnited, dst.id, -1, 0.f,
                                  dst.position, propName(dst.kind)});
                }
            }
            for (Entity* ent : entities) {
                if (!ent->alive || ent->status.burnSeconds > 0.f) continue;
                if (Vec3::distance(src.position, ent->position) < 2.f)
                    ent->status.burnSeconds = 3.f;
            }
        }
    }

    void tickEntityStatus(float dt, std::vector<Entity*>& entities, bool raining) {
        for (Entity* ent : entities) {
            auto& s = ent->status;
            if (s.burnSeconds > 0.f) {
                if (raining) s.burnSeconds = 0.f;
                else {
                    burnTick_ -= dt;
                    if (burnTick_ <= 0.f) { burnTick_ = 1.f; ent->damage(1); }
                    s.burnSeconds -= dt;
                }
            }
            s.frozenSeconds = std::max(0.f, s.frozenSeconds - dt);
            s.shockSeconds = std::max(0.f, s.shockSeconds - dt);
        }
    }

    // Thunderstorm lightning prefers metal: equipped metal gear and metal
    // props are magnets. Unlucky clear-field strikes otherwise.
    void resolveLightning(std::vector<Entity*>& entities) {
        if (!weather_.consumePendingStrike()) return;

        Entity* target = nullptr;
        for (Entity* ent : entities)
            if (ent->alive && ent->isMetalEquipped) { target = ent; break; }

        Vec3 at = target ? target->position
                         : Vec3{rng_.rollFloat(0.f, terrain_.worldWidth()), 0.f,
                                rng_.rollFloat(0.f, terrain_.worldHeight())};
        bus_.publish({EventType::LightningStrike, target ? target->id : -1, -1, 0.f, at});
        applyElement(Element::Electric, at, entities, 3.f);
        if (target) target->damage(8);
    }

    void explode(Prop& bomb, std::vector<Entity*>& entities) {
        bomb.destroyed = true;
        bus_.publish({EventType::ExplosionTriggered, bomb.id, -1,
                      static_cast<float>(kExplosionDamage), bomb.position});
        for (auto& p : props_) {
            if (p.destroyed) continue;
            float d = Vec3::distance(bomb.position, p.position);
            if (d > kExplosionRadius) continue;
            // Knockback impulse + chain ignition.
            Vec3 dir = (p.position - bomb.position).normalized();
            float falloff = 1.f - d / kExplosionRadius;
            if (p.frozen) p.storedImpulse += dir * 400.f * falloff;
            else p.velocity += dir * (400.f * falloff / p.mass);
            if (p.isFlammable()) p.onFire = true;
            if (p.kind == PropKind::Boulder && d < 3.f) p.destroyed = true; // mining
        }
        for (Entity* ent : entities) {
            float d = Vec3::distance(bomb.position, ent->position);
            if (d > kExplosionRadius || !ent->alive) continue;
            float falloff = 1.f - d / kExplosionRadius;
            ent->damage(static_cast<int>(kExplosionDamage * falloff));
            ent->velocity += (ent->position - bomb.position).normalized() * 8.f * falloff;
        }
    }

    void sweepDestroyed() {
        props_.erase(std::remove_if(props_.begin(), props_.end(),
                                    [](const Prop& p) { return p.destroyed; }),
                     props_.end());
    }

    EventBus& bus_;
    Terrain& terrain_;
    WeatherSystem& weather_;
    Rng& rng_;
    std::vector<Prop> props_;
    int nextId_ = 1;
    float fireSpreadTimer_ = 1.f;
    float burnTick_ = 1.f;
};

} // namespace ow
