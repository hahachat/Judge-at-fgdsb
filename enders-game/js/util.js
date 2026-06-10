'use strict';

// Global game namespace. All other scripts hang state and helpers off `G`.
var G = {
  // World is a fixed logical size, scaled to fit the window.
  WORLD_W: 1600,
  WORLD_H: 1000,

  state: 'MENU',          // MENU | BRIEFING | BATTLE | VICTORY | DEFEAT | ENDING
  stateTime: 0,           // seconds since the current state began
  paused: false,

  levelIndex: 0,
  score: 0,
  levelScore: { kills: 0, elapsed: 0 },

  ships: [],
  projectiles: [],
  particles: [],
  shockwaves: [],         // expanding M.D. rings {x, y, r, maxR, life, maxLife}
  selection: [],
  controlGroups: {},      // digit -> array of ship ids

  mouse: { x: 0, y: 0, sx: 0, sy: 0, down: false, dragStart: null },
  hoverEnemy: null,

  mdCharge: 0,            // 0..1
  mdChargeRate: 1 / 45,   // full charge in 45s
  mdTargeting: false,
  chainQueue: [],
  chainTimer: 0,
  chainGeneration: 0,
  planetDying: false,
  planetDeathTime: 0,

  swarmPulse: 0,          // global timer driving Formic wave pulsing
  shake: 0,               // screen shake magnitude
  flashMsg: null,         // { text, t }
  waveTimer: 0,           // for reinforcement schedules
  spawnedWaves: [],
  surviveTimer: 0,

  best: { score: 0, unlocked: 0 },
  debug: false
};

function rand(a, b) { return a + Math.random() * (b - a); }
function randInt(a, b) { return Math.floor(rand(a, b + 1)); }
function clamp(v, lo, hi) { return v < lo ? lo : (v > hi ? hi : v); }
function lerp(a, b, t) { return a + (b - a) * t; }

function dist2(ax, ay, bx, by) {
  var dx = bx - ax, dy = by - ay;
  return dx * dx + dy * dy;
}
function dist(ax, ay, bx, by) { return Math.sqrt(dist2(ax, ay, bx, by)); }

// Shortest-path angular interpolation.
function angleLerp(a, b, t) {
  var d = (b - a) % (Math.PI * 2);
  if (d > Math.PI) d -= Math.PI * 2;
  if (d < -Math.PI) d += Math.PI * 2;
  return a + d * t;
}

function loadBest() {
  try {
    var raw = localStorage.getItem('endersGameBest');
    if (raw) G.best = JSON.parse(raw);
  } catch (e) { /* storage unavailable; play without persistence */ }
}

function saveBest() {
  try {
    localStorage.setItem('endersGameBest', JSON.stringify(G.best));
  } catch (e) { /* ignore */ }
}
