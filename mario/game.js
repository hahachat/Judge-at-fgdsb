/*
 * Super Mario — a self-contained HTML5 canvas platformer.
 * No external assets: every sprite is drawn with canvas primitives.
 *
 * Controls:
 *   Left/Right or A/D ... move
 *   Up / W / Space ...... jump (hold for a higher jump)
 *   Shift ............... run
 *   Enter ............... start / restart
 *   P ................... pause
 */
(function () {
  "use strict";

  // ---------------------------------------------------------------------
  // Constants
  // ---------------------------------------------------------------------
  var TILE = 32;                 // tile size in pixels
  var GRAVITY = 2400;            // px / s^2
  var MOVE_ACCEL = 2200;         // ground acceleration
  var AIR_ACCEL = 1400;          // air acceleration
  var FRICTION = 2600;           // ground friction
  var WALK_SPEED = 200;          // max walk speed
  var RUN_SPEED = 320;           // max run speed
  var JUMP_VELOCITY = -760;      // initial jump impulse
  var JUMP_CUTOFF = -260;        // releasing jump clamps upward speed to this
  var COYOTE_TIME = 0.08;        // seconds of grace after leaving a ledge
  var JUMP_BUFFER = 0.12;        // seconds a jump press is remembered
  var STOMP_BOUNCE = -420;       // bounce after squashing an enemy
  var MAX_FALL = 1200;           // terminal velocity
  var LEVEL_TIME = 240;          // seconds on the clock

  var canvas = document.getElementById("game");
  var ctx = canvas.getContext("2d");
  var W = canvas.width, H = canvas.height;

  // ---------------------------------------------------------------------
  // Level map
  //   #  ground        =  solid block      B  brick
  //   ?  question box  o  coin             T  pipe (column; top drawn once)
  //   g  goomba        k  koopa            M  hidden mushroom box
  //   ^  spikes        F  flagpole         P  player start
  // ---------------------------------------------------------------------
  var LEVEL = [
    "                                                                                                                                                                                ",
    "                                                                                                                                                                                ",
    "                                                                                                                                                                                ",
    "                                                                                                                                                                                ",
    "                                                                                                  oooo                                                                          ",
    "                                                                                                 BBBBBB                                                          F             ",
    "                          ooo                                                                                                                                    F             ",
    "              M          B?B?B                  ooo                       BBBB?                            o o o                                                  F             ",
    "                                               B???B                                                      BBBBB        ooo                                       F             ",
    "                                                                                       g                              B???B            oo                        F             ",
    "        ?                                                   oo            BB                    BBB                                    BBBB         ooo           F             ",
    "                  g            T     g    T   g       g   BBBB     g                 BBBB              g     k                  k                 BBBBB     g    F             ",
    "                               T     g    T               B  B               k                                          g                  g                     F             ",
    "P            g       T        TT          T          g    B  B    g     g          g        g     g          g      g        g       g          g          g     F             ",
    "######################################  #####################  ###############  ##########################   ###########################  ########################  ############",
    "######################################  #####################  ###############  ##########################   ###########################  ########################  ############"
  ];

  // Pad every row to the widest one so the grid is rectangular.
  var COLS = LEVEL.reduce(function (m, r) { return Math.max(m, r.length); }, 0);
  LEVEL = LEVEL.map(function (r) { while (r.length < COLS) r += " "; return r; });
  var ROWS = LEVEL.length;
  var LEVEL_W = COLS * TILE;
  var LEVEL_H = ROWS * TILE;

  // ---------------------------------------------------------------------
  // Input
  // ---------------------------------------------------------------------
  var keys = {};
  var KEYMAP = {
    ArrowLeft: "left", KeyA: "left",
    ArrowRight: "right", KeyD: "right",
    ArrowUp: "jump", KeyW: "jump", Space: "jump",
    ShiftLeft: "run", ShiftRight: "run",
    Enter: "start", KeyP: "pause"
  };

  window.addEventListener("keydown", function (e) {
    var k = KEYMAP[e.code];
    if (!k) return;
    e.preventDefault();
    if (k === "pause") { if (!e.repeat) togglePause(); return; }
    if (k === "start") { if (!e.repeat) onStartKey(); return; }
    if (k === "jump" && !keys.jump) game.jumpBuffer = JUMP_BUFFER;
    keys[k] = true;
  });

  window.addEventListener("keyup", function (e) {
    var k = KEYMAP[e.code];
    if (k) { e.preventDefault(); keys[k] = false; }
  });

  // ---------------------------------------------------------------------
  // Sound: tiny square/triangle blips through WebAudio, built on demand.
  // ---------------------------------------------------------------------
  var audioCtx = null;
  function beep(freq, dur, type, vol, slide) {
    try {
      if (!audioCtx) audioCtx = new (window.AudioContext || window.webkitAudioContext)();
      var t = audioCtx.currentTime;
      var osc = audioCtx.createOscillator();
      var gain = audioCtx.createGain();
      osc.type = type || "square";
      osc.frequency.setValueAtTime(freq, t);
      if (slide) osc.frequency.exponentialRampToValueAtTime(Math.max(40, freq + slide), t + dur);
      gain.gain.setValueAtTime(vol || 0.08, t);
      gain.gain.exponentialRampToValueAtTime(0.001, t + dur);
      osc.connect(gain).connect(audioCtx.destination);
      osc.start(t);
      osc.stop(t + dur);
    } catch (err) { /* audio is optional */ }
  }
  var sfx = {
    jump:  function () { beep(420, 0.18, "square", 0.06, 380); },
    coin:  function () { beep(980, 0.07, "square", 0.07); setTimeout(function () { beep(1320, 0.18, "square", 0.07); }, 70); },
    stomp: function () { beep(220, 0.12, "triangle", 0.1, -120); },
    bump:  function () { beep(140, 0.08, "square", 0.07, -40); },
    power: function () { [520, 660, 780, 1040].forEach(function (f, i) { setTimeout(function () { beep(f, 0.1, "square", 0.06); }, i * 70); }); },
    hurt:  function () { beep(300, 0.3, "sawtooth", 0.07, -200); },
    die:   function () { [600, 480, 360, 240, 150].forEach(function (f, i) { setTimeout(function () { beep(f, 0.16, "square", 0.07); }, i * 110); }); },
    win:   function () { [523, 659, 784, 1046, 1318, 1568].forEach(function (f, i) { setTimeout(function () { beep(f, 0.16, "square", 0.07); }, i * 110); }); }
  };

  // ---------------------------------------------------------------------
  // Tile helpers
  // ---------------------------------------------------------------------
  var SOLID = { "#": 1, "=": 1, "B": 1, "?": 1, "T": 1, "U": 1 }; // U = used ? box

  // Mutable copy of the map so bricks/boxes can change state.
  var map;

  function tileAt(col, row) {
    if (col < 0 || col >= COLS) return "=";   // walls at level edges
    if (row < 0) return " ";
    if (row >= ROWS) return " ";
    return map[row][col];
  }
  function setTile(col, row, ch) {
    if (col < 0 || col >= COLS || row < 0 || row >= ROWS) return;
    map[row][col] = ch;
  }
  function isSolid(ch) { return !!SOLID[ch]; }

  // ---------------------------------------------------------------------
  // Entities
  // ---------------------------------------------------------------------
  function makePlayer(x, y) {
    return {
      type: "player",
      x: x, y: y, vx: 0, vy: 0,
      w: 22, h: 28,
      big: false,
      face: 1,
      onGround: false,
      coyote: 0,
      invincible: 0,
      runFrame: 0,
      dead: false
    };
  }

  function makeGoomba(x, y) {
    return { type: "goomba", x: x, y: y, vx: -55, vy: 0, w: 26, h: 24, dead: 0, alive: true, frame: 0 };
  }

  function makeKoopa(x, y) {
    return { type: "koopa", x: x, y: y, vx: -65, vy: 0, w: 26, h: 34, shell: false, shellMoving: false, alive: true, frame: 0, dead: 0 };
  }

  function makeMushroom(x, y) {
    return { type: "mushroom", x: x, y: y, vx: 90, vy: -200, w: 24, h: 24, alive: true };
  }

  function makeCoinPop(x, y) {
    return { type: "coinpop", x: x, y: y, vy: -480, t: 0, alive: true };
  }

  function makeParticle(x, y, vx, vy, color) {
    return { x: x, y: y, vx: vx, vy: vy, t: 0, life: 0.6, color: color };
  }

  // ---------------------------------------------------------------------
  // Game state
  // ---------------------------------------------------------------------
  var game = {};

  function resetGame(keepScore) {
    var score = keepScore ? game.score : 0;
    var lives = keepScore ? game.lives : 3;
    map = LEVEL.map(function (row) { return row.split(""); });

    game = {
      state: "playing",        // playing | dead | gameover | win | paused
      score: score,
      coins: keepScore ? game.coins : 0,
      lives: lives,
      time: LEVEL_TIME,
      cameraX: 0,
      jumpBuffer: 0,
      shake: 0,
      stateTimer: 0,
      enemies: [],
      items: [],
      pops: [],
      particles: [],
      flagX: 0,
      flagSlide: false,
      player: null
    };

    for (var r = 0; r < ROWS; r++) {
      for (var c = 0; c < COLS; c++) {
        var ch = map[r][c];
        var x = c * TILE, y = r * TILE;
        if (ch === "P") {
          game.player = makePlayer(x + 4, y + TILE - 28);
          setTile(c, r, " ");
        } else if (ch === "g") {
          game.enemies.push(makeGoomba(x + 3, y + TILE - 24));
          setTile(c, r, " ");
        } else if (ch === "k") {
          game.enemies.push(makeKoopa(x + 3, y + TILE - 34));
          setTile(c, r, " ");
        } else if (ch === "F") {
          game.flagX = x + TILE / 2;
        }
      }
    }
    if (!game.player) game.player = makePlayer(64, 64);
  }

  var screen = "title";          // title | game

  function onStartKey() {
    if (screen === "title") { screen = "game"; resetGame(false); return; }
    if (game.state === "gameover" || game.state === "win") { screen = "game"; resetGame(false); }
  }

  function togglePause() {
    if (screen !== "game") return;
    if (game.state === "playing") game.state = "paused";
    else if (game.state === "paused") game.state = "playing";
  }

  // ---------------------------------------------------------------------
  // Physics: move a box through the tile map, resolving each axis.
  // ---------------------------------------------------------------------
  function moveX(e, dx) {
    e.x += dx;
    var top = Math.floor(e.y / TILE);
    var bottom = Math.floor((e.y + e.h - 1) / TILE);
    if (dx > 0) {
      var col = Math.floor((e.x + e.w) / TILE);
      for (var r = top; r <= bottom; r++) {
        if (isSolid(tileAt(col, r))) {
          e.x = col * TILE - e.w - 0.01;
          return true;
        }
      }
    } else if (dx < 0) {
      var col2 = Math.floor(e.x / TILE);
      for (var r2 = top; r2 <= bottom; r2++) {
        if (isSolid(tileAt(col2, r2))) {
          e.x = (col2 + 1) * TILE + 0.01;
          return true;
        }
      }
    }
    return false;
  }

  function moveY(e, dy) {
    e.y += dy;
    var left = Math.floor(e.x / TILE);
    var right = Math.floor((e.x + e.w - 1) / TILE);
    if (dy > 0) {
      var row = Math.floor((e.y + e.h) / TILE);
      for (var c = left; c <= right; c++) {
        if (isSolid(tileAt(c, row))) {
          e.y = row * TILE - e.h - 0.01;
          return { hit: true, dir: 1 };
        }
      }
    } else if (dy < 0) {
      var row2 = Math.floor(e.y / TILE);
      for (var c2 = left; c2 <= right; c2++) {
        if (isSolid(tileAt(c2, row2))) {
          e.y = (row2 + 1) * TILE + 0.01;
          return { hit: true, dir: -1, col: c2, row: row2 };
        }
      }
    }
    return { hit: false };
  }

  function overlap(a, b) {
    return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
  }

  // Pick the tile the player's head actually hit (closest to head center).
  function headBumpTile(p) {
    var row = Math.floor((p.y - 2) / TILE);
    var cx = p.x + p.w / 2;
    var best = null, bestDist = 1e9;
    var left = Math.floor(p.x / TILE);
    var right = Math.floor((p.x + p.w - 1) / TILE);
    for (var c = left; c <= right; c++) {
      var ch = tileAt(c, row);
      if (isSolid(ch)) {
        var d = Math.abs((c + 0.5) * TILE - cx);
        if (d < bestDist) { bestDist = d; best = { col: c, row: row, ch: ch }; }
      }
    }
    return best;
  }

  function bumpBlock(col, row, ch) {
    var x = col * TILE, y = row * TILE;
    if (ch === "?" ) {
      setTile(col, row, "U");
      // Hidden mushroom boxes are marked with M one row above in the source map.
      var secret = LEVEL[row - 1] && LEVEL[row - 1][col] === "M";
      if (secret || (col % 7 === 3)) {
        game.items.push(makeMushroom(x + 4, y - 26));
        sfx.power();
      } else {
        game.pops.push(makeCoinPop(x + TILE / 2 - 6, y - 20));
        game.coins++;
        addScore(200);
        sfx.coin();
      }
    } else if (ch === "B") {
      if (game.player.big) {
        setTile(col, row, " ");
        addScore(50);
        sfx.stomp();
        for (var i = 0; i < 8; i++) {
          game.particles.push(makeParticle(
            x + TILE / 2, y + TILE / 2,
            (Math.random() - 0.5) * 360, -Math.random() * 420 - 120,
            "#b85c2e"));
        }
      } else {
        sfx.bump();
      }
    } else {
      sfx.bump();
    }
    // Knock enemies standing on the bumped block.
    game.enemies.forEach(function (en) {
      if (!en.alive) return;
      var onTop = Math.abs((en.y + en.h) - y) < 6 &&
                  en.x + en.w > x && en.x < x + TILE;
      if (onTop) killEnemy(en, true);
    });
  }

  function addScore(n) { game.score += n; }

  // ---------------------------------------------------------------------
  // Update
  // ---------------------------------------------------------------------
  function update(dt) {
    if (screen !== "game") return;
    if (game.state === "paused") return;

    game.stateTimer += dt;

    if (game.state === "dead") {
      // Death tumble, then respawn or game over.
      var p0 = game.player;
      p0.vy += GRAVITY * dt;
      p0.y += p0.vy * dt;
      if (game.stateTimer > 2.2) {
        if (game.lives > 0) resetGame(true);
        else game.state = "gameover";
      }
      return;
    }

    if (game.state === "win") {
      var pw = game.player;
      if (game.flagSlide) {
        pw.y = Math.min(pw.y + 220 * dt, (ROWS - 3) * TILE - pw.h);
        if (pw.y >= (ROWS - 3) * TILE - pw.h) game.flagSlide = false;
      } else if (pw.x < game.flagX + 140) {
        pw.x += 120 * dt;
        pw.runFrame += dt * 10;
      }
      updateEffects(dt);
      return;
    }

    if (game.state !== "playing") return;

    game.time -= dt;
    if (game.time <= 0) { game.time = 0; killPlayer(); return; }

    updatePlayer(dt);
    updateEnemies(dt);
    updateItems(dt);
    updateEffects(dt);
    updateCamera(dt);
  }

  function updatePlayer(dt) {
    var p = game.player;
    p.coyote = p.onGround ? COYOTE_TIME : Math.max(0, p.coyote - dt);
    game.jumpBuffer = Math.max(0, game.jumpBuffer - dt);
    p.invincible = Math.max(0, p.invincible - dt);

    // Horizontal control
    var maxSpeed = keys.run ? RUN_SPEED : WALK_SPEED;
    var accel = p.onGround ? MOVE_ACCEL : AIR_ACCEL;
    if (keys.left && !keys.right) {
      p.vx -= accel * dt;
      p.face = -1;
    } else if (keys.right && !keys.left) {
      p.vx += accel * dt;
      p.face = 1;
    } else if (p.onGround) {
      var dec = FRICTION * dt;
      if (p.vx > dec) p.vx -= dec;
      else if (p.vx < -dec) p.vx += dec;
      else p.vx = 0;
    }
    p.vx = Math.max(-maxSpeed, Math.min(maxSpeed, p.vx));

    // Jump (buffered + coyote time)
    if (game.jumpBuffer > 0 && p.coyote > 0) {
      p.vy = JUMP_VELOCITY;
      p.onGround = false;
      p.coyote = 0;
      game.jumpBuffer = 0;
      sfx.jump();
    }
    // Variable jump height
    if (!keys.jump && p.vy < JUMP_CUTOFF) p.vy = JUMP_CUTOFF;

    p.vy = Math.min(p.vy + GRAVITY * dt, MAX_FALL);

    if (moveX(p, p.vx * dt)) p.vx = 0;
    var resY = moveY(p, p.vy * dt);
    p.onGround = false;
    if (resY.hit) {
      if (resY.dir === 1) {
        p.onGround = true;
        p.vy = 0;
      } else {
        p.vy = 60; // head bonk: push back down a bit
        var hit = headBumpTile(p);
        if (hit) bumpBlock(hit.col, hit.row, hit.ch);
      }
    }

    if (p.onGround && Math.abs(p.vx) > 10) p.runFrame += dt * (Math.abs(p.vx) / 22);

    // Collect map coins
    var cl = Math.floor(p.x / TILE), cr = Math.floor((p.x + p.w - 1) / TILE);
    var ct = Math.floor(p.y / TILE), cb = Math.floor((p.y + p.h - 1) / TILE);
    for (var r = ct; r <= cb; r++) {
      for (var c = cl; c <= cr; c++) {
        if (tileAt(c, r) === "o") {
          setTile(c, r, " ");
          game.coins++;
          addScore(100);
          sfx.coin();
        } else if (tileAt(c, r) === "^") {
          hurtPlayer();
        }
      }
    }

    // Flagpole
    if (p.x + p.w > game.flagX - 4 && game.state === "playing") {
      game.state = "win";
      game.flagSlide = true;
      game.stateTimer = 0;
      addScore(2000 + Math.floor(game.time) * 10);
      p.vx = 0; p.vy = 0;
      p.x = game.flagX - p.w / 2;
      sfx.win();
    }

    // Fell into a pit
    if (p.y > LEVEL_H + 60) killPlayer();
  }

  function updateEnemies(dt) {
    var p = game.player;
    game.enemies.forEach(function (e) {
      if (!e.alive) {
        e.dead += dt;
        return;
      }
      // Skip far off-screen enemies so the level wakes up as you travel.
      if (e.x > game.cameraX + W + TILE * 2) return;

      e.frame += dt * 6;
      e.vy = Math.min(e.vy + GRAVITY * dt, MAX_FALL);

      var speed = e.vx;
      if (e.type === "koopa" && e.shell) speed = e.shellMoving ? e.vx : 0;
      if (moveX(e, speed * dt)) {
        e.vx = -e.vx;
        if (e.type === "koopa" && e.shellMoving) sfx.bump();
      }
      var res = moveY(e, e.vy * dt);
      if (res.hit && res.dir === 1) e.vy = 0;

      // Turn around at ledges (walking enemies only)
      if (!(e.type === "koopa" && e.shell)) {
        var aheadX = e.vx > 0 ? e.x + e.w + 2 : e.x - 2;
        var footRow = Math.floor((e.y + e.h + 4) / TILE);
        var aheadCol = Math.floor(aheadX / TILE);
        if (res.hit && res.dir === 1 && !isSolid(tileAt(aheadCol, footRow))) {
          e.vx = -e.vx;
        }
      }

      if (e.y > LEVEL_H + 60) { e.alive = false; e.dead = 99; }

      // Shell vs other enemies
      if (e.type === "koopa" && e.shell && e.shellMoving) {
        game.enemies.forEach(function (other) {
          if (other !== e && other.alive && overlap(e, other)) {
            killEnemy(other, true);
            addScore(400);
          }
        });
      }

      // Player collision
      if (game.state === "playing" && !p.dead && overlap(p, e)) {
        var stomping = p.vy > 0 && (p.y + p.h) - e.y < 16;
        if (e.type === "koopa") {
          if (stomping) {
            if (!e.shell) {
              e.shell = true; e.shellMoving = false; e.vx = 0; e.h = 22; e.y += 12;
            } else if (e.shellMoving) {
              e.shellMoving = false; e.vx = 0;
            } else {
              // resting shell: stomp kicks it
              e.shellMoving = true;
              e.vx = (p.x + p.w / 2 < e.x + e.w / 2) ? 380 : -380;
            }
            p.vy = STOMP_BOUNCE;
            addScore(100);
            sfx.stomp();
          } else if (e.shell && !e.shellMoving) {
            e.shellMoving = true;
            e.vx = (p.x + p.w / 2 < e.x + e.w / 2) ? 380 : -380;
            addScore(100);
            sfx.bump();
          } else {
            hurtPlayer();
          }
        } else { // goomba
          if (stomping) {
            killEnemy(e, false);
            p.vy = STOMP_BOUNCE;
            addScore(200);
            sfx.stomp();
          } else {
            hurtPlayer();
          }
        }
      }
    });

    game.enemies = game.enemies.filter(function (e) { return e.alive || e.dead < 0.7; });
  }

  function killEnemy(e, knocked) {
    e.alive = false;
    e.dead = 0;
    e.knocked = knocked;
    if (knocked) {
      for (var i = 0; i < 6; i++) {
        game.particles.push(makeParticle(
          e.x + e.w / 2, e.y + e.h / 2,
          (Math.random() - 0.5) * 280, -Math.random() * 380 - 100,
          e.type === "koopa" ? "#3fae49" : "#a0522d"));
      }
    }
  }

  function updateItems(dt) {
    var p = game.player;
    game.items.forEach(function (it) {
      if (!it.alive) return;
      it.vy = Math.min(it.vy + GRAVITY * dt, MAX_FALL);
      if (moveX(it, it.vx * dt)) it.vx = -it.vx;
      var res = moveY(it, it.vy * dt);
      if (res.hit && res.dir === 1) it.vy = 0;
      if (it.y > LEVEL_H + 60) it.alive = false;

      if (overlap(p, it)) {
        it.alive = false;
        if (!p.big) {
          p.big = true;
          p.h = 40;
          p.y -= 12;
        }
        addScore(1000);
        sfx.power();
      }
    });
    game.items = game.items.filter(function (it) { return it.alive; });
  }

  function updateEffects(dt) {
    game.pops.forEach(function (cp) {
      cp.t += dt;
      cp.vy += GRAVITY * 1.4 * dt;
      cp.y += cp.vy * dt;
      if (cp.t > 0.55) cp.alive = false;
    });
    game.pops = game.pops.filter(function (cp) { return cp.alive; });

    game.particles.forEach(function (pt) {
      pt.t += dt;
      pt.vy += GRAVITY * dt;
      pt.x += pt.vx * dt;
      pt.y += pt.vy * dt;
    });
    game.particles = game.particles.filter(function (pt) { return pt.t < pt.life; });

    game.shake = Math.max(0, game.shake - dt * 8);
  }

  function updateCamera() {
    var p = game.player;
    var target = p.x + p.w / 2 - W * 0.4;
    game.cameraX = Math.max(0, Math.min(LEVEL_W - W, target));
  }

  function hurtPlayer() {
    var p = game.player;
    if (p.invincible > 0 || game.state !== "playing") return;
    if (p.big) {
      p.big = false;
      p.h = 28;
      p.y += 12;
      p.invincible = 1.6;
      sfx.hurt();
    } else {
      killPlayer();
    }
  }

  function killPlayer() {
    if (game.state !== "playing") return;
    var p = game.player;
    game.lives--;
    game.state = "dead";
    game.stateTimer = 0;
    p.vy = -640;
    p.vx = 0;
    p.dead = true;
    game.shake = 1;
    sfx.die();
  }

  // ---------------------------------------------------------------------
  // Rendering
  // ---------------------------------------------------------------------
  function draw() {
    if (screen === "title") { drawTitle(); return; }

    var camX = game.cameraX;
    var shakeX = (Math.random() - 0.5) * game.shake * 10;
    var shakeY = (Math.random() - 0.5) * game.shake * 10;

    drawSky(camX);

    ctx.save();
    ctx.translate(-Math.floor(camX) + shakeX, shakeY);

    drawTiles(camX);
    drawFlag();
    game.items.forEach(drawMushroom);
    game.enemies.forEach(drawEnemy);
    game.pops.forEach(drawCoinPop);
    game.particles.forEach(drawParticle);
    drawPlayer();

    ctx.restore();

    drawHUD();

    if (game.state === "paused") drawBanner("PAUSED", "Press P to resume");
    else if (game.state === "gameover") drawBanner("GAME OVER", "Press Enter to try again");
    else if (game.state === "win" && game.stateTimer > 1.2) drawBanner("COURSE CLEAR!", "Score " + game.score + "  —  Press Enter to play again");
  }

  function drawSky(camX) {
    var grad = ctx.createLinearGradient(0, 0, 0, H);
    grad.addColorStop(0, "#5c94fc");
    grad.addColorStop(0.7, "#7db5ff");
    grad.addColorStop(1, "#a8d3ff");
    ctx.fillStyle = grad;
    ctx.fillRect(0, 0, W, H);

    // Parallax hills
    ctx.fillStyle = "#3fae49";
    for (var i = -1; i < 8; i++) {
      var hx = i * 420 - (camX * 0.3) % 420;
      ctx.beginPath();
      ctx.arc(hx, H, 150, Math.PI, 0);
      ctx.fill();
    }
    ctx.fillStyle = "#54c560";
    for (var j = -1; j < 8; j++) {
      var hx2 = j * 560 + 200 - (camX * 0.45) % 560;
      ctx.beginPath();
      ctx.arc(hx2, H, 90, Math.PI, 0);
      ctx.fill();
    }

    // Clouds
    ctx.fillStyle = "rgba(255,255,255,0.92)";
    for (var k = -1; k < 8; k++) {
      var cx = k * 380 + 120 - (camX * 0.18) % 380;
      var cy = 70 + (k % 3) * 46;
      cloud(cx, cy);
    }
  }

  function cloud(x, y) {
    ctx.beginPath();
    ctx.arc(x, y, 22, 0, Math.PI * 2);
    ctx.arc(x + 24, y - 10, 26, 0, Math.PI * 2);
    ctx.arc(x + 52, y, 22, 0, Math.PI * 2);
    ctx.fill();
  }

  function drawTiles(camX) {
    var c0 = Math.max(0, Math.floor(camX / TILE) - 1);
    var c1 = Math.min(COLS - 1, Math.ceil((camX + W) / TILE) + 1);
    for (var r = 0; r < ROWS; r++) {
      for (var c = c0; c <= c1; c++) {
        var ch = map[r][c];
        if (ch === " " || ch === "P" || ch === "M" || ch === "F") continue;
        var x = c * TILE, y = r * TILE;
        switch (ch) {
          case "#": drawGround(x, y, r); break;
          case "=": drawSolid(x, y); break;
          case "B": drawBrick(x, y); break;
          case "?": drawQuestion(x, y); break;
          case "U": drawUsed(x, y); break;
          case "T": drawPipe(x, y, c, r); break;
          case "o": drawCoin(x, y); break;
          case "^": drawSpikes(x, y); break;
        }
      }
    }
  }

  function drawGround(x, y, r) {
    var topRow = !isSolid(tileAt(Math.floor(x / TILE), r - 1));
    ctx.fillStyle = topRow ? "#c8824a" : "#a4683a";
    ctx.fillRect(x, y, TILE, TILE);
    if (topRow) {
      ctx.fillStyle = "#7ec850";
      ctx.fillRect(x, y, TILE, 8);
      ctx.fillStyle = "#5aa83a";
      ctx.fillRect(x, y + 8, TILE, 3);
    }
    ctx.fillStyle = "rgba(0,0,0,0.12)";
    ctx.fillRect(x, y + TILE - 2, TILE, 2);
    ctx.fillRect(x + TILE - 2, y, 2, TILE);
  }

  function drawSolid(x, y) {
    ctx.fillStyle = "#8a8a8a";
    ctx.fillRect(x, y, TILE, TILE);
    ctx.fillStyle = "#bdbdbd";
    ctx.fillRect(x + 2, y + 2, TILE - 4, TILE - 4);
    ctx.fillStyle = "#8a8a8a";
    ctx.fillRect(x + 6, y + 6, TILE - 12, TILE - 12);
  }

  function drawBrick(x, y) {
    ctx.fillStyle = "#b85c2e";
    ctx.fillRect(x, y, TILE, TILE);
    ctx.strokeStyle = "#7a3a1d";
    ctx.lineWidth = 2;
    ctx.strokeRect(x + 1, y + 1, TILE - 2, TILE - 2);
    ctx.beginPath();
    ctx.moveTo(x, y + TILE / 2); ctx.lineTo(x + TILE, y + TILE / 2);
    ctx.moveTo(x + TILE / 2, y); ctx.lineTo(x + TILE / 2, y + TILE / 2);
    ctx.moveTo(x + TILE / 4, y + TILE / 2); ctx.lineTo(x + TILE / 4, y + TILE);
    ctx.moveTo(x + 3 * TILE / 4, y + TILE / 2); ctx.lineTo(x + 3 * TILE / 4, y + TILE);
    ctx.stroke();
  }

  function drawQuestion(x, y) {
    var pulse = Math.sin(performance.now() / 200) * 0.5 + 0.5;
    ctx.fillStyle = "#f8b800";
    ctx.fillRect(x, y, TILE, TILE);
    ctx.fillStyle = "rgba(255,255,255," + (0.15 + pulse * 0.2) + ")";
    ctx.fillRect(x + 2, y + 2, TILE - 4, 6);
    ctx.strokeStyle = "#9c5a00";
    ctx.lineWidth = 2;
    ctx.strokeRect(x + 1, y + 1, TILE - 2, TILE - 2);
    ctx.fillStyle = "#9c5a00";
    ctx.font = "bold 20px 'Courier New', monospace";
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.fillText("?", x + TILE / 2, y + TILE / 2 + 1);
  }

  function drawUsed(x, y) {
    ctx.fillStyle = "#9c6b30";
    ctx.fillRect(x, y, TILE, TILE);
    ctx.strokeStyle = "#6b4519";
    ctx.lineWidth = 2;
    ctx.strokeRect(x + 1, y + 1, TILE - 2, TILE - 2);
    ctx.fillStyle = "#6b4519";
    ctx.fillRect(x + 6, y + 6, 4, 4);
    ctx.fillRect(x + TILE - 10, y + 6, 4, 4);
    ctx.fillRect(x + 6, y + TILE - 10, 4, 4);
    ctx.fillRect(x + TILE - 10, y + TILE - 10, 4, 4);
  }

  function drawPipe(x, y, c, r) {
    var isTop = tileAt(c, r - 1) !== "T";
    ctx.fillStyle = "#2e9e3e";
    if (isTop) {
      ctx.fillRect(x - 4, y, TILE + 8, TILE);
      ctx.fillStyle = "#56c462";
      ctx.fillRect(x - 1, y + 2, 8, TILE - 4);
      ctx.strokeStyle = "#176b22";
      ctx.lineWidth = 2;
      ctx.strokeRect(x - 3, y + 1, TILE + 6, TILE - 2);
    } else {
      ctx.fillRect(x, y, TILE, TILE);
      ctx.fillStyle = "#56c462";
      ctx.fillRect(x + 3, y, 8, TILE);
      ctx.strokeStyle = "#176b22";
      ctx.lineWidth = 2;
      ctx.strokeRect(x + 1, y, TILE - 2, TILE);
    }
  }

  function drawCoin(x, y) {
    var t = performance.now() / 300;
    var squash = Math.abs(Math.sin(t + x * 0.05));
    ctx.fillStyle = "#ffd700";
    ctx.beginPath();
    ctx.ellipse(x + TILE / 2, y + TILE / 2, 9 * Math.max(0.25, squash), 11, 0, 0, Math.PI * 2);
    ctx.fill();
    ctx.strokeStyle = "#b8860b";
    ctx.lineWidth = 2;
    ctx.stroke();
  }

  function drawSpikes(x, y) {
    ctx.fillStyle = "#c0c0c0";
    for (var i = 0; i < 4; i++) {
      ctx.beginPath();
      ctx.moveTo(x + i * 8, y + TILE);
      ctx.lineTo(x + i * 8 + 4, y + TILE - 16);
      ctx.lineTo(x + i * 8 + 8, y + TILE);
      ctx.fill();
    }
  }

  function drawFlag() {
    var x = game.flagX;
    var baseY = (ROWS - 2) * TILE;
    var topY = baseY - TILE * 9;
    ctx.fillStyle = "#d0d0d0";
    ctx.fillRect(x - 3, topY, 6, baseY - topY);
    ctx.fillStyle = "#ffd700";
    ctx.beginPath();
    ctx.arc(x, topY - 6, 8, 0, Math.PI * 2);
    ctx.fill();
    // Flag drops with the player during the slide
    var fy = topY + 14;
    if (game.state === "win") fy = Math.min(game.player.y, baseY - 60);
    ctx.fillStyle = "#e23b3b";
    ctx.beginPath();
    ctx.moveTo(x - 3, fy);
    ctx.lineTo(x - 44, fy + 14);
    ctx.lineTo(x - 3, fy + 28);
    ctx.fill();
  }

  function drawPlayer() {
    var p = game.player;
    if (p.invincible > 0 && Math.floor(p.invincible * 12) % 2 === 0 && game.state === "playing") return;

    var x = p.x, y = p.y, w = p.w, h = p.h;
    var big = p.big;
    ctx.save();
    ctx.translate(x + w / 2, y);
    ctx.scale(p.face, 1);
    ctx.translate(-w / 2, 0);

    var hatH = big ? 9 : 7;
    var headH = big ? 12 : 10;
    var bodyH = h - hatH - headH;

    // Hat
    ctx.fillStyle = "#e23b3b";
    ctx.fillRect(1, 0, w - 2, hatH);
    ctx.fillRect(w / 2 - 2, 0, w / 2 + 4, 3); // brim forward

    // Face
    ctx.fillStyle = "#ffcf9e";
    ctx.fillRect(2, hatH, w - 4, headH);
    ctx.fillStyle = "#3a2316";
    ctx.fillRect(w - 8, hatH + 2, 3, 3);          // eye
    ctx.fillStyle = "#7a4a2a";
    ctx.fillRect(w - 9, hatH + headH - 4, 8, 3);  // mustache

    // Overalls + shirt
    ctx.fillStyle = "#e23b3b";
    ctx.fillRect(1, hatH + headH, w - 2, Math.max(4, bodyH * 0.4));
    ctx.fillStyle = "#2f5fd0";
    ctx.fillRect(2, hatH + headH + Math.max(3, bodyH * 0.3), w - 4, bodyH * 0.7);

    // Legs / run cycle
    var legPhase = Math.sin(p.runFrame * Math.PI);
    var legSplit = p.onGround && Math.abs(p.vx) > 10 ? legPhase * 4 : 0;
    if (!p.onGround) legSplit = 3;
    ctx.fillStyle = "#7a3a1d";
    ctx.fillRect(2, h - 4, 8 + legSplit, 4);
    ctx.fillRect(w - 10 - legSplit, h - 4, 8 + legSplit, 4);

    ctx.restore();
  }

  function drawEnemy(e) {
    if (e.type === "goomba") drawGoomba(e);
    else drawKoopa(e);
  }

  function drawGoomba(e) {
    var x = e.x, y = e.y, w = e.w, h = e.h;
    if (!e.alive) {
      if (e.knocked) return;
      // Squashed
      ctx.fillStyle = "#a0522d";
      ctx.fillRect(x, y + h - 8, w, 8);
      return;
    }
    var wob = Math.sin(e.frame) * 1.5;
    ctx.fillStyle = "#a0522d";
    ctx.beginPath();
    ctx.ellipse(x + w / 2, y + h / 2 + 2, w / 2, h / 2 - 2 + wob * 0.4, 0, 0, Math.PI * 2);
    ctx.fill();
    ctx.fillStyle = "#f5deb3";
    ctx.fillRect(x + 4, y + h - 6, 7, 6);
    ctx.fillRect(x + w - 11, y + h - 6, 7, 6);
    ctx.fillStyle = "#fff";
    ctx.fillRect(x + 5, y + 6, 6, 6);
    ctx.fillRect(x + w - 11, y + 6, 6, 6);
    ctx.fillStyle = "#000";
    ctx.fillRect(x + 7, y + 9, 2, 3);
    ctx.fillRect(x + w - 9, y + 9, 2, 3);
    // angry brows
    ctx.fillStyle = "#3a1c0d";
    ctx.fillRect(x + 4, y + 4, 8, 2);
    ctx.fillRect(x + w - 12, y + 4, 8, 2);
  }

  function drawKoopa(e) {
    var x = e.x, y = e.y, w = e.w, h = e.h;
    if (!e.alive && e.knocked) return;
    if (e.shell) {
      var spin = e.shellMoving ? Math.sin(performance.now() / 60) * 2 : 0;
      ctx.fillStyle = "#3fae49";
      ctx.beginPath();
      ctx.ellipse(x + w / 2, y + h / 2 + spin * 0.3, w / 2, h / 2, 0, 0, Math.PI * 2);
      ctx.fill();
      ctx.strokeStyle = "#1f6e28";
      ctx.lineWidth = 2;
      ctx.stroke();
      ctx.strokeStyle = "#d8f0d8";
      ctx.beginPath();
      ctx.moveTo(x + 5, y + h / 2); ctx.lineTo(x + w - 5, y + h / 2);
      ctx.moveTo(x + w / 2, y + 4); ctx.lineTo(x + w / 2, y + h - 4);
      ctx.stroke();
      return;
    }
    // Walking koopa: shell + head
    ctx.fillStyle = "#3fae49";
    ctx.beginPath();
    ctx.ellipse(x + w / 2, y + h - 11, w / 2, 11, 0, 0, Math.PI * 2);
    ctx.fill();
    ctx.strokeStyle = "#1f6e28";
    ctx.lineWidth = 2;
    ctx.stroke();
    ctx.fillStyle = "#ffe9a8";
    var hd = e.vx < 0 ? x - 2 : x + w - 10;
    ctx.fillRect(hd, y, 12, 14);
    ctx.fillStyle = "#000";
    ctx.fillRect(e.vx < 0 ? hd + 2 : hd + 8, y + 4, 2, 3);
    // feet
    ctx.fillStyle = "#ffe9a8";
    var step = Math.sin(e.frame) * 2;
    ctx.fillRect(x + 3 + step, y + h - 5, 8, 5);
    ctx.fillRect(x + w - 11 - step, y + h - 5, 8, 5);
  }

  function drawMushroom(it) {
    var x = it.x, y = it.y, w = it.w, h = it.h;
    ctx.fillStyle = "#e23b3b";
    ctx.beginPath();
    ctx.arc(x + w / 2, y + h / 2, w / 2, Math.PI, 0);
    ctx.fill();
    ctx.fillStyle = "#fff";
    ctx.beginPath();
    ctx.arc(x + 7, y + 7, 3.5, 0, Math.PI * 2);
    ctx.arc(x + w - 7, y + 7, 3.5, 0, Math.PI * 2);
    ctx.fill();
    ctx.fillStyle = "#ffe7cf";
    ctx.fillRect(x + 4, y + h / 2, w - 8, h / 2);
    ctx.fillStyle = "#000";
    ctx.fillRect(x + 8, y + h / 2 + 3, 2, 4);
    ctx.fillRect(x + w - 10, y + h / 2 + 3, 2, 4);
  }

  function drawCoinPop(cp) {
    ctx.fillStyle = "#ffd700";
    ctx.beginPath();
    ctx.ellipse(cp.x + 6, cp.y, 6 * Math.abs(Math.sin(cp.t * 16)) + 1.5, 8, 0, 0, Math.PI * 2);
    ctx.fill();
  }

  function drawParticle(pt) {
    ctx.globalAlpha = 1 - pt.t / pt.life;
    ctx.fillStyle = pt.color;
    ctx.fillRect(pt.x - 4, pt.y - 4, 8, 8);
    ctx.globalAlpha = 1;
  }

  function drawHUD() {
    ctx.fillStyle = "rgba(0,0,0,0.35)";
    ctx.fillRect(0, 0, W, 40);
    ctx.fillStyle = "#fff";
    ctx.font = "bold 18px 'Courier New', monospace";
    ctx.textBaseline = "middle";
    ctx.textAlign = "left";
    ctx.fillText("SCORE " + String(game.score).padStart(6, "0"), 20, 21);
    ctx.fillText("×" + game.coins, 268, 21);
    ctx.fillStyle = "#ffd700";
    ctx.beginPath();
    ctx.ellipse(252, 20, 7, 9, 0, 0, Math.PI * 2);
    ctx.fill();
    ctx.fillStyle = "#fff";
    ctx.textAlign = "center";
    ctx.fillText("WORLD 1-1", W / 2, 21);
    ctx.textAlign = "right";
    ctx.fillText("TIME " + Math.ceil(game.time), W - 160, 21);
    ctx.fillText("LIVES " + Math.max(0, game.lives), W - 20, 21);
  }

  function drawBanner(title, sub) {
    ctx.fillStyle = "rgba(0,0,0,0.55)";
    ctx.fillRect(0, 0, W, H);
    ctx.fillStyle = "#fff";
    ctx.textAlign = "center";
    ctx.font = "bold 52px 'Courier New', monospace";
    ctx.fillText(title, W / 2, H / 2 - 20);
    ctx.font = "20px 'Courier New', monospace";
    ctx.fillStyle = "#ffd700";
    ctx.fillText(sub, W / 2, H / 2 + 30);
  }

  function drawTitle() {
    var grad = ctx.createLinearGradient(0, 0, 0, H);
    grad.addColorStop(0, "#5c94fc");
    grad.addColorStop(1, "#a8d3ff");
    ctx.fillStyle = grad;
    ctx.fillRect(0, 0, W, H);

    ctx.fillStyle = "#3fae49";
    ctx.beginPath(); ctx.arc(180, H, 170, Math.PI, 0); ctx.fill();
    ctx.beginPath(); ctx.arc(760, H, 130, Math.PI, 0); ctx.fill();
    ctx.fillStyle = "rgba(255,255,255,0.92)";
    cloud(150, 90); cloud(620, 140); cloud(840, 70);

    ctx.fillStyle = "#c8824a";
    ctx.fillRect(0, H - 50, W, 50);
    ctx.fillStyle = "#7ec850";
    ctx.fillRect(0, H - 50, W, 10);

    var bounce = Math.sin(performance.now() / 350) * 8;
    ctx.textAlign = "center";
    ctx.fillStyle = "rgba(0,0,0,0.25)";
    ctx.font = "bold 72px 'Courier New', monospace";
    ctx.fillText("SUPER MARIO", W / 2 + 4, 184 + bounce);
    ctx.fillStyle = "#e23b3b";
    ctx.fillText("SUPER MARIO", W / 2, 180 + bounce);
    ctx.fillStyle = "#fff";
    ctx.font = "bold 30px 'Courier New', monospace";
    ctx.fillText("HTML5 PLATFORMER", W / 2, 235 + bounce);

    if (Math.floor(performance.now() / 500) % 2 === 0) {
      ctx.fillStyle = "#1a1a2e";
      ctx.font = "bold 26px 'Courier New', monospace";
      ctx.fillText("PRESS ENTER TO START", W / 2, 360);
    }
    ctx.fillStyle = "#1a1a2e";
    ctx.font = "17px 'Courier New', monospace";
    ctx.fillText("Arrows / WASD to move — Space to jump — Shift to run", W / 2, 410);
  }

  // ---------------------------------------------------------------------
  // Main loop
  // ---------------------------------------------------------------------
  var lastTime = performance.now();
  function frame(now) {
    var dt = Math.min((now - lastTime) / 1000, 1 / 30); // clamp to avoid tunneling
    lastTime = now;
    update(dt);
    draw();
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
})();
