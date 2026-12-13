const sharp=require('sharp');
const {tau,noise,smooth,grid,texture,save,mix,clamp,hash}=require('./surfaces.cjs');
const {abs,max,min,PI,sin,cos,hypot,exp,pow,floor}=Math;
const assets=__dirname+'/../../Assets/Orchard/';
const blend=(a,b,t)=>a.map((c,i)=>mix(c,b[i],t));
const gain=(rgb,k)=>rgb.map(c=>c*k);

// Soil paths with gravel, tufts of lawn and contact shade below permanent edges.
grid(1,1,(u,v)=>[(u-.5)*1690,(v-.5)*2535,3]);
save('Ground');
texture('Ground',1024,1536,(u,v,i,j)=>{
    const x=(u-.5)*1690,y=(.5-v)*2535;
    const rough=noise(x/29,y/31),grain=noise(x/5,y/4),pebble=hash(i,j)-.5;
    const road=min(abs(x)-51,abs(y+122)-42,abs(y-569)-179,
        max(abs(x+60)-179,abs(y-353)-86))+rough*26+grain*13;
    const d=1-smooth((road+9)/22), shade=noise(x/74,y/63);
    const moss=blend([23,59,52],[98,144,61],smooth(.52+shade+.68*rough+.36*grain));
    const dirt=blend([102,66,58],[183,136,95],.53+.45*shade+.34*rough);
    const base=blend(moss,dirt,d);
    const edge=min(abs(abs(x)-486),abs(y-806));
    let light=1+.24*grain+.21*pebble-.28*exp(-edge*edge/1400);
    if(y>-80){
        const box=max(abs(abs(x)-234)-201,abs(y-88)-165);
        light*=.54+.46*smooth((box+3)/23);
    }
    light*=.42+.58*smooth(min(595-abs(x),1000-abs(y))/226);
    light*=1-.24*smooth((y-595)/240);
    return gain(base,light);
});
grid(32,20,(u,v)=>[(u-.5)*380,(v-.5)*316,22+7*cos((v-.5)*tau*3)+4*noise(23*u,31*v)]);
save('Soil');
texture('Soil',384,320,(u,v,x,y)=>{
    const a=cos((v-.5)*tau*3);
    const t=clamp(.38+.15*a+noise(x/19,y/13)*.48+noise(x/4,y/4)*.45+(hash(x,y)-.5)*.52);
    return blend([51,26,28],[173,88,48],t);
});
// Hemisphere curvature is continuous across the UV seam. The same fold field
// drives the geometry and the occlusion and highlights painted into each lobe.
function cortex(u,v,side){
    const a=tau*u,b=(v-.5)*PI*.999;
    const x=sin(a)*cos(b),y=-cos(a)*cos(b),z=sin(b);
    const w=x+.24*sin(5.6*y+side*.42)+.14*sin(8*z+4*x);
    const t=y+.15*cos(7*x+3*z)+.08*sin(12*y+3*x);
    const k=sin(6*w+4*z+side)+sin(9.2*t-2*x)+.42*cos(10*z+5*y);
    const valley=exp(-5*k*k);
    const r=1-.107*valley+.028*sin(7.5*y+6*z)*sin(8*x+side);
    const X=side*14.1+19.4*r*x;
    return [X,31*r*y,(23-2*y)*r*z+24, valley,
        (.66+.34*smooth(abs(X)/4))*(1.04+.14*z)*(.98-.09*abs(y))];
}
for(const [name,crease,flesh,glint] of [
    ['Rose',[145,42,72],[255,127,154],[255,191,187]],
    ['Lilac',[76,17,114],[187,95,224],[238,178,255]],
    ['Honey',[148,49,19],[247,151,45],[255,233,120]]]){
    for(const side of [-1,1])
        grid(28,16,(u,v)=>cortex(u,v,side).slice(0,3),(u,v)=>[u*.492+(side<0?.004:.504),v]);
    save(name);
    texture(name,512,256,(u,v)=>{
        const [x,y,z,f,k]=cortex(u<.5?(u-.004)/.492:(u-.504)/.492,1-v,u<.5?-1:1);
        const spec=smooth((z-24)/21)*(.78-.75*f)+.1*noise(40*u,28*v);
        return gain(blend(blend(flesh,glint,spec),crease,.8*f),k);
    });
}
// Stars and atmospheric perspective behind the houses.
grid(1,1,(u,v)=>[5000*(u-.5),1970,v*1900-250]);
save('Twilight');
texture('Twilight',768,320,(u,v,x,y)=>{
    const n=noise(x/130,y/19)+.6*noise(x/44,y/8);
    const ray=exp(-((v-.87)**2)/.052);
    const star=hash(x,y)>.997?220:0;
    return blend([19,31,70],[156,123,153],ray).map(c=>c+star+n*15);
});
grid(1,1,(u,v)=>[67+190*u,751,197+72*v]);
save('Sign');
sharp(Buffer.from(`<svg xmlns="http://www.w3.org/2000/svg" width="768" height="246" viewBox="0 0 768 246">
<rect width="768" height="246" fill="#301d19"/><rect x="10" y="10" width="748" height="226" stroke="#e59f62" stroke-width="7" fill="#211821"/>
<g text-anchor="middle" font-family="Helvetica,Arial,sans-serif" font-weight="900" fill="#ffe594">
<text x="384" y="89" font-size="66" letter-spacing="10">PENTUNGAN</text>
<text x="384" y="202" font-size="105">POS RONDA</text>
</g></svg>`)).png().toFile(assets+'Sign.png');
