// 028: deterministic host thought experiment; not firmware or a hardware benchmark.
function runPatchHaloModel() {
  const W=160,H=120, S=8, R=2, N=16, quota=4;
  let seed=1234567;
  function rnd(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed>>>24;}
  function image(){return Uint8Array.from({length:W*H},rnd);}
  function crop(img,w,x,y,n){const a=new Uint8Array(n*n);for(let j=0;j<n;j++)for(let i=0;i<n;i++)a[j*n+i]=img[(y+j)*w+x+i];return a;}
  function paste(img,w,x,y,a,n){for(let j=0;j<n;j++)for(let i=0;i<n;i++)img[(y+j)*w+x+i]=a[j*n+i];}
  function sad(ref,rw,rx,ry,dst,dw,dh,px,py,r){
    let gx=0,gy=0;
    if(px<r||py<r||px>dw-S-r||py>dh-S-r)return {status:"invalid",count:0};
    for(let j=0;j<S;j++)for(let i=0;i<S;i++){
      const k=(ry+j)*rw+rx+i;
      if(i)gx+=Math.abs(ref[k]-ref[k-1]);
      if(j)gy+=Math.abs(ref[k]-ref[k-rw]);
    }
    if(gx<128||gy<128)return {status:"weak",count:0};
    let best=65535,second=65535,x=0,y=0,count=0;
    for(let v=-r;v<=r;v++)for(let u=-r;u<=r;u++){
      let c=0;
      for(let j=0;j<S;j++)for(let i=0;i<S;i++)c+=Math.abs(ref[(ry+j)*rw+rx+i]-dst[(py+v+j)*dw+px+u+i]);
      count++;
      if(c<best){second=best;best=c;x=px+u;y=py+v;}else if(c<second)second=c;
    }
    const status=best>1920?"residual":second===best||second-best<64?"ambiguous":Math.abs(x-px)===r||Math.abs(y-py)===r?"edge":"ok";
    return {status,count,x,y,best,second};
  }
  function track(halo,dst,px,py,budget){
    let a=sad(halo,12,2,2,dst,W,H,px,py,2),count=a.count,retried=false;
    if(["edge","residual","ambiguous"].includes(a.status)&&budget.left>0){
      budget.left--;retried=true;a=sad(halo,12,2,2,dst,W,H,px,py,4);count+=a.count;
    }
    if(a.status!=="ok")return {status:a.status,count,retried};
    const b=sad(dst,W,a.x,a.y,halo,12,12,2,2,2);count+=b.count;
    return {status:b.status==="ok"&&b.x===2&&b.y===2?"ok":"reverse",count,retried,x:a.x,y:a.y,reverse:b};
  }
  function check(v,msg){if(!v)throw Error(msg);}
  let totals={frames:0,points:0,wideCorrect:0,wideWrong:0,wideCandidates:0,trackedCorrect:0,trackedWrong:0,trackedCandidates:0,retries:0,rejected:0,maxFrameCandidates:0,maxFrameRetries:0};
  const positions=Array.from({length:N},(_,i)=>[16+(i%4)*34,12+Math.floor(i/4)*24]);
  for(let dy=-3;dy<=3;dy++)for(let dx=-3;dx<=3;dx++){
    const ref=image(),dst=image();
    for(let y=0;y<H;y++)for(let x=0;x<W;x++){
      const xx=x+dx,yy=y+dy;if(xx>=0&&xx<W&&yy>=0&&yy<H)dst[yy*W+xx]=ref[y*W+x];
    }
    const budget={left:quota};let fc=0;
    totals.frames++;
    positions.forEach(([x,y],i)=>{
      const ex=i<10?(i%3)-1:(i%2?2:3),ey=i<10?((i+1)%3)-1:0;
      const px=x+dx+ex,py=y+dy+ey,halo=crop(ref,W,x-R,y-R,12);
      const wide=sad(halo,12,2,2,dst,W,H,px,py,4);
      const tr=track(halo,dst,px,py,budget);
      totals.points++;totals.wideCandidates+=wide.count;totals.trackedCandidates+=tr.count;fc+=tr.count;
      if(wide.status==="ok"){if(wide.x===x+dx&&wide.y===y+dy)totals.wideCorrect++;else totals.wideWrong++;}
      if(tr.status==="ok"){if(tr.x===x+dx&&tr.y===y+dy)totals.trackedCorrect++;else totals.trackedWrong++;}else totals.rejected++;
      if(tr.retried)totals.retries++;
    });
    totals.maxFrameCandidates=Math.max(totals.maxFrameCandidates,fc);
    totals.maxFrameRetries=Math.max(totals.maxFrameRetries,quota-budget.left);
    check(fc<=N*50+quota*81,"frame budget violated");
  }
  check(totals.wideCorrect===784&&totals.wideWrong===0,"wide baseline");
  check(totals.trackedCorrect===686&&totals.trackedWrong===0&&totals.rejected===98,"quota accounting");
  // A wrong match can be cycle-consistent when an identical patch occurs elsewhere.
  const ref=image(),halo=crop(ref,W,30,30,12),dst=image();
  paste(dst,W,92,65,crop(halo,12,2,2,8),8);
  const repeated=track(halo,dst,92,65,{left:0});
  check(repeated.status==="ok"&&repeated.x===92&&repeated.y===65,"cycle-consistent wrong match");
  // Destination patch resembles a neighboring old location more than the original.
  const ramp=new Uint8Array(144);
  for(let j=0;j<12;j++)for(let i=0;i<12;i++)ramp[j*12+i]=20+i*8+j*10+((i*7+j*3)%5);
  const dst2=image();paste(dst2,W,70,50,crop(ramp,12,3,2,8),8);
  const reverse=track(ramp,dst2,70,50,{left:0});
  check(reverse.status==="reverse"&&reverse.reverse.x===3&&reverse.reverse.y===2,"reverse rejection");
  const flat=new Uint8Array(144).fill(100);
  check(track(flat,dst,70,50,{left:4}).status==="weak","flat patch rejection");
  check(track(halo,dst,0,0,{left:4}).status==="invalid","boundary rejection");
  return {totals,repeated:{status:repeated.status,x:repeated.x,y:repeated.y},reverse:{status:reverse.status,backX:reverse.reverse.x,backY:reverse.reverse.y},limits:{haloBytes:N*144,plainBytes:N*64,frameBytes:W*H,worstCandidates:N*50+quota*81,worstComparisons:(N*50+quota*81)*64}};
}
console.log(JSON.stringify(runPatchHaloModel(), null, 2));
