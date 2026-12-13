const fs = require('fs'), sharp = require('sharp');
const out = __dirname + '/../../Assets/Orchard/';
const palette = [];
let vertices, faces, normals;
function reset(){vertices=new Map();faces=[];normals=new Map();}
function id(map,p){
  const key=p.map(x=>+x.toFixed(4)).join(' ');
  if(!map.has(key))map.set(key,map.size+1);
  return map.get(key);
}
function face(points,color,ns){
  if(!palette.includes(color))palette.push(color);
  const t=palette.indexOf(color)+1;
  if(!ns){
    const [a,b,c]=points;
    const u=a.map((x,i)=>b[i]-x),v=a.map((x,i)=>c[i]-x);
    const n=u.map((_,i)=>u[(i+1)%3]*v[(i+2)%3]-u[(i+2)%3]*v[(i+1)%3]);
    const l=Math.hypot(...n);
    if(!l)return;
    ns=points.map(()=>n.map(x=>x/l));
  }
  faces.push('f '+points.map((p,i)=>[id(vertices,p),t,id(normals,ns[i])].join('/')).join(' '));
}
function save(name){
  let lines=[...Array.from(vertices.keys(),k=>'v '+k),...Array.from(normals.keys(),k=>'vn '+k),
    ...palette.map((_,i)=>'vt '+(i+.5)/256+' 0.5'),...faces];
  fs.writeFileSync(out+name+'.obj',lines.join('\n')+'\n');
  console.log(name,vertices.size,faces.length);
  reset();
}
const {sin,cos,PI}=Math, tau=2*PI;
const rotate=([x,y,z],a)=>[x*cos(a)-y*sin(a),y*cos(a)+x*sin(a),z];
const add=(a,b)=>a.map((x,i)=>x+b[i]);
function rings(rows,col){
  const n=rows[0].length;
  face([...rows[0]].reverse(),col);
  for(let l=1;l<rows.length;l++)for(let i=0;i<n;i++){
    let j=(i+1)%n, a=rows[l-1], b=rows[l];
    face([a[i],a[j],b[j],b[i]],col);
  }
  face(rows.at(-1),col);
}
function box(x,y,z,w,d,h,c,b=0,a=0){
  b=Math.min(b,w*.45,d*.45,h*.45);
  const rim=(r,Z)=>{
    let X=w/2-r,Y=d/2-r,k=b*.7;
    return (b?[[-X+k,-Y],[X-k,-Y],[X,-Y+k],[X,Y-k],[X-k,Y],[-X+k,Y],[-X,Y-k],[-X,-Y+k]]:
            [[-X,-Y],[X,-Y],[X,Y],[-X,Y]]).map(([u,v])=>add([x,y,z],rotate([u,v,Z],a)));
  };
  rings(b?[rim(b,-h/2),rim(0,-h/2+b),rim(0,h/2-b),rim(b,h/2)]:[rim(0,-h/2),rim(0,h/2)],c);
}
function tube(x,y,z,r,R,h,c,n=12,axle=false){
  const row=(radius,t)=>Array.from({length:n},(_,i)=>{
    let a=tau*i/n,u=radius*cos(a),v=radius*sin(a);
    return axle?[x+t,y+u,z+v]:[x+u,y+v,z+t];
  });
  rings([row(r,-h/2),row(R,h/2)],c);
}
function ball(x,y,z,w,d,h,c,n=10,m=6,a=0){
  function point(i,j){
    let u=tau*i/n,v=Math.PI*(j/m-.5),X=cos(v)*cos(u),Y=cos(v)*sin(u),Z=sin(v);
    let normal=rotate([X/w,Y/d,Z/h],a),l=Math.hypot(...normal);
    return [add([x,y,z],rotate([w*X,d*Y,h*Z],a)),normal.map(t=>t/l)];
  }
  for(let i=0;i<n;i++)for(let j=0;j<m;j++){
    let row=[point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1)];
    if(j===0)row.shift();
    if(j===m-1)row.pop();
    face(row.map(p=>p[0]),c,row.map(p=>p[1]));
  }
}
let seed=483;
function rand(){seed=seed*16807%2147483647;return seed/2147483647;}
const ink='252144',ivory='fff0bf',snow='fffef2',lemon='ffd12c',amber='ff8b13',red='fa454d',jade='0ac788',
  wood='af5630',gold='ffb533',honey='ffcd75',sand='ffdd95',berry='d72f68',teal='10bcd4',sky='78edff',denim='4a46ac';
reset();
function rod(a,b,r,c,n=7,R=r){
  const vec=b.map((v,i)=>v-a[i]),len=Math.hypot(...vec);
  const [x,y,z]=vec.map(v=>v/len),h=Math.hypot(x,y);
  const u=h?[y/h,-x/h,0]:[1,0,0], v=[-z*u[1],z*u[0],x*u[1]-y*u[0]];
  rings([a,b].map((p,j)=>Array.from({length:n},(_,i)=>p.map((q,k)=>
    q+(u[k]*cos(tau*i/n)+v[k]*sin(tau*i/n))*(j?R:r)))),c);
}
const walnut='633931',cedar='985235',oak='b97641',black='241e33',lamp='fff8be',iron='3f3841';
const plank=[oak,cedar,'ab653c','935130'];
function blade(x,y,z,a,len,w,h,dip,c,n=5){
  const at=(t,s)=>add([x,y,z],rotate([len*t,w*s*sin(PI*t)**.74,
    t*h-dip*t*t-abs(s)*w*.33*sin(PI*t)],a));
  for(let i=0;i<n;i++)for(let s of [-1,1]){
    let t1=i/n,t2=(i+1)/n;
    const row=[at(t1,0),at(t2,0),at(t2,s),at(t1,s)];
    if(!i)row.pop();
    if(i===n-1)row.splice(2,1);
    face(s>0?row:row.reverse(),s===1?c[0]:c[1]);
  }
}
const abs=Math.abs;
const greens=[['28674a','397d4d'],['56802b','80ad30'],['10554a','237156'],['598a28','93bd32']];
for(let k=0;k<8;k++){
  const a=k*tau/8;
  blade(0,0,4,a,41+(k%2)*3,10,14+k%3*9,10,greens[k%4],4);
}
save('Leaves');
for(let s of [-1,1]){
  box(0,s*161,23,403,14,38,'925335',4);
  box(0,s*161,42,403,15,6,oak,2);
  box(s*193,0,23,15,322,38,'925335',4);
  box(s*193,0,42,16,322,6,oak,2);
  for(let t of [-1,1]){
    box(s*193,t*161,31,29,29,62,wood,4);
    box(s*193,t*161,60,32,32,12,'c27d43',4);
    tube(s*193,t*161,68,4,4,4,'805040',8);
  }
}
for(let k=0;k<80;k++)ball((rand()-.5)*356,(rand()-.5)*286,28,6,4,3,k%2?'c57549':'904125',5,3);
save('Plot');
for(let s of [-1,1]){
  for(let k=0;k<8;k++){
    box(-160+k*46,149*s,3,28,7,4,'dbc593',1);
    if(k<6) box(s*181,-115+k*46,3,7,28,4,'dbc593',1);
  }
}
box(0,0,14,117,108,23,'365846',10);
box(0,0,28,105,95,23,'69934b',10);
box(0,0,42,60,19,10,snow,3);
box(0,0,43,19,60,10,snow,3);
save('Future');
function eyes(w,y,z,r,glow=false){
  for(let s of [-1,1]){
    ball(w*s,y,z,r,r*.6,r*1.14,glow?sky:snow);
    if(!glow){
      ball(w*s+1,y-r*.5,z+2,r*.61,r*.38,r*.77,ink);
      ball(w*s-1,y-r*.82,z+5,r*.24,r*.16,r*.25,snow,6,4);
    }
  }
}
// Customers have an offset jaw, uneven eyes, fingers, a torn suit and a different silhouette each.
for(let i=0;i<3;i++){
  const coat=['4a5285','86384c','226975'][i],skin=['8ab871','65ba93','a4be6b'][i],deep='3a7052';
  ball(0,2,66,23,17,30,coat,12,8);
  box(0,-12,69,17,6,31,ivory,2);
  box(0,-16,68,6,4,25,'c93639',1,-.2);
  for(let s of [-1,1]){
    rod([s*8,1,54],[s*11,-s*5,27],10,'393552',8,8);
    rod([s*11,-s*5,27],[s*12,s*4,9],7,'3b3652');
    ball(s*12,s*4-7,8,10,18,8,ink);
    rod([s*18,1,81],[s*29,-15,67],10,coat,8,8);
    ball(s*19,1,80,10,12,11,coat);
    rod([s*29,-15,67],[s*24,-43,79+4*s],6,skin,8,4);
    ball(s*24,-44,79+4*s,6,8,5,skin,8,5);
    for(let j=-1;j<=1;j++)rod([s*24+j*3,-47,80+4*s],[s*25+j*4,-57,76+4*s-j],1.8,skin,5,1);
    rod([s*14,-13,82],[s*6,-17,65],4,coat);
  }
  ball(0,-9,113,35,30,33,skin,18,13);
  ball(0,-19,97,27,23,24,skin,14,10);
  ball(0,-39,94,17,5,10,'311e33');
  ball(-3,-43,89,9,2,3,'bb5261');
  for(let j of [-2,-1,1,2])box(j*5,-44,99+(j%2),4.7,4,j%2?7:5,ivory,1);
  for(let s of [-1,1]){
    const r=s>0?13:10;
    ball(s*32,-10,111,6,5,9,skin);
    ball(s*15,-33,118+s,r+4,7,r+4,deep);
    ball(s*15,-37,118+s,r,9,r,snow,14,8);
    ball(s*16-1,-45,118+s,5,3,6,black);
    ball(s*16,-48,121+s,1.7,1,1.7,snow,7,4);
    ball(s*4,-42,108,2,2,3,deep,7,4);
  }
  for(let j=0;j<8;j++)ball(-29+j*8,-16+4*rand(),132+rand()*6,4,4,4,deep,6,4);
  if(i===0){
    for(let k=0;k<8;k++)ball(-17+k*4,-13+7*sin(k),142,8,9,6,k%2?'f87f98':'b73761');
    for(let j=-2;j<=2;j++)rod([j*9,-3,136],[j*11+3,4,148+rand()*9],3,iron,6,.5);
  }
  if(i===1){
    tube(0,-8,140,44,44,5,black,22);tube(0,-8,152,26,30,23,black,20);
    tube(0,-8,147,28,29,8,'c42e44',20);
  }
  if(i===2){
    tube(0,-10,140,42,42,5,amber,18);ball(0,-8,140,36,32,18,lemon,16,8);
    box(0,-15,155,10,43,6,amber,2);
  }
  save('Customer'+i);
}
for(let i=0;i<2;i++){
  const c=i?red:teal;
  tube(0,0,24,19,25,32,ink);
  box(0,0,48,48,39,41,c,8);
  box(0,0,84,74,56,52,ivory,10);
  box(0,-24,84,61,17,40,ink,7);
  eyes(13,-34,85,6,true);
  for(let s of [-1,1]){
    box(s*38,0,81,14,30,30,c,5);
    ball(s*32,-8,44,12,11,14,ink);
    ball(s*33,-14,42,12,12,10,c);
  }
  tube(0,0,118,4,3,25,ink,8);
  ball(0,0,133,10,10,10,c);
  tube(0,0,108,33,27,10,c,14);
  save('Helper'+i);
}
box(0,0,41,122,142,53,amber,12);
box(0,-26,66,107,78,28,lemon,8);
box(0,-5,105,88,73,70,ink,9);
box(0,-16,110,83,57,48,'25c8e7',6);
box(0,-42,114,65,10,8,sky,2);
box(0,-5,143,107,94,16,lemon,6);
tube(0,-5,161,10,9,20,red);
box(0,49,82,113,53,35,amber,6);
box(0,49,101,115,58,10,lemon,4);
box(0,49,107,98,45,4,wood);
for(let s of [-1,1]){
  for(let k of [-1,1]){
    tube(62*s,44*k,32,33,33,31,ink,12,true);
    tube(78*s,44*k,32,20,20,7,amber,12,true);
    tube(82*s,44*k,32,10,10,8,ivory,10,true);
  }
  box(82*s,-87,35,17,71,51,red,6);
  box(35*s,-68,64,20,9,14,snow,3);
}
for(let s of [-1,1]){
  rod([s*39,-34,81],[s*39,-34,136],4,iron);
  for(let i=0;i<12;i++)for(let k of [-1,1]){
    const a=tau*i/12;
    box(s*62,44*k+32*cos(a),32+32*sin(a),32,8,8,'34293b');
  }
  for(let j=-2;j<=2;j++)box(s*10*j,-67,65,6,5,19,iron,1);
}
tube(44,28,123,6,5,77,iron);
tube(44,28,158,8,8,8,ink);
save('Combine');
tube(0,0,0,23,23,151,'b93c38',12,true);
for(let k=0;k<6;k++){
  let a=k*tau/6;
  box(0,26*cos(a),26*sin(a),146,9,9,lemon,1);
}
save('Rotor');
function palm(x,y,h,lean){
  const p=[x+lean,y,h];
  rod([x,y,2],p,15,'573635',9,9);
  for(let i=0;i<10;i++){
    const a=tau*i/10+rand()*.3,l=108+rand()*83;
    blade(...p,a,l,21+rand()*10,50+rand()*160,160,greens[i%2?0:2],8);
  }
  for(let s of [-1,1])ball(x+lean+s*9,y,h-6,14,15,18,'926037',8,5);
}
for(let s of [-1,1]){
  for(let k=0;k<10;k++){
    const y=814-170*k;
    if(y>450&&y<730)continue;
    box(s*490,y,37,23,26,75,cedar,3);
    box(s*490,y,78,27,30,8,oak,2);
    if(y<450)for(let z of [26,57])box(s*490,y+85,z,11,169,12,cedar,2);
    for(let j=0;j<5;j++){
      let x=s*(520+rand()*55);
      for(let k=0;k<6;k++)blade(x,y+35*j,4,k*1.05,32+rand()*60,13,68+rand()*92,57,greens[j%4],4);
    }
  }
  for(let k=0;k<6;k++)palm(s*(570+rand()*81),925-k*366,220+rand()*174,-s*49);
  palm(s*303,911,412,-s*35);
}
save('Grove');
for(let i=0;i<1180;i++){
  const x=rand()*1030-515,y=rand()*1760-880;
  if(abs(x)<58||abs(y+122)<49||y>288||abs(x)<430&&y>-76)continue;
  for(let j=0;j<3;j++)blade(x,y,2,rand()*tau,5+rand()*12,2,10+rand()*20,5,greens[i%4],2);
}
for(let i=0;i<266;i++){
  const x=rand()*965-482,y=rand()*1500-750;
  if(abs(x)<56||abs(y+122)<49||y>373)
    ball(x,y,3,1+rand()*6,2+rand()*3,1+rand()*1.4,i%2?'b58159':'805a42',6,3);
}
save('Grass');
function lantern(x,y,z){
  tube(x,y,z,14,14,34,lamp,12);
  ball(x,y,z,15,15,19,lamp,12,8);
  for(let s of [-1,1])tube(x,y,z+s*17,13,13,5,iron,10);
  tube(x,y,z+23,24,6,11,iron,12);
  tube(x,y,z-23,6,4,7,walnut,8);
  for(let s of [-1,1])box(x+s*14,y,z,3,4,33,iron);
}
for(let s of [-1,1])for(let y of [-479,354]){
  const x=s*472;
  tube(x,y,124,7,5,248,iron,10);
  tube(x,y,39,15,10,78,black,10);
  rod([x,y,233],[x-s*38,y,283],5,iron);
  rod([x-s*38,y,283],[x-s*75,y,283],5,iron);
  tube(x-s*75,y,271,3,3,26,iron);
  lantern(x-s*75,y,241);
}
function roof(x,y,z,w,d,h){
  for(let s of [-1,1]){
    const top=[x,y,z+h],rim=[x,y+d*s,z];
    const patch=[add(top,[-w,0,0]),add(top,[w,0,0]),add(rim,[w,0,0]),add(rim,[-w,0,0])];
    face(s>0?patch:patch.reverse(),'592d32');
    rod(add(rim,[-w,0,-6]),add(rim,[w,0,-6]),10,walnut);
    for(let u=-w;u<=w;u+=19)
      rod(add(top,[u,0,0]),add(rim,[u,0,0]),7,['883b34','793437','904332'][floor((u+w)/19)%3],7);
  }
  rod([x-w-16,y,z+h],[x+w+16,y,z+h],12,'a85239',9);
}
// Night watch shelter, raised sign and backlit shutters behind the queue.
const floor=Math.floor;
for(let i=-5;i<=5;i++){
  const x=64*i;
  box(x,938,144,62,12,285,plank[abs(i)%4]);
  if(abs(i)===5||!i)continue;
  box(x,929,160,60,7,109,'ffb555');
  box(x,924,160,5,7,109,walnut);
}
for(let x of [-350,-37,316]){
  box(x,775,147,20,24,294,cedar,3);
  box(x,775,30,30,32,54,walnut,4);
  for(let s of [-1,1])rod([x,773,211],[x+s*58,773,285],7,cedar);
}
box(0,771,278,724,22,25,oak,3);
box(145,764,233,233,19,79,cedar,3);
roof(0,896,284,373,160,108);
for(let x of [-289,-110,285]){
  tube(x,729,255,2,2,62,iron);
  lantern(x,729,201);
}
for(let x of [-534,567]){
  box(x,1237,178,342,266,356,'443243');
  for(let s of [-1,1])box(x+s*69,1098,201,56,11,72,'d88043');
  roof(x,1237,335,215,170,112);
}
for(let i=-7;i<=7;i++){
  const at=t=>[t*69,690,331+.99*t*t];
  rod(at(i),at(i+1),1.4,black,5);
  ball(...at(i),8,8,9,lamp,9,5);
}
save('Village');
// The sales counter leaves a clear view of the waiting customers from above.
box(-67,0,47,461,80,89,walnut,6);
for(let i=-10;i<=5;i++){
  box(i*29,-42,48,27,10,79,plank[abs(i)%4],2);
  for(let s of [-1,1])ball(i*29,-48,45+s*28,2,2,2,iron,5,4);
}
for(let k=-1;k<=1;k++)box(-69,k*34,94,493,33,17,plank[k+1],3);
box(0,-51,52,128,14,58,black,6);
for(let j=-1;j<=1;j++){
  ball(j*34,-61,52,13,6,15,amber);
  ball(j*34,-64,54,10,5,12,lemon);
}
for(let s of [-1,1])box(-226+76*s,4,146,12,12,128,walnut,2);
roof(-225,0,185,99,55,30);
box(-225,10,221,90,61,17,walnut,3);
lantern(-286,-30,143);
save('Kiosk');
box(0,0,8,295,122,5,'237a66',2);
box(0,0,11,274,105,3,'33b182',1);
for(let s of [-1,1])for(let t of [-1,1])box(s*16,20*t,16,45,13,5,ivory,2,-s*.56);
for(let i=-3;i<=3;i++)box(i*41,-57,13,26,10,6,snow,2);
for(let s of [-1,1])for(let i=0;i<3;i++)box(s*146,-35+i*38,13,10,22,6,snow,2);
save('Unload');
for(let k=0;k<12;k++){
  let a=k*tau/12;
  box(57*cos(a),57*sin(a),2,8,22,3,ivory,1,a);
}
save('Marker');
for(let s of [-1,1]){
  box(16*s,0,0,48,12,14,lemon,3,.61*s);
  box(16*s,0,-5,50,14,15,amber,3,.61*s);
}
save('Pointer');
tube(0,0,0,20,20,9,amber,12);
tube(0,0,6,17,17,6,lemon,12);
box(0,0,10,6,20,3,ivory);
save('Coin');
if(palette.length>256)throw Error('Palette exceeded');
const pixels=Buffer.alloc(256*8*8*3);
for(let i=0;i<pixels.length/3;i++)pixels.writeUIntBE(parseInt(palette[Math.floor(i/8)%256]||'ffffff',16),i*3,3);
sharp(pixels,{raw:{width:2048,height:8,channels:3}}).png().toFile(out+'Swatches.png');
