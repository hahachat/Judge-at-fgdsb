Super Mario — HTML5 Platformer
==============================

A self-contained Super Mario-style platformer written in vanilla JavaScript on
a single `<canvas>`. No build step, no dependencies, no external assets —
every sprite is drawn with canvas primitives and all sound effects are
synthesized with WebAudio.

### Run it

Open `mario/index.html` in any modern browser. That's it.

### Controls

| Key | Action |
| --- | ------ |
| ← / → or A / D | Move |
| ↑ / W / Space | Jump (hold for a higher jump) |
| Shift | Run |
| Enter | Start / restart |
| P | Pause |

### Features

- Tile-based scrolling level defined as an ASCII map (easy to edit in `game.js`)
- Mario-style physics: acceleration, friction, run button, variable-height
  jumps, coyote time, and jump buffering
- Goombas (stompable) and Koopas (stomp into a shell, kick the shell to mow
  down other enemies)
- Question blocks with coins and mushroom power-ups; big Mario breaks bricks
  and survives one hit
- Coins, score, lives, level timer, flagpole finish, parallax hills and clouds
- Synthesized retro sound effects (jump, coin, stomp, power-up, win, lose)

### Editing the level

The level is the `LEVEL` array at the top of `game.js`:

```
#  ground        =  solid block    B  brick
?  question box  o  coin           T  pipe (stack T's vertically)
g  goomba        k  koopa          M  marks the box below as a mushroom box
^  spikes        F  flagpole       P  player start
```

Keep pipes at most 3 tiles tall and gaps at most ~5 tiles wide so they stay
jumpable.
