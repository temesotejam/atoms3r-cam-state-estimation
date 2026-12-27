// Research 155: synthetic SO(3) thermal/residual bias integration; not device measurements.
function run155(){
 const dt=.005,N=12000,H=20,due=2,D=Math.PI/180,ref=25;
 let checks=0,steps=0;const ok=(x,m)=>{if(!x)throw Error(m);checks++};
 const add=(a,b)=>a.map((x,i)=>x+b[i]),sub=(a,b)=>a.map((x,i)=>x-b[i]),scale=(a,s)=>a.map(x=>x*s),norm=a=>Math.hypot(...a);
 const mul=([w,x,y,z],[a,b,c,d])=>[w*a-x*b-y*c-z*d,w*b+x*a+y*d-z*c,w*c-x*d+y*a+z*b,w*d+x*c-y*b+z*a];
 const inv=([w,x,y,z])=>[w,-x,-y,-z],I=()=>[1,0,0,0];
 const exp=v=>{const a=norm(v),s=a<1e-12?.5:Math.sin(a/2)/a;return [Math.cos(a/2),...scale(v,s)]};
 const log=q=>{if(q[0]<0)q=scale(q,-1);const v=q.slice(1),a=norm(v);return scale(v,a<1e-12?2:2*Math.atan2(a,q[0])/a)};
 const advance=(q,w)=>{const x=mul(q,exp(scale(w,dt)));return scale(x,1/norm(x))};
 const err=(a,b)=>norm(log(mul(inv(a),b)))/D;
 function rng(seed){let s=seed>>>0;return ()=>{let x=-6;for(let i=0;i<12;i++){s^=s<<13;s^=s>>>17;s^=s<<5;x+=((s>>>0)+.5)/4294967296}return x}}
 function accept(s,epoch,t,T){if(epoch!==s.epoch||!Number.isFinite(t)||t<=s.t||!Number.isFinite(T)||T===-41||T<0||T>70)return false;s.t=t;s.T=T;return true}
 const fresh=(s,t)=>t>=s.t&&t-s.t<=.25+1e-12;
 const st={epoch:1,t:-Infinity,T:null};
 ok(accept(st,1,1,25)&&fresh(st,1.25)&&!fresh(st,1.251),"fresh");
 ok(!accept(st,2,2,30)&&!accept(st,1,2,-41)&&!accept(st,1,.9,30)&&st.T===25,"invalid");
 ok(accept(st,1,2,25),"same value new time");
 const b=[.2,-.3,.1],old=[.4,-.2,.3],next=[.5,.2,-.1],rebased=add(b,sub(old,next));
 ok(norm(sub(add(b,old),add(rebased,next)))<1e-12,"rebase total");
 const scenarios=[["nominal",20,1,false,false],["vision_gap",20,1,true,false],["temp_gap",20,1,false,true],["wrong_slope",20,1.5,false,false],["constant",0,1,false,false]];
 const methods=["visual_only","thermal_only","residual","double"];
 const out={};const mean=x=>x.reduce((a,b)=>a+b,0)/x.length;
 for(const [label,rise,kfactor,vg,tg] of scenarios){
  out[label]={};
  for(const method of methods){
   const rows=[];
   for(let seed=1;seed<=16;seed++){
    const p=rng(85000+seed),g=rng(86000+seed),v=rng(87000+seed);
    const b0=[0,0,0].map(()=>.15*D*p()),boot=add(b0,[0,0,0].map(()=>.03*D*p()));
    const k=[1,-.5,.75].map(x=>x*.02*D*(p()>0?1:-1));
    const kh=add(k,[0,0,0].map(()=>.0005*D*p()));
    let truth=I(),q=I(),delta=I(),previous=I(),pending=null,hat=boot.slice(),ss={epoch:1,t:-Infinity,T:null},sum=0,gapsum=0,stale=0,accepted=0,missing=0,rejected=0,peak=0;
    for(let n=0;n<N;n++){
     const t=n*dt,T=ref+rise*t/60;
     if(n%H===0)accept(ss,1,t,tg&&t>=20&&t<40?-41:23+Math.round((T-23)*512)/512);
     if(!fresh(ss,t))stale++;
     const th=method==="visual_only"?[0,0,0]:scale(kh,(ss.T??ref)-ref);
     const w=[.45*Math.sin(.73*t),.32*Math.cos(.51*t),.38*Math.sin(.31*t+.4)];
     const actual=add(b0,scale(k,kfactor*(T-ref)));
     const raw=add(add(w,actual),[0,0,0].map(()=>.09*D*g()));
     if(pending&&pending.due===n){if(norm(pending.r)<=5*D){hat=add(hat,scale(pending.r,(1-Math.exp(-.1/8))/.1));accepted++}else rejected++;pending=null}
     const corrected=sub(sub(raw,th),hat);
     truth=advance(truth,w);q=advance(q,corrected);
     delta=advance(delta,method==="double"?sub(raw,hat):corrected);
     if((n+1)%H===0){
      const capture=mul(truth,exp([0,0,0].map(()=>.25/Math.sqrt(2)*D*v())));
      const dv=mul(inv(previous),capture);
      if(n+1>H&&method!=="thermal_only"){
       if(vg&&t+dt>20&&t+dt<=40)missing++;
       else pending={due:n+1+due,r:log(mul(inv(dv),delta))};
      }
      previous=capture;delta=I();
     }
     const e=err(truth,q);sum+=e*e;if(t>=20&&t<40)gapsum+=e*e;peak=Math.max(peak,e);
     if(n%200===0)ok(Math.abs(norm(q)-1)<1e-10&&Number.isFinite(e),"unit finite");
     steps++;
    }
    const final=err(truth,q);
    ok(stale===(tg?3969:0),"stale count "+stale);
    ok(method==="thermal_only"?accepted+rejected+missing===0:accepted+rejected+missing+(pending?1:0)===599,"pair count");
    rows.push({trajectory:sum/N,final:final*final,gap:gapsum/4000,peak:peak*peak,stale,accepted,missing,rejected});
   }
   out[label][method]={};for(const k of ["trajectory","final","gap","peak"])out[label][method][k]=Math.sqrt(mean(rows.map(r=>r[k])));
   for(const k of ["stale","accepted","missing","rejected"])out[label][method][k]=rows.reduce((a,b)=>a+b[k],0);
  }
 }
 ok(out.nominal.residual.trajectory<out.nominal.visual_only.trajectory,"thermal residual improvement");
 ok(out.nominal.double.trajectory>out.nominal.residual.trajectory,"double subtraction contrast");
 ok(Math.abs(out.constant.double.trajectory-out.constant.residual.trajectory)<1e-10,"constant equivalence");
 return {runs:scenarios.length*methods.length*16,steps,checks,out};
}
console.log(JSON.stringify(run155(),null,2));
