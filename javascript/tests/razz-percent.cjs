const assert=require('node:assert/strict'),P=require('../dist/engine.js'),R=require('../dist/razz-ranges.js'),O=require('../dist/razz-order.js');
assert.equal(O.classes.length,455);assert.equal(new Set(O.classes.map(c=>c.name)).size,455);assert.equal(O.classes.reduce((v,c)=>v+c.count,0),22100);
const counts={};for(let a=0;a<52;a++)for(let b=a+1;b<52;b++)for(let c=b+1;c<52;c++){const n=R.className([a,b,c]);counts[n]=(counts[n]??0)+1;}
for(const c of O.classes)assert.equal(counts[c.name],c.count);
for(const p of [0,.001,.1,1,10,25.5,50,99.999,100]){const w=R.fromPercent(p);assert(Math.abs(O.classes.reduce((sum,c)=>sum+(w[c.name]??0)*c.count,0)-221*p)<1e-7);assert.equal(R.parse(p+'%').percent,p);}
for(const p of [-1,101,NaN,Infinity])assert.throws(()=>R.fromPercent(p));
for(const text of ['-1%','101%','10%-20%','10%,A23','10%foo'])assert.throws(()=>R.parse(text));
const s={game:'razz',hands:[[],[]],ranges:['10%','20%'],samples:4000,seed:132};const a=P.calculate(s);assert.equal(a.total,4000);assert(Math.abs(a.stats[0].equity+a.stats[1].equity-1)<1e-10);assert.deepEqual(a,P.calculate(s));
const full=R.prepare({...s,ranges:['100%','100%']});assert.equal(full.players[0].list.length,22100);assert.equal(full.players[0].mass,22100);
// Known third-street and later cards intersect the pool, never get erased.
const fixed=R.prepare({...s,hands:[[12,null,0,null,1],[]],dead:[2],ranges:['100%','*']}).players[0];assert(fixed.list.every(c=>c.cards.includes(12)&&c.cards.includes(0)&&!c.cards.includes(1)&&!c.cards.includes(2)));assert.equal(fixed.list.length,48);
assert.throws(()=>P.validate({...s,ranges:['0%','*']}));
const card=s=>'shdc'.indexOf(s[1])*13+'23456789TJQKA'.indexOf(s[0]);const h=s=>s.match(/../g).map(card);
const known={game:'razz',hands:[h('As2h3d4c5sKhQd'),h('6s7h8d9cTsJhKd')],ranges:['100%','100%'],samples:20,seed:2};assert.equal(P.calculate(known).stats[0].equity,P.showdown({...known,ranges:undefined}).shares[0]);
const baseline=P.calculate({...s,ranges:undefined,samples:10000});const random=P.calculate({...s,ranges:['100%','100%'],samples:10000});assert(Math.abs(baseline.stats[0].equity-random.stats[0].equity)<.035);
const six=P.calculate({game:'razz',hands:[[],[],[],[],[],[]],ranges:['10%','20%','30%','40%','50%','100%'],samples:100,seed:4});assert.equal(six.total,100);
console.log('Passed Razz percentages: 455 classes/22,100 combos, exact weighted coverage, known/dead blockers, seeded equity, 100% baseline and six players.');
