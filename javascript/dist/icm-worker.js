importScripts('icm-engine.js?v=icm-2');
onmessage=({data})=>{try{postMessage({result:ICM.calculate(data.stacks,data.prizes,p=>postMessage({progress:p}))});}catch(e){postMessage({error:e.message});}};
