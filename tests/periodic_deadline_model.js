// Synthetic latest-only periodic-worker reference. Run: node tests/periodic_deadline_model.js
// No hardware or measured timing; costs are assumed CPU-active times, no preemption.
function simulate(costs, period=1000) {
  let i=0,t=0,skipped=0,late=0,active=0,maxResponse=0,completed=0;
  while(i<costs.length){
    t=Math.max(t,i*period);
    const newest=Math.min(costs.length-1,Math.floor(t/period));
    skipped+=newest-i; i=newest;
    const cost=costs[i]; t+=cost; active+=cost;
    const response=t-i*period;
    maxResponse=Math.max(maxResponse,response);
    if(response>period)late++;
    completed++;i++;
  }
  const horizon=costs.length*period;
  return {slots:costs.length,completed,skipped,late,misses:skipped+late,activeUs:active,maxResponseUs:maxResponse,observationUs:Math.max(horizon,t),dualCoreBusyPct:100*active/(2*Math.max(horizon,t))};
}
function check(){
  const normal=Array(1000).fill(100);
  const a=simulate(normal);
  normal[500]=3500;
  const b=simulate(normal);
  const c=simulate([1000,1000],1000);
  const d=simulate([5000,100,100],1000);
  if(a.misses!==0||a.dualCoreBusyPct!==5||b.completed!==998||b.skipped!==2||b.late!==1||b.activeUs!==103200||b.maxResponseUs!==3500||c.misses!==0||d.skipped!==1||d.late!==2)throw Error("test failed");
  return {normal:a,oneStall:b,exactDeadline:c,overWindow:d};
}
console.log(JSON.stringify(check(), null, 2));
