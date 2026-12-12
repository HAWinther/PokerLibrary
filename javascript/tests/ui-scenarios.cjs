'use strict';
// Check the UI's actual example/reset/switch handlers and payload builder
// against engine validation. DOM rendering itself is outside this test.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const Poker=require('../dist/engine.js');
const source=fs.readFileSync(require.resolve('../dist/app.js'),'utf8');
const html=fs.readFileSync(require.resolve('../dist/index.html'),'utf8');
const ids=new Set([...html.matchAll(/id="([^"]+)"/g)].map(m=>m[1]));
for(const m of source.matchAll(/\$\('([^']+)'\)/g))assert(ids.has(m[1]),'Missing DOM element '+m[1]);
assert(html.indexOf('src="engine.js')<html.indexOf('src="app.js'));
const controls=Object.fromEntries([...ids].map(id=>[id,{value:'',onclick:null,onchange:null}]));
controls.samples.value='80';
const context=vm.createContext({Poker,$:id=>controls[id],changed:()=>{},target:null,rangeEditorPlayer:null});
vm.runInContext(`const games=Poker.GAMES;const studGames=['stud','stud_hilo','stud_hilo_regular'];const supportsRange=()=>state.game==='holdem'||['razz','razz27','ostfold_razz'].includes(state.game)||studGames.includes(state.game)||state.game.startsWith('omaha'); ${source.slice(source.indexOf('let state'),source.indexOf('let target'))}const rule=()=>games[state.game];const freshPolicies=()=>Array.from({length:3},()=>({strategy:'lowdraw',maxRank:8}));`,context);
function extract(from,to){return source.slice(source.indexOf(from),source.indexOf(to,source.indexOf(from)));}
vm.runInContext(extract("$('game').onchange", "$('add').onclick"),context);
vm.runInContext(extract("$('reset').onclick", "$('example').onclick"),context);
vm.runInContext(extract("$('example').onclick", 'function scenario()'),context);
vm.runInContext(extract('function scenario()', "$('cancel').onclick"),context);
for(const [game,rule] of Object.entries(Poker.GAMES)){
  controls.game.value=game;controls.game.onchange();
  let s=vm.runInContext('scenario()',context);Poker.validate(s);
  assert.equal(s.hands[0].length,rule.handSize);
  assert(s.hands.flat().every(c=>c===null));
  if(rule.boardCount===2)assert.equal(s.boards.length,2);
  controls.example.onclick();s=vm.runInContext('scenario()',context);Poker.validate(s);
  if(game==='razz'){assert.equal(s.hands.flat().filter(c=>c!==null).length,2);assert.equal(s.hands[0][0],0);assert.equal(s.hands[1][0],20);}
  const out=Poker.calculate({...s,seed:42});
  assert(Math.abs(out.stats.reduce((a,p)=>a+p.equity,0)-1)<1e-9);
  controls.reset.onclick();s=vm.runInContext('scenario()',context);Poker.validate(s);
  assert(s.hands.flat().every(c=>c===null));
}
console.log('Passed: UI switch/example/reset payloads for all supported games, engine calculations, required DOM IDs and script loading order.');
