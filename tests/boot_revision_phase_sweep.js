// Deterministic phase sweep. All times in us; synthetic scheduling only.
function sweep() {
  const rows=[];
  let checks=0, cases=0;
  const step=50, pa=2500;
  for(const pg of [5000,2500,1000]) for(const d of [100,250,500,750,1000,1500,2500,5000]) {
    let n=0, optimistic=0, serialQ1=0, serialQ2=0, serialQ4=0, maxQueue=0, maxAge=0, serial250=0;
    for(let g=step;g<=pg;g+=step) for(let a=step;a<=pa;a+=step) {
      let q=0, first=d;
      for(let t=g;t<=d;t+=pg){q++;first=Math.min(first,t);}
      for(let t=a;t<=d;t+=pa){q++;first=Math.min(first,t);}
      const expected=Math.max(0,Math.floor((d-g)/pg)+1)+Math.max(0,Math.floor((d-a)/pa)+1);
      if(q!==expected)throw Error("count");
      checks++;
      const age=q?d-first:0;
      if(age<0||age>=d)throw Error("age");
      checks++;
      n++;cases++;
      optimistic+=q===0;
      serialQ1+=q<=1; serialQ2+=q<=2; serialQ4+=q<=4;
      serial250+=q<=4&&age<=250;
      maxQueue=Math.max(maxQueue,q);maxAge=Math.max(maxAge,age);
    }
    const closed=Math.max(0,pg-d)/pg*Math.max(0,pa-d)/pa;
    if(Math.abs(optimistic/n-closed)>1e-12)throw Error("closed form");
    checks++;
    rows.push({gyroHz:1e6/pg,d,n,optimistic,serialQ1,serialQ2,serialQ4,serial250,maxQueue,maxAge});
  }
  return {cases,checks,rows};
}
if(typeof module!=="undefined" && require.main===module)console.log(JSON.stringify(sweep(),null,2));
