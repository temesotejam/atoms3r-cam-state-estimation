// Derived from 078 clone_3d_gauge_transport.js; compare clone-only OC projection.
// Independent dense double SO(3) thought experiment, not firmware.
(function experiment(){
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
  const truthBias=[.031,-.022,.017];
  function run(extra,project){
    let R=I(3),rt=I(3),ref=null,refT=null,obs=null,obsT=null,b=[0,0,0];
    let P=scale(I(6),.02);for(let i=0;i<3;i++)P[i][i]+=extra;
    let N=gauge([R]),due=0,frame=0,seed=0,accept=0,skip=0,invalid=0;
    let peakProjected=0,peakChange=0,peakFresh=0,peakTransport=0,peakReset=0,peakCorr=0,minDiag=Infinity,peakSym=0,nisSum=0;
    for(let k=1;k<=2011;k++){
      let t=k*dt,wtrue=[.43*Math.sin(.8*t)+.15,.34*Math.cos(1.1*t)-.09,.31+.21*Math.sin(.53*t)];
      let w=wtrue.map((x,i)=>x+truthBias[i]-b[i]),n=P.length;
      let f=F(w,dt,n),q=Z(n,n),qc=Z(6,6);for(let i=0;i<6;i++)qc[i][i]=i<3?1e-5:1e-7;
      // Positive-weight composite Simpson quadrature of the continuous noise.
      for(let i=0;i<=4;i++){let a=F(w,dt*i/4,6),z=scale(M(M(a,qc),T(a)),dt/12*(i===0||i===4?1:i%2?4:2));put(q,add(q.slice(0,6).map(r=>r.slice(0,6)),z),0,0);}
      P=add(M(M(f,P),T(f)),q);N=M(f,N);
      R=M(R,exp(w.map(x=>x*dt)));rt=M(rt,exp(wtrue.map(x=>x*dt)));
      if(k%20===0){
        check(!due,"overlap");frame=k/20;
        const a=append(P.length);P=M(M(a,P),T(a));N=M(a,N);
        if(!ref){ref=R;refT=rt;seed++;}else{obs=R;obsT=rt;}
        due=k+(frame%17===0?11:2);
      }
      if(k===due){
        if(obs){
          if(frame%17===0){P=select(P,first(6));N=rows(N,first(6));ref=refT=null;invalid++;}
          else {
            if(frame%11===0)skip++;
            else {
              let d=D(ref,obs),h=Z(3,12);put(h,M(d,C),0,6);put(h,scale(C,-1),0,9);
              let fresh=gauge([R,ref,obs]);peakFresh=Math.max(peakFresh,norm(M(h,fresh)));
              peakTransport=Math.max(peakTransport,norm(M(h,N)));
              // Restrict the correction to the six clone columns, so the production
              // Joseph updater's zero current/bias columns remain valid.
              const nc=N.slice(6),hc=h.map(row=>row.slice(6));
              if(project){
                const hc2=sub(hc,M(M(M(hc,nc),inv(M(T(nc),nc))),T(nc)));
                peakChange=Math.max(peakChange,norm(sub(hc2,hc)));
                put(h,hc2,0,6);
              }
              peakProjected=Math.max(peakProjected,norm(M(h,N)));
              let z=log(M(D(refT,obsT),T(d))).map(x=>[x]);
              let s=add(M(M(h,P),T(h)),scale(I(3),sigma*sigma)),si=inv(s),K=M(M(P,T(h)),si),dx=M(K,z).flat(),A=sub(I(12),M(K,h));
              nisSum+=M(M(T(z),si),z)[0][0];
              let G=I(12);for(let j of [0,6,9]){let v=dx.slice(j,j+3);put(G,jr(v),j,j);peakCorr=Math.max(peakCorr,Math.hypot(...v));}
              R=M(R,exp(dx.slice(0,3)));ref=M(ref,exp(dx.slice(6,9)));obs=M(obs,exp(dx.slice(9,12)));b=b.map((x,i)=>x+dx[i+3]);
              peakReset=Math.max(peakReset,norm(sub(M(G,fresh),gauge([R,ref,obs]))));
              N=M(M(G,A),N);
              P=M(M(G,add(M(M(A,P),T(A)),scale(M(K,T(K)),sigma*sigma))),T(G));
              accept++;
            }
            P=select(P,promote);N=rows(N,promote);ref=obs;refT=obsT;
          }
          obs=obsT=null;
        }
        due=0;
      }
      peakSym=Math.max(peakSym,norm(sub(P,T(P))));P=scale(add(P,T(P)),.5);
      minDiag=Math.min(minDiag,...P.map((r,i)=>r[i]));
      check(P.flat().every(Number.isFinite)&&minDiag>=0,"covariance finite");
    }
    check(!due&&seed+accept+skip+invalid===100,"counts");
    check(peakFresh<1e-10,"instantaneous gauge");
    check(peakReset>1e-5,"expected reset counterexample");
    if(project)check(peakProjected<1e-12,"projected gauge");else check(peakTransport>1e-5,"baseline leakage");
    return {peakProjected,peakChange,seed,accept,skip,invalid,angleDeg:Math.hypot(...log(M(T(rt),R)))*180/Math.PI,biasError:Math.hypot(...b.map((x,i)=>x-truthBias[i])),peakFresh,peakTransport,peakReset,peakCorr,minDiag,peakSym,meanNis:nisSum/accept,P,R,b,ref,N};
  }
  function compare(project){
    const a=run(0,project),b=run(.2,project),delta=sub(b.P,a.P);
    const fresh=gauge([a.R,a.ref]),expected=scale(M(a.N,T(a.N)),.2);
    const clean=({P,R,b,ref,N,...rest})=>rest;
    return {a:clean(a),b:clean(b),transportedCovDelta:norm(sub(delta,expected)),freshCovDelta:norm(sub(delta,scale(M(fresh,T(fresh)),.2))),nominalDifferenceDeg:Math.hypot(...log(M(T(a.R),b.R)))*180/Math.PI,biasDifference:Math.hypot(...a.b.map((x,i)=>x-b.b[i]))};
  }
  const baseline=compare(false),projected=compare(true);
  check(projected.transportedCovDelta<1e-10&&projected.nominalDifferenceDeg<1e-8,"gauge prior invariance");
  const result={checks,baseline,projected};
  console.log(JSON.stringify(result));return result;
})();
