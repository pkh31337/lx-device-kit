// SPDX-License-Identifier: Apache-2.0
import spec from '../protocol/profile.json' with {type:'json'};
// No hardware access in this module. The trusted bundle supplies the verification key.
export const board = 'ESP32-S3-DevKitC-1-N16R8-v1.1';
export const profiles = ['base','button','live','pdm'];
export const layout = [['bootloader.bin',0,0x8000],['partition-table.bin',0x8000,0x1000],['lx_starter.bin',0x10000,0x177000]];
export const hex = bytes => Array.from(new Uint8Array(bytes), v => v.toString(16).padStart(2,'0')).join('');
export const digest = async data => hex(await crypto.subtle.digest('SHA-256', data));
const unpack = s => Uint8Array.from(atob(s), ch=>ch.charCodeAt(0));
function must(ok) { if (!ok) throw new Error('bundle'); }

export async function verifyBundle(pack, key) {
  const publicKey = await crypto.subtle.importKey('spki',unpack(key),
    {name:'ECDSA',namedCurve:'P-256'},false,['verify']);
  const raw = unpack(pack.manifest);
  must(await crypto.subtle.verify({name:'ECDSA',hash:'SHA-256'},publicKey,unpack(pack.signature),raw));
  const manifest = JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(raw));
  must(manifest.board===board && manifest.chip==='esp32s3' && manifest.wire===spec.wire &&
       manifest.version===spec.version && manifest.tone===spec.sample.sha256 &&
       (manifest.signing==='local-test'||manifest.signing==='distributor') &&
       manifest.keyHash===await digest(unpack(key)));
  must(Object.keys(manifest.images).length===profiles.length);
  const images={};
  for(const profile of profiles) {
    const entries=manifest.images[profile];
    must(entries.length===layout.length);
    images[profile]=[];
    for(let index=0;index<layout.length;index++) {
      const [path,at,bound]=layout[index];
      const {name,address,length,sha256}=entries[index];
      must(name===path && at===address && length>0 && length<=bound);
      const data=unpack(pack.blobs[sha256]);
      must(data.length===length && await digest(data)===sha256);
      images[profile].push({address,data,sha256});
    }
  }
  const tone=unpack(pack.blobs[manifest.tone]);
  must(tone.length===spec.sample.bytes && await digest(tone)===manifest.tone);
  return {manifest,images,tone};
}

export function validTarget(chip, size, security) {
  return chip==='ESP32-S3' && size==='16MB' && security?.chipId===9 &&
    security.flashCryptCnt===0 && security.parsedFlags?.SECURE_BOOT_EN===false &&
    security.parsedFlags?.SECURE_DOWNLOAD_ENABLE===false;
}

export function targetPartition(bytes,known,boot,app,nvs) {
  if(bytes.length!==4096 || known.length!==3072 || boot.length!==128 ||
     app.length!==128 || nvs.length!==128) return false;
  const empty = block => block.every(x=>x===255);
  if(empty(bytes)) return empty(boot) && empty(app) && empty(nvs);
  const signature = new TextEncoder().encode('lx_starter\0');
  return known.every((x,i)=>x===bytes[i]) && empty(bytes.slice(known.length)) &&
    boot[0]===0xe9 && boot[12]===9 && boot[13]===0 &&
    app[0]===0xe9 && app[12]===9 && app[13]===0 && signature.every((b,i)=>app[80+i]===b);
}
