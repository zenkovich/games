const sharp = require('sharp'), fs=require('node:fs');
const dir = __dirname+'/../../Assets/Orchard/';
const ink='#241c2e';
function png(name,w,h,body){
    const markup = '<svg xmlns="http://www.w3.org/2000/svg" width="'+w*2+'" height="'+h*2+'" viewBox="0 0 '+w+' '+h+'">'+body+'</svg>';
    return sharp(Buffer.from(markup)).png().toFile(dir+name+'.png');
}
function pill(w,h,r,base,top,bottom){
    const rect=(x,y,a,b,r,c)=>'<rect x="'+x+'" y="'+y+'" width="'+a+'" height="'+b+'" rx="'+r+'" fill="'+c+'"/>';
    return rect(0,2,w,h-2,r,ink)+rect(3,3,w-6,h-9,r-3,bottom)+rect(3,1,w-6,h-13,r-3,base)+rect(6,4,w-12,h-23,r-6,top);
}
const coin='<circle cx="32" cy="34" r="29" fill="#df6c22" stroke="#58263a" stroke-width="3"/><circle cx="32" cy="29" r="26" fill="#ffb119" stroke="#ffeb67" stroke-width="5"/><path d="M32 9 38 22 53 24 42 35 44 49 32 42 19 49 21 35 11 24 26 22Z" fill="#fff499" stroke="#f19714" stroke-width="2"/>';
png('Token',64,66,coin);
png('Value',158,62,pill(158,62,29,'#df9845','#282137','#653c36'));
png('Ribbon',408,53,pill(408,53,25,'#a76b38','#302438','#201926'));
png('Dialog',460,315,pill(460,315,42,'#fed077','#fff4d7','#b87d54'));
png('Action',280,69,pill(280,69,28,'#30c689','#55e6a2','#148764'));
png('Joystick',120,120,'<circle cx="60" cy="60" r="57" stroke="#fff" stroke-width="5" fill="#311648" fill-opacity=".33" stroke-opacity=".83"/>');
png('Thumb',64,64,'<circle cx="32" cy="32" r="29" stroke="#fff" stroke-width="4" fill="#fff" fill-opacity=".74"/>');
png('Basket',72,68,'<g stroke="#522045" stroke-width="4" stroke-linejoin="round"><path fill="#f97ba3" d="M7 32Q2 13 17 13Q23 0 36 7Q50 1 54 13Q71 14 65 33L36 44Z"/><path d="M36 7V30M18 14Q29 14 26 24M52 15Q42 15 45 25" fill="none"/><path d="M6 32H66L58 60Q34 68 14 60Z" fill="#db8227"/><rect x="3" y="29" width="66" height="11" rx="4" fill="#ffcd57"/></g><path d="M24 45 26 57M36 45V58M48 45 46 57" stroke="#ffeda0" stroke-width="5"/>');
const icons=[
  '<path d="M5 23 44 12 87 22 48 41Z" fill="#8e422f"/><path d="M5 23 48 35 87 22V36L48 50 5 37Z" fill="#ffac42"/><path d="M43 25Q18 32 15 7Q36 0 43 25Q48 0 72 4Q68 26 43 25" fill="#83ed49"/>',
  '<path d="M44 6V18" stroke-width="5"/><circle cx="44" cy="6" r="6" fill="#ff535e"/><rect x="9" y="23" width="70" height="18" rx="7" fill="#26c3db"/><rect x="15" y="13" width="58" height="37" rx="12" fill="#fff7c7"/><rect x="20" y="21" width="48" height="23" rx="9" fill="#292452"/><path d="M33 30V35 M54 30V35" stroke="#54efff" stroke-width="6"/>',
  '<path d="M15 36V12H49V23H74V40H15Z" fill="#ffad24"/><rect x="21" y="8" width="30" height="22" rx="4" fill="#73e6ff"/><rect x="16" y="4" width="39" height="7" rx="3" fill="#ff5344"/><path d="M65 21V10" stroke-width="6"/><circle cx="24" cy="37" r="15" fill="#44315c"/><circle cx="24" cy="37" r="7" fill="#ffa936"/><circle cx="68" cy="40" r="11" fill="#44315c"/><circle cx="68" cy="40" r="5" fill="#ffe75a"/>'
];
for(let i=0;i<3;i++)for(let state of ['Save','Buy','Max']){
    let card=pill(158,131,25,'#cc8037','#ffedc2','#7a3925');
    const tone={Save:'#594055',Buy:'#128058',Max:'#17797c'}[state];
    card+='<rect x="10" y="80" width="138" height="36" rx="16" fill="'+tone+'"/>';
    card+='<g transform="translate(35 3)" stroke="'+ink+'" stroke-width="3.7" stroke-linejoin="round" stroke-linecap="round">'+icons[i]+'</g>';
    if(state!=='Max')card+='<g transform="translate(32 83) scale(.43)">'+coin+'</g>';
    png(state+i,158,131,card);
}
function sound(name,notes,duration){
    const rate=22050, count=Math.floor(duration*rate), data=Buffer.alloc(count*2+44);
    data.write('RIFF',0);data.writeUInt32LE(data.length-8,4);data.write('WAVEfmt ',8);
    data.writeUInt32LE(16,16);data.writeUInt16LE(1,20);data.writeUInt16LE(1,22);
    data.writeUInt32LE(rate,24);data.writeUInt32LE(2*rate,28);data.writeUInt16LE(2,32);data.writeUInt16LE(16,34);
    data.write('data',36);data.writeUInt32LE(count*2,40);
    for(let i=0;i<count;i++){
        let mix=0;
        for(let [freq,start,decay,sweep=0] of notes){
            let t=i/rate-start;
            if(t<0)continue;
            mix+=Math.sin(6.28318*(freq*t+sweep*t*t))*Math.min(1,t*500)*Math.exp(-t*decay);
        }
        data.writeInt16LE(Math.round(mix*9700*Math.min(1,(count-i)/170)),44+i*2);
    }
    fs.writeFileSync(dir+name+'.wav',data);
}
sound('Pluck',[[354,0,27,2100],[696,.008,43,1400]],.125);
sound('Register',[[1152,0,28],[1536,.048,19]],.23);
sound('Fanfare',[[392,0,11],[494,.105,10],[587,.21,10],[784,.33,8],[1175,.33,12]],.82);
sound('Tung',[[157,0,7,-29],[309,0,15,-28],[793,0,45],[1460,.004,108]],.42);
// Short, outlined impact captions and a customer's speech bubble.
for(let i=0;i<4;i++){
    let text = i===3?'SAHUR!':Array(i+1).fill('TUNG').join(' ');
    const size=[76,58,44,82][i];
    const layer=(y,fill,stroke,w)=>'<text x="240" y="'+y+'" font-family="Helvetica,Arial,sans-serif" font-weight="900" letter-spacing="-1" font-size="'+size+'" text-anchor="middle" stroke-linejoin="round" stroke="'+stroke+'" stroke-width="'+w+'" fill="'+fill+'">'+text+'</text>';
    png('Chant'+i,480,122,'<g transform="rotate('+(i%2?2:-3)+' 240 60)">'+layer(93,'#130e19','#170f1c',12)+layer(87,'#fff2da','#21141c',10)+layer(87,i===3?'#ffcd48':'#fff8db','none',0)+'</g>');
}
png('Quip',201,53,'<path fill="#ffedbf" stroke="#30202c" stroke-width="3" d="M20 2H181Q198 2 198 20T181 38H158L167 50L137 38H20Q2 38 2 20T20 2Z"/>');
