// 136: ideal tick arithmetic only, no RTOS or hardware timing measurement.
// Run: node tests/clone_imu_ingress_tick_model.js
(function(){
    function check(v){if(!v)throw Error("assertion failed");}
    const offset=(rate,slot)=>rate===400?Math.floor(5*slot/2):5*slot;
    const due=(rate,t)=>rate===400?Math.floor((2*t+1)/5):Math.floor(t/5);
    let inverse=0,start=0,skip=0;
    for(const rate of [200,400]){
        let oracle=0;
        for(let t=0;t<=1100;t++){
            while(offset(rate,oracle+1)<=t)oracle++;
            check(due(rate,t)===oracle);
            inverse++;
        }
        for(let delay=0;delay<=100;delay++){
            let slot=0,executed=0,skipped=0;
            while(slot<rate){
                const next=slot+1;
                const actual=offset(rate,next)+(next%7===1?delay:0);
                const latest=due(rate,actual);
                check(latest>=next);
                if(latest>rate){skipped+=rate-slot;break;}
                skipped+=latest-next;slot=latest;executed++;
                check(offset(rate,slot)<=actual&&offset(rate,slot+1)>actual);
            }
            check(executed+skipped===rate);skip++;
        }
    }
    for(const base of [0,1,99,100,0xfffffffe,0xffffffff]){
        for(let relative=-100;relative<=100;relative++){
            const now=(base+relative)>>>0;
            const ahead=(base-now)>>>0;
            const wait=ahead>0&&ahead<=100?ahead:0;
            check(wait===Math.max(0,-relative));
            if(wait)check(((now+wait)>>>0)===(base>>>0));
            start++;
        }
    }
    console.log(JSON.stringify({inverse,start,skip}));
    return {inverse,start,skip};
})()
