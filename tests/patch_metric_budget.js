// Host integer reference only; no ESP32-S3 SIMD timing measured.
function metrics(a,b) {
  if (a.length !== b.length || !a.length) throw Error("shape");
  let sad=0,ssd=0,aa=0,bb=0,ab=0;
  for(let i=0;i<a.length;i++){
    const x=a[i]-128,y=b[i]-128,d=a[i]-b[i];
    sad+=Math.abs(d);ssd+=d*d;aa+=x*x;bb+=y*y;ab+=x*y;
  }
  return {sad,ssd,viaDot:aa+bb-2*ab};
}
function check(ok,label){if(!ok)throw Error(label);}
function run(){
  let seed=123456789;
  function byte(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed>>>24;}
  let n=0;
  for(const len of [8,16,64,128,256]){
    for(let k=0;k<100;k++){
      const a=Array.from({length:len},byte),b=Array.from({length:len},byte);
      const m=metrics(a,b);
      check(m.ssd===m.viaDot,"dot identity");n++;
    }
  }
  const extreme=metrics(Array(64).fill(0),Array(64).fill(255));
  check(extreme.sad===16320 && extreme.ssd===4161600 && extreme.ssd===extreme.viaDot,"extreme");
  const m1=metrics([0,0],[0,5]),m2=metrics([0,0],[3,3]);
  check(m1.sad<m2.sad && m1.ssd>m2.ssd,"ranking difference");
  const budgets=[4,2,1].map(r=>{
    const candidates=16*(2*r+1)**2, comparisons=candidates*64;
    return {r,candidates,comparisons,perSecond:comparisons*30,idealDotGroups:comparisons/16};
  });
  check(budgets[0].comparisons===82944 && budgets[2].comparisons===9216,"budget");
  return {randomCases:n,extreme,m1,m2,budgets};
}
console.log(JSON.stringify(run(),null,2));
