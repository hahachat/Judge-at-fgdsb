# Command School

A self-contained browser RTS inspired by the Command School fleet battles in
*Ender's Game*. You are the commander: direct an International Fleet task
force against Formic swarms across six escalating simulations, ending at
their homeworld with the Molecular Disruption Device — the "Little Doctor."

Plain HTML5 canvas + vanilla JavaScript. No dependencies, no build step.

## How to run

Open `index.html` in any modern browser. That's it.

Optional debug mode: open `index.html?debug=1` and use `setLevel(n)` /
`winLevel()` from the browser console to jump around the campaign.

Headless smoke test (requires Node, no browser):

```
node test/smoke.js
```

## Controls

| Input | Action |
|---|---|
| Left-click / drag | Select ships (box select); Shift adds to selection |
| Right-click | Move order; on an enemy: attack order; Shift queues orders |
| 1–4 | Select all Fighters / Interceptors / Cruisers / the Carrier |
| Ctrl+1–5 | Assign current selection to a control group; press the digit to recall |
| A | Select entire fleet |
| S | Stop selected ships |
| D | Arm the M.D. Device (when charged), then click a target to fire |
| Space / P | Pause |
| Esc | Cancel M.D. targeting / deselect |

## The M.D. Device

The carrier *Dragon* charges the Little Doctor over time. On detonation the
disruption field chains from ship to ship — **including yours**. Keep your
fleet clear, or spend it deliberately. In the final battle you cannot win by
attrition: the fleet is a screen, the Dragon is the spear.

## Manual smoke test

1. Open `index.html` — menu appears, no console errors.
2. New Campaign → briefing types out → Launch.
3. Drag-select fighters; right-click empty space (they move); right-click a
   drone (they attack and kill it).
4. Clear level 1 → victory screen → continue through the campaign.
5. Level 4: let the carrier die → defeat screen → retry.
6. Level 5: wait for "M.D. DEVICE READY", press D, click into the swarm —
   chain-reaction rings cascade through clustered ships.
7. Level 6: escort the carrier toward the planet, fire the M.D. at it —
   planet-death cascade plays, then the ending screen.
