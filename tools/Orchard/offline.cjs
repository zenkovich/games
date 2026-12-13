const fs = require('node:fs');
const zlib = require('node:zlib');
const path = require('node:path');
const base = path.resolve(__dirname, '../../Bin/WebAssembly');
const read = name => fs.readFileSync(path.join(base,'Game.'+name));
const data = name => zlib.gzipSync(read(name),{level:9}).toString('base64');
const html = read('html').toString();
const tag = /<script\b[^>]*\bsrc=["']?Game\.js["']?[^>]*><\/script>/;
if (!tag.test(html)) throw Error('Missing Game.js entry point');
const loader = `<script>
async function unpack(content) {
    const bytes = Uint8Array.from(atob(content), ch => ch.charCodeAt(0));
    const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
    return new Response(stream).arrayBuffer();
}
Promise.all([unpack('${data("wasm")}'),unpack('${data("data")}'),unpack('${data("js")}')])
    .then(([wasm, assets, script]) => {
        Module.wasmBinary = new Uint8Array(wasm);
        Module.getPreloadedPackage = () => assets;
        const start = document.createElement('script');
        start.textContent = new TextDecoder().decode(script);
        document.body.appendChild(start);
    }).catch(err => { Module.setStatus('Ошибка запуска'); console.error(err); });
</script>`;
fs.mkdirSync(path.resolve(__dirname,'../../Work'),{recursive:true});
fs.writeFileSync(path.resolve(__dirname,'../../Work/Play.html'),html.replace(tag,()=>loader));
