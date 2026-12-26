'use strict';
// Synthetic interleaving model, not a C++ memory-model or RTOS proof.
function main(){
  function check(ok,msg){if(!ok)throw Error(msg);}
  const old=[7,21,90000,100000,0.25,1];
  const transitions=[
    ["new_revision",[7,22,95000,105000,0.5,1]],
    ["invalid",[0,0,0,0,0,0]],
    ["new_epoch",[8,1,100000,110000,0.75,1]]
  ];
  const eq=(a,b)=>a.every((v,i)=>v===b[i]);
  let cases=0,torn=0,locked=0;const details=[];
  for(const [name,next] of transitions){
    let n=0,bad=0;
    function walk(w,r,shared,seen){
      if(w===old.length&&r===old.length){
        ++n;if(!eq(seen,old)&&!eq(seen,next))++bad;return;
      }
      if(w<old.length){const s=shared.slice();s[w]=next[w];walk(w+1,r,s,seen);}
      if(r<old.length)walk(w,r+1,shared,[...seen,shared[r]]);
    }
    walk(0,0,old,[]);
    check(n===924&&bad>0,name);
    cases+=n;torn+=bad;
    for(const copy of [old.slice(),next.slice()]){
      check(eq(copy,old)||eq(copy,next),"locked copy");++locked;
    }
    details.push({name,n,bad});
  }
  function usable(snapshot,now,maxAge,epoch){
    return snapshot[5]===1&&maxAge>0&&snapshot[0]===epoch&&
      now>=snapshot[3]&&now-snapshot[3]<=maxAge;
  }
  let ageCases=0,oldValid=0,expiredRejected=0;
  for(let maxAge=5000;maxAge<=20000;maxAge+=5000)
    for(let offset=-1000;offset<=50000;offset+=1000){
      const now=100000+offset;
      const got=usable(old,now,maxAge,7);
      check(got===(offset>=0&&offset<=maxAge),"fresh boundary");
      check(!usable(old,now,maxAge,8),"epoch mismatch");
      check(!usable(transitions[1][1],now,maxAge,7),"invalid publication");
      if(offset>maxAge){++expiredRejected;if(old[5])++oldValid;}
      ++ageCases;
    }
  check(!usable(old,100000,0,7),"zero freshness config");
  return {cases,torn,locked,ageCases,expiredRejected,oldValid,details};
}
console.log(JSON.stringify(main()));
