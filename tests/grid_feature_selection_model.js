// 035: deterministic host model; no camera or device timing.
function run(){
  const W=160,H=120,T=1600; let checks=0;
  function check(v,msg){if(!v)throw Error(msg);checks++}
  let state=123456789;
  function rand(){state=(Math.imul(state,1664525)+1013904223)>>>0;return state>>>24}
  const fixed=Array.from({length:16},(_,i)=>[16+i%4*34,12+Math.floor(i/4)*24]);
  const cells=Array.from({length:16},(_,i)=>Array.from({length:9},(_,j)=>[4+i%4*40+j%3*12,4+Math.floor(i/4)*30+Math.floor(j/3)*8]));
  function score(im,x,y){
    let a=0,b=0,c=0;
    for(let j=1;j<8;j+=2)for(let i=1;i<8;i+=2){
      const k=(y+j)*W+x+i,g=im[k]-im[k-1],h=im[k]-im[k-W];
      a+=g*g;b+=g*h;c+=h*h;
    }
    const d=a*c-b*b, tr=a+c, lambda=(tr-Math.hypot(a-c,2*b))/2;
    const pass=a>=T&&c>=T&&(a-T)*(c-T)>=b*b;
    check(pass===(lambda>=T-1e-7),"PSD gate");
    const rank=tr?d/tr:0;
    check(rank<=lambda+1e-7&&rank>=lambda/2-1e-7,"rank bound");
    return {pass,rank};
  }
  function select(im){
    const all=cells.flatMap((ps,cell)=>ps.map(([x,y])=>({x,y,cell,...score(im,x,y)})));
    const order=(a,b)=>b.rank-a.rank||a.y-b.y||a.x-b.x;
    const grid=cells.map((_,i)=>all.filter(p=>p.cell===i&&p.pass).sort(order)[0]).filter(Boolean);
    const global=all.filter(p=>p.pass).sort(order).slice(0,16);
    return {grid,global};
  }
  function match(ref,dst,x,y,px,py){
    let gx=0,gy=0;
    for(let j=0;j<8;j++)for(let i=0;i<8;i++){
      let k=(y+j)*W+x+i;
      if(i)gx+=Math.abs(ref[k]-ref[k-1]);
      if(j)gy+=Math.abs(ref[k]-ref[k-W]);
    }
    if(gx<128||gy<128)return null;
    let best=Infinity,second=Infinity,bx=0,by=0;
    for(let v=-2;v<=2;v++)for(let u=-2;u<=2;u++){
      let cost=0;
      for(let j=0;j<8;j++)for(let i=0;i<8;i++)cost+=Math.abs(ref[(y+j)*W+x+i]-dst[(py+v+j)*W+px+u+i]);
      if(cost<best){second=best;best=cost;bx=u;by=v}else if(cost<second)second=cost;
    }
    if(best>1920||second-best<64||Math.abs(bx)===2||Math.abs(by)===2)return null;
    return [px+bx,py+by];
  }
  const result={};
  for(const name of ["flat","diagonal_ramp","full_random","sparse_islands","clustered_islands","periodic_2px"]){
    const im=new Uint8Array(W*H).fill(100);
    if(name==="diagonal_ramp")for(let y=0;y<H;y++)for(let x=0;x<W;x++)im[y*W+x]=(x+y)%256;
    if(name==="full_random")for(let k=0;k<im.length;k++)im[k]=rand();
    if(name==="periodic_2px")for(let y=0;y<H;y++)for(let x=0;x<W;x++)im[y*W+x]=[0,100,180,230][(y%2)*2+x%2];
    if(name.endsWith("islands"))for(let i=0;i<(name==="sparse_islands"?16:2);i++){
      const chosen=name==="sparse_islands"?[cells[i][rand()%9]]:cells[i];
      for(const [x,y] of chosen)for(let j=0;j<8;j++)for(let k=0;k<8;k++)im[(y+j)*W+x+k]=rand();
    }
    const dst=new Uint8Array(W*H).fill(100);
    // Translation (+1,-1), prediction exactly the old position. All tested
    // candidates have at least 2px margins for the forward/reverse search.
    for(let y=1;y<H;y++)for(let x=0;x<W-1;x++)dst[(y-1)*W+x+1]=im[y*W+x];
    const s=select(im);
    const f=fixed.map(([x,y])=>({x,y,cell:Math.floor(y/30)*4+Math.floor(x/40),...score(im,x,y)}));
    function evaluate(ps){
      let correct=0,wrong=0;
      for(const p of ps){
        const m=match(im,dst,p.x,p.y,p.x,p.y);
        if(!m)continue;
        // Exact local reverse search (same original pixels as a 12x12 halo).
        const back=match(dst,im,m[0],m[1],p.x,p.y);
        if(!back||back[0]!==p.x||back[1]!==p.y)continue;
        if(m[0]===p.x+1&&m[1]===p.y-1)correct++;else wrong++;
      }
      return {selected:ps.length,quality:ps.filter(p=>p.pass).length,covered:new Set(ps.map(p=>p.cell)).size,correct,wrong};
    }
    const a=evaluate(f),b=evaluate(s.grid),c=evaluate(s.global);
    check(s.grid.length<=16&&new Set(s.grid.map(p=>p.cell)).size===s.grid.length,"grid");
    if(name==="flat"||name==="diagonal_ramp")check(b.selected===0,"rank-one reject");
    if(name==="full_random"||name==="sparse_islands")check(b.correct===16,"distributed tracks");
    if(name==="clustered_islands")check(b.covered===2&&c.covered===2&&b.selected===2&&c.selected===16,"cluster gate");
    if(name==="periodic_2px")check(b.correct===0&&b.wrong===0,"repetitive rejection");
    result[name]={fixed:a,grid:b,global:c};
  }
  return {checks,threshold:T,gradientSamplesPerFrame:144*16,result};
}
console.log(JSON.stringify(run(),null,2));
