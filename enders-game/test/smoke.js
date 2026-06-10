// Headless smoke test for the Command School game: stubs DOM/canvas,
// loads the scripts, then simulates every level for a while.
'use strict';
const fs = require('fs');
const vm = require('vm');
const path = require('path');

const JS_DIR = path.join(__dirname, '..', 'js');
const ORDER = ['util.js', 'entities.js', 'ai.js', 'levels.js', 'render.js', 'input.js', 'game.js'];

// --- DOM stubs ---
function makeEl() {
  return {
    classList: { toggle() {} },
    style: {},
    textContent: '',
    addEventListener() {}
  };
}
const elements = {};
const ctxStub = new Proxy({}, {
  get(target, key) {
    if (key in target) return target[key];
    if (key === 'createRadialGradient' || key === 'createLinearGradient') {
      return () => ({ addColorStop() {} });
    }
    return () => {};
  }
});
const canvasStub = {
  width: 1280, height: 800,
  getContext: () => ctxStub,
  addEventListener() {}
};
elements.game = canvasStub;

global.document = {
  getElementById: (id) => elements[id] || (elements[id] = makeEl()),
  addEventListener() {}
};
const rafQueue = [];
global.window = {
  addEventListener(ev, fn) { if (ev === 'DOMContentLoaded') global.__domReady = fn; },
  innerWidth: 1280, innerHeight: 800,
  location: { search: '' }
};
global.requestAnimationFrame = (fn) => { rafQueue.push(fn); };

// --- Load scripts in index.html order ---
for (const f of ORDER) {
  vm.runInThisContext(fs.readFileSync(path.join(JS_DIR, f), 'utf8'), { filename: f });
}

let failures = 0;
function check(cond, msg) {
  if (cond) console.log('PASS: ' + msg);
  else { failures++; console.error('FAIL: ' + msg); }
}

// --- Boot ---
boot();
check(G.state === 'MENU', 'boots into MENU');

function simulate(seconds) {
  const steps = Math.round(seconds / 0.016);
  for (let i = 0; i < steps; i++) update(0.016);
}

// --- Run every level for 20 simulated seconds ---
for (let i = 0; i < LEVELS.length; i++) {
  G.levelIndex = i;
  G.score = 0;
  startBattle();
  check(G.state === 'BATTLE', 'level ' + (i + 1) + ' starts battle');
  check(shipsOfFaction('human').length > 0, 'level ' + (i + 1) + ' spawns humans');
  // Send the whole fleet at the enemy so combat actually happens.
  G.selection = shipsOfFaction('human');
  issueOrder(LEVELS[i].enemyZone.x * G.WORLD_W, LEVELS[i].enemyZone.y * G.WORLD_H, false);
  simulate(20);
  check(true, 'level ' + (i + 1) + ' simulates 20s without throwing');
  check(G.levelScore.kills >= 0, 'level ' + (i + 1) + ' kill counter sane (' + G.levelScore.kills + ' kills)');
  if (G.state !== 'BATTLE') console.log('  (level ' + (i + 1) + ' resolved early: ' + G.state + ')');
}

// --- Victory path on level 1 ---
G.levelIndex = 0;
startBattle();
for (const s of G.ships) if (s.faction === 'formic') s.takeDamage(99999);
simulate(0.1);
check(G.state === 'VICTORY', 'killing all formics on level 1 yields VICTORY');
check(G.score > 0, 'victory awards score (' + G.score + ')');

// --- Defeat path ---
G.levelIndex = 0;
startBattle();
for (const s of G.ships) if (s.faction === 'human') s.takeDamage(99999);
simulate(0.1);
check(G.state === 'DEFEAT', 'losing the fleet yields DEFEAT');

// --- M.D. Device chain on level 5 ---
G.levelIndex = 4;
startBattle();
G.mdCharge = 1;
const ez = LEVELS[4].enemyZone;
const formicsBefore = G.ships.filter(s => s.faction === 'formic' && !s.dead).length;
fireMdDevice(ez.x * G.WORLD_W, ez.y * G.WORLD_H);
check(G.projectiles.some(p => p.kind === 'mdBeam'), 'M.D. beam launched');
simulate(12);
const formicsAfter = G.ships.filter(s => s.faction === 'formic' && !s.dead && s.type !== 'planet').length;
check(formicsAfter < formicsBefore, 'M.D. chain destroyed formics (' + formicsBefore + ' -> ' + formicsAfter + ')');

// --- Finale: planet death -> ENDING ---
G.levelIndex = 5;
startBattle();
check(G.planetRef && !G.planetRef.dead, 'finale spawns the planet');
beginPlanetDeath(G.planetRef);
simulate(5);
check(G.state === 'ENDING', 'planet death reaches ENDING (twist screen)');

// --- Render smoke: draw a few frames in every state without throwing ---
for (const st of ['MENU', 'BRIEFING', 'BATTLE', 'VICTORY', 'DEFEAT', 'ENDING']) {
  G.state = st;
  render(1000);
}
check(true, 'render() runs in all states without throwing');

console.log(failures === 0 ? '\nALL SMOKE TESTS PASSED' : '\n' + failures + ' FAILURES');
process.exit(failures === 0 ? 0 : 1);
