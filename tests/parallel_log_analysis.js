// Host-only, single-boot diagnostics. No target code or real log data.
'use strict';
function analyze(input, image) {
  // A single boot capture only. All count bounds refer to nominal reporting windows.
  const fail=m=>{throw new Error(m);};
  if (!input.endsWith("\n")) fail("capture ends in partial line");
  const fields={
    imu:["accepted_g","accepted_a"],timing:["pub","pub_fresh","pub_skipped"],
    camera:["valid","invalid","missing","bad_timestamp"],shared:["published","failed"],
    patch_diag:["empty","reject","seed","no_obs","candidate","obs","sad_candidates_total"],
    map_diag:["invalid","spread","singular","gate","candidate","expired"],
    robust_diag:["calls","fit_sum"],image_probe:["polls","empty","duplicate","stale","bad","scans","on_time"]
  };
  const required=Object.keys(fields).filter(k=>image||k!=="image_probe");
  const groups=Object.fromEntries(Object.keys(fields).map(k=>[k,[]]));
  let control=null, request=null, start=null, lastLogger=-1, line=0;
  function nat(o,k){const s=o[k];if(!/^\d+$/.test(s??"")||!Number.isSafeInteger(Number(s)))fail("invalid "+k+" at "+line);return Number(s);}
  for(const raw of input.split(/\r?\n/)){
    line++; const a=raw.trim().split(/\s+/);let kind=a[0];
    if(kind.startsWith("window_start_us="))kind="imu";
    else a.shift();
    if(kind==="ctrl_probe_invalid"||kind==="ctrl_probe_request_rejected")fail(kind);
    if(!Object.hasOwn(fields,kind)&&!["ctrl_probe_final","ctrl_probe_start","ctrl_probe_request","logger"].includes(kind))continue;
    const o={};for(const token of a){const i=token.indexOf("=");if(i<=0)fail("malformed "+kind+" at "+line);const k=token.slice(0,i);if(Object.hasOwn(o,k))fail("duplicate field "+k);o[k]=token.slice(i+1);}
    if(kind==="logger"){
      for(const k of ["queue_drop_total","format_drop_total","short_write_total"])if(nat(o,k)!==0)fail("logger loss: "+k);
      lastLogger=line;continue;
    }
    if(kind==="ctrl_probe_request"){if(request||o.mode!=="async"||nat(o,"operator_confirmed")!==1)fail("invalid/repeated request");request={t:nat(o,"now_us"),line};continue;}
    if(kind==="ctrl_probe_start"){if(start||nat(o,"created")!==1||nat(o,"slots")!==10000||nat(o,"period_us")!==1000||nat(o,"demand_chunks")!==4)fail("invalid/repeated start");start={line};continue;}
    if(kind==="ctrl_probe_final"){
      if(control)fail("multiple control finals");
      const first=nat(o,"first_us"),slots=nat(o,"slots"),ontime=nat(o,"ontime"),miss=nat(o,"miss"),skip=nat(o,"skip"),chunks=nat(o,"chunks");
      if(slots!==10000||ontime+miss+skip!==slots||chunks<4*ontime||chunks>4*(ontime+miss)||nat(o,"stop")!==0)fail("bad control accounting");
      const end=first+slots*1000;if(!Number.isSafeInteger(end))fail("bad end");
      control={first,end,slots,ontime,miss,skip,chunks,deadline_rate:ontime/slots,response_max_us:nat(o,"response_max_us"),line};continue;
    }
    const row={start:nat(o,"window_start_us"),end:nat(o,"window_end_us"),line};
    if(row.end<=row.start)fail("nonpositive window");
    if("interval_us" in o&&nat(o,"interval_us")!==row.end-row.start)fail("interval mismatch");
    for(const k of fields[kind])row[k]=nat(o,k);
    if(kind==="imu")row.mode=o.mode;
    if(kind==="timing") {row.mode_changes=nat(o,"mode_changes");if(row.pub_fresh>row.pub)fail("fresh exceeds pub");}
    if(kind==="map_diag"&&row.expired>row.candidate)fail("expired exceeds candidate");
    if(kind==="image_probe"&&(row.polls!==row.empty+row.duplicate+row.stale+row.bad+row.scans||row.on_time>row.scans))fail("image partition");
    groups[kind].push(row);
  }
  if(!control||!request||!start||request.t>control.first||request.line>=start.line||start.line>=control.line)fail("missing or inconsistent control markers");
  if(!image&&groups.image_probe.length)fail("unexpected image probe");
  const out={control,counts:{},warnings:[]};let lastUsed=control.line;
  for(const k of required){
    const all=groups[k]; // source-local order must survive; sorting would mask reboot/reorder
    for(let i=1;i<all.length;i++)if(all[i].start<all[i-1].end)fail("overlap/reorder "+k);
    const rows=all.filter(r=>r.end>control.first&&r.start<control.end);
    let cursor=control.first;
    const b=Object.fromEntries(fields[k].map(f=>[f,{lo:0,hi:0}]));
    for(const r of rows){
      if(r.start>cursor)fail("gap "+k);cursor=r.end;lastUsed=Math.max(lastUsed,r.line);
      if(k==="imu"&&r.mode!=="async")fail("not async");
      if(k==="timing"&&r.mode_changes!==0)fail("mode change");
      for(const f of fields[k]){b[f].hi+=r[f];if(r.start>=control.first&&r.end<=control.end)b[f].lo+=r[f];if(!Number.isSafeInteger(b[f].hi))fail("count overflow");}
    }
    if(cursor<control.end)fail("incomplete "+k);
    out.counts[k]=b;
  }
  if(lastLogger<=lastUsed)fail("need trailing zero-loss logger after all required rows");
  out.warnings.push("Nominal reporting-window attribution only; not exact event timestamps or proof of no host serial loss. One boot and operator-confirmed steady state required.");
  return out;
}

function compare(a,b){
  const d={};for(const k of Object.keys(a.counts))if(b.counts[k])for(const f of Object.keys(a.counts[k])){
    const x=a.counts[k][f],y=b.counts[k][f];d[k+"."+f]={lo:y.lo-x.hi,hi:y.hi-x.lo};
  }
  return {count_delta:d,control_deadline_rate_delta:b.control.deadline_rate-a.control.deadline_rate};
}

function selfTest(){
  let n=0;const check=x=>{n++;if(!x)throw Error("assert "+n);};
  function fixture(phase,image=true){
    const first=2000000+phase,end=first+10000000;
    const rows=[
      "ctrl_probe_request now_us="+(first-2000)+" mode=async operator_confirmed=1",
      "ctrl_probe_start created=1 slots=10000 period_us=1000 demand_chunks=4"
    ];
    const payloads={
      imu:"mode=async accepted_g=200 accepted_a=100",
      timing:"pub=100 pub_fresh=99 pub_skipped=0 mode_changes=0",
      camera:"valid=10 invalid=0 missing=0 bad_timestamp=0",
      shared:"published=10 failed=0",
      patch_diag:"empty=0 reject=0 seed=0 no_obs=0 candidate=10 obs=10 sad_candidates_total=8000",
      map_diag:"invalid=0 spread=0 singular=0 gate=0 candidate=10 expired=1",
      robust_diag:"calls=10 fit_sum=50",
      image_probe:"polls=10 empty=0 duplicate=1 stale=0 bad=0 scans=9 on_time=8"
    };
    for(let s=1000000;s<=end;s+=1000000)for(const [k,p] of Object.entries(payloads)){
      if(k==="image_probe"&&!image)continue;
      rows.push((k==="imu"?"":k+" ")+"window_start_us="+s+" window_end_us="+(s+1000000)+" "+p);
    }
    rows.push("ctrl_probe_final first_us="+first+" slots=10000 ontime=9980 miss=10 skip=10 chunks=39940 stop=0 response_max_us=1050");
    rows.push("logger queue_drop_total=0 format_drop_total=0 short_write_total=0");
    return rows.join("\n")+"\n";
  }
  for(let i=0;i<1000;i++){
    const phase=i*1000,a=analyze(fixture(phase),true),b=a.counts.camera.valid;
    check(b.lo===(phase?90:100)&&b.hi===(phase?110:100));
    let truth=0;for(let t=1050000;t<14000000;t+=100000)if(t>=a.control.first&&t<a.control.end)truth++;
    check(b.lo<=truth&&truth<=b.hi);
    check(a.control.deadline_rate===0.998);
  }
  const f=fixture(250000),a=analyze(fixture(250000,false),false),b=analyze(f,true);
  const delta=compare(a,b).count_delta["camera.valid"];check(delta.lo===-20&&delta.hi===20);
  const bad=[
    f.replace(/^camera window_start_us=5000000.*\n/m,""),
    f.replace(/^(camera window_start_us=5000000.*\n)/m,"$1$1"),
    f.replace("queue_drop_total=0","queue_drop_total=1"),
    f.replace(/^logger.*\n/m,""),
    f.replace("skip=10","skip=11"),
    f.replace("scans=9","scans=8"),
    f.replace("mode_changes=0","mode_changes=1").replace(/timing window_start_us=2000000[^\n]+/m,x=>x.replace("mode_changes=0","mode_changes=1")),
    f.replace("stop=0","stop=1"),
    f.slice(0,-1),
    f.replace(/^ctrl_probe_request.*\n/m,""),
    f.replace("created=1","created=0"),
    f.replace("on_time=8","on_time=11")
  ];
  for(const v of bad){let threw=false;try{analyze(v,true)}catch(e){threw=true;}check(threw);}
  return n;
}

if(require.main===module){
  try {
    const args=process.argv.slice(2);
    if(args.length===1 && args[0]==='--self-test') console.log('parallel log analysis PASS',selfTest());
    else if(args.length===2){const fs=require('fs');const a=analyze(fs.readFileSync(args[0],'utf8'),false),b=analyze(fs.readFileSync(args[1],'utf8'),true);console.log(JSON.stringify({baseline:a,image:b,comparison:compare(a,b)},null,2));}
    else throw Error('usage: node tests/parallel_log_analysis.js --self-test OR baseline.log image.log');
  } catch(e){console.error(e.message);process.exitCode=1;}
}
module.exports={analyze,compare,selfTest};
