'use strict';

var canvas, ctx;
var viewScale = 1, viewOffX = 0, viewOffY = 0;
var stars = [];

function initRender() {
  canvas = document.getElementById('game');
  ctx = canvas.getContext('2d');
  // Three parallax layers of stars in world coordinates.
  for (var layer = 0; layer < 3; layer++) {
    for (var i = 0; i < 70; i++) {
      stars.push({
        x: rand(0, G.WORLD_W), y: rand(0, G.WORLD_H),
        layer: layer,
        size: 0.5 + layer * 0.6,
        phase: rand(0, Math.PI * 2)
      });
    }
  }
  window.addEventListener('resize', fitCanvas);
  fitCanvas();
}

function fitCanvas() {
  canvas.width = window.innerWidth;
  canvas.height = window.innerHeight;
  viewScale = Math.min(canvas.width / G.WORLD_W, canvas.height / G.WORLD_H);
  viewOffX = (canvas.width - G.WORLD_W * viewScale) / 2;
  viewOffY = (canvas.height - G.WORLD_H * viewScale) / 2;
}

function screenToWorld(sx, sy) {
  return {
    x: (sx - viewOffX) / viewScale,
    y: (sy - viewOffY) / viewScale
  };
}

function render(time) {
  ctx.fillStyle = '#04060c';
  ctx.fillRect(0, 0, canvas.width, canvas.height);

  ctx.save();
  var shakeX = 0, shakeY = 0;
  if (G.shake > 0.1) {
    shakeX = rand(-G.shake, G.shake);
    shakeY = rand(-G.shake, G.shake);
  }
  ctx.translate(viewOffX + shakeX, viewOffY + shakeY);
  ctx.scale(viewScale, viewScale);

  drawStarfield(time);
  drawWorldBorder();

  var i;
  for (i = 0; i < G.ships.length; i++) drawShip(G.ships[i], time);
  for (i = 0; i < G.projectiles.length; i++) drawProjectile(G.projectiles[i]);
  drawParticles();
  drawShockwaves();
  drawSelectionBox();
  drawMdTargeting();

  // Planet death whiteout.
  if (G.planetDying) {
    var t = clamp(G.planetDeathTime / 4, 0, 1);
    ctx.fillStyle = 'rgba(255,255,255,' + (t * t * 0.95) + ')';
    ctx.fillRect(-50, -50, G.WORLD_W + 100, G.WORLD_H + 100);
  }

  ctx.restore();

  if (G.state === 'BATTLE') drawHUD();
}

function drawStarfield(time) {
  for (var i = 0; i < stars.length; i++) {
    var s = stars[i];
    var twinkle = 0.4 + 0.6 * Math.abs(Math.sin(time * 0.0006 + s.phase));
    ctx.fillStyle = 'rgba(190,205,235,' + (twinkle * (0.3 + s.layer * 0.25)).toFixed(2) + ')';
    var drift = (time * 0.002 * (s.layer + 1)) % G.WORLD_W;
    var x = (s.x - drift + G.WORLD_W) % G.WORLD_W;
    ctx.fillRect(x, s.y, s.size, s.size);
  }
}

function drawWorldBorder() {
  ctx.strokeStyle = 'rgba(80,140,180,0.25)';
  ctx.lineWidth = 1.5;
  ctx.strokeRect(0, 0, G.WORLD_W, G.WORLD_H);
}

function drawShip(ship, time) {
  if (ship.dead) return;
  var r = ship.stats().radius;

  // Selection ring.
  if (G.selection.indexOf(ship) !== -1) {
    ctx.strokeStyle = 'rgba(90,255,140,0.9)';
    ctx.lineWidth = 1.2;
    ctx.setLineDash([4, 4]);
    ctx.beginPath();
    ctx.arc(ship.x, ship.y, r + 6, 0, Math.PI * 2);
    ctx.stroke();
    ctx.setLineDash([]);
  }

  // Red bracket on hovered enemy.
  if (ship === G.hoverEnemy) {
    ctx.strokeStyle = 'rgba(255,70,70,0.95)';
    ctx.lineWidth = 1.5;
    var b = r + 8, c = 6;
    ctx.beginPath();
    ctx.moveTo(ship.x - b, ship.y - b + c); ctx.lineTo(ship.x - b, ship.y - b); ctx.lineTo(ship.x - b + c, ship.y - b);
    ctx.moveTo(ship.x + b - c, ship.y - b); ctx.lineTo(ship.x + b, ship.y - b); ctx.lineTo(ship.x + b, ship.y - b + c);
    ctx.moveTo(ship.x + b, ship.y + b - c); ctx.lineTo(ship.x + b, ship.y + b); ctx.lineTo(ship.x + b - c, ship.y + b);
    ctx.moveTo(ship.x - b + c, ship.y + b); ctx.lineTo(ship.x - b, ship.y + b); ctx.lineTo(ship.x - b, ship.y + b - c);
    ctx.stroke();
  }

  ctx.save();
  ctx.translate(ship.x, ship.y);

  if (ship.type === 'planet') {
    drawPlanet(ship, time);
    ctx.restore();
    drawHealthBar(ship, r);
    return;
  }

  ctx.rotate(ship.angle);
  ctx.lineWidth = 1.6;

  if (ship.faction === 'human') {
    ctx.strokeStyle = '#7fd8ff';
    ctx.fillStyle = 'rgba(40,90,130,0.5)';
    if (ship.type === 'fighter') {
      ctx.beginPath();
      ctx.moveTo(r, 0); ctx.lineTo(-r * 0.8, r * 0.55); ctx.lineTo(-r * 0.4, 0); ctx.lineTo(-r * 0.8, -r * 0.55);
      ctx.closePath(); ctx.fill(); ctx.stroke();
    } else if (ship.type === 'interceptor') {
      ctx.beginPath();
      ctx.moveTo(r, 0); ctx.lineTo(-r * 0.3, r * 0.8); ctx.lineTo(-r * 0.9, r * 0.5);
      ctx.lineTo(-r * 0.5, 0); ctx.lineTo(-r * 0.9, -r * 0.5); ctx.lineTo(-r * 0.3, -r * 0.8);
      ctx.closePath(); ctx.fill(); ctx.stroke();
    } else if (ship.type === 'cruiser') {
      ctx.beginPath();
      ctx.moveTo(r * 1.2, 0); ctx.lineTo(r * 0.4, r * 0.5); ctx.lineTo(-r, r * 0.5);
      ctx.lineTo(-r * 1.2, 0); ctx.lineTo(-r, -r * 0.5); ctx.lineTo(r * 0.4, -r * 0.5);
      ctx.closePath(); ctx.fill(); ctx.stroke();
      ctx.beginPath(); ctx.moveTo(r * 0.4, 0); ctx.lineTo(r * 1.6, 0); ctx.stroke();
    } else if (ship.type === 'carrier') {
      ctx.strokeStyle = '#aee8ff';
      ctx.fillStyle = 'rgba(50,100,140,0.55)';
      ctx.beginPath();
      ctx.moveTo(r * 1.1, 0); ctx.lineTo(0, r * 0.75); ctx.lineTo(-r * 1.1, 0); ctx.lineTo(0, -r * 0.75);
      ctx.closePath(); ctx.fill(); ctx.stroke();
      // M.D. core glows with charge.
      var glow = 0.15 + G.mdCharge * 0.85;
      ctx.fillStyle = 'rgba(255,255,255,' + glow.toFixed(2) + ')';
      ctx.beginPath();
      ctx.arc(0, 0, r * 0.3 * (0.7 + 0.3 * Math.sin(time * 0.005)), 0, Math.PI * 2);
      ctx.fill();
    }
  } else {
    ctx.strokeStyle = '#ffae5e';
    ctx.fillStyle = 'rgba(120,60,25,0.55)';
    if (ship.type === 'drone') {
      ctx.beginPath(); ctx.arc(0, 0, r * 0.7, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
      ctx.beginPath();
      ctx.arc(0, 0, r * 1.1, 0.4, 1.4); ctx.stroke();
      ctx.beginPath();
      ctx.arc(0, 0, r * 1.1, -1.4, -0.4); ctx.stroke();
    } else if (ship.type === 'warrior') {
      ctx.beginPath();
      ctx.ellipse(0, 0, r, r * 0.65, 0, 0, Math.PI * 2);
      ctx.fill(); ctx.stroke();
      ctx.beginPath(); ctx.arc(r * 0.9, r * 0.35, r * 0.5, Math.PI, Math.PI * 1.7); ctx.stroke();
      ctx.beginPath(); ctx.arc(r * 0.9, -r * 0.35, r * 0.5, Math.PI * 0.3, Math.PI); ctx.stroke();
    } else if (ship.type === 'guardian') {
      ctx.strokeStyle = '#ff8044';
      ctx.beginPath(); ctx.arc(0, 0, r * 0.75, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
      for (var k = 0; k < 8; k++) {
        var a = k / 8 * Math.PI * 2;
        ctx.beginPath();
        ctx.moveTo(Math.cos(a) * r * 0.75, Math.sin(a) * r * 0.75);
        ctx.lineTo(Math.cos(a) * r * 1.15, Math.sin(a) * r * 1.15);
        ctx.stroke();
      }
    } else if (ship.type === 'queen') {
      var pulse = 1 + 0.08 * Math.sin(time * 0.004);
      ctx.strokeStyle = '#ff6a9e';
      ctx.fillStyle = 'rgba(140,40,70,0.55)';
      for (var lobe = 0; lobe < 5; lobe++) {
        var la = lobe / 5 * Math.PI * 2;
        ctx.beginPath();
        ctx.ellipse(Math.cos(la) * r * 0.45 * pulse, Math.sin(la) * r * 0.45 * pulse,
          r * 0.5, r * 0.35, la, 0, Math.PI * 2);
        ctx.fill(); ctx.stroke();
      }
      ctx.fillStyle = 'rgba(255,160,200,0.8)';
      ctx.beginPath(); ctx.arc(0, 0, r * 0.35 * pulse, 0, Math.PI * 2); ctx.fill();
    }
  }
  ctx.restore();

  drawHealthBar(ship, r);
  if (Math.abs(ship.vx) + Math.abs(ship.vy) > 10) spawnEngineTrail(ship);
}

function drawPlanet(ship, time) {
  var r = ship.stats().radius;
  var grad = ctx.createRadialGradient(-r * 0.3, -r * 0.3, r * 0.1, 0, 0, r);
  grad.addColorStop(0, '#c4744a');
  grad.addColorStop(0.6, '#7a3b22');
  grad.addColorStop(1, '#3a1a10');
  ctx.fillStyle = grad;
  ctx.beginPath(); ctx.arc(0, 0, r, 0, Math.PI * 2); ctx.fill();
  // Hive bands.
  ctx.strokeStyle = 'rgba(255,170,90,0.35)';
  ctx.lineWidth = 2;
  for (var i = 0; i < 3; i++) {
    ctx.beginPath();
    ctx.ellipse(0, 0, r * 0.95, r * (0.25 + i * 0.2), 0.3, 0, Math.PI * 2);
    ctx.stroke();
  }
  // Atmosphere glow.
  ctx.strokeStyle = 'rgba(255,140,80,' + (0.25 + 0.15 * Math.sin(time * 0.002)) + ')';
  ctx.lineWidth = 4;
  ctx.beginPath(); ctx.arc(0, 0, r + 5, 0, Math.PI * 2); ctx.stroke();
}

function drawHealthBar(ship, r) {
  if (ship.hp >= ship.maxHp) return;
  var w = r * 2.2;
  var frac = clamp(ship.hp / ship.maxHp, 0, 1);
  ctx.fillStyle = 'rgba(0,0,0,0.5)';
  ctx.fillRect(ship.x - w / 2, ship.y - r - 10, w, 3);
  ctx.fillStyle = frac > 0.5 ? '#5aff8c' : (frac > 0.25 ? '#ffd24a' : '#ff5a5a');
  ctx.fillRect(ship.x - w / 2, ship.y - r - 10, w * frac, 3);
}

function drawProjectile(p) {
  var len = 0.035; // trail length as a fraction of velocity
  if (p.kind === 'mdBeam') {
    ctx.lineWidth = 6;
    ctx.strokeStyle = 'rgba(140,230,255,0.5)';
    ctx.beginPath();
    ctx.moveTo(p.x - p.vx * 0.08, p.y - p.vy * 0.08);
    ctx.lineTo(p.x, p.y);
    ctx.stroke();
    ctx.lineWidth = 2.5;
    ctx.strokeStyle = '#ffffff';
    ctx.beginPath();
    ctx.moveTo(p.x - p.vx * 0.08, p.y - p.vy * 0.08);
    ctx.lineTo(p.x, p.y);
    ctx.stroke();
    spawnParticle(p.x, p.y, rand(-15, 15), rand(-15, 15), 0.3, 'rgba(180,240,255,0.8)', 2);
    return;
  }
  ctx.lineWidth = 2;
  ctx.strokeStyle = p.faction === 'human' ? '#9fe8ff' : '#ffb35e';
  ctx.beginPath();
  ctx.moveTo(p.x - p.vx * len, p.y - p.vy * len);
  ctx.lineTo(p.x, p.y);
  ctx.stroke();
}

function drawParticles() {
  ctx.save();
  ctx.globalCompositeOperation = 'lighter';
  for (var i = 0; i < G.particles.length; i++) {
    var p = G.particles[i];
    var t = p.life / p.maxLife;
    ctx.globalAlpha = t;
    ctx.fillStyle = p.color;
    var s = p.size * (0.4 + 0.6 * t);
    ctx.fillRect(p.x - s / 2, p.y - s / 2, s, s);
  }
  ctx.restore();
  ctx.globalAlpha = 1;
}

function drawShockwaves() {
  ctx.save();
  ctx.globalCompositeOperation = 'lighter';
  for (var i = 0; i < G.shockwaves.length; i++) {
    var w = G.shockwaves[i];
    var t = w.life / w.maxLife;
    ctx.strokeStyle = 'rgba(200,240,255,' + (t * 0.8).toFixed(2) + ')';
    ctx.lineWidth = 3 + 5 * t;
    ctx.beginPath();
    ctx.arc(w.x, w.y, w.r, 0, Math.PI * 2);
    ctx.stroke();
  }
  ctx.restore();
}

function drawSelectionBox() {
  var d = G.mouse.dragStart;
  if (!d || !G.mouse.down) return;
  ctx.fillStyle = 'rgba(90,255,140,0.08)';
  ctx.strokeStyle = 'rgba(90,255,140,0.7)';
  ctx.lineWidth = 1;
  var x = Math.min(d.x, G.mouse.x), y = Math.min(d.y, G.mouse.y);
  var w = Math.abs(G.mouse.x - d.x), h = Math.abs(G.mouse.y - d.y);
  ctx.fillRect(x, y, w, h);
  ctx.strokeRect(x, y, w, h);
}

function drawMdTargeting() {
  if (!G.mdTargeting) return;
  ctx.strokeStyle = 'rgba(255,255,255,0.85)';
  ctx.lineWidth = 1.5;
  var x = G.mouse.x, y = G.mouse.y;
  ctx.beginPath(); ctx.arc(x, y, 26, 0, Math.PI * 2); ctx.stroke();
  ctx.beginPath();
  ctx.moveTo(x - 36, y); ctx.lineTo(x - 14, y);
  ctx.moveTo(x + 14, y); ctx.lineTo(x + 36, y);
  ctx.moveTo(x, y - 36); ctx.lineTo(x, y - 14);
  ctx.moveTo(x, y + 14); ctx.lineTo(x, y + 36);
  ctx.stroke();
  ctx.fillStyle = 'rgba(255,255,255,0.85)';
  ctx.font = '13px monospace';
  ctx.textAlign = 'center';
  ctx.fillText('M.D. TARGET — CLICK TO FIRE', x, y + 52);
}

function drawHUD() {
  var lvl = LEVELS[G.levelIndex];
  ctx.font = '14px monospace';
  ctx.textAlign = 'left';
  ctx.fillStyle = 'rgba(160,220,255,0.95)';

  // Top bar.
  var humans = shipsOfFaction('human').length;
  var formics = 0;
  for (var i = 0; i < G.ships.length; i++) {
    var s = G.ships[i];
    if (!s.dead && s.faction === 'formic' && s.type !== 'planet') formics++;
  }
  ctx.fillText('SIM ' + (G.levelIndex + 1) + '/' + LEVELS.length + ' — ' + lvl.name.toUpperCase(), 16, 24);
  ctx.fillText('SCORE ' + G.score, 16, 44);
  ctx.textAlign = 'right';
  ctx.fillStyle = 'rgba(150,255,180,0.95)';
  ctx.fillText('I.F. SHIPS: ' + humans, canvas.width - 16, 24);
  ctx.fillStyle = 'rgba(255,180,120,0.95)';
  ctx.fillText('FORMICS: ' + formics, canvas.width - 16, 44);

  if (lvl.winCond === 'surviveTime') {
    var remain = Math.max(0, Math.ceil(lvl.surviveTime - G.surviveTimer));
    ctx.textAlign = 'center';
    ctx.fillStyle = 'rgba(255,230,150,0.95)';
    ctx.fillText('HOLD: ' + remain + 's', canvas.width / 2, 24);
  }

  // Selection summary (bottom-left).
  if (G.selection.length > 0) {
    var counts = {};
    for (var j = 0; j < G.selection.length; j++) {
      var t = G.selection[j].type;
      counts[t] = (counts[t] || 0) + 1;
    }
    var parts = [];
    for (var key in counts) parts.push(counts[key] + 'x ' + SHIP_TYPES[key].name);
    ctx.textAlign = 'left';
    ctx.fillStyle = 'rgba(150,255,180,0.95)';
    ctx.fillText('SELECTED: ' + parts.join(', '), 16, canvas.height - 20);
  }

  // M.D. charge bar (bottom-right).
  if (lvl.mdAvailable) {
    var bw = 180, bh = 12;
    var bx = canvas.width - bw - 16, by = canvas.height - 32;
    ctx.fillStyle = 'rgba(0,0,0,0.5)';
    ctx.fillRect(bx, by, bw, bh);
    ctx.fillStyle = G.mdCharge >= 1 ? '#ffffff' : 'rgba(140,220,255,0.8)';
    ctx.fillRect(bx, by, bw * clamp(G.mdCharge, 0, 1), bh);
    ctx.strokeStyle = 'rgba(160,220,255,0.6)';
    ctx.lineWidth = 1;
    ctx.strokeRect(bx, by, bw, bh);
    ctx.textAlign = 'right';
    ctx.fillStyle = 'rgba(160,220,255,0.95)';
    var label = !findCarrier() ? 'M.D. DEVICE LOST'
      : (G.mdCharge >= 1 ? 'M.D. DEVICE READY [D]' : 'M.D. DEVICE CHARGING');
    ctx.fillText(label, canvas.width - 16, by - 8);
  }

  // Center flash message.
  if (G.flashMsg) {
    var alpha = clamp(G.flashMsg.t / 0.6, 0, 1);
    ctx.globalAlpha = alpha;
    ctx.font = '22px monospace';
    ctx.textAlign = 'center';
    ctx.fillStyle = '#ffffff';
    ctx.fillText(G.flashMsg.text, canvas.width / 2, canvas.height * 0.2);
    ctx.globalAlpha = 1;
  }

  if (G.paused) {
    ctx.fillStyle = 'rgba(0,0,0,0.5)';
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    ctx.font = '28px monospace';
    ctx.textAlign = 'center';
    ctx.fillStyle = '#ffffff';
    ctx.fillText('PAUSED', canvas.width / 2, canvas.height / 2);
  }
}

function showFlash(text) {
  G.flashMsg = { text: text, t: 2.5 };
}
