'use strict';

// All ship stats in one tunable table.
// faction: 'human' | 'formic'. radius is for collision and drawing scale.
var SHIP_TYPES = {
  fighter:     { faction: 'human',  hp: 30,  speed: 180, dmg: 6,  fireRate: 0.35, range: 160, radius: 8,  splash: 0,  name: 'Fighter' },
  interceptor: { faction: 'human',  hp: 50,  speed: 140, dmg: 10, fireRate: 0.5,  range: 200, radius: 10, splash: 24, name: 'Interceptor' },
  cruiser:     { faction: 'human',  hp: 160, speed: 70,  dmg: 22, fireRate: 1.2,  range: 280, radius: 14, splash: 0,  name: 'Cruiser' },
  carrier:     { faction: 'human',  hp: 400, speed: 45,  dmg: 0,  fireRate: 0,    range: 0,   radius: 22, splash: 0,  name: 'Carrier' },

  drone:       { faction: 'formic', hp: 18,  speed: 200, dmg: 4,  fireRate: 0.6,  range: 90,  radius: 7,  splash: 0,  name: 'Drone' },
  warrior:     { faction: 'formic', hp: 60,  speed: 120, dmg: 9,  fireRate: 0.7,  range: 130, radius: 11, splash: 0,  name: 'Warrior' },
  guardian:    { faction: 'formic', hp: 220, speed: 50,  dmg: 18, fireRate: 1.1,  range: 200, radius: 16, splash: 0,  name: 'Guardian' },
  queen:       { faction: 'formic', hp: 600, speed: 30,  dmg: 0,  fireRate: 0,    range: 0,   radius: 26, splash: 0,  name: 'Queen' },
  planet:      { faction: 'formic', hp: 2000, speed: 0,  dmg: 0,  fireRate: 0,    range: 0,   radius: 70, splash: 0,  name: 'Homeworld' }
};

var nextShipId = 1;

function Ship(type, x, y) {
  var t = SHIP_TYPES[type];
  this.id = nextShipId++;
  this.type = type;
  this.faction = t.faction;
  this.x = x; this.y = y;
  this.vx = 0; this.vy = 0;
  this.angle = t.faction === 'human' ? 0 : Math.PI;
  this.hp = t.hp;
  this.maxHp = t.hp;
  this.cooldown = rand(0, t.fireRate);
  this.target = null;          // ship currently engaged
  this.orderQueue = [];        // [{kind:'move', x, y} | {kind:'attack', target}]
  this.aiState = 'swarm';      // formics: swarm | guard | frenzy
  this.guardAnchor = null;     // {x, y, radius} for guard orbit
  this.guardPhase = rand(0, Math.PI * 2);
  this.speedMul = 1;
  this.dmgMul = 1;
  this.frenzyTime = 0;
  this.dead = false;
}

Ship.prototype.stats = function () { return SHIP_TYPES[this.type]; };

Ship.prototype.takeDamage = function (dmg) {
  this.hp -= dmg;
  if (this.hp <= 0 && !this.dead) {
    this.dead = true;
    if (this.faction === 'formic') G.levelScore.kills++;
    spawnExplosion(this.x, this.y, this.stats().radius);
  }
};

// kind: 'bolt' (human), 'spit' (formic), 'mdBeam' (Little Doctor)
function Projectile(x, y, tx, ty, speed, dmg, faction, kind, splash) {
  var d = dist(x, y, tx, ty) || 1;
  this.x = x; this.y = y;
  this.vx = (tx - x) / d * speed;
  this.vy = (ty - y) / d * speed;
  this.dmg = dmg;
  this.faction = faction;
  this.kind = kind;
  this.splash = splash || 0;
  this.life = kind === 'mdBeam' ? 6 : (d / speed + 0.15);
  this.dead = false;
}

Projectile.prototype.update = function (dt) {
  this.x += this.vx * dt;
  this.y += this.vy * dt;
  this.life -= dt;
  if (this.life <= 0) this.dead = true;
};

function Particle(x, y, vx, vy, life, color, size) {
  this.x = x; this.y = y;
  this.vx = vx; this.vy = vy;
  this.life = life; this.maxLife = life;
  this.color = color;
  this.size = size;
}

function spawnParticle(x, y, vx, vy, life, color, size) {
  if (G.particles.length > 600) return;
  G.particles.push(new Particle(x, y, vx, vy, life, color, size));
}

function spawnExplosion(x, y, radius) {
  var n = clamp(Math.floor(radius * 1.8), 12, 30);
  for (var i = 0; i < n; i++) {
    var a = rand(0, Math.PI * 2);
    var sp = rand(20, 60 + radius * 6);
    var color = Math.random() < 0.5 ? '#ffb347' : (Math.random() < 0.5 ? '#ff5533' : '#ffe9a0');
    spawnParticle(x, y, Math.cos(a) * sp, Math.sin(a) * sp, rand(0.3, 0.9), color, rand(1.5, 3.5));
  }
  G.shake = Math.min(G.shake + radius * 0.25, 14);
}

function spawnEngineTrail(ship) {
  if (Math.random() > 0.4) return;
  var color = ship.faction === 'human' ? 'rgba(120,220,255,0.7)' : 'rgba(255,160,80,0.6)';
  spawnParticle(
    ship.x - Math.cos(ship.angle) * ship.stats().radius,
    ship.y - Math.sin(ship.angle) * ship.stats().radius,
    -ship.vx * 0.2 + rand(-8, 8), -ship.vy * 0.2 + rand(-8, 8),
    rand(0.2, 0.45), color, rand(1, 2)
  );
}

function shipsOfFaction(faction) {
  var out = [];
  for (var i = 0; i < G.ships.length; i++) {
    if (!G.ships[i].dead && G.ships[i].faction === faction) out.push(G.ships[i]);
  }
  return out;
}

function nearestShip(x, y, faction, maxDist) {
  var best = null, bestD = maxDist ? maxDist * maxDist : Infinity;
  for (var i = 0; i < G.ships.length; i++) {
    var s = G.ships[i];
    if (s.dead || s.faction !== faction) continue;
    var d = dist2(x, y, s.x, s.y);
    if (d < bestD) { bestD = d; best = s; }
  }
  return best;
}

function findCarrier() {
  for (var i = 0; i < G.ships.length; i++) {
    var s = G.ships[i];
    if (!s.dead && s.type === 'carrier') return s;
  }
  return null;
}

function findShipType(type) {
  for (var i = 0; i < G.ships.length; i++) {
    var s = G.ships[i];
    if (!s.dead && s.type === type) return s;
  }
  return null;
}
