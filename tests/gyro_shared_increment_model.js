// #242: Shared nominal increment and transition A/B; FP32 model, not production.
function experiment(){
"use strict";
const f=Math.fround, add=(a,b)=>f(a+b), sub=(a,b)=>f(a-b), mul=(a,b)=>f(a*b), div=(a,b)=>f(a/b);
const dot=(a,b)=>add(add(mul(a[0],b[0]),mul(a[1],b[1])),mul(a[2],b[2]));
const cross=(a,b)=>[sub(mul(a[1],b[2]),mul(a[2],b[1])),sub(mul(a[2],b[0]),mul(a[0],b[2])),sub(mul(a[0],b[1]),mul(a[1],b[0]))];
const eye=()=>[1,0,0,0,1,0,0,0,1], zero=()=>Array(9).fill(0);
const skew=v=>[0,-v[2],v[1],v[2],0,-v[0],-v[1],v[0],0];
function mm(a,b,fp){let c=zero();for(let i=0;i<3;i++)for(let j=0;j<3;j++)for(let k=0;k<3;k++)c[3*i+j]=fp?add(c[3*i+j],mul(a[3*i+k],b[3*k+j])):c[3*i+j]+a[3*i+k]*b[3*k+j];return c;}
function plus(a,b,fp){return a.map((v,i)=>fp?add(v,b[i]):v+b[i]);}
function qmul(a,b,fp){let [w,x,y,z]=a,[c,d,e,g]=b;if(fp)return [sub(sub(sub(mul(w,c),mul(x,d)),mul(y,e)),mul(z,g)),sub(add(add(mul(w,d),mul(x,c)),mul(y,g)),mul(z,e)),add(add(sub(mul(w,e),mul(x,g)),mul(y,c)),mul(z,d)),add(sub(add(mul(w,g),mul(x,e)),mul(y,d)),mul(z,c))];return [w*c-x*d-y*e-z*g,w*d+x*c+y*g-z*e,w*e-x*g+y*c+z*d,w*g+x*e-y*d+z*c];}
function unit(q,fp){let n=fp?add(add(add(mul(q[0],q[0]),mul(q[1],q[1])),mul(q[2],q[2])),mul(q[3],q[3])):q.reduce((s,v)=>s+v*v,0);let r=fp?div(1,f(Math.sqrt(n))):1/Math.sqrt(n);return q.map(v=>fp?mul(v,r):v*r);}
function angle(a,b){let q=qmul([a[0],-a[1],-a[2],-a[3]],b,false);return 2*Math.atan2(Math.hypot(...q.slice(1)),Math.abs(q[0]))*180/Math.PI;}
function horner(t,c){let v=f(c[c.length-1]);for(let i=c.length-2;i>=0;i--)v=add(f(c[i]),mul(t,v));return v;}
function shared(w,dt){let v=w.map(x=>mul(x,dt)),t=dot(v,v),x=skew(v),a,b,c;
 if(t<.01){a=add(sub(1,div(t,6)),div(mul(t,t),120));b=add(sub(.5,div(t,24)),div(mul(t,t),720));c=add(sub(f(1/6),div(t,120)),div(mul(t,t),5040));}
 else{let u=f(Math.sqrt(t));a=div(f(Math.sin(u)),u);b=div(sub(1,f(Math.cos(u))),t);c=div(sub(u,f(Math.sin(u))),mul(t,u));}
 let A=zero(),B=zero();for(let i=0;i<3;i++)for(let j=0;j<3;j++){let k=3*i+j,id=+(i===j),xx=sub(mul(v[i],v[j]),mul(id,t));A[k]=add(sub(id,mul(a,x[k])),mul(b,xx));B[k]=mul(-dt,add(sub(id,mul(b,x[k])),mul(c,xx)));}
 let qc=horner(t,[1,-1/8,1/384,-1/46080,1/10321920]),qs=horner(t,[.5,-1/48,1/3840,-1/645120,1/185794560]);return {A,B,q:[qc,...v.map(x=>mul(qs,x))]};
}
function reference(w,dt){let v=w.map(x=>x*dt),theta=Math.hypot(...v),x=skew(v).map(y=>-y),A=eye(),J=eye(),term=eye();for(let k=1;k<=18;k++){term=mm(term,x,false).map(y=>y/k);A=plus(A,term,false);J=plus(J,term.map(y=>y/(k+1)),false);}return {A,B:J.map(y=>-dt*y),q:[Math.cos(theta/2),...v.map(y=>y*(theta?Math.sin(theta/2)/theta:.5))]};}
function separate(w,dt){let v=w.map(x=>mul(x,dt)),t=dot(v,v),u=f(Math.sqrt(t));let a,b;if(u<=f(.2)){a=horner(t,[.5,-1/24,1/720]);b=horner(t,[1/6,-1/120,1/5040]);}else{a=div(sub(1,f(Math.cos(u))),t);b=div(sub(u,f(Math.sin(u))),mul(t,u));}
 let q=unit([f(Math.cos(div(u,2))),...v.map(x=>mul(x,u===0?.5:div(f(Math.sin(div(u,2))),u)))],true);
 let B=zero();for(let j=0;j<3;j++){let e=[+(j===0),+(j===1),+(j===2)],c=cross(v,e),cc=cross(v,c);for(let i=0;i<3;i++)B[i*3+j]=mul(-dt,add(sub(e[i],mul(a,c[i])),mul(b,cc[i])));}
 return {q,B};}
function rotateJ(q,J){let out=zero(),v=q.slice(1).map(x=>-x);for(let j=0;j<3;j++){let x=[J[j],J[3+j],J[6+j]],h=cross(v,x).map(y=>mul(2,y)),c=cross(v,h);for(let i=0;i<3;i++)out[3*i+j]=add(add(x[i],mul(q[0],h[i])),c[i]);}return out;}
let seed=242;function rng(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;}
let rows=[],n=0;
for(let hz of [200,1000])for(let K of [4,8,16])for(let mode of ["rate20","stress"]){
 let row={hz,K,mode,blocks:400,steps:0,maxQshared:0,maxQseparate:0,maxJshared:0,maxJseparate:0,maxStepA:0,maxStepB:0};
 for(let z=0;z<row.blocks;z++){let Q=[1,0,0,0],S=Q.slice(),R=Q.slice(),J=zero(),L=zero(),M=zero();
 for(let k=0;k<K;k++){let dt=f((.8+.4*rng())/hz),w=[0,0,0].map(()=>f(40*rng()-20));if(mode==="stress"){let v=Math.hypot(...w),theta=.99*rng();w=w.map(x=>f(x/v*theta/dt));}
 let a=shared(w,dt),b=separate(w,dt),c=reference(w,dt);
 Q=unit(qmul(Q,a.q,true),true);S=unit(qmul(S,b.q,true),true);R=unit(qmul(R,c.q,false),false);
 J=plus(mm(a.A,J,true),a.B,true);L=plus(rotateJ(b.q,L),b.B,true);M=plus(mm(c.A,M,false),c.B,false);
 row.maxStepA=Math.max(row.maxStepA,...a.A.map((v,i)=>Math.abs(v-c.A[i])));row.maxStepB=Math.max(row.maxStepB,...a.B.map((v,i)=>Math.abs(v-c.B[i])));row.steps++;n++;
 }
 row.maxQshared=Math.max(row.maxQshared,angle(Q,R));row.maxQseparate=Math.max(row.maxQseparate,angle(S,R));
 row.maxJshared=Math.max(row.maxJshared,Math.hypot(...J.map((v,i)=>v-M[i])));row.maxJseparate=Math.max(row.maxJseparate,Math.hypot(...L.map((v,i)=>v-M[i])));
 }
 if(row.maxQshared>0.001||row.maxQseparate>0.001||row.maxJshared>1e-5||row.maxJseparate>1e-5)throw Error(JSON.stringify(row));rows.push(row);
}
const ref=(w,dt)=>reference(w,dt).q;
const wrong=[];
for(let hz of [200,1000]){let dt=1/hz;let midpoint=ref([10,10,0],dt),endpoint=ref([0,20,0],dt),split=qmul(ref([15,5,0],dt/2),ref([5,15,0],dt/2),false);wrong.push({hz,endpointDeg:angle(midpoint,endpoint),splitDeg:angle(midpoint,split),biasDeg:angle(midpoint,ref([9.5,10,0],dt))});}
return {n,rows,wrong};
}
console.log(JSON.stringify(experiment(),null,2));
