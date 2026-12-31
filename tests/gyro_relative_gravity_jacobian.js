// #253: gravity observation Jacobian in 9-state relative coordinates, linear Monte Carlo.
// Run: node tests/gyro_relative_gravity_jacobian.js
console.log(JSON.stringify((function experiment(){
 const id=x=>x,f=Math.fround,z=(n,m)=>Array.from({length:n},()=>Array(m).fill(0)),I=n=>z(n,n).map((r,i)=>r.map((_,j)=>+(i===j))),T=a=>a[0].map((_,j)=>a.map(r=>r[j])),sc=(a,s)=>a.map(r=>r.map(x=>x*s)),add=(a,b,F=id)=>a.map((r,i)=>r.map((x,j)=>F(x+b[i][j]))),sub=(a,b)=>add(a,sc(b,-1)),cast=(a,F)=>a.map(r=>r.map(F)),norm=a=>Math.hypot(...a.flat()),put=(a,b,i,j)=>b.forEach((r,k)=>r.forEach((x,l)=>a[i+k][j+l]=x)),col=v=>v.map(x=>[x]);
 function mm(a,b,F=id){return a.map(r=>b[0].map((_,j)=>{let s=0;for(let k=0;k<r.length;k++)s=F(s+F(r[k]*b[k][j]));return s}))}
 const cov=(P,A,F=id)=>mm(mm(A,P,F),T(A),F);
 const skew=([x,y,w])=>[[0,-w,y],[w,0,-x],[-y,x,0]],cross=(a,b)=>mm(skew(a),col(b)).flat(),unit=a=>a.map(x=>x/Math.hypot(...a));
 function exp(v){const a=Math.hypot(...v),K=skew(v);return a<1e-14?I(3):add(add(I(3),sc(K,-Math.sin(a)/a)),sc(mm(K,K),2*Math.sin(a/2)**2/a**2))}
 function inv2(A,F){let d=F(F(A[0][0]*A[1][1])-F(A[0][1]*A[1][0]));if(!(d>0))throw Error("innovation invalid");return [[F(A[1][1]/d),F(-A[0][1]/d)],[F(-A[1][0]/d),F(A[0][0]/d)]]}
 function filter(P,H,sigma,F=id){P=cast(P,F);H=cast(H,F);const V=sc(I(2),sigma*sigma),S=add(cov(P,H,F),V,F),Si=inv2(S,F),K=mm(mm(P,T(H),F),Si,F),A=add(I(9),sc(mm(K,H,F),-1),F);return {K,Si,P:add(cov(P,A,F),cov(V,K,F),F)}}
 let seed=2532027;function u(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed+.5)/4294967296}function gaussian(){return Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u())}
 let out={conditions:0,samples:0,maxGauge:0,maxGaugeGainChange:0,maxFiniteDiff:0,maxAbsPosteriorDifference:0,maxFp32TiltCovDifference:0,priorTilt2:0,correctTilt2:0,wrongTilt2:0,correctNis:0,wrongNis:0,correctNees:0,wrongNees:0,correctGate:0,wrongGate:0,groups:{}};
 const deg=180/Math.PI;
 for(let k=0;k<12;k++)for(let sr of [0.0001,0.001,0.01])for(let sa of [.02,.08]){
  let Rref=exp([.9*Math.sin(k+1),.7*Math.cos(k*.7),.4*k]),M=exp([.5*Math.cos(k),.8*Math.sin(k*.4),.3*k]),R=mm(M,Rref),g=mm(R,col([0,0,1])).flat(),gr=mm(Rref,col([0,0,1])).flat();
  let t=unit(cross(g,Math.abs(g[0])<.8?[1,0,0]:[0,1,0])),B=[t,cross(g,t)],D=mm(B,skew(g)),H=z(2,9),wrong=z(2,9),A=I(9);put(A,M,0,6);put(H,D,0,0);put(H,mm(D,M),0,6);put(wrong,D,0,0);
  let gauge=col([0,0,0,0,0,0,...gr]);out.maxGauge=Math.max(out.maxGauge,norm(mm(H,gauge)));
  for(let j=0;j<3;j++){let v=[0,0,0];v[j]=1e-6;let fd=sc(mm(B,sub(mm(exp(v),col(g)),col(g))),1e6);out.maxFiniteDiff=Math.max(out.maxFiniteDiff,norm(sub(fd,D.map(row=>[row[j]]))))}
  let L=z(9,9);for(let j=0;j<3;j++){L[j][j]=sr*(1+.2*j);L[j+3][j+3]=.005;L[j+3][j]=.002;L[j+6][j+6]=sa*(1+.1*j);L[j+6][j]=.2*sa}
  const P=mm(L,T(L)),sigma=.004,p=filter(P,H,sigma),q=filter(P,H,sigma,f),w=filter(P,wrong,sigma),a=filter(cov(P,A),wrong,sigma),gaugeP=add(P,sc(mm(gauge,T(gauge)),.09)),pg=filter(gaugeP,H,sigma);
  out.maxGaugeGainChange=Math.max(out.maxGaugeGainChange,norm(sub(pg.K,p.K)));
  out.maxAbsPosteriorDifference=Math.max(out.maxAbsPosteriorDifference,norm(sub(cov(p.P,A),a.P))/norm(a.P));
  const pc=cov(p.P,H),qc=cov(q.P,H),wc=cov(w.P,H);out.maxFp32TiltCovDifference=Math.max(out.maxFp32TiltCovDifference,norm(sub(qc,pc))/norm(pc));
  const pi=inv2(pc,id),wi=inv2(wc,id),key=String(sr),group=out.groups[key]??={n:0,c:0,w:0,cnis:0,wnis:0};
  for(let j=0;j<256;j++){const x=mm(L,col(Array.from({length:9},gaussian))),y=add(mm(H,x),col([sigma*gaussian(),sigma*gaussian()])),e0=mm(H,x),ec=mm(H,sub(x,mm(q.K,y,f))),ew=mm(H,sub(x,mm(w.K,y))),cn=mm(mm(T(y),q.Si),y)[0][0],wn=mm(mm(T(y),w.Si),y)[0][0],ce=mm(mm(T(ec),pi),ec)[0][0],we=mm(mm(T(ew),wi),ew)[0][0];
   out.priorTilt2+=norm(e0)**2;out.correctTilt2+=norm(ec)**2;out.wrongTilt2+=norm(ew)**2;out.correctNis+=cn;out.wrongNis+=wn;out.correctNees+=ce;out.wrongNees+=we;out.correctGate+=+(cn>5.991464547);out.wrongGate+=+(wn>5.991464547);out.samples++;group.n++;group.c+=norm(ec)**2;group.w+=norm(ew)**2;group.cnis+=cn;group.wnis+=wn}
  out.conditions++;
 }
 for(let key of ["prior","correct","wrong"])out[key+"TiltRMSEDeg"]=Math.sqrt(out[key+"Tilt2"]/out.samples)*deg;
 for(let key of ["correctNis","wrongNis","correctNees","wrongNees"])out[key]/=out.samples;
 for(let g of Object.values(out.groups)){g.correctRMSEDeg=Math.sqrt(g.c/g.n)*deg;g.wrongRMSEDeg=Math.sqrt(g.w/g.n)*deg;g.correctMeanNis=g.cnis/g.n;g.wrongMeanNis=g.wnis/g.n}
 if(out.maxGauge>1e-12||out.maxGaugeGainChange>1e-10||out.maxFiniteDiff>1e-6||out.maxAbsPosteriorDifference>1e-10||out.maxFp32TiltCovDifference>1e-3||Math.abs(out.correctNis-2)>.1||Math.abs(out.correctNees-2)>.1||out.correctTiltRMSEDeg>=out.wrongTiltRMSEDeg)throw Error(JSON.stringify(out));
 return out;
})(),null,2));
