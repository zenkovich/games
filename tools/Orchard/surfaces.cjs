// Parametric patches for o2. OBJ uses +Z up, front at -Y and V=1 along the top.
const fs=require('fs'), sharp=require('sharp');
const out=__dirname+'/../../Assets/Orchard/';
const {min,max,cos,sin,PI,floor}=Math, tau=PI*2;
const clamp=t=>max(0,min(t,1)), mix=(a,b,t)=>a+(b-a)*t;
const smooth=t=>clamp(t)**2*(3-2*clamp(t));
function hash(i,j){
    let n=Math.imul(i,12449)^Math.imul(j,79517);
    n=Math.imul(n^(n>>>16),0x7feb352d);
    n=Math.imul(n^(n>>>15),0x846ca68b);
    return ((n^(n>>>16))>>>0)/4294967296;
}
function noise(x,y){
    const i=floor(x),j=floor(y),s=smooth(x-i);
    return mix(mix(hash(i,j),hash(i+1,j),s),mix(hash(i,j+1),hash(i+1,j+1),s),smooth(y-j))-.5;
}
function texture(name,width,height,sample) {
    const raw=Buffer.alloc(width*height*3);
    for(let y=0,k=0;y<height;y++)for(let x=0;x<width;x++){
        const c=sample((x+.5)/width,(y+.5)/height,x,y);
        for(let d=0;d<3;d++)raw[k++]=Math.round(clamp(c[d]/255)*255);
    }
    return sharp(raw,{raw:{width,height,channels:3}}).png().toFile(out+name+'.png');
}
const cross=([x,y,z],[a,b,c])=>[y*c-z*b,z*a-x*c,x*b-y*a];
const sub=(a,b)=>a.map((x,i)=>x-b[i]);
const unit=a=>a.map(x=>x/(Math.hypot(...a)||1));
const line=a=>a.map(x=>+x.toFixed(5)).join(' ');
let vertices=[],faces=[];
function grid(nx,ny,point,uv=(u,v)=>[u,v],xAt=i=>i/nx,yAt=j=>j/ny,pole=false){
    const base=vertices.length+1, e=.00001;
    for(let j=0;j<=ny;j++)for(let i=0;i<=nx;i++){
        const u=xAt(i),v=yAt(j),p=point(u,v);
        // A radial cap converges to one centre vertex. Take the tangent on the first ring.
        const center = pole && j===0;
        const sampleV = center ? e : v;
        const du=sub(point(u+e,sampleV),point(u-e,sampleV));
        const dv=sub(point(u,v+e),point(u,v-e));
        vertices.push([line(p),line(uv(u,v,p)),line(unit(cross(du,dv)))]);
        if(i<nx&&j<ny){
            const k=base+j*(nx+1)+i;
            const indices=center ? [base,k+nx+2,k+nx+1] : [k,k+1,k+nx+2,k+nx+1];
            faces.push('f '+indices.map(id=>[id,id,id].join('/')).join(' '));
        }
    }
}
function save(name){
    if(vertices.length>=65535)throw Error(name+' exceeds o2 mesh limit');
    const lines=['v ','vt ','vn '].flatMap((tag,d)=>vertices.map(a=>tag+a[d]));
    fs.writeFileSync(out+name+'.obj',lines.concat(faces).join('\n')+'\n');
    console.log(name,vertices.length,faces.length*2);
    vertices=[];faces=[];
}
module.exports={tau,clamp,mix,smooth,hash,noise,texture,grid,save};
