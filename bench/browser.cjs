// SPDX-License-Identifier: Apache-2.0
// Usage: node browser.cjs ../out/bench [directory for optional screenshots]
// The serial service is simulated. Never prompts for a real USB device.
const {chromium}=require('playwright-core');
const assert=require('node:assert/strict');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
const root=path.resolve(process.argv[2]??'../out/bench');
const target=pathToFileURL(path.join(root,'index.html')).href;
const shots=process.argv[3];
async function run(){
  const browser=await chromium.launch({headless:true,...(process.env.CHROME?
    {executablePath:process.env.CHROME}:{channel:'chrome'})});
  try{
    const ctx=await browser.newContext({offline:true});
    const page=await ctx.newPage(), errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.on('console',msg=>{if(msg.type()==='error')errors.push(msg.text());});
    page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url());});
    page.setDefaultTimeout(5500);
    await page.addInitScript(()=>{
      let source;
      window.testOut=[];
      window.testIn=line=>source.enqueue(new TextEncoder().encode('LX '+line+'\r\n'));
      const port={
        getInfo:()=>({usbVendorId:0x10c4,usbProductId:0xea60}),
        async open(){
          this.writable=new WritableStream({write(value){window.testOut.push(new TextDecoder().decode(value));}});
          this.readable=new ReadableStream({start(c){source=c;}});
        },
        async close(){this.readable=null;this.writable=null;}
      };
      Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>port}});
    });
    await page.goto(target);
    const snap=async id=>{
      assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>window.innerWidth),false,'overflow '+id);
      if(shots)await page.screenshot({path:path.join(shots,id+'.png'),fullPage:true});
    };
    await page.waitForFunction(()=>document.getElementById('listen').disabled===false).catch(async e=>{
      console.error(await page.locator('#verified').textContent(),errors);throw e;
    });
    assert.deepEqual(errors,[]);
    for(const width of [1260,390,320]){
      await page.setViewportSize({width,height:860});
      await snap('welcome-'+width);
      await page.click('#listen');
      await page.waitForFunction(()=>Math.abs(document.querySelector('audio').duration-10)<.001);
      const elapsed=await page.evaluate(async()=>{
        const player=document.querySelector('audio');
        player.muted=true;
        await player.play();
        await new Promise(resolve=>player.addEventListener('timeupdate',resolve,{once:true}));
        player.pause();
        return player.currentTime;
      });
      assert(elapsed>0);
      await snap('audio-'+width);
      await page.click('#demo .back');
      await page.click('#useBoard');
      assert(await page.isDisabled('#inspect'));
      assert(await page.isHidden('#wiring'));
      await page.selectOption('#profile','button');
      await page.click('#wiring summary');
      assert(await page.isVisible('#buttonOnly'));
      assert(await page.isHidden('#micWires'));
      await page.selectOption('#profile','pdm');
      assert(await page.isVisible('#micWires'));
      assert.equal(await page.locator('#micWires tbody tr').count(),4);
      await page.waitForFunction(()=>document.querySelector('#wiring img').naturalWidth>0);
      await snap('wires-'+width);
      await page.click('#wiring summary');
      await page.selectOption('#profile','base');
      await page.check('#model');
      assert(await page.isEnabled('#inspect'));
      assert(await page.isDisabled('#flash'));
      await snap('device-'+width);
      await page.click('#attach');
      await page.waitForSelector('#console');
      assert.deepEqual(await page.evaluate(()=>window.testOut),[]);
      await page.click('[data-cmd=pair]');
      await page.evaluate(()=>{
        testIn('board '+'01234567'.repeat(8));
        testIn('pairing window open for 90 seconds');
        testIn('phone '+'89abcdef'.repeat(8));
        testIn('compare BOTH fingerprints on the phone. Accept there first.');
      });
      assert(await page.isHidden('#consent'));
      await page.evaluate(()=>testIn('if both match type yes now. Type no to decline.'));
      await page.waitForSelector('#consent');
      assert(await page.isDisabled('#yes'));
      await page.check('#match');
      assert.equal((await page.innerText('#board')).replace(/\s/g,''),'01234567'.repeat(8));
      assert.equal((await page.innerText('#phone')).replace(/\s/g,''),'89ABCDEF'.repeat(8));
      await snap('pins-'+width);
      await page.click('#yes');
      assert.deepEqual(await page.evaluate(()=>window.testOut),['pair\n','yes\n']);
      await page.evaluate(()=>testIn('session result=0 elapsed_ms=1800'));
      assert(await page.isHidden('#consent'));
      assert.equal(await page.innerText('#phone'),'—');
      await page.getByText('이름 바꾸기',{exact:true}).click();
      for(const bad of ['한'.repeat(22),'aa\u202ebb','  ']){
        await page.fill('#name',bad);
        await page.click('#rename');
        await page.waitForFunction(()=>document.querySelector('#hint').textContent.includes('64바이트'));
        assert.deepEqual(await page.evaluate(()=>window.testOut),['pair\n','yes\n']);
      }
      await page.fill('#name','내 보드 7');
      await page.click('#rename');
      await page.waitForFunction(()=>window.testOut.length===3);
      assert.equal(await page.evaluate(()=>window.testOut[2]),'name 내 보드 7\n');
      await page.evaluate(()=>testIn('name saved'));
      await page.waitForFunction(()=>document.querySelector('#hint').textContent.includes('저장했습니다'));
      await page.getByText('이름 바꾸기',{exact:true}).click();
      await page.click('#close');
      await page.evaluate(()=>{window.testOut=[];});
      await page.selectOption('#profile','pdm');
      await page.click('#attach');
      await page.waitForSelector('#console');
      assert.equal(await page.innerText('#presses'),'0');
      await page.evaluate(()=>{testIn('GPIO6 pressed'); testIn('GPIO6 pressed')});
      await page.waitForFunction(()=>document.querySelector('#presses').textContent==='2');
      await page.click('#microphone summary');
      await page.click('[data-cmd=meter]');
      await page.evaluate(()=>{testIn('level 12345 / 32768');testIn('level 99999 / 32768')});
      await page.waitForFunction(()=>document.querySelector('#level').value===12345);
      await snap('meter-'+width);
      await page.click('#localRevoke summary');
      assert(await page.isDisabled('#forget'));
      await page.check('#confirmForget');
      assert(await page.isEnabled('#forget'));
      await page.evaluate(()=>testIn('live synthetic tone for 10 seconds. Type yes or no.'));
      await page.waitForSelector('#consent');
      assert(await page.isDisabled('#forget'));
      assert(!await page.isChecked('#confirmForget'));
      await page.click('[data-cmd=no]');
      await page.evaluate(()=>testIn('cancelled'));
      await page.check('#confirmForget');
      await page.click('#forget');
      await page.waitForFunction(()=>window.testOut.length===3);
      assert.deepEqual(await page.evaluate(()=>window.testOut),['meter\n','no\n','forget\n']);
      assert(await page.isDisabled('#forget'));
      await page.evaluate(()=>testIn('pairing removed'));
      await page.waitForFunction(()=>document.querySelector('#hint').textContent.includes('등록을 해제했습니다'));
      await page.click('#close');
      await page.selectOption('#profile','base');
      await page.click('#device .back');
      await page.evaluate(()=>{window.testOut=[];});
      console.log(width,'px · offline audio, virtual serial, explicit approval, UTF-8 name, wiring, button, meter, revoke, close');
    }
    assert.deepEqual(errors,[]);
  } finally{await browser.close();}
}
run().catch(e=>{console.error(e);process.exitCode=1;});
