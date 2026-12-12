const assert=require('node:assert/strict'),P=require('../dist/engine.js'),R=require('../dist/stud-ranges.js'),O=require('../dist/stud-order.js');
const games=['stud','stud_hilo','stud_hilo_regular'],counts={};
for(let a=0;a<52;a++)for(let b=a+1;b<52;b++)for(let c=b+1;c<52;c++){const name=R.className([a,b,c]);counts[name]=(counts[name]??0)+1;}
assert.equal(Object.keys(counts).length,1755);
for(const game of games){
 const classes=O[game].classes;assert.equal(classes.length,1755);assert.equal(new Set(classes.map(c=>c.name)).size,1755);assert.equal(classes.reduce((sum,c)=>sum+c.count,0),22100);
 for(let i=0;i<classes.length;i++){assert.equal(counts[classes[i].name],classes[i].count);if(i)assert(classes[i].equity<=classes[i-1].equity);}
 for(const p of [0,.001,.1,1,10,25.5,50,99.999,100]){const w=R.fromPercent(p,game);assert(Math.abs(classes.reduce((sum,c)=>sum+(w[c.name]??0)*c.count,0)-221*p)<1e-7);assert.equal(R.parse(p+'%',game).percent,p);}
 const s={game,hands:[[],[]],ranges:['10%','20%'],samples:500,seed:321};const a=P.calculate(s);assert.equal(a.total,500);assert.deepEqual(a,P.calculate(s));assert(Math.abs(a.stats.reduce((v,t)=>v+t.equity,0)-1)<1e-10);
 const full=R.prepare({...s,ranges:['100%','100%']});assert.equal(full.players[0].list.length,22100);assert.equal(full.players[0].mass,22100);
 const fixed=R.prepare({...s,hands:[[12,null,0,null,1],[]],dead:[2],ranges:['100%','*']}).players[0];assert(fixed.list.every(c=>c.cards.includes(12)&&c.cards.includes(0)&&!c.cards.includes(1)&&!c.cards.includes(2)));assert.equal(fixed.list.length,48);
 assert.throws(()=>P.validate({...s,ranges:['0%','*']}));
 assert.equal(P.calculate({game,hands:[[],[],[],[],[],[]],ranges:['10%','20%','30%','40%','50%','100%'],samples:50,seed:4}).total,50);
 const baseline=P.calculate({...s,ranges:undefined,samples:3000}),random=P.calculate({...s,ranges:['100%','100%'],samples:3000});assert(Math.abs(baseline.stats[0].equity-random.stats[0].equity)<.06);
}
assert.notDeepEqual(O.stud.classes.map(c=>c.name),O.stud_hilo.classes.map(c=>c.name));assert.notDeepEqual(O.stud_hilo.classes.map(c=>c.name),O.stud_hilo_regular.classes.map(c=>c.name));
for(const p of [-1,101,NaN,Infinity])assert.throws(()=>R.fromPercent(p));
console.log('Passed three Stud percentage orders: 1,755 suit classes/22,100 combos, weights, blockers, reproducibility, random baseline and six players.');
