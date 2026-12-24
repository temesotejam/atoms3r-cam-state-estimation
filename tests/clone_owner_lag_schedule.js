// 093: synthetic fixed-lag scheduling, NOT hardware or estimator accuracy.
function model(){
 const delays=[1000,5000,12000,24000], works=[2000,8000,20000,40000], lags=[0,5000,10000,20000,30000], periods=[100000,33333];
 function check(x){if(!x)throw Error("assertion failed");}
 function run(period,phase,delay,work,lag,wallGuard){
   let busyUntil=-1, ref=-1, n={frames:0,lateNotice:0,noBracket:0,busy:0,deadline:0,seed:0,pair:0,stalePair:0,staleSeed:0};
   for(let i=0;i<120;i++){
     const t=1000000+phase+i*period, begin=t+lag;
     // Optimistic 200 Hz gyro, 0.5ms transport. At the watermark the
     // exact exposure must be bracketed by real samples, never extrapolated.
     const bracket=Math.ceil(t/5000)*5000+500;
     n.frames++;
     if(t+delay>begin){n.lateNotice++;continue;}
     if(bracket>begin){n.noBracket++;continue;}
     if(busyUntil>begin){n.busy++;continue;}
     const done=begin+work; busyUntil=done;
     // The owner state is lagged: logical age=work, wall age=lag+work.
     const stale=done-t>50000;
     if((wallGuard?done-t:work)>50000){n.deadline++;ref=-1;continue;}
     if(ref<0||t-ref>140000){n.seed++;if(stale)n.staleSeed++;}
     else {n.pair++;if(stale)n.stalePair++;}
     ref=t;
   }
   check(n.frames===n.lateNotice+n.noBracket+n.busy+n.deadline+n.seed+n.pair);
   if(wallGuard)check(n.stalePair===0&&n.staleSeed===0);
   return n;
 }
 let rows=[];
 for(const period of periods)for(const lag of lags){
   let a={},b={},cases=0;
   for(let phase=0;phase<5000;phase+=500)for(const delay of delays)for(const work of works){
     const x=run(period,phase,delay,work,lag,true),y=run(period,phase,delay,work,lag,false);
     for(const k of Object.keys(x)){a[k]=(a[k]||0)+x[k];b[k]=(b[k]||0)+y[k];}
     check(x.lateNotice===y.lateNotice&&x.noBracket===y.noBracket&&x.busy===y.busy);
     cases++;
   }
   rows.push({period,lag,cases,...a,logicalStalePair:b.stalePair,logicalStaleSeed:b.staleSeed});
 }
 check(rows[0].lateNotice===rows[0].frames);
 check(rows.some(r=>r.logicalStalePair>0));
 return rows;
}
console.log(JSON.stringify(model(),null,2));
