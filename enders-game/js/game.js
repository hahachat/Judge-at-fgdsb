'use strict';

// ---------------------------------------------------------------------------
// State machine + overlays
// ---------------------------------------------------------------------------

var overlayIds = ['menu', 'briefing', 'victory', 'defeat', 'ending'];
var typewriter = { lines: [], line: 0, chars: 0, timer: null };

function setState(s) {
  G.state = s;
  G.stateTime = 0;
  G.paused = false;
  G.mdTargeting = false;

  for (var i = 0; i < overlayIds.length; i++) {
    var el = document.getElementById(overlayIds[i]);
    if (el) el.classList.toggle('visible', overlayIds[i] === s.toLowerCase());
  }
  document.getElementById('overlay').classList.toggle(
    'visible', s !== 'BATTLE'
  );

  if (s === 'MENU') {
    var cont = document.getElementById('menu-continue');
    cont.style.display = G.best.unlocked > 0 ? 'inline-block' : 'none';
    cont.textContent = 'CONTINUE — SIM ' + (Math.min(G.best.unlocked, LEVELS.length - 1) + 1);
    document.getElementById('menu-best').textContent =
      G.best.score > 0 ? 'BEST SCORE: ' + G.best.score : '';
  } else if (s === 'BRIEFING') {
    startBriefingText();
  } else if (s === 'VICTORY') {
    document.getElementById('victory-stats').textContent =
      'Formics destroyed: ' + G.levelScore.kills +
      '  |  Time: ' + Math.round(G.levelScore.elapsed) + 's' +
      '  |  Score: ' + G.score;
  } else if (s === 'ENDING') {
    document.getElementById('ending-score').textContent = 'FINAL SCORE: ' + G.score;
    if (G.score > G.best.score) { G.best.score = G.score; saveBest(); }
  }
}

function startBriefingText() {
  var lvl = LEVELS[G.levelIndex];
  document.getElementById('briefing-title').textContent =
    'SIMULATION ' + (G.levelIndex + 1) + ' — ' + lvl.name.toUpperCase();
  var body = document.getElementById('briefing-body');
  body.textContent = '';
  typewriter.lines = lvl.briefing;
  typewriter.line = 0;
  typewriter.chars = 0;
  if (typewriter.timer) clearInterval(typewriter.timer);
  typewriter.timer = setInterval(function () {
    if (G.state !== 'BRIEFING' || typewriter.line >= typewriter.lines.length) {
      clearInterval(typewriter.timer);
      typewriter.timer = null;
      return;
    }
    var line = typewriter.lines[typewriter.line];
    typewriter.chars += 2;
    if (typewriter.chars >= line.length) {
      typewriter.chars = 0;
      typewriter.line++;
    }
    var out = '';
    for (var i = 0; i < typewriter.line; i++) out += typewriter.lines[i] + '\n';
    if (typewriter.line < typewriter.lines.length) {
      out += typewriter.lines[typewriter.line].substring(0, typewriter.chars);
    }
    body.textContent = out;
  }, 25);
}

// Advance from any non-battle state (Enter/Space/buttons).
function advanceState() {
  switch (G.state) {
    case 'MENU':
      startCampaign(0);
      break;
    case 'BRIEFING':
      startBattle();
      break;
    case 'VICTORY':
      G.levelIndex++;
      if (G.levelIndex >= LEVELS.length) setState('ENDING');
      else setState('BRIEFING');
      break;
    case 'DEFEAT':
      setState('BRIEFING');
      break;
    case 'ENDING':
      G.levelIndex = 0;
      G.score = 0;
      setState('MENU');
      break;
  }
}

function startCampaign(levelIndex) {
  G.levelIndex = levelIndex;
  G.score = 0;
  setState('BRIEFING');
}

// ---------------------------------------------------------------------------
// Level setup
// ---------------------------------------------------------------------------

function spawnFleet(fleet, zone) {
  var cx = zone.x * G.WORLD_W, cy = zone.y * G.WORLD_H;
  var spawned = [];
  for (var type in fleet) {
    for (var n = 0; n < fleet[type]; n++) {
      var a = rand(0, Math.PI * 2);
      var r = rand(0, 90);
      var s = new Ship(type, clamp(cx + Math.cos(a) * r, 30, G.WORLD_W - 30),
        clamp(cy + Math.sin(a) * r, 30, G.WORLD_H - 30));
      G.ships.push(s);
      spawned.push(s);
    }
  }
  return spawned;
}

function startBattle() {
  var lvl = LEVELS[G.levelIndex];
  G.ships = [];
  G.projectiles = [];
  G.particles = [];
  G.shockwaves = [];
  G.selection = [];
  G.controlGroups = {};
  G.levelScore = { kills: 0, elapsed: 0 };
  G.waveTimer = 0;
  G.spawnedWaves = [];
  G.surviveTimer = 0;
  G.swarmPulse = 0;
  G.chainQueue = [];
  G.chainTimer = 0;
  G.planetDying = false;
  G.planetDeathTime = 0;
  G.queenRef = null;
  G.planetRef = null;
  G.frenzyTriggered = false;
  G.trickleTimer = 0;
  G.mdCharge = lvl.mdAvailable ? (lvl.mdStartCharge || 0) : 0;

  spawnFleet(lvl.playerFleet, lvl.playerZone);
  spawnFleet(lvl.enemyFleet, lvl.enemyZone);

  if (lvl.queen) {
    var qx = lvl.queen.x * G.WORLD_W, qy = lvl.queen.y * G.WORLD_H;
    var queen = new Ship('queen', qx, qy);
    queen.aiState = 'guard';
    queen.guardAnchor = { x: qx, y: qy, radius: 25 };
    G.ships.push(queen);
    G.queenRef = queen;
    for (var g = 0; g < lvl.queen.guardians; g++) {
      var ga = g / lvl.queen.guardians * Math.PI * 2;
      var guard = new Ship('guardian',
        qx + Math.cos(ga) * lvl.queen.guardRadius,
        qy + Math.sin(ga) * lvl.queen.guardRadius);
      guard.aiState = 'guard';
      guard.guardAnchor = { x: qx, y: qy, radius: lvl.queen.guardRadius };
      guard.guardPhase = ga;
      G.ships.push(guard);
    }
  }

  if (lvl.planet) {
    var px = lvl.planet.x * G.WORLD_W, py = lvl.planet.y * G.WORLD_H;
    var planet = new Ship('planet', px, py);
    G.ships.push(planet);
    G.planetRef = planet;
    for (var ri = 0; ri < lvl.rings.length; ri++) {
      var ring = lvl.rings[ri];
      for (var k = 0; k < ring.count; k++) {
        var ra = k / ring.count * Math.PI * 2 + ri * 0.4;
        var ship = new Ship(ring.type,
          clamp(px + Math.cos(ra) * ring.radius, 20, G.WORLD_W - 20),
          clamp(py + Math.sin(ra) * ring.radius, 20, G.WORLD_H - 20));
        ship.aiState = 'guard';
        ship.guardAnchor = { x: px, y: py, radius: ring.radius };
        ship.guardPhase = ra;
        G.ships.push(ship);
      }
    }
  }

  setState('BATTLE');
}

// ---------------------------------------------------------------------------
// Per-frame update
// ---------------------------------------------------------------------------

function update(dt) {
  G.swarmPulse += dt;
  G.levelScore.elapsed += dt;
  G.shake = Math.max(0, G.shake - dt * 30);
  if (G.flashMsg) {
    G.flashMsg.t -= dt;
    if (G.flashMsg.t <= 0) G.flashMsg = null;
  }

  var lvl = LEVELS[G.levelIndex];

  // M.D. charge.
  if (lvl.mdAvailable && G.mdCharge < 1 && findCarrier()) {
    var was = G.mdCharge;
    G.mdCharge = Math.min(1, G.mdCharge + G.mdChargeRate * dt);
    if (was < 1 && G.mdCharge >= 1) showFlash('M.D. DEVICE READY — PRESS D');
  }

  // Scheduled reinforcement waves.
  G.waveTimer += dt;
  for (var w = 0; w < lvl.waves.length; w++) {
    if (G.waveTimer >= lvl.waves[w].t && G.spawnedWaves.indexOf(w) === -1) {
      G.spawnedWaves.push(w);
      spawnFleet(lvl.waves[w].fleet, lvl.waves[w].zone);
      showFlash('FORMIC REINFORCEMENTS DETECTED');
    }
  }

  // Endless trickle (finale).
  if (lvl.trickle && !G.planetDying) {
    G.trickleTimer += dt;
    if (G.trickleTimer >= lvl.trickle.every) {
      G.trickleTimer = 0;
      var edge = Math.random() < 0.5 ? { x: 0.98, y: rand(0.1, 0.9) } : { x: rand(0.6, 0.98), y: Math.random() < 0.5 ? 0.02 : 0.98 };
      spawnFleet(lvl.trickle.fleet, edge);
    }
  }

  // Ships.
  for (var i = 0; i < G.ships.length; i++) {
    var s = G.ships[i];
    if (s.dead) continue;
    s.cooldown = Math.max(0, s.cooldown - dt);
    if (s.faction === 'human') updateHumanShip(s, dt);
    else if (!G.planetDying) updateFormicAI(s, dt);

    s.x = clamp(s.x + s.vx * dt, 15, G.WORLD_W - 15);
    s.y = clamp(s.y + s.vy * dt, 15, G.WORLD_H - 15);

    // Face direction of travel, or the current target when nearly still.
    var speed = Math.abs(s.vx) + Math.abs(s.vy);
    if (speed > 20) {
      s.angle = angleLerp(s.angle, Math.atan2(s.vy, s.vx), clamp(dt * 6, 0, 1));
    } else if (s.target && !s.target.dead) {
      s.angle = angleLerp(s.angle, Math.atan2(s.target.y - s.y, s.target.x - s.x), clamp(dt * 4, 0, 1));
    }
  }

  // Queen decapitation.
  if (G.queenRef && G.queenRef.dead && !G.frenzyTriggered) {
    G.frenzyTriggered = true;
    triggerFrenzy();
  }

  updateProjectiles(dt);
  updateChainReaction(dt);
  updateParticles(dt);
  updateShockwaves(dt);

  if (G.planetDying) {
    updatePlanetDeath(dt);
    return; // scripted ending sequence overrides win/lose checks
  }

  // Sweep dead ships out (selection/groups keep references; they filter dead).
  G.ships = G.ships.filter(function (sh) { return !sh.dead; });
  G.selection = G.selection.filter(function (sh) { return !sh.dead; });

  checkWinLose(lvl);
}

function updateHumanShip(ship, dt) {
  var stats = ship.stats();
  var order = ship.orderQueue[0];

  if (order) {
    if (order.kind === 'move') {
      var d = dist(ship.x, ship.y, order.x, order.y);
      if (d < 14) {
        ship.orderQueue.shift();
        ship.vx *= 0.5; ship.vy *= 0.5;
      } else {
        // Seek with arrive: ease off inside 80 units.
        var sp = stats.speed * clamp(d / 80, 0.3, 1);
        ship.vx = lerp(ship.vx, (order.x - ship.x) / d * sp, clamp(dt * 4, 0, 1));
        ship.vy = lerp(ship.vy, (order.y - ship.y) / d * sp, clamp(dt * 4, 0, 1));
      }
    } else if (order.kind === 'attack') {
      if (!order.target || order.target.dead) {
        ship.orderQueue.shift();
      } else {
        ship.target = order.target;
        var td = dist(ship.x, ship.y, order.target.x, order.target.y);
        if (td > stats.range * 0.8) {
          ship.vx = lerp(ship.vx, (order.target.x - ship.x) / td * stats.speed, clamp(dt * 4, 0, 1));
          ship.vy = lerp(ship.vy, (order.target.y - ship.y) / td * stats.speed, clamp(dt * 4, 0, 1));
        } else {
          ship.vx *= Math.pow(0.2, dt * 3);
          ship.vy *= Math.pow(0.2, dt * 3);
        }
      }
    }
  } else {
    ship.vx *= Math.pow(0.15, dt * 3);
    ship.vy *= Math.pow(0.15, dt * 3);
  }

  // Auto-acquire: ships defend themselves while idle or moving (an explicit
  // attack order keeps its target, but it never blocks shots of opportunity).
  if (!(order && order.kind === 'attack') &&
      (!ship.target || ship.target.dead ||
       dist2(ship.x, ship.y, ship.target.x, ship.target.y) > stats.range * stats.range)) {
    ship.target = stats.range > 0 ? nearestShip(ship.x, ship.y, 'formic', stats.range) : null;
  }

  // Fire (turreted — no facing requirement, keeps control feel responsive).
  var t = ship.target;
  if (t && !t.dead && stats.dmg > 0 && ship.cooldown <= 0 &&
      dist2(ship.x, ship.y, t.x, t.y) <= stats.range * stats.range) {
    ship.cooldown = stats.fireRate;
    G.projectiles.push(new Projectile(
      ship.x, ship.y, t.x, t.y, 480, stats.dmg, 'human', 'bolt', stats.splash));
  }
}

function updateProjectiles(dt) {
  for (var i = 0; i < G.projectiles.length; i++) {
    var p = G.projectiles[i];
    if (p.dead) continue;
    p.update(dt);

    if (p.kind === 'mdBeam') {
      // Detonates on contact with any Formic ship or the planet,
      // or when it burns out at the end of its run.
      for (var j = 0; j < G.ships.length; j++) {
        var s = G.ships[j];
        if (s.dead || s.faction !== 'formic') continue;
        var rr = s.stats().radius + 6;
        if (dist2(p.x, p.y, s.x, s.y) < rr * rr) {
          p.dead = true;
          detonateMd(p.x, p.y, s);
          break;
        }
      }
      if (!p.dead && p.life <= 0) detonateMd(p.x, p.y, null);
      continue;
    }

    var targetFaction = p.faction === 'human' ? 'formic' : 'human';
    for (var k = 0; k < G.ships.length; k++) {
      var sh = G.ships[k];
      if (sh.dead || sh.faction !== targetFaction) continue;
      var hr = sh.stats().radius + 3;
      if (dist2(p.x, p.y, sh.x, sh.y) < hr * hr) {
        p.dead = true;
        sh.takeDamage(p.dmg);
        spawnParticle(p.x, p.y, rand(-25, 25), rand(-25, 25), 0.25,
          p.faction === 'human' ? '#bff0ff' : '#ffcf90', 2);
        // Interceptor splash.
        if (p.splash > 0) {
          for (var m = 0; m < G.ships.length; m++) {
            var os = G.ships[m];
            if (os.dead || os === sh || os.faction !== targetFaction) continue;
            if (dist2(p.x, p.y, os.x, os.y) < p.splash * p.splash) {
              os.takeDamage(p.dmg * 0.5);
            }
          }
        }
        break;
      }
    }
  }
  G.projectiles = G.projectiles.filter(function (p2) { return !p2.dead; });
}

function updateParticles(dt) {
  for (var i = 0; i < G.particles.length; i++) {
    var p = G.particles[i];
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    p.life -= dt;
  }
  G.particles = G.particles.filter(function (p2) { return p2.life > 0; });
}

function updateShockwaves(dt) {
  for (var i = 0; i < G.shockwaves.length; i++) {
    var w = G.shockwaves[i];
    w.life -= dt;
    w.r = w.maxR * (1 - w.life / w.maxLife);
  }
  G.shockwaves = G.shockwaves.filter(function (w2) { return w2.life > 0; });
}

// ---------------------------------------------------------------------------
// M.D. Device — the Little Doctor
// ---------------------------------------------------------------------------

function fireMdDevice(tx, ty) {
  var carrier = findCarrier();
  if (!carrier || G.mdCharge < 1) return;
  G.mdCharge = 0;
  G.projectiles.push(new Projectile(carrier.x, carrier.y, tx, ty, 260, 0, 'human', 'mdBeam', 0));
  showFlash('M.D. DEVICE FIRED');
  G.shake = 6;
}

function detonateMd(x, y, struck) {
  if (struck && struck.type === 'planet') {
    beginPlanetDeath(struck);
    return;
  }
  if (struck) struck.takeDamage(500);
  G.chainQueue = [{ x: x, y: y, gen: 0 }];
  G.chainTimer = 0;
  addShockwave(x, y, 120, 0.6);
  G.shake = 12;
}

function addShockwave(x, y, maxR, life) {
  G.shockwaves.push({ x: x, y: y, r: 0, maxR: maxR, life: life, maxLife: life });
}

// BFS by generation, one generation every 80ms, radius and damage decaying.
function updateChainReaction(dt) {
  if (G.chainQueue.length === 0) return;
  G.chainTimer += dt;
  if (G.chainTimer < 0.08) return;
  G.chainTimer = 0;

  var queue = G.chainQueue;
  G.chainQueue = [];

  for (var q = 0; q < queue.length; q++) {
    var node = queue[q];
    var radius = 120 * Math.pow(0.85, node.gen);
    var dmg = 90 * Math.pow(0.85, node.gen);
    if (radius < 30) continue;

    addShockwave(node.x, node.y, radius, 0.5);

    for (var i = 0; i < G.ships.length; i++) {
      var s = G.ships[i];
      if (s.dead) continue; // the chain does not know friend from enemy
      if (dist2(node.x, node.y, s.x, s.y) < radius * radius) {
        if (s.type === 'planet') {
          beginPlanetDeath(s);
          return;
        }
        var wasAlive = !s.dead;
        s.takeDamage(dmg);
        if (wasAlive && s.dead) {
          G.chainQueue.push({ x: s.x, y: s.y, gen: node.gen + 1 });
          // Blast pushes debris outward.
          var a = Math.atan2(s.y - node.y, s.x - node.x);
          for (var pp = 0; pp < 6; pp++) {
            spawnParticle(s.x, s.y, Math.cos(a + rand(-0.5, 0.5)) * rand(60, 140),
              Math.sin(a + rand(-0.5, 0.5)) * rand(60, 140), rand(0.4, 0.8), '#ffffff', 2.5);
          }
        }
      }
    }
  }
  if (G.chainQueue.length > 0) G.shake = Math.min(G.shake + 4, 14);
}

function beginPlanetDeath(planet) {
  if (G.planetDying) return;
  G.planetDying = true;
  G.planetDeathTime = 0;
  G.chainQueue = [];
  G.mdTargeting = false;
  showFlash('MOLECULAR DISRUPTION CASCADE — TOTAL');
  G.shake = 14;
  G.planetRef = planet;
}

// Scripted 4-second cascade: expanding rings consume everything, then ENDING.
function updatePlanetDeath(dt) {
  G.planetDeathTime += dt;
  var p = G.planetRef;
  var waveR = G.planetDeathTime * 350; // expanding kill front

  if (p) {
    if (Math.random() < dt * 12) {
      addShockwave(p.x, p.y, rand(150, waveR + 200), rand(0.5, 1.0));
    }
    for (var i = 0; i < G.ships.length; i++) {
      var s = G.ships[i];
      if (s.dead || s === p) continue;
      if (dist2(p.x, p.y, s.x, s.y) < waveR * waveR) {
        s.takeDamage(99999);
      }
    }
    if (G.planetDeathTime > 1.2 && !p.dead) {
      p.dead = true;
      spawnExplosion(p.x, p.y, 70);
      addShockwave(p.x, p.y, 700, 1.5);
    }
  }
  G.shake = Math.min(G.shake + dt * 8, 16);

  if (G.planetDeathTime >= 4) {
    // Finale complete — score it and roll the twist.
    G.score += G.levelScore.kills * 10 + 1000;
    if (G.levelIndex >= G.best.unlocked) {
      G.best.unlocked = G.levelIndex + 1;
      saveBest();
    }
    setState('ENDING');
  }
}

// ---------------------------------------------------------------------------
// Win / lose
// ---------------------------------------------------------------------------

function checkWinLose(lvl) {
  var humansAlive = false, formicsAlive = false, carrierAlive = false;
  for (var i = 0; i < G.ships.length; i++) {
    var s = G.ships[i];
    if (s.dead) continue;
    if (s.faction === 'human') {
      humansAlive = true;
      if (s.type === 'carrier') carrierAlive = true;
    } else if (s.type !== 'planet') {
      formicsAlive = true;
    }
  }

  // Lose first: defeat trumps simultaneous wipeouts.
  if (!humansAlive || (lvl.loseCond === 'carrierDead' &&
      hasShipType(lvl.playerFleet, 'carrier') && !carrierAlive)) {
    setState('DEFEAT');
    return;
  }

  var won = false;
  switch (lvl.winCond) {
    case 'destroyAll':
      won = !formicsAlive && allWavesSpawned(lvl);
      break;
    case 'killQueen':
      won = !!G.queenRef && G.queenRef.dead;
      break;
    case 'surviveTime':
      G.surviveTimer = G.levelScore.elapsed;
      won = G.surviveTimer >= lvl.surviveTime;
      break;
    case 'destroyPlanet':
      // Handled by beginPlanetDeath; normal-fire kill also counts.
      won = !!G.planetRef && G.planetRef.dead;
      if (won) { beginPlanetDeath(G.planetRef); return; }
      break;
  }

  if (won) {
    var shipsRemaining = shipsOfFaction('human').length;
    var timeBonus = Math.max(0, Math.round(lvl.parTime - G.levelScore.elapsed));
    G.score += G.levelScore.kills * 10 + shipsRemaining * 50 + timeBonus;
    if (G.levelIndex + 1 > G.best.unlocked) {
      G.best.unlocked = G.levelIndex + 1;
      saveBest();
    }
    setState('VICTORY');
  }
}

function hasShipType(fleet, type) {
  return fleet && fleet[type] > 0;
}

function allWavesSpawned(lvl) {
  return G.spawnedWaves.length >= lvl.waves.length;
}

// ---------------------------------------------------------------------------
// Boot + main loop
// ---------------------------------------------------------------------------

function boot() {
  loadBest();
  initRender();
  initInput();

  G.debug = /[?&]debug=1/.test(window.location.search);
  if (G.debug) {
    window.setLevel = function (n) {
      G.levelIndex = clamp(n, 0, LEVELS.length - 1);
      setState('BRIEFING');
    };
    window.winLevel = function () {
      for (var i = 0; i < G.ships.length; i++) {
        var s = G.ships[i];
        if (s.faction === 'formic') s.takeDamage(99999);
      }
    };
  }

  document.getElementById('menu-start').addEventListener('click', function () {
    startCampaign(0);
  });
  document.getElementById('menu-continue').addEventListener('click', function () {
    startCampaign(Math.min(G.best.unlocked, LEVELS.length - 1));
  });
  document.getElementById('briefing-launch').addEventListener('click', advanceState);
  document.getElementById('victory-next').addEventListener('click', advanceState);
  document.getElementById('defeat-retry').addEventListener('click', advanceState);
  document.getElementById('ending-restart').addEventListener('click', advanceState);

  setState('MENU');

  var last = performance.now();
  function frame(now) {
    var dt = clamp((now - last) / 1000, 0, 0.05);
    last = now;
    G.stateTime += dt;

    if (G.state === 'BATTLE' && !G.paused) {
      update(dt);
    } else if (G.state === 'ENDING' || G.state === 'VICTORY' || G.state === 'DEFEAT') {
      // Let debris drift behind the overlay.
      updateParticles(dt);
      updateShockwaves(dt);
      G.shake = Math.max(0, G.shake - dt * 30);
    }

    render(now);
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
}

// Allow `node --check` / headless inspection without a DOM.
if (typeof window !== 'undefined') {
  window.addEventListener('DOMContentLoaded', boot);
}
