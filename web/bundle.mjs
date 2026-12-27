// SPDX-License-Identifier: Apache-2.0
// Run from web/ with the reviewed dependencies. No download, serial access or publication.
import fs from 'node:fs';
import {createHash} from 'node:crypto';
import path from 'node:path';
import {execFileSync} from 'node:child_process';
import assert from 'node:assert/strict';
import {build} from 'esbuild';
const [basic,button,idf,out]=process.argv.slice(2);
assert(basic&&button&&idf&&out);
const kit=path.resolve('..');
const sha=b=>createHash('sha256').update(b).digest('hex');
const bin=(folder,name)=>fs.readFileSync(path.join(folder,name));
const parts={};
for(const [mode,folder] of [['basic',basic],['inmp441',button]]){
  execFileSync(process.env.KIT_PYTHON||'python3',['-B','-c',
    'import sys;sys.path.insert(0,sys.argv[1]);import board_check;board_check.verify(*sys.argv[2:])',
    path.join(kit,'scripts'),folder,mode],{stdio:'inherit'});
  for(const [key,file] of [['boot','bootloader/bootloader.bin'],['table','partition_table/partition-table.bin'],[mode,'lx_starter.bin']]){
    const data=bin(folder,file);
    // The ESP-IDF PEM parser includes NUL-terminated labels, never a key.
    const plain=data.toString('latin1');
    assert(!/\/Users\/|\/home\/|[A-Z]:\\Users\\/.test(plain));
    assert(!/-----BEGIN [A-Z ]*PRIVATE KEY-----(?!\x00)/.test(plain));
    const item={sha256:sha(data),b64:data.toString('base64')};
    if(parts[key])assert.deepEqual(parts[key],item);
    parts[key]=item;
    console.log(key,data.length,item.sha256);
  }
}
const notice=['LX Device Kit · Apache-2.0. ESP32-S3 practice builds only. Built with ESP-IDF v5.5.6.',
  'Installer bundles esptool-js and esp-flasher-stub, pako and atob-lite. Source code available with the same release.'];
notice.push(bin(button,'esp_audio_codec/LICENSE').toString());
for(const item of ['esptool-js/LICENSE','esp-flasher-stub/LICENSE-MIT','atob-lite/LICENSE.md','pako/LICENSE']){
  notice.push(item,bin('node_modules',item).toString());
}
for(const file of ['LICENSE','components/freertos/FreeRTOS-Kernel/LICENSE.md','components/bt/common/tinycrypt/LICENSE',
 'components/esp_phy/lib/LICENSE','components/bt/host/nimble/nimble/LICENSE','components/bt/host/nimble/nimble/NOTICE',
 'components/bt/controller/lib_esp32c3_family/LICENSE','components/mbedtls/mbedtls/LICENSE']){
  notice.push('ESP-IDF / '+file,bin(idf,file).toString());
}
const result=await build({entryPoints:['install.js'],bundle:true,platform:'browser',format:'iife',
  minify:true,write:false,target:'chrome110',legalComments:'inline',define:{__IMAGES__:JSON.stringify(parts)}});
const js=result.outputFiles[0].text.replace(/<\/script/gi,'<\\/script').replace(/\r\n?/g,'\n');
const hash=createHash('sha256').update(js).digest('base64');
const text=fs.readFileSync('installer.html','utf8').replace('__SRI__',hash)
  .replace('__LICENSE__',()=>notice.join('\n\n').replaceAll('&','&amp;').replaceAll('<','&lt;'))
  .replace('__SCRIPT__',()=>js);
assert((text.match(/<script>/g)||[]).length===1);
fs.writeFileSync(out,text,{flag:'wx'});
