'use strict';

// Mouse coords are kept in world space (G.mouse.x/y) plus raw screen space
// (G.mouse.sx/sy). Selection and orders operate on world space.

var DRAG_THRESHOLD = 6; // world units before a click becomes a drag

function initInput() {
  canvas.addEventListener('mousedown', onMouseDown);
  canvas.addEventListener('mousemove', onMouseMove);
  canvas.addEventListener('mouseup', onMouseUp);
  canvas.addEventListener('contextmenu', function (e) { e.preventDefault(); });
  window.addEventListener('keydown', onKeyDown);
}

function updateMouse(e) {
  G.mouse.sx = e.clientX;
  G.mouse.sy = e.clientY;
  var w = screenToWorld(e.clientX, e.clientY);
  G.mouse.x = w.x;
  G.mouse.y = w.y;
}

function shipAt(x, y, faction) {
  var best = null, bestD = Infinity;
  for (var i = 0; i < G.ships.length; i++) {
    var s = G.ships[i];
    if (s.dead) continue;
    if (faction && s.faction !== faction) continue;
    var r = s.stats().radius + 8;
    var d = dist2(x, y, s.x, s.y);
    if (d < r * r && d < bestD) { bestD = d; best = s; }
  }
  return best;
}

function onMouseDown(e) {
  updateMouse(e);
  if (G.state !== 'BATTLE' || G.paused) return;

  if (e.button === 0) {
    if (G.mdTargeting) {
      fireMdDevice(G.mouse.x, G.mouse.y);
      G.mdTargeting = false;
      return;
    }
    G.mouse.down = true;
    G.mouse.dragStart = { x: G.mouse.x, y: G.mouse.y };
  } else if (e.button === 2) {
    G.mdTargeting = false;
    issueOrder(G.mouse.x, G.mouse.y, e.shiftKey);
  }
}

function onMouseMove(e) {
  updateMouse(e);
  G.hoverEnemy = (G.state === 'BATTLE') ? shipAt(G.mouse.x, G.mouse.y, 'formic') : null;
}

function onMouseUp(e) {
  updateMouse(e);
  if (e.button !== 0) return;
  if (!G.mouse.down) return;
  G.mouse.down = false;

  var d = G.mouse.dragStart;
  G.mouse.dragStart = null;
  if (!d || G.state !== 'BATTLE' || G.paused) return;

  var add = e.shiftKey;
  var dragged = dist(d.x, d.y, G.mouse.x, G.mouse.y) > DRAG_THRESHOLD;

  if (!add) G.selection = [];

  if (dragged) {
    var x0 = Math.min(d.x, G.mouse.x), x1 = Math.max(d.x, G.mouse.x);
    var y0 = Math.min(d.y, G.mouse.y), y1 = Math.max(d.y, G.mouse.y);
    for (var i = 0; i < G.ships.length; i++) {
      var s = G.ships[i];
      if (s.dead || s.faction !== 'human') continue;
      var r = s.stats().radius;
      if (s.x + r >= x0 && s.x - r <= x1 && s.y + r >= y0 && s.y - r <= y1) {
        if (G.selection.indexOf(s) === -1) G.selection.push(s);
      }
    }
  } else {
    var hit = shipAt(G.mouse.x, G.mouse.y, 'human');
    if (hit && G.selection.indexOf(hit) === -1) G.selection.push(hit);
  }
}

function issueOrder(x, y, queue) {
  if (G.selection.length === 0) return;
  var enemy = shipAt(x, y, 'formic');

  for (var i = 0; i < G.selection.length; i++) {
    var s = G.selection[i];
    if (s.dead) continue;
    var order;
    if (enemy) {
      order = { kind: 'attack', target: enemy };
    } else {
      // Small per-ship offset so squads spread instead of stacking.
      var a = (i / G.selection.length) * Math.PI * 2;
      var spread = Math.min(14 * Math.sqrt(G.selection.length), 70);
      var off = i === 0 ? 0 : spread;
      order = { kind: 'move', x: x + Math.cos(a) * off, y: y + Math.sin(a) * off };
    }
    if (queue) s.orderQueue.push(order);
    else { s.orderQueue = [order]; s.target = null; }
  }

  // Order feedback marker.
  var color = enemy ? 'rgba(255,90,90,0.9)' : 'rgba(90,255,140,0.9)';
  for (var p = 0; p < 8; p++) {
    var pa = p / 8 * Math.PI * 2;
    spawnParticle(x, y, Math.cos(pa) * 40, Math.sin(pa) * 40, 0.35, color, 2);
  }
}

function selectByType(type, add) {
  if (!add) G.selection = [];
  for (var i = 0; i < G.ships.length; i++) {
    var s = G.ships[i];
    if (!s.dead && s.faction === 'human' && s.type === type && G.selection.indexOf(s) === -1) {
      G.selection.push(s);
    }
  }
}

function onKeyDown(e) {
  var key = e.key;

  if (G.state !== 'BATTLE') {
    // Overlay screens advance on Enter/Space (also wired to buttons).
    if (key === 'Enter' || key === ' ') advanceState();
    return;
  }

  if (key === ' ' || key === 'p' || key === 'P') {
    G.paused = !G.paused;
    e.preventDefault();
    return;
  }
  if (G.paused) return;

  if (key >= '1' && key <= '5') {
    var digit = key;
    if (e.ctrlKey) {
      // Assign control group.
      G.controlGroups[digit] = G.selection.slice();
      showFlash('GROUP ' + digit + ' ASSIGNED');
      e.preventDefault();
    } else if (G.controlGroups[digit] && G.controlGroups[digit].length) {
      G.selection = G.controlGroups[digit].filter(function (s) { return !s.dead; });
    } else {
      // No group stored: select by ship class (1-4).
      var types = { '1': 'fighter', '2': 'interceptor', '3': 'cruiser', '4': 'carrier' };
      if (types[digit]) selectByType(types[digit], e.shiftKey);
    }
    return;
  }

  switch (key) {
    case 'a': case 'A':
      G.selection = shipsOfFaction('human');
      break;
    case 's': case 'S':
      for (var i = 0; i < G.selection.length; i++) {
        var sh = G.selection[i];
        sh.orderQueue = [];
        sh.target = null;
        sh.vx = 0; sh.vy = 0;
      }
      break;
    case 'd': case 'D':
      tryArmMdDevice();
      break;
    case 'Escape':
      if (G.mdTargeting) G.mdTargeting = false;
      else G.selection = [];
      break;
  }
}

function tryArmMdDevice() {
  var lvl = LEVELS[G.levelIndex];
  if (!lvl.mdAvailable) return;
  var carrier = findCarrier();
  if (!carrier) { showFlash('M.D. DEVICE LOST WITH THE DRAGON'); return; }
  if (G.mdCharge < 1) { showFlash('M.D. DEVICE STILL CHARGING'); return; }
  G.mdTargeting = !G.mdTargeting;
  if (G.mdTargeting) showFlash('M.D. DEVICE ARMED — CLICK TARGET');
}
