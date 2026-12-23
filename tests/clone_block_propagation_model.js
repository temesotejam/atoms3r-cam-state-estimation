"use strict";
// Deterministic host thought experiment. Node.js or JS runtime.
function experiment(){
  const f=Math.fround;
  let seed=70001,checks=0,steps=0;
  const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;};
  const rnd=()=>2*rand()-1;
  const mat=(n,m)=>Array.from({length:n},()=>Array(m).fill(0));
  const assert=(ok,msg)=>{checks++;if(!ok)throw Error(msg);};
  function transition(w,dt){
    const v=w.map(x=>x*dt), t=Math.hypot(...v);
    const a=t<1e-4?1-t*t/6:Math.sin(t)/t;
    const b=t<1e-4?.5-t*t/24:(1-Math.cos(t))/(t*t);
    const c=t<1e-4?1/6-t*t/120:(t-Math.sin(t))/(t*t*t);
    const W=[[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]];
    const F=mat(3,6);
    for(let i=0;i<3;i++)for(let j=0;j<3;j++){
      const I=+(i===j), W2=v[i]*v[j]-I*t*t;
      F[i][j]=f(I-a*W[i][j]+b*W2);
      F[i][j+3]=f(-dt*(I-b*W[i][j]+c*W2));
    }
    return F;
  }
  function gram(n,scale){
    const L=Array.from({length:n},()=>Array.from({length:n},()=>rnd()*scale));
    return L.map(a=>L.map(b=>f(a.reduce((s,x,k)=>s+x*b[k],0))));
  }
  function initial(n){
    const p=gram(6,.05);
    // Exactly correlated clone(s), including exact duplicate rows.
    const ids=Array.from({length:n},(_,i)=>i<6?i:(i-6)%3);
    return ids.map(i=>ids.map(j=>p[i][j]));
  }
  function dense(p,g,q){
    const n=p.length,F=mat(n,n);
    for(let i=0;i<3;i++)for(let j=0;j<6;j++)F[i][j]=g[i][j];
    for(let i=3;i<n;i++)F[i][i]=1;
    const w=mat(n,n),out=mat(n,n);
    for(let i=0;i<n;i++)for(let j=0;j<n;j++)
      for(let k=0;k<n;k++)w[i][j]+=F[i][k]*p[k][j];
    for(let i=0;i<n;i++)for(let j=0;j<n;j++){
      for(let k=0;k<n;k++)out[i][j]+=w[i][k]*F[j][k];
      if(i<6&&j<6)out[i][j]+=q[i][j];
    }
    return out;
  }
  function block(p,g,q){
    const n=p.length,W=mat(3,n),out=p.map(r=>r.slice());
    for(let i=0;i<3;i++)for(let j=0;j<n;j++)
      for(let k=0;k<6;k++)W[i][j]=f(W[i][j]+f(g[i][k]*p[k][j]));
    for(let i=0;i<3;i++)for(let j=i;j<n;j++){
      let x=0;
      if(j<3){for(let k=0;k<6;k++)x=f(x+f(W[i][k]*g[j][k]));}
      else x=W[i][j];
      if(j<6)x=f(x+q[i][j]);
      out[i][j]=out[j][i]=x;
    }
    for(let i=3;i<6;i++)for(let j=i;j<6;j++)out[i][j]=out[j][i]=f(p[i][j]+q[i][j]);
    return out;
  }
  function relative(a,b){
    let d=0,s=0;
    for(let i=0;i<a.length;i++)for(let j=0;j<a.length;j++){d+=(a[i][j]-b[i][j])**2;s+=b[i][j]**2;}
    return Math.sqrt(d/Math.max(s,1e-30));
  }
  const rows=[];
  for(const n of [6,9,12]){
    let maxLocal=0,maxAccum=0,maxAbs=0,minQuadratic=Infinity;
    for(let run=0;run<120;run++){
      let p=initial(n), ref=p.map(r=>r.slice());
      for(let step=0;step<20;step++){
        // 1--10 ms, up to 10 rad/s per axis. Q is synthetic PSD discrete noise,
        // not a calibrated or physically integrated BMI270 process noise.
        const dt=.001+.009*rand();
        const g=transition([10*rnd(),10*rnd(),10*rnd()],dt);
        const q=gram(6,.0003);
        const local=dense(p,g,q);
        const next=block(p,g,q);ref=dense(ref,g,q);
        const e=relative(next,local),acc=relative(next,ref);
        maxLocal=Math.max(maxLocal,e);maxAccum=Math.max(maxAccum,acc);
        assert(e<2e-6,"local relative error");
        assert(acc<5e-6,"accumulated relative error");
        for(let i=0;i<n;i++)for(let j=0;j<n;j++){
          assert(next[i][j]===next[j][i]&&Number.isFinite(next[i][j]),"symmetry/finite");
          maxAbs=Math.max(maxAbs,Math.abs(next[i][j]-local[i][j]));
          if(i>=6&&j>=6)assert(next[i][j]===p[i][j],"clone block changed");
          if(i>=3&&i<6&&j>=6)assert(next[i][j]===p[i][j],"bias-clone changed");
        }
        for(let k=0;k<4;k++){
          const x=Array.from({length:n},()=>rnd());
          let v=0;for(let i=0;i<n;i++)for(let j=0;j<n;j++)v+=x[i]*next[i][j]*x[j];
          minQuadratic=Math.min(minQuadratic,v);
          assert(v>=-1e-7,"sampled quadratic");
        }
        p=next;steps++;
      }
    }
    rows.push({n,steps:2400,maxLocal,maxAccum,maxAbs,minQuadratic,blockMAC:18*n+36,denseMAC:2*n*n*n});
  }
  // Zero-rate analytical check: right-error gyro bias coupling has negative sign.
  const z=transition([0,0,0],.005);
  for(let i=0;i<3;i++)for(let j=0;j<3;j++){
    assert(z[i][j]===+(i===j),"zero-rate A");
    assert(z[i][j+3]===f(i===j?-.005:0),"zero-rate B");
  }
  // At zero rate the exact continuous white-bias noise induces cross covariance.
  // One-dimensional example with arbitrary density; this is an equation check.
  const dt=.005,sg2=1e-5,sb2=1e-6;
  const qtt=sg2*dt+sb2*dt**3/3,qtb=-sb2*dt**2/2,qbb=sb2*dt;
  assert(qtt*qbb-qtb*qtb>0,"zero rate Q positive determinant");
  return {steps,checks,rows,zeroRateQ:{qtt,qtb,qbb}};
}
console.log(JSON.stringify(experiment(),null,2));
