// Host synthetic model; no firmware integration. Run: node tests/clone_joseph_reset_model.js
function model(){
 const n=12; let seed=65001;
 const rnd=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;};
 const F=Math.fround, D=x=>x;
 const mat=(m,n,fn)=>Array.from({length:m},(_,i)=>Array.from({length:n},(_,j)=>fn(i,j)));
 const I=n=>mat(n,n,(i,j)=>+(i===j));
 const T=a=>mat(a[0].length,a.length,(i,j)=>a[j][i]);
 const mul=(a,b,f)=>mat(a.length,b[0].length,(i,j)=>{let s=0;for(let k=0;k<b.length;k++)s=f(s+f(a[i][k]*b[k][j]));return s;});
 const add=(a,b,f,sign=1)=>mat(a.length,a[0].length,(i,j)=>f(a[i][j]+sign*b[i][j]));
 const sym=(a,f)=>mat(a.length,a.length,(i,j)=>f(f(a[i][j]+a[j][i])*.5));
 const maxabs=a=>Math.max(...a.flat().map(Math.abs));
 const minEig=a=>{a=a.map(r=>r.slice());for(let it=0;it<3000;it++){let p=0,q=1,m=0;for(let i=0;i<a.length;i++)for(let j=i+1;j<a.length;j++)if(Math.abs(a[i][j])>m){m=Math.abs(a[i][j]);p=i;q=j;}if(m<1e-13)break;
 const ang=.5*Math.atan2(2*a[p][q],a[q][q]-a[p][p]),c=Math.cos(ang),s=Math.sin(ang),u=a[p][p],v=a[q][q],w=a[p][q];
 for(let k=0;k<a.length;k++)if(k!==p&&k!==q){const x=a[k][p],y=a[k][q];a[k][p]=a[p][k]=c*x-s*y;a[k][q]=a[q][k]=s*x+c*y;}
 a[p][p]=c*c*u-2*s*c*w+s*s*v;a[q][q]=s*s*u+2*s*c*w+c*c*v;a[p][q]=a[q][p]=0;}
 return Math.min(...a.map((r,i)=>r[i]));};
 const cholSolve=(a,b,f)=>{const m=a.length,L=mat(m,m,()=>0);for(let i=0;i<m;i++)for(let j=0;j<=i;j++){let v=a[i][j];for(let k=0;k<j;k++)v=f(v-f(L[i][k]*L[j][k]));if(i===j){if(!(v>0))throw Error("innovation not SPD");L[i][j]=f(Math.sqrt(v));}else L[i][j]=f(v/L[j][j]);}
 const x=b.map(r=>r.slice());for(let col=0;col<x[0].length;col++){for(let i=0;i<m;i++){for(let j=0;j<i;j++)x[i][col]=f(x[i][col]-f(L[i][j]*x[j][col]));x[i][col]=f(x[i][col]/L[i][i]);}for(let i=m-1;i>=0;i--){for(let j=i+1;j<m;j++)x[i][col]=f(x[i][col]-f(L[j][i]*x[j][col]));x[i][col]=f(x[i][col]/L[i][i]);}}return x;};
 const skew=v=>[[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]];
 const jr=(v,f)=>{const t=Math.hypot(...v),W=skew(v),W2=mul(W,W,f);const a=t<1e-3?.5-t*t/24:(1-Math.cos(t))/(t*t),b=t<1e-3?1/6-t*t/120:(t-Math.sin(t))/(t*t*t);return mat(3,3,(i,j)=>f(f(+(i===j)-f(a*W[i][j]))+f(b*W2[i][j])));};
 const reset=(dx,f)=>{const G=I(n);for(const o of [0,6,9]){const J=jr(dx.slice(o,o+3).map(r=>r[0]),f);for(let i=0;i<3;i++)for(let j=0;j<3;j++)G[o+i][o+j]=J[i][j];}return G;};
 const update=(P,H,z,f,gate=Infinity)=>{const U=mul(P,T(H),f),S=sym(add(mul(H,U,f),I(H.length),f),f),sol=cholSolve(S,z,f);
 const nis=mul(T(z),sol,f)[0][0];if(!Number.isFinite(nis)||nis>gate)return {P,dx:mat(n,1,()=>0),accepted:false};
 const K=T(cholSolve(S,T(U),f)),dx=mul(K,z,f),A=add(I(n),mul(K,H,f),f,-1);
 const J=sym(add(mul(mul(A,P,f),T(A),f),mul(K,T(K),f),f),f),simple=sym(mul(A,P,f),f),G=reset(dx,f);
 return {P:sym(mul(mul(G,J,f),T(G),f),f),pre:J,simple,dx,accepted:true};};
 const qmul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
 const exp=v=>{const t=Math.hypot(...v),a=t===0?.5:Math.sin(t/2)/t;return [Math.cos(t/2),...v.map(x=>x*a)];};
 const log=q=>{const t=Math.hypot(...q.slice(1)),a=t===0?2:2*Math.atan2(t,q[0])/t;return q.slice(1).map(x=>x*a);};
 let checks=0;const check=(b,s)=>{checks++;if(!b)throw Error(s);};
 let maxReset=0,maxDiff=0,minJ=Infinity,minSimple=Infinity,maxGauge=0,negativeJ=0,negativeSimple=0;
 for(let it=0;it<600;it++){
 const r=1+it%3, gain=[1,30,300][Math.floor(it/3)%3], common=[.001,.01,.1][Math.floor(it/9)%3];
 // Same axes, current/observed share past increments. Cross-covariance from a latent factor, including bias.
 const L=mat(n,n,()=>0);
 for(let k=0;k<3;k++){L[k][k]=L[6+k][k]=L[9+k][k]=common;L[3+k][3+k]=.002;L[k][3+k]=.0002;L[9+k][3+k]=.0001;L[k][6+k]=L[9+k][6+k]=.003;L[k][9+k]=.001;}
 // Rotate the observation rows through a random dense linear combination; whitened row noise is I.
 const B=mat(r,3,()=>gain*(2*rnd()-1)),H=mat(r,n,(i,j)=>j>=6&&j<9?B[i][j-6]:j>=9?-B[i][j-9]:0),z=mat(r,1,()=>.2*(2*rnd()-1));
 const P=mul(L,T(L),D),Pf=P.map(row=>row.map(F)),Hf=H.map(row=>row.map(F)),zf=z.map(row=>row.map(F));
 const a=update(Pf,Hf,zf,F),b=update(Pf,Hf,zf,D);
 check(a.accepted,"accepted");const diff=maxabs(add(a.P,b.P,D,-1))/maxabs(b.P);maxDiff=Math.max(maxDiff,diff);check(diff<.001,"float covariance");
 const j=minEig(a.P),s=minEig(a.simple);minJ=Math.min(minJ,j);minSimple=Math.min(minSimple,s);if(j<0)negativeJ++;if(s<0)negativeSimple++;check(j>=-1e-7*maxabs(a.P),"PSD tolerance");
 const N=mat(n,3,(i,k)=>+(i%3===k&&(i<3||i>=6)));maxGauge=Math.max(maxGauge,maxabs(mul(H,N,D)));check(maxabs(mul(H,N,D))===0,"gauge HN");
 const reject=update(Pf,Hf,mat(r,1,()=>1000),F,12);check(!reject.accepted&&reject.P===Pf&&maxabs(reject.dx)===0,"gate atomic");
 const v=Array.from({length:3},()=>.4*(rnd()-.5)),qi=exp(v.map(x=>-x)),eps=1e-6;
 const num=mat(3,3,(i,j)=>{let vp=v.slice(),vm=v.slice();vp[j]+=eps;vm[j]-=eps;return (log(qmul(qi,exp(vp)))[i]-log(qmul(qi,exp(vm)))[i])/(2*eps);});
 const d=maxabs(add(num,jr(v,D),D,-1));maxReset=Math.max(maxReset,d);check(d<1e-8,"reset Jacobian");
 }
 // Deliberate scalar cancellation in binary32: update one state with very strong observation.
 const stress=[];
 for(const h of [1e2,1e3,1e4,1e5]){const p=F(1),S=F(F(h*h)+1),k=F(h/S),a=F(1-F(k*h)),simple=F(a*p),joseph=F(F(a*a*p)+F(k*k)),ref=1/(1+h*h);stress.push({h,simple,joseph,ref});check(Math.abs(joseph/ref-1)<.001,"Joseph scalar");}
 // Exact simultaneous clone: rank deficient P is valid, observation has no prior relative variance.
 const L=mat(n,6,(i,j)=>+(i<6?i===j:i%3===j));const P=mul(L,T(L),F),H=mat(3,n,(i,j)=>j===6+i?1:j===9+i?-1:0),z=mat(3,1,()=>.1);
 const a=update(P,H,z,F);check(maxabs(a.dx)===0&&maxabs(add(a.P,P,D,-1))===0,"identical clone");
 return {checks,maxReset,maxDiff,minJ,minSimple,negativeJ,negativeSimple,maxGauge,stress};
}
console.log(JSON.stringify(model(),null,2));
