/* Independent implementation of Inariba (GTO Wizard), arXiv:2610.06028v1,
 * DE-ICM Algorithm 1 and Appendix C, October 2026. Not product code.
 * Small fields also have an exact subset-DP reference implementation.
 */
(function(root){
  'use strict';
  const MAX_PLAYERS=4000, sum=a=>a.reduce((s,x)=>s+x,0);
  function validate(stacks,prizes){
    if(!Array.isArray(stacks)||!stacks.length||stacks.length>MAX_PLAYERS||Array.from(stacks).some(x=>!Number.isFinite(x)||x<=0))throw Error('Enter 1–4,000 positive, finite stacks.');
    if(!Array.isArray(prizes)||!prizes.length||Array.from(prizes).some(x=>!Number.isFinite(x)||x<0)||prizes[0]<=0)throw Error('Enter non-negative payouts, with a positive first prize.');
    for(let i=1;i<prizes.length;i++)if(prizes[i]>prizes[i-1])throw Error('List payouts in descending order, first place first.');
    if(Math.max(...stacks)/Math.min(...stacks)>1e9)throw Error('Supported stack ratio is at most 1,000,000,000:1.');
    if(!Number.isFinite(sum(stacks))||!Number.isFinite(sum(prizes)))throw Error('Stack or prize totals are too large.');
  }
  function setup(stacks,prizes){
    validate(stacks,prizes);const n=stacks.length,payouts=prizes.slice(0,n);
    while(payouts.length&&payouts.at(-1)===0)payouts.pop();
    return{n,m:payouts.length,payouts,totalChips:sum(stacks),remainingPool:sum(payouts)};
  }
  function finish(stacks,s,q,method,extra={}){
    const rows=stacks.map((stack,i)=>{
      let equity=0,cash=0;for(let r=0;r<s.m;r++){equity+=q[i][r]*s.payouts[r];cash+=q[i][r];}
      return{stack,equity,chipShare:stack/s.totalChips,prizeShare:equity/s.remainingPool,chipEV:stack/s.totalChips*s.remainingPool,win:stack/s.totalChips,cash,probabilities:Array.from(q[i])};
    });
    let columnError=0;for(let r=0;r<s.m;r++)columnError=Math.max(columnError,Math.abs(sum(rows.map(p=>p.probabilities[r]))-1));
    const poolError=Math.abs(sum(rows.map(p=>p.equity))-s.remainingPool)/s.remainingPool;
    if(!rows.every(p=>Number.isFinite(p.equity)&&p.equity>=0)||columnError>1e-7||poolError>1e-7)throw Error('Numerical checks failed. Check your stacks and payouts.');
    return{method,players:s.n,paidPlaces:s.m,remainingPool:s.remainingPool,totalChips:s.totalChips,rows,diagnostics:{maxColumnError:columnError,relativePoolError:poolError},...extra};
  }
  function exact(stacks,prizes,progress=()=>{}){
    const s=setup(stacks,prizes),{n,m}=s;if(n>10)throw Error('Exact subset enumeration supports up to ten players.');
    const max=Math.max(...stacks),weights=stacks.map(x=>x/max),size=1<<n;
    const totals=new Float64Array(size),counts=new Uint8Array(size),mass=new Float64Array(size),q=stacks.map(()=>new Float64Array(m));
    for(let mask=1;mask<size;mask++){const bit=mask&-mask,i=31-Math.clz32(bit),rest=mask^bit;totals[mask]=totals[rest]+weights[i];counts[mask]=counts[rest]+1;}
    mass[size-1]=1;
    // States are sets of players still unplaced. Sum remaining weights directly,
    // avoiding subtraction of a large placed stack from a nearly equal total.
    for(let mask=size-1;mask>0;mask--){
      const r=n-counts[mask];if(r>=m||mass[mask]===0)continue;
      for(let bits=mask;bits;bits&=bits-1){const bit=bits&-bits,i=31-Math.clz32(bit),p=mass[mask]*weights[i]/totals[mask];q[i][r]+=p;mass[mask^bit]+=p;}
    }
    progress(1);return finish(stacks,s,q,'exact-subset');
  }
  function deICM(stacks,prizes,progress=()=>{}){
    const s=setup(stacks,prizes),{n,m}=s;if(n===1)return exact(stacks,prizes,progress);
    const order=stacks.map((v,i)=>({v,i})).sort((a,b)=>a.v-b.v),max=order[n-1].v,rates=order.map(x=>(x.v/max)/20);
    const h=n<=50?1/8:n<=200?1/16:n<=1000?1/32:1/64,left=-3.75,right=27.5,nodes=Math.round((right-left)/h);
    const C=new Float64Array(n+1),q=new Float64Array(n),p=new Float64Array(n),matrix=stacks.map(()=>new Float64Array(m));
    for(let node=0;node<nodes;node++){
      const x=left+node*h,e=Math.exp(-x),t=Math.exp(x-e),w=h*t*(1+e);C.fill(0);C[0]=1;
      for(let j=0;j<n;j++){
        const a=-rates[j]*t;q[j]=Math.exp(a);p[j]=-Math.expm1(a);
        // Full Poisson-binomial generating polynomial, non-negative convolution.
        for(let r=j+1;r>0;r--)C[r]=C[r]*q[j]+C[r-1]*p[j];C[0]*=q[j];
      }
      for(let i=0;i<n;i++){
        const out=matrix[order[i].i],factor=w*rates[i];let carried=0;
        if(q[i]>=.5){
          const alpha=p[i]/q[i];
          for(let r=0;r<m;r++){carried=Math.min(C[r],Math.max(0,C[r]-alpha*carried));out[r]+=factor*carried;}
        }else if(q[i]>0){
          const alpha=q[i]/p[i];
          // Backward recurrence starts at degree n, even when m < n.
          for(let r=n;r>=1;r--){carried=Math.min(C[r-1],Math.max(0,alpha*(C[r]-carried)));if(r<=m)out[r-1]+=factor*carried;}
        }
      }
      if(node%16===0)progress((node+1)/nodes);
    }
    progress(1);return finish(stacks,s,matrix,'de-icm',{quadrature:{h,nodes,window:[left,right],headroom:20,stackRatioLimit:1e9},paper:'https://arxiv.org/abs/2610.06028'});
  }
  function calculate(stacks,prizes,progress=()=>{}){validate(stacks,prizes);return stacks.length<=10?exact(stacks,prizes,progress):deICM(stacks,prizes,progress);}
  function seeded(seed){let a=seed>>>0;return()=>{a=(a+0x6D2B79F5)>>>0;let t=a;t=Math.imul(t^(t>>>15),t|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296;};}
  function generateField(n,heroRatio,spread='typical',seed=42){
    if(!Number.isInteger(n)||n<2||n>MAX_PLAYERS)throw Error('Players remaining must be 2–4,000.');
    if(!Number.isFinite(heroRatio)||heroRatio<=0||heroRatio>=n)throw Error('Your stack / average must be positive and less than the player count.');
    if(!Number.isInteger(seed)||seed<0||seed>4294967295)throw Error('Seed must be a 32-bit unsigned integer.');
    const sigmas={equal:0,narrow:.35,typical:.85,wide:1.4};if(!Object.hasOwn(sigmas,spread))throw Error('Unknown stack distribution.');
    const rng=seeded(seed),sigma=sigmas[spread],weights=[];
    for(let i=1;i<n;i++)weights.push(Math.exp(sigma*Math.sqrt(-2*Math.log(Math.max(rng(),1e-16)))*Math.cos(2*Math.PI*rng())));
    const scale=(n-heroRatio)/sum(weights),stacks=[heroRatio,...weights.map(x=>x*scale)];stacks[n-1]+=n-sum(stacks);validate(stacks,[1]);
    return{stacks,heroIndex:0,heroRatio,average:1,totalChips:n,spread,seed};
  }
  function parseStacks(text){
    if(typeof text!=='string'||text.length>2e6)throw Error('Use a text file smaller than 2 MB.');
    text=text.replace(/^\uFEFF/,'').trim();if(!text)throw Error('Enter or import stacks.');let names=[],stacks=[];
    if(text.startsWith('[')){
      let values;try{values=JSON.parse(text);}catch{throw Error('Invalid JSON stack list.');}if(!Array.isArray(values))throw Error('JSON must be an array.');
      values.forEach((v,i)=>{const object=typeof v==='object'&&v!==null;names.push(object?String(v.name??('Player '+(i+1))):'Player '+(i+1));stacks.push(object?v.stack:v);});
    }else{
      let lines=text.split(/\r?\n/).map(x=>x.trim()).filter(x=>x&&!x.startsWith('#'));
      if(!lines.length)throw Error('Enter some stacks.');
      const header=lines[0].split(/[,;\t]/).map(x=>x.trim().toLowerCase());
      if((header.length===1&&['stack','chips'].includes(header[0]))||(header.length===2&&['player','name'].includes(header[0])&&['stack','chips'].includes(header[1])))lines=lines.slice(1);
      const named=lines.some(x=>/[A-Za-z]/.test(x.replace(/[eE][+-]?\d+/g,'')));
      if(named)for(const line of lines){
        const match=line.match(/^(.+?)[,;\t]\s*([+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?)$/);
        if(!match)throw Error('Named rows must be name,stack. Do not use thousands separators.');
        names.push(match[1].replace(/^"|"$/g,'').trim());stacks.push(Number(match[2]));
      }else{stacks=lines.join(' ').split(/[\s,;]+/).filter(Boolean).map(Number);names=stacks.map((_,i)=>'Player '+(i+1));}
    }
    validate(stacks,[1]);return{names,stacks};
  }
  function parsePayouts(text){const payouts=String(text).trim().split(/[\s,;]+/).filter(Boolean).map(Number);validate([1],payouts);return payouts;}
  function modelPayouts(entries,pool,fraction=.15,exponent=.8){
    if(!Number.isInteger(entries)||entries<2||entries>100000)throw Error('Original entrants must be 2–100,000.');
    if(!Number.isFinite(pool)||pool<=0)throw Error('Prize pool must be positive.');
    if(!Number.isFinite(fraction)||fraction<=0||fraction>1||!Number.isFinite(exponent)||exponent<0)throw Error('Invalid payout model parameters.');
    const weights=Array.from({length:Math.ceil(entries*fraction)},(_,i)=>(i+1)**(-exponent)),total=sum(weights);return weights.map(x=>x/total*pool);
  }
  const api={MAX_PLAYERS,validate,exact,deICM,calculate,generateField,parseStacks,parsePayouts,modelPayouts};root.ICM=api;if(typeof module!=='undefined')module.exports=api;
})(typeof self!=='undefined'?self:globalThis);
