'use strict';
// Finite interleaving model, not a thread/RTOS test. Run: node tests/boot_gap_cancel_fence.js
function* perms(a,p=[]){if(!a.length){yield p;return;}for(let i=0;i<a.length;i++)yield* perms(a.slice(0,i).concat(a.slice(i+1)),p.concat(a[i]));}
function run(){
 let cases=0,checks=0; const bad=[0,0,0],good=[0,0,0],miss=[0,0,0]; let tail=0,tailBad=[0,0,0];
 const check=(x)=>{checks++;if(!x)throw Error('assertion '+checks);};
 // P: candidate precheck; C: atomic publication; D: drain controls;
 // G: gap detection; X: cancel request; R: reset. All target original epoch
 // except reset. Candidate already prepared with epoch=1,key=7,generation=0.
 for(const a of perms(['P','C','D','G','X','R'])){
  if(a.indexOf('P')>a.indexOf('C'))continue;
  for(const cap of [1,2,4])for(let fill=0;fill<=cap;fill++)
  for(const gapEpoch of [0,1])for(const cancelKey of [6,7])
  for(const reset of [false,true]) {
   cases++;
   const wanted=!(reset&&a.indexOf('R')<a.indexOf('C'))&&
    !(gapEpoch===1&&a.indexOf('G')<a.indexOf('C'))&&
    !(cancelKey===7&&a.indexOf('X')<a.indexOf('C'));
   const isTail=fill===cap&&a.indexOf('G')<a.indexOf('C')&&a.indexOf('G')<a.indexOf('D')&&gapEpoch===1&&!reset&&cancelKey===6;
   if(isTail)tail++;
   for(let m=0;m<3;m++){
    let epoch=1,gen=0,cancel=false,q=Array(fill).fill('data'),seenGap=false,seenCancel=false,pre=false,ok=false;
    for(const e of a){
     if(e==='R'&&reset){epoch=2;gen=0;cancel=false;q=[];seenGap=false;seenCancel=false;}
     if(e==='G'&&gapEpoch===epoch){if(m===0){if(q.length<cap)q.push('gap');}else gen++;}
     if(e==='X'&&cancelKey===7&&epoch===1){if(m===0){if(q.length<cap)q.push('cancel');}else cancel=true;}
     if(e==='D'){seenGap=q.includes('gap');seenCancel=q.includes('cancel');q=[];}
     if(e==='P')pre=epoch===1&&(m===0?!seenGap&&!seenCancel:gen===0&&!cancel);
     if(e==='C')ok=epoch===1&&(m===0?pre&&!seenGap&&!seenCancel:m===1?pre:pre&&gen===0&&!cancel);
    }
    if(ok&&!wanted){bad[m]++;if(isTail)tailBad[m]++;}
    if(ok&&wanted)good[m]++;
    if(!ok&&wanted)miss[m]++;
    if(m===2)check(ok===wanted);
   }
  }
 }
 // ACK race: a consumer reads generation g, producer can add 0..3 new gaps
 // before ACK. A blind clear loses later gaps; compare-and-ack cannot.
 let ackCases=0,blindLost=0,guardLost=0;
 for(let g=1;g<=8;g++)for(let newer=0;newer<=3;newer++){
  ackCases++;const current=g+newer;
  const blindPending=false,guardPending=current!==g;
  if(newer&&!blindPending)blindLost++;
  if(newer&&!guardPending)guardLost++;
  check(guardPending===(newer>0));
 }
 return {cases,checks,bad,good,miss,tail,tailBad,ackCases,blindLost,guardLost};
}
console.log(JSON.stringify(run()));
