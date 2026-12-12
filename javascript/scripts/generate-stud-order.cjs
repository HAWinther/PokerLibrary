// Offline suit-aware Stud / Stud8 / no-qualifier Stud Hi-Lo equity orders.
const fs=require('node:fs'),P=require('../dist/engine.js'),R=require('../dist/stud-ranges.js');
const samples=3000,groups=new Map(),games=['stud','stud_hilo','stud_hilo_regular'];
for(let a=0;a<52;a++)for(let b=a+1;b<52;b++)for(let c=b+1;c<52;c++){const cards=[a,b,c],name=R.className(cards);if(groups.has(name))groups.get(name).count++;else groups.set(name,{name,hand:cards,count:1});}
function rng(seed){return()=>{seed=(seed+0x6D2B79F5)>>>0;let t=seed;t=Math.imul(t^(t>>>15),t|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296;};}
const values=Object.fromEntries(games.map(g=>[g,[]])),threshold=P.lowFive([6,5,4,3,2]);let index=0;
for(const group of groups.values()){
 const {hand}=group,deck=Array.from({length:52},(_,i)=>i).filter(i=>!hand.includes(i)),random=rng(98000+index),totals=[0,0,0];
 for(let t=0;t<samples;t++){
  const d=deck.slice();for(let k=0;k<11;k++){const j=k+Math.floor(random()*(d.length-k));[d[k],d[j]]=[d[j],d[k]];}
  const x=P.evaluate([...hand,...d.slice(0,4)],[],'stud_hilo_regular'),y=P.evaluate(d.slice(4,11),[],'stud_hilo_regular');
  const high=x.high>y.high?1:x.high===y.high?.5:0,low=x.low>y.low?1:x.low===y.low?.5:0;
  const xl=x.low>=threshold,yl=y.low>=threshold;
  totals[0]+=high;totals[1]+=!xl&&!yl?high:.5*high+.5*(xl&&yl?low:xl?1:0);totals[2]+=.5*high+.5*low;
 }
 games.forEach((g,i)=>values[g].push({name:group.name,count:group.count,equity:totals[i]/samples}));
 if(++index%100===0)console.log('Ranked',index,'/',groups.size);
}
const data={};for(const game of games){values[game].sort((a,b)=>b.equity-a.equity||a.name.localeCompare(b.name));data[game]={method:'Estimated third-street heads-up pot share vs random, 3,000 seeded deals per suit-isomorphic class; not PPT ordering or GTO',samples,total:22100,classes:values[game]};}
fs.writeFileSync('dist/stud-order.js','(function(r){const data='+JSON.stringify(data)+';r.StudOrder=data;if(typeof module!=="undefined")module.exports=data;})(typeof self!=="undefined"?self:globalThis);\n');console.log('Saved three orders for',groups.size,'classes each.');
