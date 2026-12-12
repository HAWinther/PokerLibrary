const assert=require('node:assert/strict'),P=require('../dist/engine.js'),R=require('../dist/omaha-ranges.js'),D=require('../dist/omaha-order.js'),M=require('../dist/omaha-model.js'),MD=require('../dist/omaha-model-order.js');
const card=s=>'shdc'.indexOf(s[1])*13+'23456789TJQKA'.indexOf(s[0]),h=s=>s.match(/../g).map(card),match=(text,cards,game='omaha')=>R.parse(text,game).fn(h(cards));
assert.equal(match('AA','KsAs2dAh'),1);assert.equal(match('AA','KsAs2dQh'),0);assert.equal(match('AA:$ds','AsKsAhKh'),1);assert.equal(match('AA:$ds','AsKhAhQd'),0);
assert.equal(match('(AA,KK):$ds','KsQsKhJh'),1);assert.equal(match('AA!As','AhAdKsQd'),1);assert.equal(match('AA!As','AsAdKsQd'),0);
assert.equal(match('AxKx','AsKsQhJh'),1);assert.equal(match('AxKy','AsKsQhJh'),0);assert.equal(match('xxyy','AsKsQhJh'),1);assert.equal(match('RROO','AsAhKdKh'),1);assert.equal(match('RRON','AsAhKdQh'),1);assert.equal(match('RRON','AsAhAdQh'),0);
assert.equal(match('[A-J]','Js2h3d4c'),1);assert.equal(match('[2s,Jc,T]','2s3h4d5c'),1);assert.equal(match('TT-77','8s8hAdKc'),1);assert.equal(match('Q+','As2h3d4c'),1);assert.equal(match('Q+','Js2h3d4c'),0);
assert.equal(match('$ts','AsKsQhJhTd9d','omaha6'),1);assert.equal(match('xxyyzz','AsKsQhJhTd9d','omaha6'),1);assert.equal(match('$ds','AsKsQhJhTd9c','omaha6'),1);
for(const t of ['','AA:',':AA','(AA','AA)','[A-J','101%','10%-5%','AA@50','$nonsense','AAAAAAA'])assert.throws(()=>R.parse(t));assert.throws(()=>R.parse('$ss','omaha6'));
for(const [game,data] of Object.entries(D.orders)){assert.equal(data.total,R.info(100,game).total);assert.equal(new Set(data.classes.map(r=>r[0])).size,data.classes.length);assert.equal(data.classes.length,game==='omaha5'?134459:16432);}
for(const model of Object.values(MD.models)){assert.equal(model.histogram.reduce((v,r)=>v+r[1],0),MD.referenceSamples);assert(model.weights.every(Number.isFinite));}
// Offline canonical lookup and models preserve physical suit relabeling and card order.
for(const game of ['omaha','omaha_hilo','omaha5','omaha5_hilo','omaha6','omaha6_hilo']){
 const n=P.GAMES[game].handSize,a=Array.from({length:n},(_,i)=>i),b=a.map(c=>c+13);assert.equal(R.parse('10%',game).fn(a),R.parse('10%',game).fn(b));assert.equal(R.parse('10%',game).fn(a),R.parse('10%',game).fn(a.slice().reverse()));
 assert(R.info(10,game).weightedCombos>0);
 const hands=[Array.from({length:n},(_,i)=>i),Array.from({length:n},(_,i)=>i+n)],board=[40,41,42,43,44];
 const s={game,hands,board,ranges:['*','*'],samples:5,seed:7},expected=P.calculate({...s,ranges:undefined}),result=P.calculate(s);for(let i=0;i<2;i++)for(const k of ['equity','win','tie','highEquity','lowEquity','quarter','lowQualify'])assert.equal(result.stats[i][k],expected.stats[i][k],game+' '+k);
 const unknown={game,hands:[[],[]],board:[0,14,28],ranges:['AA','KK'],samples:100,seed:19};const out=P.calculate(unknown);assert.equal(out.total,100);assert(Math.abs(out.stats[0].equity+out.stats[1].equity-1)<1e-10);assert.deepEqual(out,P.calculate(unknown));
}
const literal={game:'omaha',hands:[[],[]],board:h('2c3d4h5c9s'),ranges:['AsKsQhJh,AhKhQsJs','AcAdKcKd'],samples:100,seed:7};const parsed=R.prepare(literal);assert.equal(parsed.players[0].list.length,2);assert.equal(parsed.players[1].list.length,1);assert.equal(P.calculate(literal).total,100);
assert.throws(()=>P.validate({...literal,dead:[card('As')],ranges:['AsKsQhJh','AcAdKcKd']}));
for(const game of ['omaha4_doubleboard','omaha5_doubleboard','omaha6_doubleboard']){const n=P.GAMES[game].handSize,s={game,hands:[Array.from({length:n},(_,i)=>i),Array.from({length:n},(_,i)=>i+n)],boards:[[30,31,32,33,34],[35,36,37,38,39]],ranges:['*','*'],samples:3};assert.deepEqual(P.calculate(s).stats.map(t=>t.equity),P.calculate({...s,ranges:undefined}).stats.map(t=>t.equity));}
console.log('Passed Omaha patterns, operators, suit/rank variables, macros, three stored tables/three models, blockers, all nine Omaha game settlements and joint sampling.');
