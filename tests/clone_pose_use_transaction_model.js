// Independent integer timing/event model; not execution of the C++ header.
function run(){
  let cases=0,prepared=0,accepted=0,advance=0,bad=0;
  let withoutDeadline=0,withoutRevision=0,withoutOwner=0,withoutTicket=0;
  for(const t of [1000n,1000000n,(1n<<64n)-1001n])
  for(const age of [30n,80n,150n])
  for(const thermal of [30n,90n,150n])
  for(const slack of [0n,20n,60n])
  for(let event=0;event<8;event++)
  for(const delta of [-1n,0n,1n,20n,60n,61n]){
    cases++;
    const p=t+20n,u=p+slack,now=p+delta;
    const ready=u-t<=age&&u-(t-10n)<=thermal;
    if(!ready)continue;
    prepared++;
    const owner=event!==4,revision=event!==5&&event!==6;
    const retained=event!==2&&event!==3&&event!==7;
    const fresh=now>=t&&now-t<=age&&now-(t-10n)<=thermal;
    const deadline=now>=p&&now<=u;
    const ok=owner&&revision&&retained&&fresh&&deadline;
    const expected=(event===0||event===1)&&delta>=0n&&delta<=slack;
    if(ok!==expected)bad++;
    if(ok){accepted++;if(event===1)advance++;}
    if(!expected){
      withoutDeadline+=Number(owner&&revision&&retained&&fresh);
      withoutRevision+=Number(owner&&retained&&fresh&&deadline);
      withoutOwner+=Number(revision&&retained&&fresh&&deadline);
      withoutTicket+=Number(owner&&revision&&fresh&&deadline);
    }
  }
  if(bad||!advance)throw Error("model regression");
  return {cases,prepared,accepted,advance,bad,withoutDeadline,withoutRevision,withoutOwner,withoutTicket};
}

console.log(JSON.stringify(run(),null,2));
