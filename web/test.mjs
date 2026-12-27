// SPDX-License-Identifier: Apache-2.0
// Use synthetic board responses. No port or installation.
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {createHash, webcrypto} from 'node:crypto';
import vm from 'node:vm';
const code=fs.readFileSync(new URL('install.js',import.meta.url),'utf8')
  .replace("import {ESPLoader,Transport} from 'esptool-js';",'');
const img=Buffer.from('test');
const base={b64:img.toString('base64'),sha256:createHash('sha256').update(img).digest('hex')};
for(const why of ['basic','inmp441','port','cancel','damaged','size','ram','target','secure','encrypted','stub','verify']){
  const el=()=>({checked:false,disabled:false,className:'',append(){},scrollIntoView(){}});
  const ids={},by=id=>ids[id]??=el();
  let writes=0,resets=0,closed=0;
  const port={};
  class Loader{
    constructor(){this.chip={CHIP_NAME:why==='target'?'ESP32':'ESP32-S3',getPsramCap:async()=>why==='ram'?0:1}}
    async detectChip(){}
    async getSecurityInfo(){return {chipId:9,parsedFlags:{SECURE_BOOT_EN:why==='secure',SECURE_DOWNLOAD_ENABLE:false},flashCryptCnt:why==='encrypted'?1:0}}
    async runStub(){this.IS_STUB=why!=='stub'}
    async detectFlashSize(){return why==='size'?'8MB':'16MB'}
    async writeFlash(opts){
      writes++;
      assert.deepEqual(Array.from(opts.fileArray,x=>x.address),[0,32768,65536]);
      assert(!opts.eraseAll);
      assert.equal(opts.fileArray.length,3);
      opts.reportProgress(1,20,30);
      if(why==='verify')throw Error('verification');
    }
    async after(){resets++}
  }
  const ctx={isSecureContext:true,Uint8Array,crypto:webcrypto,atob,location:{hash:'#en'},
    __IMAGES__:{boot:why==='damaged'?{...base,b64:'AAAA'}:base,table:base,inmp441:base,basic:base},
    document:{documentElement:{},getElementById:by,querySelectorAll:()=>[],createElement:el,
      querySelector:()=>({value:why==='inmp441'?'inmp441':'basic'})},
    navigator:{serial:{async requestPort(){if(why==='port')throw Error();return port}}},
    window:{addEventListener(){},removeEventListener(){}},confirm:()=>why!=='cancel',
    ESPLoader:Loader,Transport:class{async disconnect(){closed++}}};
  vm.runInNewContext(code,ctx);
  assert(by('flash').disabled);
  await by('flash').onclick();
  assert.equal(writes,0);
  by('consent').checked=true;by('consent').onchange();
  await by('flash').onclick();
  assert.equal(writes,Number(['basic','inmp441','verify'].includes(why)),why);
  assert.equal(resets,Number(['basic','inmp441'].includes(why)),why);
  assert.equal(closed,Number(!['port','damaged'].includes(why)),why);
  assert(by('flash').disabled);
}
console.log('12 USB scenarios passed');
