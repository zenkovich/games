// Local measurements in orchard units. The actor origin is the pelvis, 111 units above the ground.
const sharp=require('sharp');
const {tau,clamp,mix,smooth,noise,texture,grid,save}=require('./surfaces.cjs');
const {abs,sin,cos,exp,sqrt,PI,hypot,min,max,floor}=Math;
const bell=(x,y)=>exp(-x*x-y*y);
const px=a=>512+498*sin(a), py=z=>(195-z)*14.85-44;
function wood(u,v){
    const x=u+.004*noise(u*9,v*3)+.0009*sin(15*v+u*140);
    const grain=32*noise(x*60,v*2)+36*noise(x*176,v*4)+20*noise(x*500,v*12)
        +21*noise(x*970,v*87)+15*noise(x*1250,v*1190)-38*max(0,noise(x*320,v*5))**2;
    const tone=.82+.34*(1-v)+.12*noise(u*17,v*1.8);
    return [193,99,43].map((c,i)=>(c+grain*(1-.24*i))*tone);
}
async function material(){
    const {data,info}=await sharp(__dirname+'/art/Face.png').removeAlpha()
        .resize(1024,1536,{fit:'fill'}).raw().toBuffer({resolveWithObject:true});
    await texture('Sahur',1536,1536,(u,v)=>{
        const a=(u-.5)*tau, z=195*(1-v),x=px(a),y=py(z);
        const m=smooth((1.44-abs(a))/.49)*smooth(y/173)*smooth((1534-y)/215);
        const col=wood(u,v);
        if(m>0){
            const k=info.channels*(floor(x)+1024*floor(y));
            for(let i=0;i<3;i++) col[i]=mix(col[i],data[k+i]*(i===0?1.02:1),m);
        }
        return col;
    });
    await texture('Timber',512,512,(u,v)=>{
        if(v<.65)return wood(u,v);
        const r=hypot(u-.5,v-.824)+noise(13*u,18*v)*.007;
        const ring=sin(470*r+4*sin(76*r))+noise(u*230,v*210);
        return [223+ring*12,151+ring*17,75+ring*13];
    });
}
// Continuous carved relief, including brow ridges, eyelid rims, spherical corneas and the rolled lip.
function relief(x,y){
    const d=abs(x-512), e=d-270;
    const eye=hypot(e/169,(y-602)/143);
    const lip=y-(1164-112*(d/320)**2.45);
    const bridge=10*bell(d/85,(y-785)/256);
    const nose=13*bell(d/105,(y-956)/83)+6*bell((d-112)/55,(y-958)/64);
    const cheeks=11*bell((d-327)/216,(y-850)/125)+6*bell((d-200)/325,(y-910)/438);
    const brow=8.7*bell(e/212,(y-308-e*e*.0018)/95);
    const socket=-5.6*bell(e/224,(y-555)/210);
    const globe=13*sqrt(max(0,1-(eye/1.12)**2))*smooth((1.12-eye)*9);
    const lid=3.9*bell((eye-1.075)/.12,0);
    const smile=(4*bell(d/291,(lip+55)/44)+6*bell(d/244,(lip-51)/48)
        -2.1*bell(d/335,lip/19)-3.2*bell((d-314)/53,lip/45));
    const chin=5.5*bell(d/220,(y-1310)/106);
    return bridge+nose+cheeks+brow+socket+globe+lid+smile+chin;
}
function trunk(u,v){
    const a=(u-.5)*tau,z=v*195;
    const edge=max(0,z-186);
    const r=31.4+.62*v+.42*sin(v*4)-9+sqrt(max(0,81-edge*edge))
        -1.1*exp(-z*z/2)+.13*sin(13*a+v)+.12*sin(a*22+sin(5*v));
    const m=smooth((1.47-abs(a))/.56)*smooth((z-83)/26);
    return [r*sin(a),-r*cos(a)-m*relief(px(a),py(z)),z];
}
// More samples in the front sector, so the profile of the eyelids stays round in close shots.
grid(144,115,trunk,undefined,i=>{
    const t=(i-72)/72;
    return .5+.5*t*(.56+.44*t**4);
},j=>j<10?j*.043:.43+.57*(j-10)/105);
save('Sahur');
function cap(z,r,sign){
    grid(72,5,(u,v)=>[sin(tau*u)*r*v*sign,cos(tau*u)*r*v,z+sign*(1-v*v)*1.2],
        (u,v,p)=>[.5+p[0]*.005,.176+p[1]*.005],undefined,undefined,true);
}
cap(195,23,1);cap(.1,30.5,-1);
save('Rings');
// C1 splines through variable elliptical sections. Rows are [height, rx, ry, x, y].
function loft(rows,n=16,steps=2){
    const path=rows.map(([z,r,d=r,x=0,y=0])=>[z,r,d,x,y]);
    const at=i=>path[max(0,min(path.length-1,i))];
    grid(n,(path.length-1)*steps,(u,v)=>{
        const k=v*(path.length-1),i=floor(k),t=k-i;
        const [z,r,d,x,y]=at(i).map((b,j)=>{
            const a=at(i-1)[j],c=at(i+1)[j],e=at(i+2)[j];
            return b+.5*t*(c-a+t*(2*a-5*b+4*c-e+t*(3*(b-c)+e-a)));
        });
        return [x+r*sin(tau*u),y-d*cos(tau*u),z];
    },(u,v)=>[.05+.82*u,.38+.57*v]);
}
function oval(x,y,z,rx,ry,rz,n=12){
    grid(n,8,(u,v)=>{
        let a=PI*(v-.5)*.999;
        return [x+rx*cos(a)*sin(tau*u),y-ry*cos(a)*cos(tau*u),z+rz*sin(a)];
    },(u,v)=>[.1+.6*u,.48+.48*v]);
}
loft([[-60,.1],[-58,5],[-53,7,8,0,-1],[-45,6.2],[-18,7.9,8.3,0,.8],[-6,8.5],[4,7],[8,.1]]);
save('Thigh');
loft([[-48,5.9],[-44,5.1],[-39,4.7],[-21,5.9,7,0,1.1],[-10,6.4,7.3,0,1],[-2,6.8,7.1],[4,5.4],[6,.1]]);
save('Shin');
loft([[-35,.1],[-33,3.4],[-29,4.2],[-19,4.5,5.1,0,-.8],[-4,5.6],[1,5.7],[5,3.5],[6,.1]]);
save('Upper');
loft([[-32,2.8],[-28,2.9],[-20,3.1],[-8,3.8],[-2,4.3],[3,3],[4,.1]]);
save('Forearm');
for(const s of [-1,1]){
    loft([[-13,.1,.1,0,-7],[-12,9,16,0,-8],[-9,11,18,0,-9],[-6,10,16,0,-8],
        [-2,7.2,10,0,-3],[4,5.4,6],[9,4.9,4.9],[11,.1]],24,3);
    for(let j=0;j<5;j++){
        const x=s*[-8.1,-3,1.8,6,9.7][j],y=-26+.35*j*j,r=3.4-j*.36;
        oval(x,y,-10,r,7.1-.61*j,r);
        oval(x*.92,y+5,-8.5,r*.9,7.4,r*.77);
    }
    save(s===1?'RightFoot':'LeftFoot');
    oval(0,-.8,-4,3.3,5,6.2);
    for(let j=0;j<4;j++){
        const y=j*2.3-4.2,l=14.5-(j-1)**2*.8;
        loft([[-l,.08,.08,-s*3,y],[-l+.8,1,1,-s*2.6,y],[-10,1.2,1.1,-s*.3,y],
            [-6,1.35,1.2,s*.55,y],[-3,.1,.1,0,y]],9);
    }
    loft([[-10,.1,.1,-s*4.8,-6],[-9,1.3,1.4,-s*4.5,-6],[-5,1.6,1.7,-s*3.6,-5],[0,1,1,0,-3]],10);
    save(s===1?'RightHand':'LeftHand');
}
loft([[-139,.1],[-138,6.8],[-135,10.2],[-130,10.9],[-92,9.2],[-54,6.4],[-15,3.6],[4,3.4],[6,4.4],[8,4.1],[9,.1]],24,4);
save('Prop');
material().catch(e=>{console.error(e);process.exitCode=1;});
