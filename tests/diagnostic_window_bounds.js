// Host reference only. Counts assigned to half-open windows, never proportional interpolation.
function bounds(rows,start,end){
  if(!Number.isSafeInteger(start)||!Number.isSafeInteger(end)||start>=end)throw Error("bad target");
  let lo=0,hi=0,cursor=start;
  const a=rows.slice().sort((x,y)=>x.start-y.start);
  for(let i=0;i<a.length;i++){
    const r=a[i];
    if(![r.start,r.end,r.count].every(Number.isSafeInteger)||r.start>=r.end||r.count<0||(i&&a[i-1].end>r.start))throw Error("bad or duplicate row");
    if(r.end<=start||r.start>=end)continue;
    if(r.start>cursor)return {complete:false};
    cursor=Math.max(cursor,r.end);
    hi+=r.count;
    if(r.start>=start&&r.end<=end)lo+=r.count;
  }
  return cursor>=end?{complete:true,lo,hi}:{complete:false};
}
function tests(){
  let n=0;function check(ok){++n;if(!ok)throw Error("assert "+n);}
  const rows=Array.from({length:12},(_,i)=>({start:i*1000,end:(i+1)*1000,count:10}));
  for(let phase=0;phase<1000;phase++){
    const a=bounds(rows,phase,10000+phase);
    check(a.complete&&a.lo===(phase===0?100:90)&&a.hi===(phase===0?100:110));
    // Ten regularly spaced events in each source interval. True target count
    // is computed independently, including half-open boundary convention.
    let truth=0;
    for(let t=50;t<12000;t+=100)if(t>=phase&&t<10000+phase)++truth;
    check(a.lo<=truth&&truth<=a.hi);
  }
  check(!bounds(rows.filter((_,i)=>i!==5),250,10250).complete);
  check(!bounds(rows.slice(1),250,10250).complete);
  check(!bounds(rows.slice(0,10),250,10250).complete);
  check(bounds(rows.slice().reverse(),250,10250).lo===90);
  let threw=false;try{bounds([...rows,rows[0]],250,10250)}catch(e){threw=true}check(threw);
  check(bounds([{start:0,end:1000,count:0}],100,900).hi===0);
  return n;
}
console.log('diagnostic window bounds PASS',tests());
module.exports={bounds};
