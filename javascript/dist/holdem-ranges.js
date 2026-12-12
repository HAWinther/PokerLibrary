/* Hold'em weighted ranges. Physical combos, joint card-removal conditioning. */
(function(root){
'use strict';
const Poker=root.Poker||(typeof require==='function'?require('./engine.js'):null);
const RANKS='23456789TJQKA',SUITS='shdc',DESC='AKQJT98765432';
const COMBOS=[],BY_CLASS=Object.create(null),BY_PAIR=new Map(),CLASSES=[];
const cardText=c=>RANKS[c%13]+SUITS[Math.floor(c/13)];
function label(a,b){const hi=Math.max(a%13,b%13),lo=Math.min(a%13,b%13);return RANKS[hi]+RANKS[lo]+(hi===lo?'':Math.floor(a/13)===Math.floor(b/13)?'s':'o');}
for(let a=0;a<52;a++)for(let b=a+1;b<52;b++){
 const id=COMBOS.length,name=label(a,b),lo=(a<32?1<<a:0)|(b<32?1<<b:0),hi=(a>=32?1<<(a-32):0)|(b>=32?1<<(b-32):0);
 COMBOS.push({id,a,b,lo,hi,label:name,text:cardText(a)+cardText(b)});(BY_CLASS[name]??=[]).push(id);BY_PAIR.set(a+','+b,id);
}
for(let row=0;row<13;row++)for(let col=0;col<13;col++)CLASSES.push(row===col?DESC[row]+DESC[col]:row<col?DESC[row]+DESC[col]+'s':DESC[col]+DESC[row]+'o');
function empty(){return new Float64Array(1326);}
function check(range){if(!range||range.length!==1326||Array.from(range).some(w=>!Number.isFinite(w)||w<0||w>1))throw Error('Range must contain 1,326 combo weights from 0 to 1.');}
function handClass(s){const m=s.match(/^([2-9TJQKA])([2-9TJQKA])([so])?$/i);if(!m)throw Error('Invalid hand class: '+s);let a=RANKS.indexOf(m[1].toUpperCase()),b=RANKS.indexOf(m[2].toUpperCase());if(a<b)[a,b]=[b,a];const suffix=m[3]?.toLowerCase()??'';if(a===b&&suffix)throw Error('Pairs do not take s/o: '+s);return{a,b,suffix};}
function labels(h){return h.a===h.b?[RANKS[h.a]+RANKS[h.b]]:h.suffix?[RANKS[h.a]+RANKS[h.b]+h.suffix]:[RANKS[h.a]+RANKS[h.b]+'s',RANKS[h.a]+RANKS[h.b]+'o'];}
function expand(spec){
 if(['*','random','any'].includes(spec.toLowerCase()))return COMBOS.map(c=>c.id);
 const specific=spec.match(/^([2-9TJQKA])([shdc])([2-9TJQKA])([shdc])$/i);
 if(specific){let a=SUITS.indexOf(specific[2].toLowerCase())*13+RANKS.indexOf(specific[1].toUpperCase()),b=SUITS.indexOf(specific[4].toLowerCase())*13+RANKS.indexOf(specific[3].toUpperCase());if(a===b)throw Error('A combo cannot repeat a card: '+spec);if(a>b)[a,b]=[b,a];return[BY_PAIR.get(a+','+b)];}
 let classes=[];
 if(spec.endsWith('+')){
  const h=handClass(spec.slice(0,-1));
  if(h.a===h.b)for(let r=h.a;r<13;r++)classes.push(...labels({a:r,b:r,suffix:''}));
  else for(let r=h.b;r<h.a;r++)classes.push(...labels({...h,b:r}));
 }else if(spec.includes('-')){
  const parts=spec.split('-');if(parts.length!==2)throw Error('Invalid interval: '+spec);
  const a=handClass(parts[0]),b=handClass(parts[1]);if(a.suffix!==b.suffix)throw Error('Interval endpoints must use the same s/o suffix.');
  if(a.a===a.b&&b.a===b.b)for(let r=Math.min(a.a,b.a);r<=Math.max(a.a,b.a);r++)classes.push(...labels({a:r,b:r,suffix:''}));
  else if(a.a!==a.b&&b.a!==b.b&&a.a===b.a)for(let r=Math.min(a.b,b.b);r<=Math.max(a.b,b.b);r++)classes.push(...labels({...a,b:r}));
  else if(a.a!==a.b&&b.a!==b.b&&a.a-a.b===b.a-b.b)for(let r=Math.min(a.a,b.a);r<=Math.max(a.a,b.a);r++)classes.push(...labels({...a,a:r,b:r-(a.a-a.b)}));
  else throw Error('Use pair, fixed-high-card, or diagonal intervals: '+spec);
 }else classes=labels(handClass(spec));
 return classes.flatMap(c=>BY_CLASS[c]);
}
function fromPercent(percent){
 if(!Number.isFinite(percent)||percent<0||percent>100)throw Error('Range percentage must be from 0 to 100.');
 let ranking=root.HoldemOrder;if(!ranking&&typeof require==='function')ranking=require('./holdem-order.js');if(!ranking)throw Error('Percentage ordering is unavailable.');
 const out=empty();let remaining=1326*percent/100;
 for(const name of ranking.classes){if(remaining<=1e-12)break;const ids=BY_CLASS[name],w=Math.min(1,remaining/ids.length);for(const id of ids)out[id]=w;remaining-=w*ids.length;}
 return out;
}
function parse(text){
 if(typeof text!=='string'||text.length>100000)throw Error('Range notation must be text under 100 KB.');text=text.trim();
 if(/^\d+(?:\.\d+)?%$/.test(text))return fromPercent(Number(text.slice(0,-1)));
 const out=empty();if(!text)return out;
 for(const token of text.split(/[,;\s]+/).filter(Boolean)){
  const m=token.match(/^([^:@]+)(?:([:@])([^:@]+))?$/);if(!m)throw Error('Invalid range token: '+token);
  let weight=1;if(m[2]){const raw=m[3];weight=Number(raw.replace(/%$/,''));if(m[2]==='@'||raw.endsWith('%'))weight/=100;if(!Number.isFinite(weight)||weight<0||weight>1)throw Error('Use :weights in [0,1], or @percent in [0,100].');}
  for(const id of expand(m[1]))out[id]=Math.max(out[id],weight); // Union, never double-count overlaps.
 }
 return out;
}
function serialize(range){check(range);const tokens=[];const weighted=(name,w)=>name+(w===1?'':':'+String(w));for(const name of CLASSES){const ids=BY_CLASS[name],first=range[ids[0]];if(ids.every(id=>range[id]===first)){if(first>0)tokens.push(weighted(name,first));}else for(const id of ids)if(range[id]>0)tokens.push(weighted(COMBOS[id].text,range[id]));}return tokens.join(', ');}
function percentage(range){check(range);return Array.from(range).reduce((a,b)=>a+b,0)/1326*100;}
function setClass(range,name,weight){check(range);if(!Object.hasOwn(BY_CLASS,name)||!Number.isFinite(weight)||weight<0||weight>1)throw Error('Invalid hand class or weight.');for(const id of BY_CLASS[name])range[id]=weight;return range;}
function classWeight(range,name){const ids=BY_CLASS[name];return ids.reduce((a,id)=>a+range[id],0)/ids.length;}
function seeded(seed){let a=seed>>>0;return()=>{a=(a+0x6D2B79F5)>>>0;let t=a;t=Math.imul(t^(t>>>15),t|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296;};}
function prepare(s){
 s=Poker.normalizeScenario(s);if(s.game!=='holdem')throw Error('Hand ranges are supported for Hold’em only.');
 if(!Array.isArray(s.ranges)||s.ranges.length!==s.hands.length)throw Error('Specify one range or null per player.');
 const fixed=[...s.board,...s.dead].filter(c=>c!==null),globalKnown=[...fixed,...s.hands.flat().filter(c=>c!==null)];
 const options=s.hands.map((h,p)=>{
  const own=h.filter(c=>c!==null),blocked=new Set(globalKnown.filter(c=>!own.includes(c)));
  const entry=s.ranges[p];let range=null;if(entry!==null&&entry!==undefined){range=typeof entry==='string'?parse(entry):Float64Array.from(entry);check(range);}
  const list=COMBOS.filter(c=>(!range||range[c.id]>0)&&own.every(x=>x===c.a||x===c.b)&&!blocked.has(c.a)&&!blocked.has(c.b)).map(c=>({...c,weight:range?range[c.id]:1}));
  if(!list.length)throw Error('Player '+(p+1)+' has no unblocked hand combinations.');
  let cumulative=0;for(const c of list)c.cumulative=cumulative+=c.weight;
  return{list,total:cumulative};
 });
 let visits=0;
 function possible(left,lo,hi){if(!left.length)return true;if(++visits>1000000)throw Error('Could not find a valid joint deal within the search limit. Broaden overlapping ranges.');const p=left[0];for(const c of options[p].list)if(!(lo&c.lo)&&!(hi&c.hi)&&possible(left.slice(1),lo|c.lo,hi|c.hi))return true;return false;}
 const order=options.map((o,i)=>i).sort((a,b)=>options[a].list.length-options[b].list.length);
 if(!possible(order,0,0))throw Error('These ranges cannot be dealt together without reusing a card.');
 return{s,options,order};
}
function choose(n,k){let v=1;for(let i=1;i<=k;i++)v=v*(n-i+1)/i;return Math.round(v);}
function eachCombination(deck,k,fn){const chosen=[];function go(start){if(chosen.length===k){fn(chosen);return;}for(let i=start;i<=deck.length-(k-chosen.length);i++){chosen.push(deck[i]);go(i+1);chosen.pop();}}go(0);}
function calculate(input,progress=()=>{}){
 const{s,options,order}=prepare(input),random=s.seed===undefined?Math.random:seeded(s.seed),n=s.hands.length;
 const missing=s.board.filter(c=>c===null).length,boardCount=choose(52-2*n-s.board.filter(c=>c!==null).length-s.dead.length,missing);
 let bound=boardCount;for(const o of options)bound*=o.list.length;
 const exact=s.method!=='montecarlo'&&bound<=Poker.EXACT_LIMIT;
 if(s.method==='exact'&&!exact)throw Error('Range enumeration exceeds '+Poker.EXACT_LIMIT+' possible deals. Use auto or montecarlo.');
 const stats=options.map(()=>({win:0,tie:0,equity:0,square:0,quarter:0})),hands=options.map(()=>[0,0]);
 let total=0,mass=0,attempts=0;
 function record(board,weight){
  const scores=hands.map(h=>Poker.rank(h,board,'holdem')),best=Math.max(...scores),winners=scores.map((v,i)=>v===best?i:-1).filter(i=>i>=0),share=1/winners.length;
  for(const i of winners){const out=stats[i];out.equity+=weight*share;out.square+=weight*share*share;out[winners.length===1?'win':'tie']+=weight;if(share===.25)out.quarter+=weight;}
  total++;mass+=weight;if(total%500===0)progress(exact?Math.min(.99,total/bound):total/(s.samples??50000));
 }
 function boardForHands(){const used=new Set([...hands.flat(),...s.board.filter(c=>c!==null),...s.dead]);return Array.from({length:52},(_,i)=>i).filter(c=>!used.has(c));}
 if(exact){
  function enumerate(index,lo,hi,weight){if(index===n){const deck=boardForHands();eachCombination(deck,missing,cards=>{let i=0;record(s.board.map(c=>c===null?cards[i++]:c),weight);});return;}
   const p=order[index];for(const c of options[p].list)if(!(lo&c.lo)&&!(hi&c.hi)){hands[p]=[c.a,c.b];enumerate(index+1,lo|c.lo,hi|c.hi,weight*c.weight);}
  }enumerate(0,0,0,1);
 }else{
  const samples=s.samples??50000,maxAttempts=Math.min(10000000,Math.max(100000,samples*500));
  while(total<samples){
   if(++attempts>maxAttempts)throw Error('Ranges overlap too heavily for efficient sampling. Reduce samples or broaden the ranges.');
   let lo=0,hi=0,valid=true;
   // Draw each player's combo independently, then reject the WHOLE lineup
   // on any collision. Re-filtering later players would bias earlier ranges.
   for(const p of order){const o=options[p],x=random()*o.total;let a=0,b=o.list.length-1;while(a<b){const mid=(a+b)>>1;if(x<o.list[mid].cumulative)b=mid;else a=mid+1;}const c=o.list[a];if((lo&c.lo)||(hi&c.hi)){valid=false;break;}lo|=c.lo;hi|=c.hi;hands[p]=[c.a,c.b];}
   if(!valid)continue;
   const deck=boardForHands();let pos=0;
   const board=s.board.map(c=>{if(c!==null)return c;const j=pos+Math.floor(random()*(deck.length-pos));[deck[pos],deck[j]]=[deck[j],deck[pos]];return deck[pos++];});record(board,1);
  }
 }
 if(!(mass>0))throw Error('The ranges have zero compatible probability mass.');progress(1);
 return{exact,total,weightedMass:mass,rangeMode:true,attempts,availableCombos:options.map(o=>o.list.length),lowAwarded:0,stats:stats.map(p=>{const equity=p.equity/mass,win=p.win/mass,tie=p.tie/mass;return{equity,win,tie,scoop:win,quarter:p.quarter/mass,highEquity:equity,lowEquity:0,highWin:win,highTie:tie,lowWin:0,lowTie:0,lowQualify:0,error:exact?0:1.96*Math.sqrt(Math.max(0,p.square/mass-equity*equity)/total)};})};
}
const api={COMBOS,CLASSES,BY_CLASS,empty,parse,serialize,fromPercent,percentage,setClass,classWeight,prepare,calculate};root.PokerRanges=api;if(typeof module!=='undefined')module.exports=api;
})(typeof self!=='undefined'?self:globalThis);
