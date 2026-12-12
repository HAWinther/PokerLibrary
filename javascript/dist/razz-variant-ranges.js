/* Classic Razz pattern subset. Ordered dealt slots; future slots random. */
(function(root){
'use strict';
const Poker=root.Poker||(typeof require==='function'?require('./engine.js'):null),ranks='A23456789TJQK',suits='shdc';
const rank=c=>c%13===12?0:c%13+1;
const triples=new Map();
const games=["razz27","ostfold_razz"];
const Canonical=root.StudRanges||(typeof require==='function'?require('./stud-ranges.js'):null);
const rankIndex=(c,game)=>game==='razz27'?c%13:rank(c);
function order(game='razz27'){const data=root.VariantRazzOrder||(typeof require==='function'?require('./razz-variant-order.js'):null);if(!data||!data[game])throw Error('Variant Razz percentage ordering is unavailable.');return data[game];}
function className(cards,game='razz27'){return game==='razz27'?Canonical.className(cards):cards.map(c=>rank(c)*2+(Math.floor(c/13)===3?1:0)).sort((a,b)=>a-b).map(x=>String(x).padStart(2,'0')).join('.');}
function fromPercent(percent,game='razz27'){
 if(!Number.isFinite(percent)||percent<0||percent>100)throw Error('Razz percentage must be from 0 to 100.');
 const weights=Object.create(null);let remaining=22100*percent/100;
 for(const c of order(game).classes){if(remaining<=1e-10)break;const w=Math.min(1,remaining/c.count);weights[c.name]=w;remaining-=w*c.count;}
 return weights;
}
function percentageInfo(percent,game='razz27'){const weights=fromPercent(percent,game);return{percent,weightedCombos:Object.entries(weights).reduce((sum,[name,w])=>sum+w*order(game).classes.find(c=>c.name===name).count,0)};}
function allTriples(game){if(!triples.has(game)){const list=[];for(let a=0;a<52;a++)for(let b=a+1;b<52;b++)for(let c=b+1;c<52;c++){const cards=[a,b,c];list.push({cards,name:className(cards,game)});}triples.set(game,list);}return triples.get(game);}
function parse(text,game='razz27'){
 const ranks=game==='razz27'?'23456789TJQKA':'A23456789TJQK';
 if(typeof text!=='string'||text.length>4000||!text.trim())throw Error('Enter a Razz range, for example (8-8-5).');
 const pct=text.trim().match(/^(\d+(?:\.\d+)?)%$/);if(pct){const percent=Number(pct[1]);fromPercent(percent,game);return{percent,text:text.trim()};}
 const clauses=text.split(',').map(part=>{
  const slots=[],groups=[];let group=null,i=0;
  while(i<part.length){const c=part[i];if(/\s|\|/.test(c)){i++;continue;}
   if(c==='('){if(group)throw Error('Nested parentheses are not supported.');group=[];groups.push(group);i++;continue;}
   if(c===')'){if(!group||!group.length)throw Error('Unmatched or empty parentheses.');group=null;i++;continue;}
   let allowed, suit=null;
   if(c==='*'||c==='?'){allowed=Array.from({length:13},(_,j)=>j);i++;}
   else{const r=ranks.indexOf(c.toUpperCase());if(r<0)throw Error('Unsupported Razz syntax near '+part.slice(i)+'. Use ranks, suits, *, +, -, parentheses or commas.');i++;allowed=[r];if(part[i]==='-'||part[i]==='+'){const low=part[i++]==='-';allowed=Array.from({length:13},(_,j)=>j).filter(j=>low?j<=r:j>=r);}}
   if(suits.includes(part[i]?.toLowerCase())&&part[i])suit=suits.indexOf(part[i++].toLowerCase());
   if(slots.length===7)throw Error('A Razz pattern has at most seven cards.');
   if(group)group.push(slots.length);slots.push(Array.from({length:52},(_,c)=>c).filter(c=>allowed.includes(rankIndex(c,game))&&(suit===null||Math.floor(c/13)===suit)));
  }
  if(group)throw Error('Unclosed parentheses.');if(!slots.length)throw Error('Empty range alternative.');
  return{slots,groups};
 });
 return{clauses,text:text.trim()};
}
function matches(clause,hand){return clause.slots.every((d,i)=>d.includes(hand[i]))&&clause.groups.every(g=>new Set(g.map(i=>rank(hand[i]))).size===g.length);}
function prepare(input){
 const s=Poker.normalizeScenario(input);if(!games.includes(s.game))throw Error('Variant Razz ranges require 2–7 Razz or Østfold Razz.');
 if(!Array.isArray(s.ranges)||s.ranges.length!==s.hands.length)throw Error('Specify one range or null per player.');
 const allKnown=s.hands.flat().filter(c=>c!==null),players=s.hands.map((h,p)=>{
  const known=h.filter(c=>c!==null),blocked=new Set([...s.dead,...allKnown.filter(c=>!known.includes(c))]);
  const parsed=s.ranges[p]==null?parse('*',s.game):parse(s.ranges[p],s.game);
  if(parsed.percent!==undefined){
   const weights=fromPercent(parsed.percent,s.game),firstKnown=h.slice(0,3).filter(c=>c!==null),laterKnown=h.slice(3).filter(c=>c!==null);
   let mass=0;const list=allTriples(s.game).filter(c=>weights[c.name]>0&&firstKnown.every(x=>c.cards.includes(x))&&!c.cards.some(x=>blocked.has(x)||laterKnown.includes(x))).map(c=>({...c,weight:weights[c.name],cumulative:mass+=weights[c.name]}));
   if(!list.length)throw Error('Player '+(p+1)+' has no unblocked three-card combinations in this percentage range.');
   const length=Math.max(3,...h.map((c,i)=>c===null?0:i+1)),tail=Array.from({length:length-3},(_,i)=>Array.from({length:52},(_,x)=>x).filter(x=>!blocked.has(x)&&(h[i+3]===null||h[i+3]===x)));
   return{percent:parsed.percent,list,mass,length,known:h.slice(0,3),tail};
  }
  let clauses=parsed.clauses;
  const length=Math.max(0,...clauses.flatMap(c=>c.slots.map((d,i)=>d.length<52||c.groups.some(g=>g.includes(i))?i+1:0)),...h.map((c,i)=>c===null?0:i+1));
  clauses=clauses.map(c=>{const slots=Array.from({length},(_,i)=>(c.slots[i]??Array.from({length:52},(_,j)=>j)).filter(x=>!blocked.has(x)&&(h[i]===null||h[i]===x)));return{slots,groups:c.groups,mass:slots.reduce((v,d)=>v*d.length,1)};}).filter(c=>c.mass>0);
  // Verify each alternative can supply distinct physical cards and group ranks.
  clauses=clauses.filter(c=>{let visits=0;const hand=[];function search(i){if(++visits>200000)throw Error('Razz range is too complex to validate.');if(i===length)return true;for(const x of c.slots[i])if(!hand.includes(x)&&!c.groups.some(g=>g.includes(i)&&g.some(j=>j<i&&rank(hand[j])===rank(x)))){hand[i]=x;if(search(i+1))return true;hand.pop();}return false;}return search(0);});
  if(!clauses.length)throw Error('Player '+(p+1)+' has no legal range assignments after known/dead cards.');
  return{clauses,length,mass:clauses.reduce((v,c)=>v+c.mass,0)};
 });return{s,players};
}
function calculate(input,progress=()=>{}){
 const{s,players}=prepare(input);if(s.method==='exact')throw Error('Razz ranges currently use Monte Carlo.');
 let seed=s.seed>>>0;const random=s.seed===undefined?Math.random:()=>{seed=(seed+0x6D2B79F5)>>>0;let t=seed;t=Math.imul(t^(t>>>15),t|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296;};
 const samples=s.samples??50000,stats=players.map(()=>({equity:0,square:0,win:0,tie:0,quarter:0}));let total=0,attempts=0;
 while(total<samples){if(++attempts>Math.min(10000000,Math.max(100000,samples*500)))throw Error('Razz ranges are impossible together or too restrictive to sample. Broaden them or reduce samples.');
  const hands=[],used=new Set(s.dead);let valid=true;
  for(const p of players){let hand;
   if(p.list){const x=random()*p.mass;let a=0,b=p.list.length-1;while(a<b){const mid=(a+b)>>1;if(x<p.list[mid].cumulative)b=mid;else a=mid+1;}
    const remaining=p.list[a].cards.filter(c=>!p.known.includes(c));
    for(let i=remaining.length-1;i>0;i--){const j=Math.floor(random()*(i+1));[remaining[i],remaining[j]]=[remaining[j],remaining[i]];}
    let i=0;hand=p.known.map(c=>c===null?remaining[i++]:c);hand.push(...p.tail.map(d=>d[Math.floor(random()*d.length)]));
   }else{let x=random()*p.mass,c=p.clauses.at(-1);for(const alt of p.clauses){x-=alt.mass;if(x<0){c=alt;break;}}
    hand=c.slots.map(d=>d[Math.floor(random()*d.length)]);
    if(!matches(c,hand)){valid=false;break;}
    const overlap=p.clauses.filter(alt=>matches(alt,hand)).length;if(random()*overlap>=1){valid=false;break;}
   }
   if(hand.some(card=>used.has(card))||new Set(hand).size!==hand.length){valid=false;break;}
   hand.forEach(card=>used.add(card));hands.push(hand);
  }
  if(!valid)continue;
  const deck=Array.from({length:52},(_,i)=>i).filter(c=>!used.has(c));let pos=0;
  for(const hand of hands)while(hand.length<7){const j=pos+Math.floor(random()*(deck.length-pos));[deck[pos],deck[j]]=[deck[j],deck[pos]];hand.push(deck[pos++]);}
  const scores=hands.map(h=>Poker.rank(h,[],s.game)),best=Math.max(...scores),winners=scores.map((v,i)=>v===best?i:-1).filter(i=>i>=0),share=1/winners.length;
  for(const i of winners){const t=stats[i];t.equity+=share;t.square+=share*share;t[winners.length===1?'win':'tie']++;if(share===.25)t.quarter++;}
  total++;if(total%500===0)progress(total/samples);
 }
 progress(1);return{exact:false,total,rangeMode:true,attempts,lowAwarded:1,stats:stats.map(t=>{const equity=t.equity/total,win=t.win/total,tie=t.tie/total;return{equity,win,tie,scoop:win,quarter:t.quarter/total,highEquity:0,lowEquity:equity,highWin:0,highTie:0,lowWin:win,lowTie:tie,lowQualify:1,error:1.96*Math.sqrt(Math.max(0,t.square/total-equity*equity)/total)};})};
}
const api={parse,matches,prepare,calculate,fromPercent,percentageInfo,className};root.VariantRazzRanges=api;if(typeof module!=='undefined')module.exports=api;
})(typeof self!=='undefined'?self:globalThis);
