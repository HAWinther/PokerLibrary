'use strict';
// Independent combinatorial benchmarks over all 2,598,960 five-card hands.
const assert = require('node:assert/strict');
const {five, lowFive, deuceSevenFive} = require('../dist/engine.js');
const highCounts = Array(9).fill(0), lowCounts = Array(6).fill(0);
const distinctLows = new Set(), deuceCounts = Array(9).fill(0), distinctDeuces = new Set();
let qualified = 0;
for (let a = 0; a < 48; a++)
  for (let b = a + 1; b < 49; b++)
    for (let c = b + 1; c < 50; c++)
      for (let d = c + 1; d < 51; d++)
        for (let e = d + 1; e < 52; e++) {
          const hand = [a, b, c, d, e];
          highCounts[Math.floor(five(hand) / 15 ** 5)]++;
          const low = lowFive(hand);
          lowCounts[Math.floor((6 * 15 ** 5 - low) / 15 ** 5)]++;
          distinctLows.add(low);
          const deuce = deuceSevenFive(hand);
          deuceCounts[Math.floor((9 * 15 ** 5 - deuce) / 15 ** 5)]++;
          distinctDeuces.add(deuce);
          if (lowFive(hand, 8) !== null) qualified++;
        }
assert.deepEqual(highCounts, [1302540, 1098240, 123552, 54912, 10200, 5108, 3744, 624, 40]);
// Straights/flushes merge into unpaired hands in ace-to-five lowball.
assert.deepEqual(lowCounts, [1317888, 1098240, 123552, 54912, 3744, 624]);
assert.equal(distinctLows.size, 6175);
// C(8,5) choices of distinct low ranks, with four suits per card.
assert.equal(qualified, 56 * 4 ** 5);
assert.deepEqual(deuceCounts, [1303560, 1098240, 123552, 54912, 9180, 5112, 3744, 624, 36]);
assert.equal(distinctDeuces.size, 7462);
console.log('All 2,598,960 hands verified: high/ace-to-five/deuce-to-seven category counts, 6,175 low ranks, and 57,344 eight-or-better qualifying hands.');
