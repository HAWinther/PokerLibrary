'use strict';
// Exercise the actual browser-worker source with its importScripts/postMessage
// contract, without a browser or changes to production code.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const {GAMES, calculate} = require('../dist/engine.js');
const directory = path.join(__dirname, '../dist');
function run(scenario) {
  const messages = [];
  const context = vm.createContext({postMessage: m => messages.push(JSON.parse(JSON.stringify(m)))});
  context.self = context;
  context.importScripts = (...names) => names.forEach(name => vm.runInContext(fs.readFileSync(path.join(directory, name.split('?')[0]), 'utf8'), context));
  vm.runInContext(fs.readFileSync(path.join(directory, 'worker.js'), 'utf8'), context);
  context.onmessage({data: scenario});
  return messages;
}
for (const [game, rule] of Object.entries(GAMES)) {
  const scenario = {game, hands: Array.from({length: 2}, (_, i) =>
    Array.from({length: rule.handSize}, (_, j) => i * rule.handSize + j)),
    board: Array.from({length: rule.boardSize}, (_, i) => i + 2 * rule.handSize), dead: []};
  if (rule.boardCount === 2) { scenario.boards = [scenario.board, Array.from({length: 5}, (_, i) => i + 2 * rule.handSize + 5)]; delete scenario.board; }
  if (rule.draw) scenario.startDraw = 4;
  const messages = run(scenario);
  assert.deepEqual(messages.at(-1), {result: calculate(scenario)});
  assert(messages.some(m => m.progress === 1));
}
const ranged = {game:'holdem', hands:[[],[]], ranges:['10%','20%'], board:[], dead:[], samples:100, seed:42, method:'montecarlo'};
assert.deepEqual(run(ranged).at(-1), {result:calculate(ranged)});
const razzRange = {game:'razz',hands:[[],[]],ranges:['(8-8-5)','**9'],samples:100,seed:42};
assert.deepEqual(run(razzRange).at(-1),{result:calculate(razzRange)});
const razzPercent = {...razzRange,ranges:['10%','20%']};
assert.deepEqual(run(razzPercent).at(-1),{result:calculate(razzPercent)});
for(const game of ['stud','stud_hilo','stud_hilo_regular']){
 const studRange={game,hands:[[],[]],ranges:['AA*,KK*','**Q'],samples:100,seed:42};
 assert.deepEqual(run(studRange).at(-1),{result:calculate(studRange)});
 const studPercent={...studRange,ranges:['10%','20%']};
 assert.deepEqual(run(studPercent).at(-1),{result:calculate(studPercent)});
}
for(const game of ['omaha','omaha_hilo','omaha5','omaha5_hilo','omaha6','omaha6_hilo']){const s={game,hands:[[],[]],board:[0,14,28],ranges:['10%','20%'],samples:10,seed:4};assert.deepEqual(run(s).at(-1),{result:calculate(s)});}
for(const game of ['razz27','ostfold_razz']){const s={game,hands:[[],[]],ranges:['10%','20%'],samples:50,seed:4};assert.deepEqual(run(s).at(-1),{result:calculate(s)});}
for(const handSize of [4,5,6,7]){const s={game:'badugi',handSize,hands:[[],[]],samples:50,seed:4};assert.deepEqual(run(s).at(-1),{result:calculate(s)});}
const error = run({game: 'razz', hands: [[12], [12]], dead: []});
assert.equal(error.length, 1);
assert.equal(typeof error[0].error, 'string');
assert(!('result' in error[0]));
console.log('Passed: Worker result/progress/error messages for all supported games.');
