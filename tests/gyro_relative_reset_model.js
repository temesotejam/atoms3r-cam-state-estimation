// #247: isolated 12-state right-error reset stress test. Run: node tests/gyro_relative_reset_model.js
function run(){
const f=Math.fround,id=x=>x,z=(n,m)=>Array.from({length:n},()=>Array(m).fill(0)),I=n=>z(n,n).map((r,i)=>r.map((_,j)=>+(i===j))),tr=a=>a[0].map((_,j)=>a.map(r=>r[j])),cast=(a,F)=>a.map(r=>r.map(F));
const mm=(a,b,F=id)=>a.map(r=>b[0].map((_,j)=>r.reduce((s,x,k)=>F(s+F(x*b[k][j])),0)));
const add=(a,b,F=id)=>a.map((r,i)=>r.map((x,j)=>F(x+b[i][j]))),sc=(a,s,F=id)=>a.map(r=>r.map(x=>F(x*s))),sub=(a,b,F=id)=>add(a,sc(b,-1,F),F),norm=a=>Math.hypot(...a.flat()),put=(a,b,i,j)=>b.forEach((r,k)=>r.forEach((x,l)=>a[i+k][j+l]=x)),sk=([x,y,z])=>[[0,-z,y],[z,0,-x],[-y,x,0]],mv=(a,v,F=id)=>mm(a,v.map(x=>[x]),F).map(r=>r[0]),vadd=(a,b,F=id)=>a.map((x,i)=>F(x+b[i]));
function coeff(v){const t=Math.hypot(...v),q=t*t,K=sk(v),K2=mm(K,K);const s=t<.01?1-q/6+q*q/120:Math.sin(t)/t,b=t<.01?.5-q/24+q*q/720:(1-Math.cos(t))/q,c=t<.01?1/6-q/120+q*q/5040:(t-Math.sin(t))/(q*t);return {E:add(add(I(3),sc(K,-s)),sc(K2,b)),J:add(add(I(3),sc(K,-b)),sc(K2,c))}}
function stable(M,c,d,F,n){
 M=cast(M,F);c=c.map(F);d=d.map(F);
 const u=mv(M,c,F),a=vadd(u,d,F),X=sk(a),Y=sk(u),D=sk(d);
 let diff=D,yp=Y,S=sc(D,.5,F),fac=2;
 for(let k=2;k<=n;k++){diff=add(mm(X,diff,F),mm(D,yp,F),F);fac*=k+1;S=add(S,sc(diff,1/fac,F),F);if(k<n)yp=mm(Y,yp,F);}
 const {E,J}=coeff(a);return {J:cast(J,F),C:mm(mm(cast(E,F),S,F),M,F),Jc:cast(coeff(c).J,F)};
}
function naive(M,c,d,F){
 M=cast(M,F);c=c.map(F);d=d.map(F);const a=vadd(mv(M,c,F),d,F),{E,J}=coeff(a),ref=coeff(c),Mp=mm(mm(cast(E,F),M,F),tr(cast(ref.E,F)),F);
 return {J:cast(J,F),C:sub(mm(cast(J,F),M,F),mm(Mp,cast(ref.J,F),F),F),Jc:cast(ref.J,F)};
}
function G(p,q,omit=false){let g=I(12);put(g,p.J,0,0);put(g,p.Jc,6,6);put(g,q.J,9,9);if(!omit){put(g,p.C,0,6);put(g,q.C,9,6);}return g}
let seed=123456789;const rand=()=>{seed=(Math.imul(1664525,seed)+1013904223)>>>0;return seed/4294967296*2-1;};
const vec=s=>{const v=[rand(),rand(),rand()],n=Math.hypot(...v);return v.map(x=>x*s/n)};
const rel=a=>[0,1,2,9,10,11].map(i=>[0,1,2,9,10,11].map(j=>a[i][j]));
const cov=(P,g,F)=>mm(mm(g,P,F),tr(g),F);
let stats={cases:0,pairs:0,zeroPairs:0,naiveZeroNonzero:0,stableZeroNonzero:0,naiveCMaxRel:0,stableCMaxRel:0,closedDoubleMaxAbs:0,naivePMaxRel:0,stablePMaxRel:0,naivePOver1pct:0,stablePOver1pct:0,zeroCPhysicalMax:0,omitCMaxRel:0,stablePMaxAbs:0,nonzeroPhysicalCoupling:0};
for(const angle of [0,.01,.2,.45])for(const delta of [0,1e-10,1e-8,1e-6,1e-4,.01])for(const sigma of [0,1e-10,1e-6,1e-3])for(let t=0;t<20;t++){
 const c=vec(angle),d=[vec(delta),vec(delta)],M=[coeff(vec(2.8* Math.abs(rand()))).E,coeff(vec(2.8*Math.abs(rand()))).E];
 const ref=M.map((m,i)=>stable(m,c,d[i],id,20)),nf=M.map((m,i)=>naive(m,c,d[i],f)),sf=M.map((m,i)=>stable(m,c,d[i],f,8));
 for(let i=0;i<2;i++){const truth=ref[i].C,n=norm(truth),closed=naive(M[i],c,d[i],id).C;stats.pairs++;stats.closedDoubleMaxAbs=Math.max(stats.closedDoubleMaxAbs,norm(sub(truth,closed)));
 if(delta===0){stats.zeroPairs++;if(norm(nf[i].C)>0)stats.naiveZeroNonzero++;if(norm(sf[i].C)>0)stats.stableZeroNonzero++;}
 else{stats.naiveCMaxRel=Math.max(stats.naiveCMaxRel,norm(sub(nf[i].C,truth))/n);stats.stableCMaxRel=Math.max(stats.stableCMaxRel,norm(sub(sf[i].C,truth))/n);stats.nonzeroPhysicalCoupling=Math.max(stats.nonzeroPhysicalCoupling,n);}
 }
 const L=z(12,12);for(let i=0;i<12;i++){const s=i<3||i>=9?sigma:i<6?.01:.7;for(let j=0;j<=i;j++)L[i][j]=s*(i===j?1:rand()*.25);}
 const P=cast(mm(L,tr(L)),f),truth=rel(cov(P,G(...ref),id)),pN=rel(cov(P,G(...nf),f)),pS=rel(cov(P,G(...sf),f)),pO=rel(cov(P,G(ref[0],ref[1],true),id)),den=norm(truth);
 stats.cases++;stats.stablePMaxAbs=Math.max(stats.stablePMaxAbs,norm(sub(pS,truth)));
 if(den===0){stats.zeroCPhysicalMax=Math.max(stats.zeroCPhysicalMax,norm(pN));if(norm(pS)!==0)throw Error("zero relative covariance lost");}
 else{const en=norm(sub(pN,truth))/den,es=norm(sub(pS,truth))/den;stats.naivePMaxRel=Math.max(stats.naivePMaxRel,en);stats.stablePMaxRel=Math.max(stats.stablePMaxRel,es);stats.omitCMaxRel=Math.max(stats.omitCMaxRel,norm(sub(pO,truth))/den);if(en>.01)stats.naivePOver1pct++;if(es>.01)stats.stablePOver1pct++;}
}
if(stats.stableZeroNonzero||stats.stablePOver1pct||stats.stableCMaxRel>1e-5||stats.closedDoubleMaxAbs>1e-12||!stats.naivePOver1pct||stats.omitCMaxRel<.9)throw Error(JSON.stringify(stats));
return stats;
}
console.log(JSON.stringify(run(),null,2));
