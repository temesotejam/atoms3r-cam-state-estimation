"use strict";
// #245 zero-rotation scalar stress model, not firmware.
function experiment(){
 const f=Math.fround, m=(a,b)=>f(a*b), a=(x,y)=>f(x+y);
 const zero=[0,0,0]; // [attitude variance, attitude-bias covariance, bias variance]
 function prop(p,dt,q){
   const w0=a(p[0],m(-dt,p[1])),w1=a(p[1],m(-dt,p[2]));
   return [a(a(w0,m(-dt,w1)),q[0]),a(w1,q[1]),a(p[2],q[2])];
 }
 function check(b,msg){if(!b)throw Error(msg);}
 const names=["absoluteSequential","absoluteBlock","relativeSequential","relativeBlock"];
 const stats=Object.fromEntries(names.map(k=>[k,{lost:0,maxVarianceRelative:0,maxSRelative:0,invalidS:0,gateMismatch:0,maxGainRelative:0}]));
 let cases=0,observations=0,steps=0,example=null;
 for(const hz of [200,1000])for(const seconds of [.01,.05,.1])for(const common0 of [1e-4,.01,1])
 for(const bias0 of [0,1e-10,1e-6])for(const sg0 of [0,1e-12,1e-8,1e-5])for(const sb0 of [0,1e-10]){
   const dt=f(1/hz),K=Math.round(seconds*hz),T=K*dt,common=f(common0),b=f(bias0),sg=f(sg0),sb=f(sb0);
   const q=[f(sg*dt+sb*dt**3/3),f(-sb*dt**2/2),f(sb*dt)];
   let abs=[common,0,b],rel=[0,0,b],Q=zero,B=0;
   for(let i=0;i<K;i++){abs=prop(abs,dt,q);rel=prop(rel,dt,q);Q=prop(Q,dt,q);B=a(B,dt);steps++;}
   const ab=prop([common,0,b],B,Q),rb=prop([0,0,b],B,Q);
   const v=b*T*T+sg*T+sb*T**3/3;
   const vals=[f(abs[0]-common),f(ab[0]-common),rel[0],rb[0]];
   for(let i=0;i<4;i++){
     const st=stats[names[i]],ve=vals[i];
     if(v>0){if(ve<=0)st.lost++;st.maxVarianceRelative=Math.max(st.maxVarianceRelative,Math.abs(ve-v)/v);}
     else check(ve===0,"zero noise and bias");
     if(i>=2)check(Math.abs(ve-v)<=Math.max(1e-30,v*3e-5),"relative variance");
   }
   cases++;
   for(const R of [1e-12,1e-8,1e-4]){
     const h=f(1/Math.sqrt(R)),Sref=1+h*h*v,refGain=h*v/Sref;
     for(let i=0;i<4;i++){
       // H=[-h,+h] on reference/observation clones. Frozen reference is
       // exactly common and cross covariance is exactly common in this fixture.
       // Mimic FP32 U=P*H^T before S; relative path never adds common variance.
       const u=i<2?a(m(-h,common),m(h,i===0?abs[0]:ab[0])):m(h,vals[i]);
       const S=a(1,m(h,u)),st=stats[names[i]];
       st.maxSRelative=Math.max(st.maxSRelative,Math.abs(S-Sref)/Sref);
       if(!(S>0)||!Number.isFinite(S)){st.invalidS++;st.gateMismatch+=2;continue;}
       if(v>0)st.maxGainRelative=Math.max(st.maxGainRelative,Math.abs(f(u/S)-refGain)/refGain);
       for(const target of [3,5]){
         const z=f(Math.sqrt(target*Sref)),refNis=z*z/Sref;
         const L=f(Math.sqrt(S)),nis=m(z,f(f(z/L)/L));
         if((nis>3.84)!==(refNis>3.84))st.gateMismatch++;
         if(i>=2)check((nis>3.84)===(refNis>3.84),"relative gate");
       }
       if(i>=2)check(Math.abs(S-Sref)/Sref<3e-5,"relative innovation");
     }
     if(hz===1000&&seconds===.1&&common0===.01&&bias0===0&&sg0===1e-8&&sb0===0&&R===1e-12){
       example={v,vals,Sref,Sabs:a(1,m(h,a(m(-h,common),m(h,abs[0])))),Sblock:a(1,m(h,a(m(-h,common),m(h,ab[0])))),Srelative:a(1,m(h,m(h,rel[0]))),SrelativeBlock:a(1,m(h,m(h,rb[0])))};
     }
     observations++;
   }
 }
 check(stats.absoluteSequential.lost>0&&stats.absoluteBlock.lost>0,"cancellation counterexample");
 return {cases,steps,observations,gateTestsPerMethod:2*observations,stats,example};
}
console.log(JSON.stringify(experiment(),null,2));
