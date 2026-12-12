/* Stud pattern ranges and game-specific stored percentage orders. Ordered dealt slots; future slots random. */
(function(root){
'use strict';
const Poker=root.Poker||(typeof require==='function'?require('./engine.js'):null),ranks='23456789TJQKA',suits='shdc';
const rank=c=>c%13;
let triples;
const games=['stud','stud_hilo','stud_hilo_regular'];
function order(game='stud'){const data=root.StudOrder||(typeof require==='function'?require('./stud-order.js'):null);if(!data||!data[game])throw Error('Stud percentage ordering is unavailable for '+game);return data[game];}
const suitPermutations=[];function permutations(a,left){if(!left.length){suitPermutations.push(a);return;}for(const s of left)permutations([...a,s],left.filter(x=>x!==s));}permutations([],[0,1,2,3]);
// Suit-isomorphic starting hands share strength, while flush structure is retained.
function className(cards){let best=null;for(const p of suitPermutations){const key=cards.map(c=>(c%13)*4+p[Math.floor(c/13)]).sort((a,b)=>a-b).map(x=>String(x).padStart(2,'0')).join('.');if(best===null||key<best)best=key;}return best;}
function fromPercent(percent,game='stud'){
 if(!Number.isFinite(percent)||percent<0||percent>100)throw Error('Stud percentage must be from 0 to 100.');
 const weights=Object.create(null);let remaining=22100*percent/100;
 for(const c of order(game).classes){if(remaining<=1e-10)break;const w=Math.min(1,remaining/c.count);weights[c.name]=w;remaining-=w*c.count;}
 return weights;
}
function percentageInfo(percent,game='stud'){const weights=fromPercent(percent,game);return{percent,weightedCombos:Object.entries(weights).reduce((sum,[name,w])=>sum+w*order(game).classes.find(c=>c.name===name).count,0)};}
function allTriples(){if(!triples){triples=[];for(let a=0;a<52;a++)for(let b=a+1;b<52;b++)for(let c=b+1;c<52;c++){const cards=[a,b,c];triples.push({cards,name:className(cards)});}}return triples;}
function parse(text,game='stud'){
 if(typeof text!=='string'||text.length>4000||!text.trim())throw Error('Enter a Stud range, for example (8-8-5).');
 const pct=text.trim().match(/^(\d+(?:\.\d+)?)%$/);if(pct){const percent=Number(pct[1]);fromPercent(percent,game);return{percent,text:text.trim()};}
 const clauses=text.split(',').map(part=>{
  const slots=[],groups=[];let group=null,i=0;
  while(i<part.length){const c=part[i];if(/\s|\|/.test(c)){i++;continue;}
   if(c==='('){if(group)throw Error('Nested parentheses are not supported.');group=[];groups.push(group);i++;continue;}
   if(c===')'){if(!group||!group.length)throw Error('Unmatched or empty parentheses.');group=null;i++;continue;}
   let allowed, suit=null;
   if(c==='*'||c==='?'){allowed=Array.from({length:13},(_,j)=>j);i++;}
   else{const r=ranks.indexOf(c.toUpperCase());if(r<0)throw Error('Unsupported Stud syntax near '+part.slice(i)+'. Use ranks, suits, *, +, -, parentheses or commas.');i++;allowed=[r];if(part[i]==='-'||part[i]==='+'){const low=part[i++]==='-';allowed=Array.from({length:13},(_,j)=>j).filter(j=>low?j<=r:j>=r);}}
   if(suits.includes(part[i]?.toLowerCase())&&part[i])suit=suits.indexOf(part[i++].toLowerCase());
   if(slots.length===7)throw Error('A Stud pattern has at most seven cards.');
   if(group)group.push(slots.length);slots.push(Array.from({length:52},(_,c)=>c).filter(c=>allowed.includes(rank(c))&&(suit===null||Math.floor(c/13)===suit)));
  }
  if(group)throw Error('Unclosed parentheses.');if(!slots.length)throw Error('Empty range alternative.');
  return{slots,groups};
 });
 return{clauses,text:text.trim()};
}
function matches(clause,hand){return clause.slots.every((d,i)=>d.includes(hand[i]))&&clause.groups.every(g=>new Set(g.map(i=>rank(hand[i]))).size===g.length);}
function prepare(input){
 const s=Poker.normalizeScenario(input);if(!games.includes(s.game))throw Error('Stud ranges require a Stud variant.');
 if(!Array.isArray(s.ranges)||s.ranges.length!==s.hands.length)throw Error('Specify one range or null per player.');
 const allKnown=s.hands.flat().filter(c=>c!==null),players=s.hands.map((h,p)=>{
  const known=h.filter(c=>c!==null),blocked=new Set([...s.dead,...allKnown.filter(c=>!known.includes(c))]);
  const parsed=s.ranges[p]==null?parse('*',s.game):parse(s.ranges[p],s.game);
  if(parsed.percent!==undefined){
   const weights=fromPercent(parsed.percent,s.game),firstKnown=h.slice(0,3).filter(c=>c!==null),laterKnown=h.slice(3).filter(c=>c!==null);
   let mass=0;const list=allTriples().filter(c=>weights[c.name]>0&&firstKnown.every(x=>c.cards.includes(x))&&!c.cards.some(x=>blocked.has(x)||laterKnown.includes(x))).map(c=>({...c,weight:weights[c.name],cumulative:mass+=weights[c.name]}));
   if(!list.length)throw Error('Player '+(p+1)+' has no unblocked three-card combinations in this percentage range.');
   const length=Math.max(3,...h.map((c,i)=>c===null?0:i+1)),tail=Array.from({length:length-3},(_,i)=>Array.from({length:52},(_,x)=>x).filter(x=>!blocked.has(x)&&(h[i+3]===null||h[i+3]===x)));
   return{percent:parsed.percent,list,mass,length,known:h.slice(0,3),tail};
  }
  let clauses=parsed.clauses;
  const length=Math.max(0,...clauses.flatMap(c=>c.slots.map((d,i)=>d.length<52||c.groups.some(g=>g.includes(i))?i+1:0)),...h.map((c,i)=>c===null?0:i+1));
  clauses=clauses.map(c=>{const slots=Array.from({length},(_,i)=>(c.slots[i]??Array.from({length:52},(_,j)=>j)).filter(x=>!blocked.has(x)&&(h[i]===null||h[i]===x)));return{slots,groups:c.groups,mass:slots.reduce((v,d)=>v*d.length,1)};}).filter(c=>c.mass>0);
  // Verify each alternative can supply distinct physical cards and group ranks.
  clauses=clauses.filter(c=>{let visits=0;const hand=[];function search(i){if(++visits>200000)throw Error('Stud range is too complex to validate.');if(i===length)return true;for(const x of c.slots[i])if(!hand.includes(x)&&!c.groups.some(g=>g.includes(i)&&g.some(j=>j<i&&rank(hand[j])===rank(x)))){hand[i]=x;if(search(i+1))return true;hand.pop();}return false;}return search(0);});
  if(!clauses.length)throw Error('Player '+(p+1)+' has no legal range assignments after known/dead cards.');
  return{clauses,length,mass:clauses.reduce((v,c)=>v+c.mass,0)};
 });return{s,players};
}
function calculate(input,progress=()=>{}){
 const{s,players}=prepare(input);if(s.method==='exact')throw Error('Stud ranges currently use Monte Carlo.');
 let seed=s.seed>>>0;const random=s.seed===undefined?Math.random:()=>{seed=(seed+0x6D2B79F5)>>>0;let t=seed;t=Math.imul(t^(t>>>15),t|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296;};
 const samples=s.samples??50000,stats=players.map(()=>({equity:0,square:0,win:0,tie:0,quarter:0,highEquity:0,lowEquity:0,highWin:0,highTie:0,lowWin:0,lowTie:0,lowQualify:0}));let total=0,attempts=0,lowAwarded=0;
 while(total<samples){if(++attempts>Math.min(10000000,Math.max(100000,samples*500)))throw Error('Stud ranges are impossible together or too restrictive to sample. Broaden them or reduce samples.');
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
  const outcome=Poker.showdown({game:s.game,hands,board:[],dead:[]});if(outcome.lowWinners.length)lowAwarded++;
  for(let i=0;i<hands.length;i++){const share=outcome.shares[i],t=stats[i];t.equity+=share;t.square+=share*share;t.highEquity+=outcome.highShares[i];t.lowEquity+=outcome.lowShares[i];if(share===1)t.win++;else if(share>0)t.tie++;if(share===.25)t.quarter++;if(outcome.highShares[i]>0)t[outcome.highWinners.length===1?'highWin':'highTie']++;if(outcome.lowShares[i]>0)t[outcome.lowWinners.length===1?'lowWin':'lowTie']++;if(outcome.scores[i].low!==null)t.lowQualify++;}
  total++;if(total%500===0)progress(total/samples);
 }
 progress(1);return{exact:false,total,rangeMode:true,attempts,lowAwarded:lowAwarded/total,stats:stats.map(t=>{const out={};for(const [key,value] of Object.entries(t))if(key!=='square')out[key]=value/total;out.scoop=out.win;out.error=1.96*Math.sqrt(Math.max(0,t.square/total-out.equity*out.equity)/total);return out;})};
}
const api={parse,matches,prepare,calculate,fromPercent,percentageInfo,className};root.StudRanges=api;if(typeof module!=='undefined')module.exports=api;
})(typeof self!=='undefined'?self:globalThis);
