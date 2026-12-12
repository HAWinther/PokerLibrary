'use strict';
const assert=require('node:assert/strict'),P=require('../dist/engine.js'),R=require('../dist/holdem-ranges.js'),order=require('../dist/holdem-order.js');
const cards=s=>s.split(' ').map(c=>'shdc'.indexOf(c[1])*13+'23456789TJQKA'.indexOf(c[0]));
const count=s=>Array.from(R.parse(s)).reduce((a,b)=>a+b,0),near=(a,b,e=1e-10)=>assert(Math.abs(a-b)<e,`${a} != ${b}`);
assert.equal(R.COMBOS.length,1326);assert.equal(R.CLASSES.length,169);assert.equal(new Set(R.CLASSES).size,169);assert.equal(new Set(order.classes).size,169);assert.equal(order.classes[0],'AA');
for(const c of R.COMBOS){assert(c.a<c.b);assert.equal(R.parse(c.text)[c.id],1);}
for(const name of R.CLASSES)assert.equal(count(name),name.length===2?6:name.endsWith('s')?4:12);
for(const[s,n]of [['*',1326],['random',1326],['QQ+',18],['AK',16],['AJs+',12],['TT-66',30],['A5s-A2s',16],['JTs-76s',20],['AKs-KQs',8],['AsKh',1],['KhAs',1],['AKo:0.5',6],['AKs@25',1],['AA,AA:0.5',6]])near(count(s),n);
for(const s of ['QQ+, AKs, AsKh:0.3','AKo:0.5, A5s-A2s:0.1','*',''])assert.deepEqual(R.parse(R.serialize(R.parse(s))),R.parse(s));
for(const pct of [0,.01,1,5,10,25,50,99.9,100]){const weights=R.fromPercent(pct);near(R.percentage(weights),pct);near(R.percentage(R.parse(R.serialize(weights))),pct);assert.deepEqual(R.parse(pct+'%'),weights);}
const changed=R.empty();R.setClass(changed,'AKs',.5);near(R.classWeight(changed,'AKs'),.5);near(R.percentage(changed),2/1326*100);
for(const s of ['AXs','AAo','AsAs','AKs:2','AKs@101','AKs:-.1','AKs:NaN','AJs-ATo','AKs-QTs','AsKh+','20%%'])assert.throws(()=>R.parse(s));
const blocked={game:'holdem',hands:[[],[]],board:cards('As 2h 3d 4c 8s'),dead:cards('Ah'),ranges:['QQ+','KK']};
assert.equal(R.prepare(blocked).options[0].list.length,13);
const known={game:'holdem',hands:[cards('As'),cards('Kh Kd')],board:cards('2s 3h 7d 9c Js'),ranges:['AA',null]};
assert.equal(R.prepare(known).options[0].list.length,3);
const fixed={game:'holdem',hands:[cards('As Ah'),cards('Ks Kh')],board:cards('2c 3d 7h'),dead:[]};
const base=P.calculate(fixed),range=P.calculate({...fixed,ranges:[null,'KsKh']});assert(range.exact);assert.equal(base.total,range.total);assert.deepEqual(base.stats,range.stats);
const river=cards('2c 3d 7h Js Qd');
const s={game:'holdem',hands:[[],[]],board:river,ranges:['AsAh,8s8h','AsKd,AsQh,AsTh,9s9h'],samples:14000,seed:123};
const original=JSON.stringify(s),exact=P.calculate(s);assert(exact.exact);assert.equal(exact.total,5);near(exact.stats[0].equity,.6);assert.equal(JSON.stringify(s),original);
const monte=P.calculate({...s,method:'montecarlo'});assert(!monte.exact);near(monte.stats[0].equity,.6,.025);assert.deepEqual(monte,P.calculate({...s,method:'montecarlo'}));
const weighted={...s,ranges:['AsAh:0.25,8s8h','AsKd,AsQh,AsTh,9s9h']};
const w=P.calculate(weighted);near(w.weightedMass,4.25);near(w.stats[0].equity,2.25/4.25);near(P.calculate({...weighted,method:'montecarlo'}).stats[0].equity,w.stats[0].equity,.025);
const permuted=P.calculate({...s,ranges:s.ranges.slice().reverse()});near(permuted.stats[1].equity,exact.stats[0].equity);
// Compare weighted results against an independent nested-combo and core-showdown oracle.
let mass=0,equity=0;
for(const a of R.prepare(weighted).options[0].list)for(const b of R.prepare(weighted).options[1].list){
 const hand=[a.a,a.b,b.a,b.b];if(new Set(hand).size!==4)continue;const prob=a.weight*b.weight;
 const out=P.showdown({game:'holdem',hands:[[a.a,a.b],[b.a,b.b]],board:river});mass+=prob;equity+=prob*out.shares[0];
}near(w.stats[0].equity,equity/mass);
// Three-way AA cannot be dealt from four aces, even though no range is empty.
assert.throws(()=>P.calculate({game:'holdem',hands:[[],[],[]],ranges:['AA','AA','AA']}),/cannot be dealt/);
assert.throws(()=>P.calculate({...s,ranges:['AsAh','AsKd']}),/cannot be dealt/);
assert.throws(()=>P.calculate({...s,ranges:['','KK']}),/no unblocked/);
assert.throws(()=>P.calculate({...s,board:cards('As Ah Ad 2c 3d'),ranges:['AA','KK']}),/no unblocked/);
assert.throws(()=>P.calculate({...s,ranges:['AA']}));
assert.throws(()=>R.prepare({...s,game:'omaha',hands:[[],[]]}),/Hold/);
assert.throws(()=>P.calculate({...s,board:[],ranges:['*','*'],method:'exact'}));
// Exact full-board universal tie, regardless of weighted ranges.
const tie=P.calculate({game:'holdem',hands:[[],[]],board:cards('As Ks Qs Js Ts'),ranges:['22','33:0.25']});near(tie.stats[0].equity,.5);near(tie.stats[1].equity,.5);near(tie.stats[0].tie,1);
// Broad, weighted, fixed/partial, and six-way ranges conserve the pot.
for(const ranges of [['10%','20%'],['AKs:0.5,QQ+','*'],Array(6).fill('*')]){
 const out=P.calculate({game:'holdem',hands:ranges.map(()=>[]),ranges,samples:120,seed:9});near(out.stats.reduce((v,p)=>v+p.equity,0),1);
}
console.log('Passed: 169 classes/1,326 combos, notation/weights/percent round trips, blockers, exact oracle, unbiased joint Monte Carlo, impossible lineups, ties and six-way ranges.');
