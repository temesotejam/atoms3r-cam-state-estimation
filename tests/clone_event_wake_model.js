// 110: finite event-wake interleaving model; NOT FreeRTOS execution.
// Run: node tests/clone_event_wake_model.js
// One capture and one ACK, independent one-item queues abstracted by bits.
// Notification delivery/clear modeled atomically. A service marker before
// an unblock does nothing; a later ready state means another service remains.
// No timeouts, preemption costs, reset, queue errors, or repeat publications.
function experiment(){
  function run(reverse,clear){
    const threads=[reverse?["s1","p1"]:["p1","s1"],reverse?["s2","p2"]:["p2","s2"],clear?["check","clear","wait","service"]:["check","wait","service"]];
    let cases=0,lost=0,emptyWake=0,example=null;
    function simulate(trace){
      let q=0,bits=0,state="running",empty=false;
      for(const op of trace){
        if(op[0]==="p"){q|=Number(op[1]);continue;}
        if(op[0]==="s" && op!=="service"){
          bits|=Number(op[1]);
          if(state==="blocked"){state="ready";bits=0;}
          continue;
        }
        if(op==="check"){q=0;continue;}
        if(op==="clear"){bits=0;continue;}
        if(op==="wait"){if(bits){bits=0;state="ready";}else state="blocked";continue;}
        if(op==="service"&&state==="ready"){empty=q===0;q=0;state="done";}
      }
      ++cases;
      if(empty)++emptyWake;
      // A late wake or a pending bit guarantees another service opportunity.
      if(q&&state!=="ready"&&!bits){++lost;if(!example)example=trace.join(" ");}
    }
    function visit(pos,trace){
      if(pos.every((n,i)=>n===threads[i].length)){simulate(trace);return;}
      for(let i=0;i<threads.length;i++)if(pos[i]<threads[i].length){
        const next=pos.slice();next[i]++;
        visit(next,trace.concat(threads[i][pos[i]]));
      }
    }
    visit([0,0,0],[]);
    return {cases,lost,emptyWake,example};
  }
  const good=run(false,false),badClear=run(false,true),badOrder=run(true,false);
  if(good.cases!==210||badClear.cases!==420||badOrder.cases!==210||good.lost!==0||badClear.lost===0||badOrder.lost===0)throw Error("schedule regression");
  return {good,badClear,badOrder};
}
console.log(JSON.stringify(experiment(),null,2));
