// SPDX-License-Identifier: Apache-2.0
import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {generateKeyPairSync,sign} from 'node:crypto';
import {inspect,checkParts} from './install.mjs';
import {verifyBundle,digest,board,layout,profiles,validTarget} from './verify.mjs';
import spec from '../protocol/profile.json' with {type:'json'};

const blank=n=>new Uint8Array(n).fill(255);
const security=()=>({chipId:9,flashCryptCnt:0,parsedFlags:{SECURE_BOOT_EN:false,SECURE_DOWNLOAD_ENABLE:false}});
function image(app){
  const data=new Uint8Array(1024);
  data[0]=0xe9;data[12]=9;
  if(app)data.set(Buffer.from('lx_starter\0'),80);
  return data;
}
function table(){
  // Reference ESP-IDF output for nvs, phy_init and a single factory image.
  const data=blank(3072);
  data.set(Buffer.from('aa50010200900000006000006e76730000000000000000000000000000000000'+
    'aa50010100f00000001000007068795f696e6974000000000000000000000000'+
    'aa50000000000100007017006c785f7374617274657200000000000000000000'+
    'ebebffffffffffffffffffffffffffffc0891cc63d9d14326d39d00ff9251799','hex'));
  return data;
}
const data=[image(false),table(),image(true)];
const images=await Promise.all(layout.map(async ([name,address],i)=>({name,address,
  data:data[i],length:data[i].length,sha256:await digest(data[i])})));
const b64=data=>Buffer.from(data).toString('base64');
async function bundle(edit=()=>{}){
  const {privateKey,publicKey}=generateKeyPairSync('ec',{namedCurve:'prime256v1'});
  const key=publicKey.export({type:'spki',format:'der'});
  const blobs={};
  blobs[spec.sample.sha256]=b64(await readFile(new URL('../'+spec.sample.file,import.meta.url)));
  const files=images.map(({data,...file})=>{blobs[file.sha256]=b64(data);return {...file};});
  const m={chip:'esp32s3',board,version:spec.version,wire:spec.wire,signing:'local-test',
    keyHash:await digest(key),tone:spec.sample.sha256,images:Object.fromEntries(profiles.map(p=>[p,files]))};
  edit(m);
  const raw=Buffer.from(JSON.stringify(m));
  const signature=b64(sign('sha256',raw,{key:privateKey,dsaEncoding:'ieee-p1363'}));
  return [{manifest:b64(raw),signature,blobs},b64(key)];
}
function target(){
  return {
    mem:blank(0x20000),writes:0,resets:0,security:security(),chip:{CHIP_NAME:'ESP32-S3'},
    detectFlashSize:async()=>'16MB',
    async getSecurityInfo(){return this.security;},
    async readFlash(at,n){return this.mem.slice(at,at+n);},
    async writeFlash(options){
      assert.equal(options.eraseAll,false);
      ++this.writes;
      for(const [i,{address,data}] of options.fileArray.entries()){
        assert.equal(address,layout[i][1]);this.mem.set(data,address);
        options.reportProgress(i,data.length,data.length);
      }
      if(this.damage)this.mem[0x10000+231]^=1;
    },
    async after(how){assert.equal(how,'hard_reset');this.resets++;}
  };
}
test('offline artifact, modified bytes, unrelated key, altered signature',async()=>{
  const [pack,key]=await bundle();
  const other=(await bundle())[1];
  const result=await verifyBundle(pack,key);
  assert.equal(result.tone.length,spec.sample.bytes);
  await assert.rejects(()=>verifyBundle(pack,other));
  await assert.rejects(()=>verifyBundle({...pack,signature:b64(new Uint8Array(64))},key));
  const hash=images[2].sha256;
  const corrupt=Uint8Array.from(images[2].data);corrupt[65]^=1;
  pack.blobs[hash]=b64(corrupt);
  await assert.rejects(()=>verifyBundle(pack,key));
});
test('even a re-signed package must respect the board, version, layout and size',async()=>{
  for(const edit of [m=>m.board='unknown',m=>m.images.base[1].address=0x9000,m=>m.version='2',
      m=>m.tone='anything',m=>m.images.base[0].length++,m=>delete m.images.pdm]){
    const [pack,key]=await bundle(edit);
    await assert.rejects(()=>verifyBundle(pack,key));
  }
  const bad=structuredClone(images);bad[2].data[83]=0;bad[2].sha256=await digest(bad[2].data);
  await assert.rejects(()=>checkParts(bad),/parts/);
});
test('unknown protections, secure boot, smaller flash and other chips are refused',async()=>{
  for(const s of [null,{}, {...security(),flashCryptCnt:1},{...security(),chipId:12},
    {...security(),parsedFlags:{SECURE_BOOT_EN:true,SECURE_DOWNLOAD_ENABLE:false}},
    {...security(),parsedFlags:{SECURE_BOOT_EN:false,SECURE_DOWNLOAD_ENABLE:true}}]) {
    assert(!validTarget('ESP32-S3','16MB',s));
  }
  assert(!validTarget('ESP32-S3','8MB',security()));
  const dev=target();dev.chip.CHIP_NAME='ESP32';
  await assert.rejects(()=>inspect(dev,images),/target/);assert(!dev.writes);
});
test('any occupied sector in the prospective range stops a first write',async()=>{
  for(const at of [2,0x8002,0x8fff,0x9000,0x9800,0x10123,0x10fff]){
    const dev=target();dev.mem[at]=0;
    await assert.rejects(()=>inspect(dev,images),/occupied/);assert(!dev.writes);
  }
  const broken=target();broken.readFlash=async()=>blank(0);
  await assert.rejects(()=>inspect(broken,images),/read/);assert(!broken.writes);
});
test('explicit consent, one use, no erase, exact read-back, matching NVS preserved',async()=>{
  const dev=target();const ticket=await inspect(dev,images);
  assert.equal(ticket.kind,'blank');assert(!dev.writes);
  await assert.rejects(()=>ticket.install(false,()=>{}),/approval/);assert(!dev.writes);
  const stages=new Map();
  await ticket.install(true,(verb,percent)=>stages.set(verb,percent));
  assert.equal(stages.size,3);assert.deepEqual([...stages.values()],[1,1,1]);
  await assert.rejects(()=>ticket.install(true,()=>{}),/approval/);
  assert.equal(dev.writes,1);assert.equal(dev.resets,1);
  dev.mem[0x9010]=0x45;
  const update=await inspect(dev,images);assert.equal(update.kind,'starter');
  await update.install(true,()=>{});assert.equal(dev.mem[0x9010],0x45);
  dev.mem[0x10000+82]=0;
  await assert.rejects(()=>inspect(dev,images),/occupied/);
});
test('a device change after selection and a damaged written image are detected',async()=>{
  const dev=target();const first=await inspect(dev,images);
  dev.security.flashCryptCnt=2;
  await assert.rejects(()=>first.install(true,()=>{}),/target/);assert(!dev.writes);
  dev.security=security();dev.damage=true;
  await assert.rejects(async()=>(await inspect(dev,images)).install(true,()=>{}),/verify/);
  assert.equal(dev.resets,0);
});
