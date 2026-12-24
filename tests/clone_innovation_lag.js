// 085: host-only synthetic scalar lag-pair diagnostic. Node.js, no dependencies.
function experiment() {
  "use strict";
  let checks=0;
  function check(b){checks++;if(!b)throw Error("check "+checks);}
  class Lag {
    constructor(){this.reset();}
    reset(){this.prev=null;this.n=0;this.mx=0;this.my=0;this.xx=0;this.yy=0;this.xy=0;}
    breakChain(){this.prev=null;}
    push(epoch,basis,ref,obs,z){
      if(!Number.isFinite(z)||Math.abs(z)>32||!Number.isSafeInteger(ref)||!Number.isSafeInteger(obs)||obs<=ref){this.breakChain();return false;}
      const p=this.prev;
      this.prev={epoch,basis,ref,obs,z};
      if(!p||p.epoch!==epoch||p.basis!==basis||p.obs!==ref||p.obs-p.ref!==obs-ref)return false;
      if(this.n>=4096)return false;
      const x=p.z,y=z; ++this.n;
      const dx=x-this.mx,dy=y-this.my;
      this.mx+=dx/this.n;this.my+=dy/this.n;
      this.xx+=dx*(x-this.mx);this.yy+=dy*(y-this.my);this.xy+=dx*(y-this.my);
      return true;
    }
    rho(){return this.n>=2&&this.xx>0&&this.yy>0?this.xy/Math.sqrt(this.xx*this.yy):null;}
  }
  function batch(a){let x=0,y=0;for(const p of a){x+=p[0];y+=p[1];}x/=a.length;y/=a.length;let xx=0,yy=0,xy=0;for(const p of a){const dx=p[0]-x,dy=p[1]-y;xx+=dx*dx;yy+=dy*dy;xy+=dx*dy;}return xy/Math.sqrt(xx*yy);}
  let state=0x53be7a11;
  function u(){state^=state<<13;state^=state>>>17;state^=state<<5;return ((state>>>0)+.5)/4294967296;}
  function gauss(){return Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());}
  const output=[];
  for(const f of [0,.5,1]){
    let sums=[0,0,0],pairs=[0,0,0],maxDiff=0;
    for(let trial=0;trial<64;trial++){
      const full=new Lag(),drop=new Lag(),gated=new Lag(),a=[];
      let last=0,e=gauss();
      for(let k=1;k<=600;k++){
        const en=gauss(),z=(Math.sqrt(f)*(en-e)+Math.sqrt(2*(1-f)+.0225)*gauss())/Math.sqrt(2.0225);
        e=en;
        if(full.push(1,1,k-1,k,z))a.push([last,z]);
        last=z;
        if(k%7===0)drop.breakChain();else drop.push(1,1,k-1,k,z);
        if(Math.abs(z)>1)gated.breakChain();else gated.push(1,1,k-1,k,z);
      }
      check(full.n===599);check(drop.n===429);
      const delta=Math.abs(full.rho()-batch(a));maxDiff=Math.max(maxDiff,delta);check(delta<1e-12);
      [full,drop,gated].forEach((v,i)=>{sums[i]+=v.rho();pairs[i]+=v.n;});
    }
    const rho=sums.map(x=>x/64),theory=-f/2.0225;
    check(Math.abs(rho[0]-theory)<.025);check(Math.abs(rho[1]-theory)<.025);
    output.push({f,theory,rho,meanPairs:pairs.map(x=>x/64),maxDiff});
  }
  const l=new Lag();
  check(!l.push(1,1,0,1,1));check(l.push(1,1,1,2,2));
  check(!l.push(1,1,3,4,3));check(!l.push(2,1,4,5,4));check(!l.push(2,2,5,6,5));
  check(!l.push(2,2,6,8,6));check(!l.push(2,2,8,10,NaN));check(!l.push(2,2,10,12,2));
  check(!l.push(2,2,12,14,33));check(!l.push(2,2,14,16,1));check(l.n===1);l.reset();
  for(let k=1;k<=5000;k++)l.push(1,1,k-1,k,k%5);
  check(l.n===4096);check(Number.isFinite(l.rho()));l.reset();check(l.rho()===null);
  return {checks,output};
}
console.log(JSON.stringify(experiment(),null,2));
