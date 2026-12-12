'use strict';
const assert = require('node:assert/strict');
const {GAMES, normalizeScenario, validate, calculate, showdown, simulateDraw} = require('../dist/engine.js');
const near=(a,b,e=1e-10)=>assert(Math.abs(a-b)<e,`${a} != ${b}`);
// A single known deuce versus a single known nine, six unknown cards each.
const one = {game:'razz',hands:[[0],[20]],samples:12000,seed:42};
const before=JSON.stringify(one), padded=normalizeScenario(one);
assert.deepEqual(padded.hands,[[0,null,null,null,null,null,null],[20,null,null,null,null,null,null]]);
assert.deepEqual(padded.board,[]);assert.deepEqual(padded.dead,[]);
const result=calculate(one);
assert.deepEqual(result,calculate(padded));
assert(!result.exact);assert(result.stats[0].equity>.52&&result.stats[0].equity<.59);
near(result.stats.reduce((a,p)=>a+p.equity,0),1);
assert.equal(JSON.stringify(one),before);
assert.throws(()=>showdown(one),/complete/);
// Explicit unknown slots in any position are honored, not moved or overwritten.
const positions=normalizeScenario({game:'razz',hands:[[null,0,null,12],[]]});
assert.deepEqual(positions.hands[0],[null,0,null,12,null,null,null]);
assert(positions.hands[1].every(c=>c===null));
// Every game permits 0 through its maximum known cards per hand.
for(const [game,rule] of Object.entries(GAMES)){
  for(let count=0;count<=rule.handSize;count++){
    const s={game,hands:[Array.from({length:count},(_,i)=>i),Array.from({length:count},(_,i)=>i+13)],samples:3,seed:3};
    if(rule.boardCount===2)s.boards=[[],[26]];
    else if(rule.boardSize)s.board=[26,27];
    const normalized=normalizeScenario(s);
    assert.equal(normalized.hands[0].length,rule.handSize);
    assert.equal(normalized.hands[0].filter(c=>c!==null).length,count);
    const r=calculate(s);near(r.stats.reduce((a,p)=>a+p.equity,0),1);
  }
}
// Omitted and short single/double boards are completed from the same deck.
assert.deepEqual(normalizeScenario({game:'holdem',hands:[[],[]]}).board,Array(5).fill(null));
const flop=normalizeScenario({game:'holdem',hands:[[12],[11]],board:[0,1,2]});
assert.deepEqual(flop.board,[0,1,2,null,null]);
const bomb=normalizeScenario({game:'omaha6_doubleboard',hands:[[12],[]]});
assert.deepEqual(bomb.boards,[Array(5).fill(null),Array(5).fill(null)]);
const twoBoards=normalizeScenario({game:'omaha4_doubleboard',hands:[[12],[11]],boards:[[0,1,2],[13]]});
assert.deepEqual(twoBoards.boards,[[0,1,2,null,null],[13,null,null,null,null]]);
// Exact enumeration still works with short hands when only one card is unknown.
const completed={game:'holdem',hands:[[12],[11,24]],board:[0,18,33,41,49],seed:2};
assert(calculate(completed).exact);
assert.equal(calculate(completed).total,44);
// Draw normalization runs before drawing, allowing one-card current hands.
const draw=simulateDraw({game:'triple_draw27',hands:[[0],[13]],seed:8});
assert.equal(draw.initialHands[0][0],0);assert.equal(draw.initialHands[1][0],13);
assert(draw.initialHands.flat().every(Number.isInteger));
assert.equal(new Set(draw.initialHands.flat()).size,10);
// Padding must preserve duplicate/deck-capacity and malformed-input checks.
for(const s of [
  {game:'razz',hands:[[0],[0]]},
  {game:'razz',hands:[Array(8).fill(null),[]]},
  {game:'razz',hands:[Array(1),[]]},
  {game:'razz',hands:[[undefined],[]]},
  {game:'razz',hands:[[0],[]],dead:[0]},
  {game:'razz',hands:[[],[]],dead:[null]},
  {game:'holdem',hands:[[],[]],board:Array(6).fill(null)},
  {game:'razz',hands:[[],[]],board:[1]},
  {game:'razz',hands:Array.from({length:6},()=>[]),dead:Array.from({length:11},(_,i)=>i)},
  {game:'omaha4_doubleboard',hands:[[],[]],boards:[[0],[0]]}
])assert.throws(()=>validate(s));
console.log('Passed: lone 2 versus 9, automatic padding, every known-card count in all supported games, short/omitted boards, exact enumeration, Triple Draw, immutability, and invalid inputs.');
console.log('Seeded 12,000-deal Razz example:',result.stats.map(p=>(p.equity*100).toFixed(2)+'%').join(' / '));
