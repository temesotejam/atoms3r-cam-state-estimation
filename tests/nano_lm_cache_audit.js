// Original host audit, source weights not redistributed.
// Node: node tests/nano_lm_cache_audit.js /path/to/pinned/weights.h
// Source pin: https://github.com/nejdetkadir/arduino-nano-lm/blob/c08b28528b37c316a566557b174710c54d5bdd6f/firmware/nano-lm/weights.h
function auditWeights(source) {
  const sizes={TOK:960,POS:256,G1:32,G2:32,GF:32,WQ:1024,WK:1024,WV:1024,WO:1024,W1:4096,W2:4096};
  const w={}, shifts={};
  const check=(ok,msg)=>{if(!ok)throw Error(msg)};
  for(const [k,n] of Object.entries(sizes)){
    const m=source.match(new RegExp("static const int8_t "+k+"\\[[^=]+?=\\s*([^;]+);"));
    check(m, "missing "+k);
    w[k]=m[1].match(/-?\d+/g).map(Number);
    check(w[k].length===n && w[k].every(x=>x>=-128&&x<=127),"bad tensor "+k);
    shifts[k]=Number(source.match(new RegExp("#define S_"+k+" (\\d+)"))[1]);
  }
  const ks=Number(source.match(/#define KS (\d+)/)[1]),vs=Number(source.match(/#define VS (\d+)/)[1]);
  const shr=(v,s)=>Math.floor(v/2**s),clip=(v,a,b)=>Math.max(a,Math.min(b,v));
  const int32=(v)=>{check(v>=-2147483648&&v<=2147483647,"int32 overflow");return v};
  function project(token,pos){
    const x=Array.from({length:32},(_,i)=>shr(w.TOK[token*32+i]*256,shifts.TOK)+shr(w.POS[pos*32+i]*256,shifts.POS));
    const r=Math.max(1,Math.floor(Math.sqrt(Math.floor(x.reduce((a,v)=>a+shr(v,2)**2,0)/32))));
    const inv=Math.floor(4194304/r);
    const norm=x.map((v,i)=>clip(shr(clip(shr(int32(v*inv),16),-32768,32767)*w.G1[i],shifts.G1),-32768,32767));
    function proj(key,shift){
      return Array.from({length:32},(_,row)=>clip(shr(clip(shr(int32(norm.reduce((a,v,i)=>a+v*w[key][row*32+i],0)),shifts[key]),-32768,32767),shift),-128,127));
    }
    return [...proj("WK",ks),...proj("WV",vs)];
  }
  // Exhaustive token/position pairs; only the K/V path, not full inference.
  const tab=Array.from({length:30},(_,t)=>Array.from({length:8},(_,p)=>project(t,p)));
  let differentPairs=0, differentComponents=0,totalComponents=0;
  for(let t=0;t<30;t++)for(let p=1;p<8;p++){
    const a=tab[t][p],b=tab[t][p-1];
    const d=a.filter((x,i)=>x!==b[i]).length;
    differentPairs+=Number(d>0);differentComponents+=d;totalComponents+=a.length;
  }
  // Compare naive cache shift with freshly calculated values for the exact same tokens.
  // Every token and every retained position transition is covered above.
  const params=Object.values(sizes).reduce((a,b)=>a+b,0);
  check(params===13600,"parameter count");
  const macs=8*2*32*32+2*32*32+2*32*128+2*8*32+30*32;
  check(macs===28096,"MAC count");
  return {params,macs,differentPairs,pairs:30*7,differentComponents,totalComponents,lookupBytes:30*8*32*2};
}
if (typeof require !== "undefined" && require.main === module) {
  const fs = require("node:fs");
  console.log(JSON.stringify(auditWeights(fs.readFileSync(process.argv[2], "utf8")), null, 2));
}
