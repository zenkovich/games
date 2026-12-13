const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const work = path.resolve(__dirname, '../../Work');
const url = process.env.ORCHARD_URL || 'http://127.0.0.1:17864/Game.html';
const errors = [];
const watch = page => {
    page.on('pageerror', e => errors.push(e.message));
    page.on('console', msg => {
        if (msg.type()==='error' || /exception|script error|failed to load/i.test(msg.text()))
            errors.push(msg.text().slice(0,300));
    });
    page.on('response', r => { if (!r.ok()) errors.push([r.status(),r.url()]); });
};
const frame = (page, name) => page.screenshot({path:work+'/ScreenShots/'+name+'.png'});
async function load(page) {
    watch(page);
    await page.goto(url);
    await page.waitForFunction(()=>globalThis.orchard?._time > .25);
}
function inventory() {
    let g = globalThis.orchard;
    return {
        time: +g._time.toFixed(2), money:g._money, revenue:g._revenue, sold:g._sales,
        harvested:g._picked, upgrades:g._stages, win:g._won,
        x:Math.round(g._team[0].x), y:Math.round(g._team[0].y),
        cargo:g._team.map(u => u.load.length), delivered:g._team.map(u => u.delivered),
        stock:g._stock.length, crew:g._team.filter(u=>u.active).length
    };
}
async function verifyInputs(browser) {
    const desktop = await browser.newPage({viewport:{width:1280,height:832}});
    await load(desktop);
    const rect = await desktop.locator('canvas').boundingBox();
    assert(Math.abs(rect.width/rect.height-9/16)<.001);
    await desktop.keyboard.down('ArrowRight');
    await desktop.waitForTimeout(430);
    await desktop.keyboard.up('ArrowRight');
    const keyboard = await desktop.evaluate(inventory);
    assert(keyboard.x>90);
    await frame(desktop,'12-desktop');
    await desktop.close();
    const phone = await browser.newPage({viewport:{width:360,height:640},isMobile:true,hasTouch:true,deviceScaleFactor:2});
    await load(phone);
    const px = await phone.locator('canvas').evaluate(c=>[c.width,c.height]);
    assert.deepEqual(px,[720,1280]);
    const client = await phone.context().newCDPSession(phone);
    const touch = (type, touchPoints) => client.send('Input.dispatchTouchEvent',{type,touchPoints});
    await touch('touchStart',[{x:180,y:433}]);
    await phone.waitForTimeout(100);
    await touch('touchMove',[{x:126,y:385}]);
    await phone.waitForTimeout(620);
    await frame(phone,'13-touch');
    await touch('touchEnd',[]);
    await phone.waitForTimeout(520);
    const drag = await phone.evaluate(inventory);
    assert(drag.harvested>0 && drag.x < -100);
    await phone.touchscreen.tap(148,196);
    await phone.waitForFunction(()=>orchard._sales>0,null,{timeout:4000});
    const tap = await phone.evaluate(inventory);
    await phone.close();
    return {rect,keyboard,px,drag,tap};
}

async function play(browser) {
    const page=await browser.newPage({viewport:{width:540,height:960},deviceScaleFactor:2});
    await page.addInitScript(()=>{
        const connect = AudioNode.prototype.connect;
        AudioNode.prototype.connect = function(dest,...args) {
            if (dest===this.context.destination) {
                window.soundTrack ||= this.context.createMediaStreamDestination();
                connect.call(this,window.soundTrack);
            }
            return connect.call(this,dest,...args);
        };
    });
    await load(page);
    await page.evaluate(()=>{
        const capture = document.querySelector('canvas').captureStream(30);
        if (window.soundTrack) capture.addTrack(soundTrack.stream.getAudioTracks()[0]);
        const chunks=[];
        window.recorder=new MediaRecorder(capture,{mimeType:'video/webm;codecs=vp8,opus',videoBitsPerSecond:12500000});
        recorder.ondataavailable=e=>chunks.push(e.data);
        window.recorded = new Promise(resolve => {
            recorder.onstop=()=>resolve(new Blob(chunks,{type:'video/webm'}));
        });
        recorder.start(1000);
    });
    const milestones = [];
    async function step(name) {
        const state=await page.evaluate(inventory);
        milestones.push({name,...state});
        console.log(name, JSON.stringify(state));
        assert.equal(state.harvested,state.sold+state.stock+state.cargo.reduce((a,b)=>a+b,0));
        await frame(page,name);
    }
    const pause = ms => page.waitForTimeout(ms);
    const tap = async (x,y) => { await page.mouse.click(x,y,{delay:90}); await pause(110); };
    const travel = async (x,y,ms) => { await tap(x,y); await pause(ms); };
    async function buy(id) {
        let level=await page.evaluate(id=>orchard._stages[id],id);
        await page.waitForFunction(i=>orchard._money >= orchard.price(i),id,{timeout:44000});
        await tap(99+171*id,879);
        await page.waitForFunction(([i,n])=>orchard._stages[i]===n+1,[id,level],{timeout:3000});
    }
    try {
        await frame(page,'00-web-face');
        await page.waitForFunction(()=>orchard._time>1.72);
        await frame(page,'00-chant');
        await page.waitForFunction(()=>orchard._time>2.15);
        await frame(page,'00-web-full');
        await page.waitForFunction(()=>orchard._time>3.72);
        await step('05-start');
        await pause(760);
        await travel(154,442,800);
        await travel(76,377,620);
        await travel(202,422,580);
        await step('06-harvest');
        await travel(235,302,750);
        await step('07-shop');
        if ((await page.evaluate(inventory)).harvested < 12) {
            await travel(388,426,810);
            await travel(421,380,600);
            await travel(235,309,1050);
        }
        await buy(1);
        await step('08-helper');
        await travel(380,439,920);
        await travel(455,378,600);
        await travel(320,392,500);
        await travel(227,298,1170);
        await buy(0);
        await pause(680);
        await step('09-garden');
        await travel(110,630,1590);
        await travel(179,569,730);
        await travel(208,306,1800);
        await buy(0);
        await travel(389,650,1650);
        await travel(465,587,630);
        await travel(327,589,670);
        await travel(245,306,1710);
        await buy(1);
        await travel(118,628,1540);
        await travel(170,565,580);
        await travel(232,306,1900);
        await buy(2);
        await pause(950);
        await step('10-combine');
        await travel(270,510,1100);
        await buy(2);
        await page.waitForFunction(()=>orchard._won,null,{timeout:30000});
        await step('11-finish');
        await pause(1200);
        await tap(270,555);
        await pause(1800);
        await step('14-freeplay');
        let final=await page.evaluate(inventory);
        assert(!final.win && final.sold>milestones.at(-2).sold);
        assert(final.delivered.every(n=>n>0));
        assert.equal(final.revenue-final.money,438);
        assert.deepEqual(final.upgrades,[2,2,2]);
        await page.evaluate(()=>recorder.stop());
        const data=await page.evaluate(async()=>{
            const blob=await recorded;
            return await new Promise(resolve=>{
                const reader=new FileReader();
                reader.onload=()=>resolve(reader.result.split(',')[1]);
                reader.readAsDataURL(blob);
            });
        });
        fs.writeFileSync(work+'/Videos/Orchard.webm',Buffer.from(data,'base64'));
        return milestones;
    } catch(e) {
        console.error(e, await page.evaluate(inventory),errors);
        await frame(page,'failure');
        throw e;
    } finally { await page.close(); }
}
(async()=>{
    fs.mkdirSync(work+'/ScreenShots',{recursive:true});
    fs.mkdirSync(work+'/Videos',{recursive:true});
    const browser = await chromium.launch({channel:'chrome',headless:true,args:['--enable-webgl','--ignore-gpu-blocklist','--autoplay-policy=no-user-gesture-required']});
    try {
        const inputs=await verifyInputs(browser);
        console.log('Controls',JSON.stringify(inputs));
        const milestones=await play(browser);
        assert.deepEqual(errors,[]);
        fs.writeFileSync(work+'/verification.json',JSON.stringify({chrome:browser.version(),inputs,milestones,errors},null,2));
    } finally {await browser.close();}
})().catch(e=>{console.error(e,errors);process.exitCode=1;});
