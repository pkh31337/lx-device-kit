// SPDX-License-Identifier: Apache-2.0
import {ESPLoader,Transport} from 'esptool-js';
import {verifyBundle} from './verify.mjs';
import {inspect} from './install.mjs';

const $=id=>document.getElementById(id);
const label=(id,value)=>{$(id).textContent=value;};
const view=(id,visible)=>{$(id).hidden=!visible;};
const describe={
  base:'보드에 들어 있는 10초 시험음을 폰으로 가져옵니다. 배선은 필요 없습니다.',
  button:'전원을 빼고 GPIO6과 GND 사이에 버튼을 연결합니다. 눌러서 연결을 허용할 수 있습니다.',
  live:'보드의 합성음을 실시간으로 10초 동안 받습니다. 보드에서 먼저 승인하세요.',
  pdm:'등록을 마치고 버튼을 시험한 뒤 배선도를 따라 마이크를 연결합니다. USB 전원을 먼저 빼세요.'
};
let kit,port,transport,loader,permission,reader,serialLoop,expiry,consentTimer;
let busy=false,writing=false,approval='',closing=false;
const available=Boolean(navigator.serial && window.isSecureContext);
const chosen=()=>$('profile').value;
const fingerprint=s=>s.toUpperCase().match(/.{8}/g).join(' ');
function report(message='',error=false){
  label('notice',message);
  $('notice').classList.toggle('alert',error);
}
function controls(){
  const locked=busy || !!port;
  $('model').disabled=$('profile').disabled=locked;
  $('inspect').disabled=$('attach').disabled=locked || !available || !kit || !$('model').checked;
  $('flash').disabled=busy || !permission || !$('replace').checked;
  $('cancel').disabled=busy;
  for(const b of document.querySelectorAll('.back')) b.disabled=locked;
  for(const b of document.querySelectorAll('#console button')) b.disabled=busy || !reader;
  $('yes').disabled=busy || !reader || !approval || !$('match').checked;
  label('description',describe[chosen()]);
  view('ready',Boolean(permission) && !writing);
  view('console',!!reader);
  const pdm=chosen()==='pdm',button=pdm || chosen()==='button';
  view('microphone',pdm);
  view('wiring',button);
  view('buttonOnly',!pdm);
  view('micWires',pdm);
  view('counts',button);
  $('forget').disabled=busy || !reader || !!approval || !$('confirmForget').checked;
  $('confirmForget').disabled=!!approval;
  if(approval)$('confirmForget').checked=false;
}
function clearApproval(){
  clearTimeout(consentTimer);
  approval='';
  $('match').checked=false;
  view('consent',false);
  controls();
}
function clearPins(){
  clearApproval();
  label('phone','—');
  label('board','—');
}
function resetLab(){
  $('confirmForget').checked=false;
  $('localRevoke').open=false;
  $('microphone').open=false;
  $('name').value='';
  $('level').value=0;
  label('peak','입력 대기');
  label('presses','0');
  label('log','');
}
function reset(){
  clearTimeout(expiry);
  clearPins();
  $('replace').checked=false;
  permission=null;
  view('progress',false);
  controls();
}
function show(id){
  $('tone').pause();
  for(const name of ['start','demo','device'])view(name,name===id);
  window.scrollTo(0,0);
  if(id==='device'){
    report();reset();$('model').checked=false;controls();
  }
}
function stage(phase,fraction){
  const verb={check:'빈 영역 확인',write:'펌웨어 설치',verify:'설치 내용 대조'}[phase];
  const percent=Math.max(0,Math.min(100,Math.floor(100*fraction)));
  $('progress').value=percent;
  view('progress',true);
  $('progress').setAttribute('aria-label',verb);
  report(verb+' · '+percent+'%');
}
async function close(){
  closing=true;
  reset();
  try {
    if(reader){
      try{await reader.cancel();}catch{}
      await serialLoop;
    }
    if(transport){
      try{if(!writing && loader?.chip)await loader.after('hard_reset');}catch{}
      await transport.disconnect();
    } else if(port?.readable || port?.writable){
      await port.close();
    }
  } finally {
    resetLab();
    reader=null;serialLoop=null;transport=null;loader=null;port=null;
    label('log','');label('hint','처음 등록하는 보드라면 이 보드 연결 허용을 누르세요.');
    closing=false;controls();
  }
}
async function task(run){
  if(busy)return;
  busy=true;
  controls();
  try {
    await run();
  } catch(e) {
    const message={
      target:'칩, 플래시 용량 또는 보호 설정이 맞지 않습니다. 설치하지 않았습니다.',
      occupied:'기존 데이터나 다른 프로그램을 발견했습니다. 덮어쓰지 않았습니다.',
      approval:'설치 확인 시간이 지났습니다. 포트를 다시 선택하세요.',
      parts:'설치할 파일이 올바르지 않습니다. 신뢰하는 원본을 새로 열어 주세요.',
      read:'기존 데이터를 확인하지 못했습니다. 쓰기를 시작하지 않았습니다.',
      verify:'설치한 내용이 원본과 다릅니다. 사용을 중단하고 케이블과 복구 절차를 확인하세요.'
    }[e.message];
    report(message || (e.name==='NotFoundError'?'포트 선택을 취소했습니다.':
      writing?'설치 과정을 마치지 못했습니다. 연결과 설치 파일을 확인하세요.':
      '포트와 케이블을 확인하세요. 다른 프로그램에서 사용 중인 포트를 먼저 닫습니다.'),true);
    try{await close();}catch{}
  } finally {
    busy=false;
    writing=false;
    controls();
  }
}
async function pick(){
  if(!kit || !$('model').checked || port)throw Error('target');
  const candidate=await navigator.serial.requestPort({
    filters:[{usbVendorId:0x10c4,usbProductId:0xea60}]
  });
  const {usbVendorId,usbProductId}=candidate.getInfo();
  if(usbVendorId!==0x10c4 || usbProductId!==0xea60)throw Error('target');
  port=candidate;
}
async function probe(){
  await pick();
  report('보드와 기존 펌웨어를 확인하고 있습니다. 포트를 닫지 마세요.');
  transport=new Transport(port);
  loader=new ESPLoader({transport,baudrate:460800,terminal:{clean(){},write(){},writeLine(){}},debugLogging:false});
  await loader.main();
  const images=kit.images[chosen()];
  permission=await inspect(loader,images,f=>stage('check',f));
  $('replace').checked=false;
  view('progress',false);
  label('checked','ESP32-S3 · 16 MB · '+(permission.kind==='blank'?'설치 영역 비어 있음':'기존 LX 실습 보드')+
    ' · '+chosen()+' · '+Math.ceil(images.reduce((n,i)=>n+i.data.length,0)/1024)+' KiB');
  report('확인을 마쳤습니다. 2분 안에 설치를 시작하거나 포트를 닫으세요.');
  expiry=setTimeout(()=>task(async()=>{await close();report('설치 시간이 지나 포트를 닫았습니다.');}),120000);
}
async function flash(){
  if(!permission || !$('replace').checked)return;
  clearTimeout(expiry);
  writing=true;controls();
  await permission.install(true,stage);
  permission=null;
  await transport.disconnect();
  transport=loader=null;writing=false;
  reset();
  report('쓴 내용을 모두 다시 읽어 원본과 대조했습니다. USB 창을 열고 있습니다.');
  await openConsole();
}
function consent(type,message){
  clearApproval();
  approval=type;
  label('reason',message);
  view('consent',true);
  controls();
  consentTimer=setTimeout(()=>{
    clearApproval();
    label('hint','요청이 만료되었습니다. 폰을 분리한 뒤 다시 시작하세요.');
  },50000);
}
function line(text){
  if(!/^LX [^\u0000-\u001f\u007f-\u009f\u061c\u200b-\u200f\u2028-\u202e\u2066-\u2069\ufeff]{1,180}$/u.test(text))return;
  const pin=/^LX (board|phone) ([a-f0-9]{64})$/.exec(text);
  if(pin){
    clearApproval();
    if(pin[1]==='board')label('phone','—');
    label(pin[1],fingerprint(pin[2]));return;
  }
  const log=$('log');
  log.textContent=(log.textContent+text+'\n').slice(-3200);
  log.scrollTop=log.scrollHeight;
  if(text==='LX pairing window open for 90 seconds'){
    label('hint','90초 안에 앱의 기기 → 외부 기기 → 기기 찾기에서 LX로 시작하는 항목을 선택하세요. 끝의 문자는 신원 확인용이 아닙니다.');
  } else if(text.startsWith('LX compare BOTH')){
    label('hint','두 화면의 보드 지문과 폰 지문을 모두 대조하세요. 같다면 폰에서 먼저 승인하세요.');
  } else if(text.startsWith('LX if both match')){
    if($('board').textContent!=='—' && $('phone').textContent!=='—'){
      label('hint','두 지문을 끝까지 확인한 뒤 50초 안에 승인하세요. 하나라도 다르면 거절하세요.');
      consent('pair','보드와 폰 지문이 모두 같고 폰에서 이 요청을 승인했습니다.');
    }
  } else if(text.startsWith('LX live synthetic')){
    label('hint','등록한 폰에서 실시간 합성음을 요청했습니다.');
    consent('live','10초 동안 합성음을 보내도록 허용합니다.');
  } else if(text==='LX paired'){
    clearApproval();
    label('hint',chosen()==='live'?'등록했습니다. 앱에서 실시간 시험을 시작하세요.':'등록했습니다. 앱에서 10초 시험음을 폰으로 가져오세요.');
  } else if(text.startsWith('LX session result=') || text==='LX cancelled' || text==='LX pairing removed'){
    clearPins();
    label('hint',text==='LX pairing removed'?'이 보드의 폰 등록을 해제했습니다. 폰에서도 이전 등록을 지워 주세요.':
      '연결을 마쳤습니다. 폰에서 다시 연결하거나 여기서 포트를 닫을 수 있습니다.');
  } else if(text.startsWith('LX name=')){
    const state=/^LX name=(.{1,64}) paired=(\d) window=\d connected=(\d)$/.exec(text);
    if(state)label('hint',state[1]+' · '+(state[2]==='1'?'등록됨':'등록 전')+' · '+(state[3]==='1'?'폰 연결됨':'폰 연결 대기'));
  } else if(text==='LX GPIO6 pressed'){
    label('presses',String(Number($('presses').textContent)+1));
  } else if(text.startsWith('LX level ')){
    const level=/^LX level ([0-9]{1,5}) \/ 32768$/.exec(text);
    if(!level || Number(level[1])>32768)return;
    $('level').value=Number(level[1]);
    label('peak',level[1]+' / 32768');
  } else {
    const reply={
      'LX could not persist revocation':'보드에 등록 해제를 저장하지 못했습니다. 상태를 다시 확인하세요.',
      'LX transfer first or type clear':'임시 파일이 남았습니다. 폰으로 가져오거나 RAM 비우기를 누르세요.',
      'LX release button first':'버튼에서 손을 떼고 다시 시작하세요.',
      'LX no microphone in this image':'현재 펌웨어에는 마이크 실습이 없습니다.',
      'LX already paired. Use forget locally to switch.':'이미 등록한 폰에서 연결하세요. 다른 폰은 등록 해제 후 연결할 수 있습니다.',
      'LX disconnect first':'폰 연결을 먼저 끊으세요.',
      'LX name saved':'저장했습니다. 다시 연결한 뒤 새 이름을 확인하세요.',
      'LX disconnect, then use 1-64 UTF-8 bytes':'폰 연결을 끊고 한글 21자 또는 UTF-8 64바이트 이내로 입력하세요.',
      'LX run meter first':'먼저 소리 크기를 확인하세요.',
      'LX meter done, nothing saved':'크기 확인이 끝났습니다. 저장한 소리는 없습니다.',
      'LX pair first, then disconnect before capture':'등록을 마치고 폰 연결을 끊으세요.',
      'LX RAM WAV 3 s. Connect with the paired app within 5 minutes.':'3초를 RAM에 담았습니다. 5분 안에 등록한 폰을 연결하세요.',
      'LX cancelled or no signal':'버튼에서 손을 떼었거나 신호가 없습니다. 배선을 확인하세요.',
      'LX volatile test file cleared':'임시 파일을 지웠습니다.',
      'LX check red LED. With consent hold GPIO6 for 3 seconds. Release cancels.':'빨간 표시등과 동의를 확인하고 GPIO6 버튼을 3초간 누르세요.',
      'LX no pending request':'승인할 요청이 없습니다. 다시 연결하세요.'
    }[text];
    if(reply)label('hint',reply);
  }
}

async function pump(source){
  let pending='';
  const decoder=new TextDecoder();
  try {
    for(;;) {
      const {value,done}=await source.read();
      if(done)break;
      pending+=decoder.decode(value,{stream:true});
      const parts=pending.split(/\r?\n/);
      pending=parts.pop();
      if(pending.length>320)pending='';
      for(const item of parts)line(item);
    }
  } catch{} finally {
    source.releaseLock();
    if(!closing && source===reader){
      resetLab();
      reader=null;
      clearPins();
      controls();
      report('시리얼 연결이 끊겼습니다. 포트를 다시 선택하세요.',true);
      const previous=port;port=null;
      try{await previous?.close();}catch{}
      controls();
    }
  }
}
async function command(cmd){
  if(!reader || !port?.writable)return;
  if(cmd==='yes' && (!approval || !$('match').checked))return;
  if(['pair','no'].includes(cmd))clearPins();
  if(cmd==='yes')clearApproval();
  if(cmd==='meter' || cmd==='record'){
    $('level').value=0;
    label('peak','입력 대기');
  }
  $('confirmForget').checked=false;
  const writer=port.writable.getWriter();
  try{await writer.write(new TextEncoder().encode(cmd+'\n'));}
  finally{writer.releaseLock();}
}
async function openConsole(){
  resetLab();
  await port.open({baudRate:115200});
  reader=port.readable.getReader();
  serialLoop=pump(reader);
  controls();
  report('USB 창을 열었습니다. 보드가 준비되면 상태 읽기를 누르세요.');
  $('console').scrollIntoView({block:'start'});
  // No serial commands on open, including on an already-programmed board.
}
function draw(buffer,elapsed){
  const canvas=$('wave');
  const ctx=canvas.getContext('2d');
  ctx.clearRect(0,0,canvas.width,canvas.height);
  const n=120, window=Math.floor(buffer.length/n), h=canvas.height;
  let peak=.01;
  const tops=Array.from({length:n},(_,i)=>{
    let p=0;
    for(let at=window*i;at<window*(i+1);at++)p=Math.max(p,Math.abs(buffer[at]));
    peak=Math.max(peak,p);
    return p;
  });
  tops.forEach((p,i)=>{
    const height=Math.max(4,(h-16)*p/peak);
    ctx.fillStyle=i/n<elapsed?'#f8d090':'#8de1c7';
    ctx.fillRect(i*8+2,(h-height)/2,4,height);
  });
}
function wav(samples){
  const bytes=new Uint8Array(44+samples.length*2);
  const data=new DataView(bytes.buffer);
  const tag=(at,text)=>bytes.set(new TextEncoder().encode(text),at);
  tag(0,'RIFF'); data.setUint32(4,bytes.length-8,true);
  tag(8,'WAVEfmt '); data.setUint32(16,16,true);
  data.setUint16(20,1,true);data.setUint16(22,1,true);
  data.setUint32(24,16000,true);data.setUint32(28,32000,true);
  data.setUint16(32,2,true);data.setUint16(34,16,true);
  tag(36,'data');data.setUint32(40,bytes.length-44,true);
  for(let i=0;i<samples.length;i++){
    data.setInt16(44+i*2,Math.round(32767*Math.max(-1,Math.min(1,samples[i]))),true);
  }
  return new Blob([bytes],{type:'audio/wav'});
}
async function preview(tone){
  const player=$('tone');
  try {
    // A media element may include the 312-sample Opus pre-skip in its length.
    // Decode the verified original for a sample-accurate, local-only preview.
    const context=new OfflineAudioContext(1,160000,16000);
    const decoded=await context.decodeAudioData(tone.slice().buffer);
    if(decoded.numberOfChannels!==1 || decoded.length!==160000)throw Error('decode');
    const pcm=decoded.getChannelData(0);
    draw(pcm,0);
    player.ontimeupdate=()=>draw(pcm,player.currentTime/decoded.duration);
    player.src=URL.createObjectURL(wav(pcm));
  } catch{
    view('wave',false);
    label('sampleHash','브라우저에서 10초 시험음을 확인하지 못했습니다. 시험 앱에서 들어보세요.');
  }
}
for(const b of document.querySelectorAll('.back')) b.onclick=()=>{if(!port && !busy)show('start');};
for(const id of ['profile','model','replace','match','confirmForget'])$(id).onchange=controls;
$('useBoard').onclick=()=>show('device');
$('listen').onclick=()=>show('demo');
$('inspect').onclick=()=>task(probe);
$('flash').onclick=()=>task(flash);
$('attach').onclick=()=>task(async()=>{await pick();await openConsole();});
for(const id of ['close','cancel'])$(id).onclick=()=>task(async()=>{await close();report('포트를 닫았습니다.');});
for(const button of document.querySelectorAll('[data-cmd]')){
  button.onclick=()=>task(()=>command(button.dataset.cmd));
}
$('forget').onclick=()=>task(async()=>{
  if(approval || !$('confirmForget').checked)return;
  $('confirmForget').checked=false;
  await command('forget');
});
$('yes').onclick=()=>task(()=>command('yes'));
$('rename').onclick=()=>task(async()=>{
  const name=$('name').value.trim();
  if(!name || new TextEncoder().encode(name).length>64 ||
      /[\u0000-\u001f\u007f-\u009f\u061c\u200b-\u200f\u2028-\u202e\u2066-\u2069\ufeff]/u.test(name)){
    label('hint','이름에 제어 문자를 쓰지 마세요. 한글 21자 또는 UTF-8 64바이트까지 쓸 수 있습니다.');
    return;
  }
  await command('name '+name);
});
window.addEventListener('beforeunload',event=>{
  if(writing){event.preventDefault();event.returnValue='';}
});
view('unsupported',!available);
controls();
(async()=>{
  try{
    kit=await verifyBundle(globalThis.LX_KIT,LX_VERIFY_KEY);
    const m=kit.manifest;
    label('version',m.version+' · 개발판');
    label('trust',m.signing==='local-test'?
      '이 실습본은 만들 때 임시 키로 서명했습니다. 아래는 검증 키의 SHA-256입니다.':
      '배포자가 지정한 키로 서명했습니다. 아래 검증 키의 SHA-256을 별도로 확인하세요.');
    label('key',m.keyHash);
    label('sampleHash','SHA-256 · '+m.tone);
    label('verified','설치 파일 4종과 시험음의 서명 및 해시 확인 완료');
    $('listen').disabled=$('useBoard').disabled=false;
    controls();
    await preview(kit.tone);
  }catch(e){
    kit=null;
    $('listen').disabled=$('useBoard').disabled=true;
    $('verified').classList.add('alert');
    label('verified','파일 확인에 실패했습니다. 압축을 모두 푼 뒤 Chrome 또는 Edge에서 열어 주세요.');
    controls();
  }
})();
