// Independent finite-state contract model, not a C++ execution or RTOS test.
function run(){
 let cases=0,accepted=0,rejected=0,checks=0;
 const check=x=>{checks++;if(!x)throw Error("contract violation");};
 for(const ready of [false,true])for(const state of ["idle","pending","draining"])
 for(const active of [false,true])for(const valid of [false,true])
 for(const local of [false,true])for(const reset of [false,true])
 for(const n of [6,9,12])for(const ref of [false,true]){
   const before={epoch:1,revision:4,n,ref,q:1,p:0.02,b:0.03,history:1,quality:"stale"};
   const after={...before};
   let status="ok";
   if(!ready)status="admission";
   else if(state!=="idle"||active)status="busy";
   else if(!valid||(n!==6&&n!==9)||((n===6)!==(!ref)))status="invariant";
   else if(!local)status="history";
   else if(!reset)status="reset_rejected";
   else Object.assign(after,{epoch:2,revision:5,n:6,ref:false,b:0.01,history:2});
   const expected=ready&&state==="idle"&&!active&&valid&&local&&reset&&
     ((n===6&&!ref)||(n===9&&ref));
   check((status==="ok")===expected);
   if(expected){accepted++;check(after.epoch===after.history&&after.revision===5&&!after.ref&&after.n===6);
     check(after.q===before.q&&after.p===before.p&&after.quality===before.quality);
   }else{rejected++;check(JSON.stringify(before)===JSON.stringify(after));}
   cases++;
 }
 return {cases,accepted,rejected,checks};
}
if(typeof console!=="undefined")console.log(run());
