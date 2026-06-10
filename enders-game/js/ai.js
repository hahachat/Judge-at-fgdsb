'use strict';

// Formic steering: cohesion/separation (boids-lite) + an objective force that
// depends on aiState, modulated by a global "wave pulse" so the swarm surges.

var AI = {
  COHESION_RADIUS: 150,
  SEPARATION_RADIUS: 28,
  GUARD_THREAT_RADIUS: 350
};

function updateFormicAI(ship, dt) {
  var stats = ship.stats();
  if (stats.speed === 0) return; // queen-less planet etc.

  var fx = 0, fy = 0;

  // --- Cohesion + separation against nearby formics ---
  var cx = 0, cy = 0, count = 0;
  for (var i = 0; i < G.ships.length; i++) {
    var o = G.ships[i];
    if (o === ship || o.dead || o.faction !== 'formic') continue;
    var d2 = dist2(ship.x, ship.y, o.x, o.y);
    if (d2 < AI.COHESION_RADIUS * AI.COHESION_RADIUS) {
      cx += o.x; cy += o.y; count++;
      if (d2 < AI.SEPARATION_RADIUS * AI.SEPARATION_RADIUS && d2 > 0.01) {
        var d = Math.sqrt(d2);
        fx += (ship.x - o.x) / d * 90;
        fy += (ship.y - o.y) / d * 90;
      }
    }
  }
  if (count > 0) {
    cx /= count; cy /= count;
    fx += (cx - ship.x) * 0.25;
    fy += (cy - ship.y) * 0.25;
  }

  // --- Objective force ---
  // Swarm aggression ebbs and surges with a global sine pulse.
  var pulse = 0.65 + 0.35 * Math.sin(G.swarmPulse * 0.9);

  if (ship.frenzyTime > 0) {
    ship.frenzyTime -= dt;
    if (ship.frenzyTime <= 0) ship.speedMul = 1; // rage over; dmgMul stays reduced
  }

  if (ship.aiState === 'guard' && ship.guardAnchor) {
    var anchor = ship.guardAnchor;
    var threat = nearestShip(anchor.x, anchor.y, 'human', AI.GUARD_THREAT_RADIUS);
    if (threat) {
      ship.target = threat;
      fx += (threat.x - ship.x) * 0.8 * pulse;
      fy += (threat.y - ship.y) * 0.8 * pulse;
    } else {
      // Orbit the anchor.
      ship.guardPhase += dt * (30 / anchor.radius) * 2;
      var gx = anchor.x + Math.cos(ship.guardPhase) * anchor.radius;
      var gy = anchor.y + Math.sin(ship.guardPhase) * anchor.radius;
      fx += (gx - ship.x) * 1.2;
      fy += (gy - ship.y) * 1.2;
      ship.target = null;
    }
  } else {
    // swarm / frenzy: seek a human target.
    var target = ship.target;
    if (!target || target.dead) {
      // Drones fight in waves: copy the target of the nearest warrior if it has one.
      target = null;
      if (ship.type === 'drone') {
        var leader = null, bestD = 220 * 220;
        for (var j = 0; j < G.ships.length; j++) {
          var w = G.ships[j];
          if (w.dead || w.type !== 'warrior' || !w.target || w.target.dead) continue;
          var wd = dist2(ship.x, ship.y, w.x, w.y);
          if (wd < bestD) { bestD = wd; leader = w; }
        }
        if (leader) target = leader.target;
      }
      if (!target) target = nearestShip(ship.x, ship.y, 'human');
      ship.target = target;
    }
    if (target) {
      fx += (target.x - ship.x) * 0.9 * pulse;
      fy += (target.y - ship.y) * 0.9 * pulse;
    }
  }

  // --- Apply steering ---
  var fmag = Math.sqrt(fx * fx + fy * fy);
  if (fmag > 1) {
    var maxSpeed = stats.speed * ship.speedMul;
    ship.vx = lerp(ship.vx, fx / fmag * maxSpeed, clamp(dt * 2.5, 0, 1));
    ship.vy = lerp(ship.vy, fy / fmag * maxSpeed, clamp(dt * 2.5, 0, 1));
  }

  // --- Fire at target when in range and roughly facing it ---
  var t = ship.target;
  if (t && !t.dead && stats.dmg > 0) {
    var dd = dist(ship.x, ship.y, t.x, t.y);
    if (dd < stats.range) {
      var aimAngle = Math.atan2(t.y - ship.y, t.x - ship.x);
      var diff = Math.abs(((aimAngle - ship.angle) % (Math.PI * 2) + Math.PI * 3) % (Math.PI * 2) - Math.PI);
      if (diff < 0.9 && ship.cooldown <= 0) {
        ship.cooldown = stats.fireRate;
        G.projectiles.push(new Projectile(
          ship.x, ship.y, t.x, t.y, 320,
          stats.dmg * ship.dmgMul, 'formic', 'spit', 0
        ));
      }
    }
  }
}

// Called once when the queen dies: surviving formics rage, then weaken.
function triggerFrenzy() {
  for (var i = 0; i < G.ships.length; i++) {
    var s = G.ships[i];
    if (s.dead || s.faction !== 'formic') continue;
    if (s.type === 'planet') continue;
    s.aiState = 'frenzy';
    s.guardAnchor = null;
    s.speedMul = 1.3;
    s.dmgMul = 0.75;
    s.frenzyTime = 10;
  }
  showFlash('THE QUEEN IS DEAD — THE SWARM FALTERS');
}
