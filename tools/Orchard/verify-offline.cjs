const assert = require('node:assert/strict');
const { chromium } = require('playwright');
const { pathToFileURL } = require('node:url');
const path = require('node:path');
(async()=>{
    const browser = await chromium.launch({channel:'chrome',headless:true});
    try {
        const page = await browser.newPage({viewport:{width:540,height:960},offline:true});
        const errors = [];
        page.on('pageerror', e=>errors.push(e.message));
        page.on('console', m=>{if(m.type()==='error') errors.push(m.text());});
        page.on('request', r=>{if(r.url().startsWith('http')) errors.push(r.url());});
        await page.goto(pathToFileURL(path.resolve(__dirname,'../../Work/Play.html')).href);
        await page.waitForFunction(()=>globalThis.orchard?._time>.25,null,{timeout:10000});
        for (let [x,y] of [[151,432],[83,381],[222,401],[230,290]]) {
            await page.mouse.click(x,y);
            await page.waitForTimeout(1050);
        }
        await page.waitForFunction(()=>orchard._money >= 24,null,{timeout:4000});
        await page.mouse.click(406,626);
        await page.waitForTimeout(550);
        const result=await page.evaluate(()=>({open:orchard._open, money:orchard._money, sold:orchard._sales}));
        console.log('Offline result',result,errors);
        assert.deepEqual(result.open,[true,true,false,true]);
        assert.deepEqual(errors,[]);
    } finally { await browser.close(); }
})().catch(e=>{console.error(e);process.exitCode=1;});
