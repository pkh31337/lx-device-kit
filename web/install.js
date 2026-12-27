// SPDX-License-Identifier: Apache-2.0
import {ESPLoader,Transport} from 'esptool-js';
const parts = __IMAGES__;
const $ = id=>document.getElementById(id);
let en=(location.hash==='#en'||(location.hash!=='#ko'&&!navigator.language.startsWith('ko')));
const tr=(kr,us)=>en?us:kr;
function locale(){
  document.documentElement.lang=en?'en':'ko';
  $('language').textContent=en?'한국어':'English';
}
locale();
$('language').onclick=()=>{en=!en;locale();message(...last)};
let last=['',''],busy=false,consolePort=null,reader=null,readJob=null;
const enabled=!!(isSecureContext&&navigator.serial&&crypto.subtle&&window.top===window.self);
function message(a,b,error=false){
  last=[a,b,error]; $('state').textContent=tr(a,b);$('state').className=error?'err':'';
}
function lock(value){
  busy=value;
  $('open').disabled=!enabled||busy||!!consolePort;
  $('close').disabled=busy||!consolePort;
  $('flash').disabled=!enabled||busy||!!consolePort||!$('consent').checked;
  for(const el of document.querySelectorAll('input')) el.disabled=busy||!!consolePort;
}
$('consent').onchange=()=>lock(busy);
for(const el of document.querySelectorAll('[name=example]')) el.onchange=()=>{$('consent').checked=false;lock(busy)};
if(!enabled) message('컴퓨터의 Chrome 또는 Edge에서 파일을 직접 여세요.','Open this file directly in desktop Chrome or Edge.',true);
lock(false);
async function images(mode){
  const files=[];
  for(const [address,part] of [[0,parts.boot],[32768,parts.table],[65536,parts[mode]]]){
    const data=Uint8Array.from(atob(part.b64),s=>s.charCodeAt(0));
    const hash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',data)),x=>x.toString(16).padStart(2,'0')).join('');
    if(hash!==part.sha256)throw Error('image');
    files.push({address,data});
  }
  return files;
}
function warn(e){e.preventDefault();e.returnValue=''}
$('flash').onclick=async()=>{
  if($('flash').disabled||busy)return;
  const mode=document.querySelector('[name=example]:checked').value;
  let transport,loader,writing=false;
  lock(true);
  try{
    const port=await navigator.serial.requestPort();
    message('보드와 설치 파일을 확인합니다.','Checking the board and firmware.');
    const fileArray=await images(mode);
    transport=new Transport(port);
    loader=new ESPLoader({transport,baudrate:115200,terminal:{clean(){},write(){},writeLine(){}}});
    await loader.detectChip();
    if(loader.chip?.CHIP_NAME!=='ESP32-S3')throw Error('board');
    const info=await loader.getSecurityInfo();
    if(info.chipId!==9||info.parsedFlags.SECURE_BOOT_EN!==false||
       info.parsedFlags.SECURE_DOWNLOAD_ENABLE!==false||info.flashCryptCnt!==0) throw Error('protected');
    if(await loader.chip.getPsramCap(loader)!==1)throw Error('board');
    await loader.chip.postConnect?.(loader);
    await loader.runStub();
    if(!loader.IS_STUB||await loader.detectFlashSize()!=='16MB')throw Error('board');
    if(!confirm(tr('ESP32-S3 · 16 MB. 선택한 실습 보드에 설치할까요? 기존 프로그램이 사라집니다.',
                   'ESP32-S3 · 16 MB. Replace the program on this practice board?')))throw Error('cancel');
    const bar=$('progress');bar.hidden=false;bar.value=0;
    message('설치 중입니다. USB를 빼지 마세요.','Installing. Keep USB connected.');
    window.addEventListener('beforeunload',warn);
    writing=true;
    const sizes=fileArray.map(x=>x.data.length),sum=v=>v.reduce((x,y)=>x+y,0);
    await loader.writeFlash({fileArray,flashSize:'keep',flashMode:'keep',flashFreq:'keep',
      eraseAll:false,compress:true,reportProgress(i,n,total){
        if(total)bar.value=Math.min(99,100*(sum(sizes.slice(0,i))+n/total*sizes[i])/sum(sizes));
      }});
    bar.value=100;
    await loader.after('hard_reset');
    message('설치와 검사가 끝났습니다. 아래에서 보드와 대화를 여세요.','Verified. Open the console below to pair.');
  }catch(e){
    $('progress').hidden=true;
    if(e.name==='NotFoundError'||e.message==='cancel')message('설치를 취소했습니다.','Installation cancelled.');
    else if(writing)message('설치 또는 확인에 실패했습니다. USB 연결을 확인하고 같은 보드에서 다시 시도하세요.','Write or verification failed. Check USB and retry on the same board.',true);
    else if(e.message==='protected')message('보호된 보드에는 설치할 수 없습니다.','Protected device. Installation stopped.',true);
    else if(e.message==='image')message('파일이 손상됐습니다. 다시 받으세요.','Download a fresh installer.',true);
    else message('쓰지 않았습니다. N16R8 모델과 UART 선을 확인하고 다른 터미널을 닫으세요.','Nothing written. Check the N16R8 model and UART cable and close other terminals.',true);
  }finally{
    window.removeEventListener('beforeunload',warn);
    try{await transport?.disconnect()}catch{}
    $('consent').checked=false;lock(false);
  }
};
async function stop(){
  if (!consolePort)return;
  lock(true);
  const port=consolePort;consolePort=null;
  try{await reader?.cancel();await readJob}catch{}
  try{await port.close()}catch{}
  $('panel').hidden=true;$('log').textContent='';lock(false);
}
$('close').onclick=stop;
async function read(port){
  const decoder=new TextDecoder(), log=$('log');
  reader=port.readable.getReader();
  try{
    while(consolePort===port){
      const {value,done}=await reader.read();
      if(done)break;
      log.textContent=(log.textContent+decoder.decode(value,{stream:true})).slice(-6000);
      log.scrollTop=log.scrollHeight;
    }
  }catch{}finally{
    reader.releaseLock();reader=null;
    if(consolePort===port){
      message('USB 연결이 끊겼습니다. 다시 열어 주세요.','Disconnected. Reopen the console.',true);
      setTimeout(()=>{if(consolePort===port)stop()},0);
    }
  }
}
$('open').onclick=async()=>{
  if(busy||consolePort)return;
  lock(true);
  try{
    const port=await navigator.serial.requestPort();
    await port.open({baudRate:115200});
    consolePort=port;
    readJob=read(port);
    $('panel').hidden=false;
    $('panel').scrollIntoView({block:'nearest'});
    message('대화가 열렸습니다.','Console ready.');
  }catch{message('포트를 열지 못했습니다. 다른 터미널을 닫고 다시 시도하세요.','Port not opened. Close any other serial console and retry.',true)}
  finally{lock(false)}
};
for(const command of ['status','pair','pins','match','reject','meter','capture','clear','stream','studio']){
  const btn=document.createElement('button');
  btn.textContent=command;
  btn.onclick=async()=>{
    if(!consolePort||busy)return;
    if(['stream','studio'].includes(command)&&!confirm(tr(command==='studio'?'카드의 녹음을 승인한 폰에서 읽을 수 있습니다. 계속할까요?':'카드에 원본이 남지 않습니다. 계속할까요?',command==='studio'?'The approved phone can read all kit recordings on the card. Continue?':'Live only. No local original. Continue?')))return;
    if(command==='match'&&!confirm(tr('두 지문이 모두 같고 폰에서 먼저 승인했나요?','Both IDs match and the phone approved first?')))return;
    if(['meter','capture'].includes(command)&&!confirm(tr('마이크 사용에 동의했나요? 빨간불이 켜질 때만 버튼을 누르세요.','Everyone consents? Press the button only while the red light is on.')))return;
    try{
      const w=consolePort.writable.getWriter();
      try{await w.write(new TextEncoder().encode(command+'\n'))}finally{w.releaseLock()}
    }catch{message('명령을 보내지 못했습니다.','Command not sent.',true)}
  };
  $('tools').append(btn);
}
