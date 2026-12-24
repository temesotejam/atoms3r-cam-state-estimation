// 081: independent dense double Monte Carlo; helpers derived from 079 clone_gauge_projection.js.
const result=(function experiment(){
  const I=n=>Array.from({length:n},(_,i)=>Array.from({length:n},(_,j)=>+(i===j)));
  const Z=(n,m)=>Array.from({length:n},()=>Array(m).fill(0));
  const T=a=>a[0].map((_,j)=>a.map(r=>r[j]));
  const M=(a,b)=>a.map(r=>b[0].map((_,j)=>r.reduce((s,x,k)=>s+x*b[k][j],0)));
  const add=(a,b)=>a.map((r,i)=>r.map((x,j)=>x+b[i][j]));
  const scale=(a,s)=>a.map(r=>r.map(x=>x*s));
  const sub=(a,b)=>add(a,scale(b,-1));
  const norm=a=>Math.hypot(...a.flat());
  const skew=v=>[[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]];
  const exp=v=>{const a=Math.hypot(...v),s=skew(v),a2=a*a;return add(add(I(3),scale(s,a<1e-4?1-a2/6:Math.sin(a)/a)),scale(M(s,s),a<1e-4?.5-a2/24:(1-Math.cos(a))/a2));};
  const jr=v=>{const a=Math.hypot(...v),s=skew(v),a2=a*a;return add(sub(I(3),scale(s,a<1e-4?.5-a2/24:(1-Math.cos(a))/a2)),scale(M(s,s),a<1e-4?1/6-a2/120:(a-Math.sin(a))/(a2*a)));};
  const log=r=>{const a=Math.acos(Math.max(-1,Math.min(1,(r[0][0]+r[1][1]+r[2][2]-1)/2)));const f=a<1e-5?.5+a*a/12:a/(2*Math.sin(a));return [r[2][1]-r[1][2],r[0][2]-r[2][0],r[1][0]-r[0][1]].map(x=>x*f);};
  const put=(a,b,i,j)=>{for(let k=0;k<b.length;k++)for(let l=0;l<b[0].length;l++)a[i+k][j+l]=b[k][l];};
  const inv=a=>{let n=a.length,b=a.map((r,i)=>r.concat(I(n)[i]));for(let i=0;i<n;i++){let k=i;for(let j=i+1;j<n;j++)if(Math.abs(b[j][i])>Math.abs(b[k][i]))k=j;[b[i],b[k]]=[b[k],b[i]];let v=b[i][i];if(Math.abs(v)<1e-15)throw Error("singular");b[i]=b[i].map(x=>x/v);for(let j=0;j<n;j++)if(j!==i){let f=b[j][i];b[j]=b[j].map((x,l)=>x-f*b[i][l]);}}return b.map(r=>r.slice(n));};
  let checks=0;const check=(v,msg)=>{checks++;if(!v)throw Error(msg);};
  const C=exp([.41,-.28,.17]), Ct=T(C), dt=.005, sigma=.02;
  const gauge=rs=>{let a=Z(3*rs.length+3,3);put(a,T(rs[0]),0,0);for(let i=1;i<rs.length;i++)put(a,T(rs[i]),3+3*i,0);return a;};
  const D=(r,o)=>M(M(M(C,T(o)),r),Ct);
  const F=(w,t,n)=>{let a=I(n),v=w.map(x=>x*t);put(a,exp(v.map(x=>-x)),0,0);put(a,scale(jr(v),-t),0,3);return a;};
  const append=n=>{let a=Z(n+3,n);put(a,I(n),0,0);put(a,I(3),n,0);return a;};
  const select=(a,idx)=>idx.map(i=>idx.map(j=>a[i][j]));
  const rows=(a,idx)=>idx.map(i=>a[i]);
  const first=n=>Array.from({length:n},(_,i)=>i);
  const promote=[0,1,2,3,4,5,9,10,11];

  const qg=1e-5,qb=1e-7,ntr=64,steps=402;
  const quad=(e,p)=>M(M([e],inv(p)),T([e]))[0][0];
  const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
  function run(seed,project){
    let rng=seed>>>0;
    function uniform(){rng^=rng<<13;rng^=rng>>>17;rng^=rng<<5;return ((rng>>>0)+.5)/4294967296;}
    const normal=()=>Math.sqrt(-2*Math.log(uniform()))*Math.cos(2*Math.PI*uniform());
    const noise=s=>Array.from({length:3},()=>s*normal());
    let R=I(3),rt=exp(noise(Math.sqrt(.02))),b=[0,0,0],bt=noise(.04),ref=null,refT=null,obs=null,obsT=null;
    let P=scale(I(6),.02);for(let j=3;j<6;j++)P[j][j]=.04**2;
    let N=gauge([R]),due=0,frame=0,peakLeak=0,peakUsed=0,minRatio=1,peakChange=0,nis,nees,angle,bias,updates=0;
    for(let k=1;k<=steps;k++){
      const t=k*dt,u=[.43*Math.sin(.8*t)+.15,.34*Math.cos(1.1*t)-.09,.31+.21*Math.sin(.53*t)];
      const w=u.map((x,i)=>x-b[i]),v=w.map(x=>x*dt),n=P.length,f=F(w,dt,n),Q=Z(n,n);
      // Zero-rotation Q; rotational corrections to the cross block omitted.
      for(let j=0;j<3;j++){Q[j][j]=qg*dt+qb*dt**3/3;Q[j][j+3]=Q[j+3][j]=-qb*dt**2/2;Q[j+3][j+3]=qb*dt;}
      P=add(M(M(f,P),T(f)),Q);N=M(f,N);R=M(R,exp(v));
      // Conditional gyro-input truth: Brownian bias and independent bridge integral.
      const db=noise(Math.sqrt(qb*dt)),bridge=noise(Math.sqrt(qb*dt**3/12)),white=noise(Math.sqrt(qg*dt));
      rt=M(rt,exp(u.map((x,i)=>(x-bt[i])*dt-.5*dt*db[i]-bridge[i]+white[i])));
      bt=bt.map((x,i)=>x+db[i]);
      if(k%20===0){
        check(!due,"overlap");frame=k/20;const a=append(P.length);P=M(M(a,P),T(a));N=M(a,N);
        if(!ref){ref=R;refT=rt;}else{obs=R;obsT=rt;}due=k+2;
      }
      if(k===due){
        if(obs){
          const d=D(ref,obs),dtrue=D(refT,obsT),h=Z(3,12);put(h,M(d,C),0,6);put(h,scale(C,-1),0,9);
          const physical=h.map(r=>r.slice()),nc=N.slice(6),hc=h.map(r=>r.slice(6));
          peakLeak=Math.max(peakLeak,norm(M(h,N)));
          // Actual transported basis, double MGS2.
          const q=[],lens=[];
          for(const col of T(nc)){let a=col.slice();for(let pass=0;pass<2;pass++)for(const z of q){const c=dot(a,z);a=a.map((x,i)=>x-c*z[i]);}const l=Math.hypot(...a);check(l>1e-10,"rank");lens.push(l);q.push(a.map(x=>x/l));}
          minRatio=Math.min(minRatio,Math.min(...lens)/Math.max(...lens));
          if(project){const hp=hc.map(r=>{let a=r.slice();for(const z of q){const c=dot(a,z);a=a.map((x,i)=>x-c*z[i]);}return a;});peakChange=Math.max(peakChange,norm(sub(hp,hc)));put(h,hp,0,6);}
          peakUsed=Math.max(peakUsed,norm(M(h,N)));
          const z=log(M(M(exp(noise(sigma)),dtrue),T(d))),S=add(M(M(h,P),T(h)),scale(I(3),sigma**2));
          if(frame===20){
            nis=quad(z,S);
            // Physical gauge-invariant relative rotation and bias, not projected H.
            const J=Z(6,12);put(J,physical,0,0);put(J,I(3),3,3);
            const e=log(M(dtrue,T(d))).concat(bt.map((x,i)=>x-b[i]));
            nees=quad(e,M(M(J,P),T(J)));angle=Math.hypot(...e.slice(0,3))*180/Math.PI;bias=Math.hypot(...e.slice(3));
          }
          const K=M(M(P,T(h)),inv(S)),dx=M(K,T([z])).flat(),A=sub(I(12),M(K,h)),G=I(12);
          for(const j of [0,6,9])put(G,jr(dx.slice(j,j+3)),j,j);
          R=M(R,exp(dx.slice(0,3)));ref=M(ref,exp(dx.slice(6,9)));obs=M(obs,exp(dx.slice(9,12)));b=b.map((x,i)=>x+dx[i+3]);
          N=M(M(G,A),N);P=M(M(G,add(M(M(A,P),T(A)),scale(M(K,T(K)),sigma**2))),T(G));
          P=select(P,promote);N=rows(N,promote);ref=obs;refT=obsT;obs=obsT=null;updates++;
        }due=0;
      }
      P=scale(add(P,T(P)),.5);
      check(P.flat().every(Number.isFinite)&&P.every((row,i)=>row[i]>=0),"covariance");
    }
    check(updates===19&&[nis,nees,angle,bias].every(x=>Number.isFinite(x)&&x>=0),"metrics");
    if(project)check(peakUsed<1e-10,"gauge projection");
    return {nis,nees,angle,bias,peakLeak,peakUsed,minRatio,peakChange};
  }
  function summarize(a){
    const mean=k=>a.reduce((s,x)=>s+x[k],0)/a.length;
    const rms=k=>Math.sqrt(a.reduce((s,x)=>s+x[k]**2,0)/a.length);
    return {meanNIS:mean("nis"),meanNEES:mean("nees"),relativeAngleRMSEDeg:rms("angle"),biasRMSE:rms("bias"),maxRawLeak:Math.max(...a.map(x=>x.peakLeak)),maxUsedLeak:Math.max(...a.map(x=>x.peakUsed)),minMgsRatio:Math.min(...a.map(x=>x.minRatio)),maxProjectionChange:Math.max(...a.map(x=>x.peakChange))};
  }
  const baseline=[],projected=[];
  for(let i=0;i<ntr;i++){const seed=(0x811ac0de+Math.imul(i+1,0x9e3779b9))>>>0;baseline.push(run(seed,false));projected.push(run(seed,true));}
  return {checks,trialsPerMode:ntr,stepsPerTrial:steps,updatesPerTrial:19,baseline:summarize(baseline),projected:summarize(projected),nominal95:{NIS:[2.4300096317185766,3.62914292573611],NEES:[5.181285539938678,6.877889309617919]}};

})();
console.log(JSON.stringify(result));
