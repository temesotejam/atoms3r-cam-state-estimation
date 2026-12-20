// Original host reference, not firmware. Run: node tests/imu_multirate_reference.js
'use strict';
function assert(ok, msg) { if (!ok) throw new Error(msg); }
const norm = a => Math.hypot(...a);
const cross = (a,b) => [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
function integrate(q,d) {
  const [w,x,y,z]=q, [a,b,c]=d;
  const p=[w-(x*a+y*b+z*c)/2,x+(w*a+y*c-z*b)/2,y+(w*b+z*a-x*c)/2,z+(w*c+x*b-y*a)/2];
  const n=norm(p); return p.map(v=>v/n);
}
function up(q) {
  const [w,x,y,z]=q;
  return [2*(x*z-w*y),2*(y*z+w*x),1-2*(x*x+y*y)];
}
const finite3 = v => v.length===3 && v.every(Number.isFinite);
class Tilt {
  constructor(q=[1,0,0,0],bias=[0,0,0],kp=2) {
    this.q=q.slice(); this.bias=bias.slice(); this.kp=kp;
    this.tg=null; this.ta=null; this.valid=true; this.corrections=0;
  }
  gyro(t,w) {
    if (!this.valid || !Number.isFinite(t) || !finite3(w) || (this.tg!==null && t<=this.tg)) return false;
    if (this.tg===null) { this.tg=t; return true; }
    const dt=(t-this.tg)*1e-6;
    if(dt>0.020000001) { this.valid=false; return false; }
    this.q=integrate(this.q,w.map((v,i)=>(v-this.bias[i])*dt));
    this.tg=t; return true;
  }
  accel(t,a) {
    // Strict co-timed reference: delayed observations need a separate history/replay implementation.
    if (!this.valid || t!==this.tg || this.tg===null || !finite3(a) || (this.ta!==null && t<=this.ta)) return false;
    const dt=this.ta===null?0:(t-this.ta)*1e-6; this.ta=t;
    const m=norm(a);
    if(dt<=0 || dt>0.020000001 || m<0.9 || m>1.1) return false;
    const e=cross(a.map(v=>v/m),up(this.q));
    this.q=integrate(this.q,e.map(v=>v*this.kp*dt)); this.corrections++; return true;
  }
}
const rad=d=>d*Math.PI/180, deg=r=>r*180/Math.PI;
const roll=q=>deg(Math.atan2(2*(q[0]*q[1]+q[2]*q[3]),1-2*(q[1]**2+q[2]**2)));
const pitch=q=>deg(Math.asin(Math.max(-1,Math.min(1,2*(q[0]*q[2]-q[3]*q[1])))));
const yaw=q=>deg(Math.atan2(2*(q[0]*q[3]+q[1]*q[2]),1-2*(q[2]**2+q[3]**2)));
function simulate(gyroHz,accelHz,seconds,q,a,w=[0,0,0],bias=[0,0,0]) {
  const f=new Tilt(q,bias); const stride=gyroHz/accelHz;
  assert(Number.isInteger(stride),'aligned sample grids only');
  for(let i=0;i<=gyroHz*seconds;i++){const t=i*1e6/gyroHz; f.gyro(t,w); if(i%stride===0)f.accel(t,a);}
  return f;
}
function run() {
  const q=[Math.cos(rad(10)),Math.sin(rad(10)),0,0];
  const a=simulate(400,400,2,q,[0,0,1]), b=simulate(400,200,2,q,[0,0,1]);
  assert(Math.abs(roll(a.q))<0.4 && Math.abs(roll(b.q))<0.4,'static convergence');
  assert(Math.abs(roll(a.q)-roll(b.q))<0.02,'elapsed-time gain invariance');
  assert(a.corrections===800 && b.corrections===400,'correction counts');
  const z=simulate(400,200,1,[1,0,0,0],[0,0,1],[0,0,rad(90)]);
  assert(Math.abs(yaw(z.q)-90)<0.001,'yaw integration');
  const drift=simulate(400,200,10,[1,0,0,0],[0,0,1],[0,0,rad(1)]);
  assert(Math.abs(yaw(drift.q)-10)<0.001,'yaw bias unobservable');
  const calibrated=simulate(400,200,10,[1,0,0,0],[0,0,1],[0,0,rad(1)],[0,0,rad(1)]);
  assert(Math.abs(yaw(calibrated.q))<1e-8,'known bias subtraction');
  const falseTilt=simulate(400,200,5,[1,0,0,0],[0.3,0,Math.sqrt(.91)]);
  assert(Math.abs(Math.abs(pitch(falseTilt.q))-deg(Math.asin(.3)))<.01,'norm-gate counterexample');
  const reject=simulate(400,200,2,[1,0,0,0],[0.4,0,1.2]);
  assert(reject.corrections===0 && Math.abs(pitch(reject.q))<1e-8,'norm reject');
  const f=new Tilt(); f.gyro(0,[0,0,0]); f.accel(0,[0,0,1]); f.gyro(2500,[0,0,0]);
  assert(f.accel(2500,[0,0,1]),'new accel');
  assert(!f.accel(2500,[0,0,1]) && !f.accel(0,[0,0,1]) && !f.gyro(2500,[0,0,0]),'duplicate or old sample');
  assert(!f.gyro(30000,[0,0,0]) && !f.valid && !f.gyro(32500,[0,0,0]),'gap latches invalid');
  for(const x of [a,b,z,drift,calibrated,falseTilt,reject]) assert(Math.abs(norm(x.q)-1)<1e-12,'unit quaternion');
  return {roll400:roll(a.q),roll200:roll(b.q),corrections:[a.corrections,b.corrections],yaw90:yaw(z.q),yawDrift:yaw(drift.q),yawCalibrated:yaw(calibrated.q),falsePitch:pitch(falseTilt.q),normRejected:reject.corrections,duplicateAndGap:'pass',normalization:'pass'};
}
console.log(JSON.stringify(run()));
