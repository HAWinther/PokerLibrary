'use strict';
const assert=require('node:assert/strict');const ICM=require('../dist/icm-engine.js');
const near=(a,b,e=2e-12)=>assert(Math.abs(a-b)<=e*Math.max(1,Math.abs(b)),`${a} != ${b}`);
function naive(stacks,prizes){const values=stacks.map(()=>0);function go(left,mass,r){if(r>=prizes.length||!left.length)return;const total=left.reduce((a,i)=>a+stacks[i],0);for(const i of left){const p=mass*stacks[i]/total;values[i]+=p*prizes[r];go(left.filter(j=>j!==i),p,r+1);}}go(stacks.map((_,i)=>i),1,0);return values;}
for(const s of [[1],[1,2],[1,2,3],[1,1,1,1],[1,7,3,9,2],[1e-9,1,1,.3]]){
 const p=s.map((_,i)=>s.length-i),ref=naive(s,p),a=ICM.exact(s,p),b=ICM.deICM(s,p);
 a.rows.forEach((v,i)=>{near(v.equity,ref[i]);near(b.rows[i].equity,v.equity);v.probabilities.forEach((x,r)=>near(b.rows[i].probabilities[r],x));});
}
const ten=Array.from({length:10},(_,i)=>Math.exp(i/2));
for(const p of [[100],[100,50],[100,100,100],ten.map((_,i)=>10-i)]){const a=ICM.exact(ten,p),b=ICM.deICM(ten,p);a.rows.forEach((v,i)=>near(b.rows[i].equity,v.equity));}
for(const n of [11,30,100,220]){
 const s=Array(n).fill(1),p=Array.from({length:Math.ceil(n*.15)},(_,i)=>1000/(i+1)),mean=p.reduce((a,b)=>a+b,0)/n;
 ICM.deICM(s,p).rows.forEach(v=>{near(v.equity,mean);v.probabilities.forEach(x=>near(x,1/n));});
}
for(const n of [12,50,100]){
 const s=Array.from({length:n},(_,i)=>(i+1)**1.5),total=s.reduce((a,b)=>a+b,0);
 ICM.deICM(s,[100]).rows.forEach((v,i)=>near(v.equity,100*s[i]/total));
 ICM.deICM(s,s.map((_,i)=>n-i)).rows.forEach((v,i)=>near(v.equity,n-s.reduce((a,x,j)=>a+(i===j?0:x/(s[i]+x)),0)));
 ICM.deICM(s,Array(n).fill(7)).rows.forEach(v=>near(v.equity,7));
}
for(const s of [[1e-9,...Array(49).fill(1)],[1,...Array(49).fill(1e-9)],Array.from({length:30},(_,i)=>10**(9*i/29))]){
 const total=s.reduce((a,b)=>a+b,0);
 ICM.deICM(s,[100,50]).rows.forEach((v,i)=>{let second=0;for(let j=0;j<s.length;j++)if(i!==j)second+=s[j]/total*s[i]/s.reduce((a,x,k)=>a+(k===j?0:x),0);near(v.equity,100*s[i]/total+50*second,1e-10);});
}
const a=ICM.calculate([1,2,3],[500,300,200]),b=ICM.calculate([1e6,2e6,3e6],[5000,3000,2000]);a.rows.forEach((v,i)=>near(b.rows[i].equity,v.equity*10));
assert.equal(ICM.calculate(Array(11).fill(1),[1]).method,'de-icm');assert.equal(ICM.calculate([1,2],[100,50,25]).remainingPool,150);
for(const n of [2,10,100,1000])for(const spread of ['equal','narrow','typical','wide']){const f=ICM.generateField(n,1.5,spread,12);near(f.stacks.reduce((a,b)=>a+b,0),n);assert.equal(f.stacks[0],1.5);assert.deepEqual(f,ICM.generateField(n,1.5,spread,12));}
for(const text of ['100\n200\n300','100,200,300','[100,200,300]','\uFEFF# list\n100\n200\n300'])assert.deepEqual(ICM.parseStacks(text).stacks,[100,200,300]);
assert.deepEqual(ICM.parseStacks('name,stack\nHans,100\nAlice,200').names,['Hans','Alice']);
assert.deepEqual(ICM.parseStacks('player\tchips\nHans\t100\nAlice\t200').stacks,[100,200]);
assert.deepEqual(ICM.parseStacks('[{"name":"Hans","stack":100},{"name":"Alice","stack":200}]').names,['Hans','Alice']);
assert.deepEqual(ICM.parseStacks('Stack,1000\nAlice,2000').stacks,[1000,2000]);
const model=ICM.modelPayouts(1000,100000);assert.equal(model.length,150);near(model.reduce((a,b)=>a+b,0),100000);
for(const x of ['','0\n10','-1\n10','NaN','Infinity','[]','[null]','name,stack\nHans,wrong'])assert.throws(()=>ICM.parseStacks(x));
for(const[s,p]of [[[0,1],[1]],[[1,-1],[1]],[[NaN,1],[1]],[[1e-10,1],[1]],[[1,2],[1,2]],[[1,2],[]]])assert.throws(()=>ICM.calculate(s,p));
assert.throws(()=>ICM.generateField(10,10));assert.throws(()=>ICM.generateField(10,-1));assert.throws(()=>ICM.exact(Array(11).fill(1),[1]));
console.log('Passed ICM: exact recursion/DP, DE-ICM, equal/linear/flat/extreme-ratio references, conservation, fields, text/CSV/JSON, validation.');
