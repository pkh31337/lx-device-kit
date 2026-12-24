// SPDX-License-Identifier: Apache-2.0
// A capability to write is scoped to this one open USB handle and image.
// No fallback discovery, whole-chip erasure or changes to protection settings.
import {digest, layout, targetPartition, validTarget} from './verify.mjs';
export const partitionHash = '4fd39223680b5ac804af1377f2c78d3c206d3706e41692bb6d190d7f60b60bf5';
const erased = data => data.every(x=>x===255);
const label = new TextEncoder().encode('lx_starter\0');
export async function checkParts(images){
  if(images?.length!==3) throw Error('parts');
  for(const [i,{address,data,sha256}] of images.entries()) {
    if(!(data instanceof Uint8Array) || address!==layout[i][1] ||
       !data.length || data.length>layout[i][2] || await digest(data)!==sha256) throw Error('parts');
    if(i===1) {
      if(sha256!==partitionHash) throw Error('parts');
    } else if(data[0]!==0xe9 || data[12]!==9 || data[13]!==0 ||
              (i===2 && !label.every((v,n)=>v===data[80+n]))) throw Error('parts');
  }
}

async function readTarget(loader,images,advance){
  if(!validTarget(loader.chip?.CHIP_NAME,await loader.detectFlashSize(),await loader.getSecurityInfo())) {
    throw Error('target');
  }
  const read=async (at,length)=>{
    const block=await loader.readFlash(at,length);
    if(block?.length!==length)throw Error('read');
    return block;
  };
  const table=await read(0x8000,4096);
  const boot=await read(0,128), app=await read(0x10000,128), nvs=await read(0x9000,128);
  if(!targetPartition(table,images[1].data,boot,app,nvs))throw Error('occupied');
  if(!erased(table))return 'starter';
  // Initial install. Inspect all sectors to be written, including holes
  // (reserved NVS and PHY). A blank-looking header alone is insufficient.
  const end=0x10000+Math.ceil(images[2].data.length/4096)*4096;
  for(let at=0;at<end;at+=65536) {
    const n=Math.min(65536,end-at);
    if(!erased(await read(at,n)))throw Error('occupied');
    advance?.((at+n)/end);
  }
  return 'blank';
}

export async function inspect(loader, images, advance) {
  await checkParts(images);
  const kind=await readTarget(loader,images,advance);
  const expires=Date.now()+120000;
  let used=false;
  return {kind,async install(approved,progress) {
    if(used || approved!==true || Date.now()>=expires)throw Error('approval');
    used=true;
    await checkParts(images);
    const fresh=await readTarget(loader,images,portion=>progress('check',portion));
    if(fresh!==kind)throw Error('occupied');
    const total=images.reduce((n,img)=>n+img.data.length,0);
    const start=i=>images.slice(0,i).reduce((n,img)=>n+img.data.length,0);
    await loader.writeFlash({
      fileArray:images.map(({address,data})=>({address,data:data.slice()})),
      flashSize:'keep',flashFreq:'keep',flashMode:'keep',eraseAll:false,compress:true,
      reportProgress:(i,w,n)=>{if(n>0)progress('write',(start(i)+images[i].data.length*w/n)/total);}
    });
    for(const [i,img] of images.entries()){
      const data=await loader.readFlash(img.address,img.data.length,
        (_packet,n)=>progress('verify',(start(i)+n)/total));
      if(data.length!==img.data.length || await digest(data)!==img.sha256)throw Error('verify');
    }
    progress('verify',1);
    await loader.after('hard_reset');
  }};
}
