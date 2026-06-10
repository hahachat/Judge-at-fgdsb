'use strict';

// Campaign data. Fleets are spawned in clusters around `zone` anchors
// (fractions of world size). waves entries spawn reinforcements mid-battle.
//
// winCond:  'destroyAll' | 'killQueen' | 'surviveTime' | 'destroyPlanet'
// loseCond: 'fleetDead'  | 'carrierDead' (carrierDead implies fleetDead too)

var LEVELS = [
  {
    name: 'First Contact',
    briefing: [
      'RACKHAM: Commander. The simulator is live.',
      'A Formic scout swarm has crossed the picket line.',
      'Your fighters answer to you alone. Drag to select them.',
      'Right-click to move. Right-click an enemy to attack.',
      'Destroy every drone. Begin.'
    ],
    playerFleet: { fighter: 6 },
    playerZone: { x: 0.15, y: 0.5 },
    enemyFleet: { drone: 8 },
    enemyZone: { x: 0.85, y: 0.5 },
    waves: [],
    winCond: 'destroyAll',
    loseCond: 'fleetDead',
    mdAvailable: false,
    parTime: 90
  },
  {
    name: 'The Gate Is Down',
    briefing: [
      'RACKHAM: You won. So what. Scouts are nothing.',
      'A raiding column is driving at your flank — drones',
      'screening warriors. Mass your fire on one ship at a',
      'time and they die faster than they can sting.',
      'Remember your Battle School: the enemy\'s gate is down.'
    ],
    playerFleet: { fighter: 10, interceptor: 2 },
    playerZone: { x: 0.2, y: 0.75 },
    enemyFleet: { drone: 10, warrior: 4 },
    enemyZone: { x: 0.8, y: 0.25 },
    waves: [
      { t: 35, fleet: { drone: 6 }, zone: { x: 0.9, y: 0.6 } }
    ],
    winCond: 'destroyAll',
    loseCond: 'fleetDead',
    mdAvailable: false,
    parTime: 120
  },
  {
    name: "Queen's Guard",
    briefing: [
      'RACKHAM: Listen carefully. The swarm is one mind,',
      'and that mind rides in the queen ship.',
      'Her guardians will hold formation around her — punch',
      'through, kill the queen, and the swarm tears itself',
      'apart. Decapitation, Commander. Nothing else matters.'
    ],
    playerFleet: { fighter: 8, interceptor: 4, cruiser: 2 },
    playerZone: { x: 0.15, y: 0.5 },
    enemyFleet: { drone: 12, warrior: 5 },
    enemyZone: { x: 0.7, y: 0.5 },
    queen: { x: 0.88, y: 0.5, guardians: 3, guardRadius: 130 },
    waves: [],
    winCond: 'killQueen',
    loseCond: 'fleetDead',
    mdAvailable: false,
    parTime: 150
  },
  {
    name: 'Hold the Line',
    briefing: [
      'RACKHAM: Fleet command is escort duty, mostly.',
      'The carrier Dragon is moving through this sector —',
      'unarmed, slow, and irreplaceable.',
      'The swarm will come in waves for ninety seconds.',
      'If the Dragon dies, you have lost everything.'
    ],
    playerFleet: { fighter: 8, interceptor: 4, cruiser: 2, carrier: 1 },
    playerZone: { x: 0.5, y: 0.5 },
    enemyFleet: { drone: 8 },
    enemyZone: { x: 0.95, y: 0.3 },
    waves: [
      { t: 20, fleet: { drone: 8 },             zone: { x: 0.05, y: 0.7 } },
      { t: 40, fleet: { drone: 6, warrior: 3 }, zone: { x: 0.95, y: 0.8 } },
      { t: 60, fleet: { drone: 8, warrior: 4 }, zone: { x: 0.05, y: 0.2 } },
      { t: 75, fleet: { warrior: 5 },           zone: { x: 0.5,  y: 0.02 } }
    ],
    winCond: 'surviveTime',
    surviveTime: 90,
    loseCond: 'carrierDead',
    mdAvailable: false,
    parTime: 90
  },
  {
    name: 'Little Doctor',
    briefing: [
      'RACKHAM: The Molecular Disruption Device. The crews',
      'call it the Little Doctor. It unbinds matter, and the',
      'unbinding spreads — ship to ship, as long as they are',
      'close. Press D to fire it from the Dragon when charged.',
      'It does not know friend from enemy. Keep your distance.'
    ],
    playerFleet: { fighter: 8, interceptor: 4, cruiser: 2, carrier: 1 },
    playerZone: { x: 0.12, y: 0.5 },
    enemyFleet: { drone: 16, warrior: 6, guardian: 2 },
    enemyZone: { x: 0.78, y: 0.5 },
    waves: [
      { t: 45, fleet: { drone: 10, warrior: 3 }, zone: { x: 0.95, y: 0.5 } }
    ],
    winCond: 'destroyAll',
    loseCond: 'carrierDead',
    mdAvailable: true,
    mdStartCharge: 0.5,
    parTime: 180
  },
  {
    name: 'The Third Invasion',
    briefing: [
      'RACKHAM: This is the last one. Their homeworld.',
      'Every ship they have stands between you and it, and',
      'more are hatching as I speak. You cannot win a battle',
      'of attrition. You are not meant to.',
      'The fleet is a screen. The Dragon is the spear.',
      'Get the Little Doctor in range of the planet and fire.',
      'However it ends — end it.'
    ],
    playerFleet: { fighter: 6, interceptor: 4, cruiser: 2, carrier: 1 },
    playerZone: { x: 0.08, y: 0.5 },
    enemyFleet: {},
    enemyZone: { x: 0.85, y: 0.5 },
    planet: { x: 0.85, y: 0.5 },
    // Concentric defensive rings around the planet.
    rings: [
      { type: 'guardian', count: 5,  radius: 150 },
      { type: 'warrior',  count: 12, radius: 250 },
      { type: 'drone',    count: 24, radius: 360 },
      { type: 'drone',    count: 14, radius: 470 }
    ],
    // Endless trickle: repeats forever.
    trickle: { every: 12, fleet: { drone: 4, warrior: 1 } },
    waves: [],
    winCond: 'destroyPlanet',
    loseCond: 'carrierDead',
    mdAvailable: true,
    mdStartCharge: 0.6,
    parTime: 240
  }
];
