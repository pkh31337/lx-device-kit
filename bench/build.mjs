// SPDX-License-Identifier: Apache-2.0
// A single, offline folder. The demo signing key exists only in RAM. A distributor
// can opt into a stable private key outside this tree. Never place that key here.
import { readFile, writeFile, mkdir, copyFile } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import { dirname,join,resolve } from 'node:path';
import { createPrivateKey, createPublicKey, generateKeyPairSync, sign } from 'node:crypto';
import { build } from 'esbuild';
import { board, profiles, layout, digest, verifyBundle } from './verify.mjs';
import { checkParts } from './install.mjs';

const here=dirname(fileURLToPath(import.meta.url));
const kit=dirname(here);
const imagesDir=resolve(process.argv[2]??join(kit,'out/esp'));
const out=resolve(process.argv[3]??join(kit,'out/bench'));
const spec=JSON.parse(await readFile(join(kit,'protocol/profile.json'),'utf8'));
const keyPath=process.env.LX_BENCH_SIGNING_KEY;
const privateKey=keyPath?createPrivateKey(await readFile(keyPath)):generateKeyPairSync(
  'ec',{namedCurve:'prime256v1'}).privateKey;
const publicKey=createPublicKey(privateKey).export({type:'spki',format:'der'});
const manifest={version:spec.version,wire:spec.wire,chip:'esp32s3',board,
  signing:keyPath?'distributor':'local-test',keyHash:await digest(publicKey),
  images:{},tone:spec.sample.sha256};
const blobs={};
for(const profile of profiles) {
  const entries=manifest.images[profile]=[];
  const input=join(imagesDir,profile,'image');
  const meta=JSON.parse(await readFile(join(input,'manifest.json'),'utf8'));
  if(meta.board!==board || meta.profile!==profile || meta.chip!=='esp32s3') throw Error('input profile');
  for(const [name,address,limit] of layout) {
    const body=await readFile(join(input,name));
    const sha256=await digest(body);
    if(body.length>limit || !meta.parts.some(f=>f.path===name && f.sha256===sha256 &&
        f.bytes===body.length && f.offset===address)) throw Error('input digest');
    if(address===0x10000 && (body.toString('ascii',80,90)!=='lx_starter' ||
        body.toString('ascii',48,48+spec.version.length)!==spec.version || body[12]!==9)) {
      throw Error('unexpected image');
    }
    entries.push({name,address,length:body.length,sha256});
    blobs[sha256]=body.toString('base64');
  }
}
blobs[manifest.tone]=(await readFile(join(kit,spec.sample.file))).toString('base64');
const raw=Buffer.from(JSON.stringify(manifest));
const signature=sign('sha256',raw,{key:privateKey,dsaEncoding:'ieee-p1363'});
const pack={manifest:raw.toString('base64'),signature:signature.toString('base64'),blobs};
const key=publicKey.toString('base64');
const verified=await verifyBundle(pack,key);
for(const group of Object.values(verified.images))await checkParts(group);
await mkdir(out,{recursive:true});
await writeFile(join(out,'kit-data.js'),'globalThis.LX_KIT='+JSON.stringify(pack)+';\n');
await writeFile(join(out,'manifest.json'),raw);
await writeFile(join(out,'manifest.p1363'),signature);
await writeFile(join(out,'verify-key.der'),publicKey);
await build({entryPoints:[join(here,'main.mjs')],bundle:true,outfile:join(out,'workbench.js'),
  platform:'browser',format:'iife',target:'chrome116',minify:true,
  define:{LX_VERIFY_KEY:JSON.stringify(key)},legalComments:'inline'});
for(const file of ['index.html','bench.css'])await copyFile(join(here,file),join(out,file));
for(const file of ['board.svg','wiring.svg'])await copyFile(join(kit,'docs',file),join(out,file));
let notices='';
for(const [name,file] of [['esptool-js','LICENSE'],['pako','LICENSE'],['atob-lite','LICENSE.md']]){
  const root=join(here,'node_modules',name);
  const {version}=JSON.parse(await readFile(join(root,'package.json'),'utf8'));
  notices+=name+' '+version+'\n'+await readFile(join(root,file),'utf8')+'\n';
}
await writeFile(join(out,'third-party.txt'),notices);
console.log('offline installer:',out,'verification key SHA-256:',manifest.keyHash);
