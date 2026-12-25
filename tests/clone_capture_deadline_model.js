// Synthetic timing grid, not firmware execution or measured timing.
function model(){let total=0,late=0,ok=0;for(let age=0;age<=50;age++)for(let work=0;work<=10;work++){total++;if(age+work>50)late++;else ok++;}if(total!==561||late!==55||ok!==506)throw Error("deadline count");return {total,late,ok};}
console.log(model());
