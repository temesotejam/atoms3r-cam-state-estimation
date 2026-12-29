// Integer-us synthetic blackout model. Run: node tests/pose_use_camera_blackout_model.js
// Not an RTOS simulator: no lock, DMA, timer callback jitter or sensor data.
'use strict';
const assert = require('node:assert/strict');
const begin=100000, end=1100000, horizon=1200000;
function unblock(t, p, b, phi) {
  if (!b) return t;
  const r=((t-phi)%p+p)%p;
  return r<b ? t+b-r : t;
}
function runCpu(t, cost, p, b, phi) {
  while(cost) {
    t=unblock(t,p,b,phi);
    if (!b) return t+cost;
    const r=((t-phi)%p+p)%p;
    const free=p-r;
    if(cost<=free) return t+cost;
    t+=free;cost-=free;
  }
  return t;
}
function jobs(period, phase, cost, load, phi) {
  const out=[]; let k=0,t=phase;
  while(phase+k*period<horizon) {
    const start=unblock(Math.max(t,phase+k*period),load.p,load.b,phi);
    k=Math.max(k,Math.floor((start-phase)/period));
    const release=phase+k*period;
    if(release>=horizon)break;
    t=runCpu(start,cost,load.p,load.b,phi);
    out.push({release,start,finish:t});++k;
  }
  return out;
}
const zero={p:100000,b:0};
function trial(prodPhase, camPhase, core, load) {
  const prod=jobs(2500,prodPhase,40,core===0?load:zero,camPhase);
  const cons=jobs(1000,0,100,core===1?load:zero,camPhase);
  let j=0,accepted=0,late=0,replaced=0,unavailable=0,claimed=0,maxResponse=0;
  let prodClaim=0,prodLate=0;
  for(const p of prod) if(p.release>=begin&&p.release<end) {
    ++prodClaim;if(p.finish>p.release+2500)++prodLate;
  }
  for(const c of cons) {
    if(c.release<begin||c.release>=end)continue;
    ++claimed;
    maxResponse=Math.max(maxResponse,c.finish-c.release);
    // Publish wins at identical timestamp, including at commit.
    while(j<prod.length&&prod[j].finish<=c.start)++j;
    const available=j>0;
    const replacedNow=j<prod.length&&prod[j].finish<=c.finish;
    if(!available)++unavailable;
    else if(replacedNow)++replaced;
    else if(c.finish>c.release+1000)++late;
    else ++accepted;
  }
  const skip=1000-claimed,prodSkip=400-prodClaim;
  assert.equal(accepted+late+replaced+unavailable+skip,1000);
  assert(accepted>=0&&skip>=0&&prodSkip>=0);
  return {accepted,late,replaced,unavailable,skip,prodSkip,prodLate,maxResponse};
}
function main(){
  assert.equal(unblock(0,100,20,0),20);
  assert.equal(runCpu(90,20,100,20,0),130);
  assert.equal(runCpu(80,20,100,20,0),100);
  const scenarios=[
    ['baseline',-1,zero],
    ['core0-burst',0,{p:100000,b:2000}],
    ['core1-burst',1,{p:100000,b:2000}],
    ['core0-spread',0,{p:1000,b:20}],
    ['core1-spread',1,{p:1000,b:20}],
  ];
  const rows=[];
  for(const [name,core,load] of scenarios){
    let sum={},min=1000,max=0,n=0;
    for(let pp=0;pp<2500;pp+=250)for(let cp=0;cp<5000;cp+=250){
      const r=trial(pp,cp,core,load);++n;
      for(const [k,v] of Object.entries(r))sum[k]=(sum[k]||0)+v;
      min=Math.min(min,r.accepted);max=Math.max(max,r.accepted);
    }
    rows.push({name,n,...sum,minAccepted:min,maxAccepted:max});
  }
  assert.equal(rows[0].skip,0);assert.equal(rows[0].late,0);
  assert(rows[2].skip>0);assert.equal(rows[4].skip,0);
  assert.equal(rows[0].unavailable,0);
  console.log(JSON.stringify(rows,null,2));
}
main();
