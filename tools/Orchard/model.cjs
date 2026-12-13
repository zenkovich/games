// Export the rest pose from the o2 OBJ assets for independent inspection in a glTF viewer.
// Mesh patches written by surfaces.cjs use one index for position, normal and UV.
const fs = require('fs'), path = require('path');
const root = path.resolve(__dirname,'../..'), asset=file=>path.join(root,'Assets/Orchard',file);
const gltf = {
    asset:{version:'2.0',generator:'Orchard / Sahur'}, scene:0, scenes:[{nodes:[0]}],
    nodes:[], meshes:[], materials:[], images:[], textures:[], buffers:[], bufferViews:[], accessors:[]
};
const chunks = [];
let size = 0;
function append(data){
    const padding = (4-data.length%4)%4;
    chunks.push(data,Buffer.alloc(padding));
    const v = gltf.bufferViews.push({buffer:0,byteLength:data.length,byteOffset:size})-1;
    size += data.length+padding;
    return v;
}
function accessor(data,width,position=false){
    const list = width===1 ? new Uint16Array(data) : new Float32Array(data);
    const entry = {bufferView:append(Buffer.from(list.buffer)),componentType:width===1?5123:5126,
        count:list.length/width,type:width===1?'SCALAR':'VEC'+width};
    gltf.bufferViews[entry.bufferView].target = width===1 ? 34963 : 34962;
    if(position){
        entry.min=[Infinity,Infinity,Infinity];
        entry.max=[-Infinity,-Infinity,-Infinity];
        list.forEach((v,i)=>{
            entry.min[i%3]=Math.min(entry.min[i%3],v);
            entry.max[i%3]=Math.max(entry.max[i%3],v);
        });
    }
    return gltf.accessors.push(entry)-1;
}
for (const name of ['Sahur','Timber']){
    const bufferView=append(fs.readFileSync(asset(name+'.png')));
    const source=gltf.images.push({mimeType:'image/png',bufferView})-1;
    const index=gltf.textures.push({source})-1;
    gltf.materials.push({name,pbrMetallicRoughness:{
        baseColorTexture:{index},metallicFactor:0,roughnessFactor:.51
    }});
}
const cache=new Map();
let triangles=0;
function mesh(name){
    if(cache.has(name))return cache.get(name);
    const pos=[],uv=[],norm=[],ids=[];
    for(const line of fs.readFileSync(asset(name+'.obj'),'utf8').trim().split('\n')){
        const [key,...a]=line.split(' ');
        if(key==='v')pos.push(...a.map(Number));
        if(key==='vn'){
            const len=Math.hypot(...a);
            if(len<.5)throw Error(name+' normal');
            norm.push(...a.map(x=>x/len));
        }
        if(key==='vt')uv.push(+a[0],1-a[1]);
        if(key==='f'){
            const face=a.map(x=>parseInt(x,10)-1);
            for(let i=2;i<face.length;i++) ids.push(face[0],face[i-1],face[i]);
        }
    }
    const attributes={POSITION:accessor(pos,3,true),NORMAL:accessor(norm,3),TEXCOORD_0:accessor(uv,2)};
    const id=gltf.meshes.push({name,primitives:[{attributes,indices:accessor(ids,1),material:name==='Sahur'?0:1}]})-1;
    cache.set(name,id);
    return id;
}
function rotation(x=0,y=0,z=0) {
    const [a,b,c]=[x,y,z].map(v=>Math.sin(v/2)), [u,v,w]=[x,y,z].map(n=>Math.cos(n/2));
    return [a*v*w-u*b*c,u*b*w+a*v*c,u*v*c-a*b*w,u*v*w+a*b*c];
}
gltf.nodes.push({name:'Tung Tung Tung Sahur',scale:[.006,.006,.006],rotation:rotation(-Math.PI/2)});
function part(parent,name,translation,angles){
    const node={name,mesh:mesh(name)};
    if(translation)node.translation=translation;
    if(angles)node.rotation=rotation(...angles);
    const id=gltf.nodes.push(node)-1;
    (gltf.nodes[parent].children??=[]).push(id);
    triangles+=gltf.accessors[gltf.meshes[node.mesh].primitives[0].indices].count/3;
    return id;
}
const trunk=part(0,'Sahur',[0,0,111]);
part(trunk,'Rings');
for(const s of [-1,1]){
    const side=s>0?'Right':'Left';
    const arm=part(trunk,'Upper',[31*s,-5,75],[.14,-s*.22]);
    const elbow=part(arm,'Forearm',[0,0,-30],[-.52,s*.21]);
    const hand=part(elbow,side+'Hand',[0,0,-30],[.12,s*.16,s*.09]);
    if(s<0)part(hand,'Prop',[2,-3,-8],[-.17,.455,-.12]);
    const thigh=part(0,'Thigh',[14*s,0,111],[-.055,-s*.037]);
    const knee=part(thigh,'Shin',[0,0,-53],[.11]);
    part(knee,side+'Foot',[0,0,-45],[-.031,0,s*.19]);
}
gltf.buffers.push({byteLength:size});
const json=JSON.stringify(gltf), head=Buffer.from(json+' '.repeat((4-json.length%4)%4));
const words=(...numbers)=>Buffer.from(new Uint32Array(numbers).buffer);
const glb=Buffer.concat([words(0x46546c67,2,28+head.length+size,head.length,0x4e4f534a),
    head,words(size,0x004e4942),...chunks]);
fs.mkdirSync(path.join(root,'Work'),{recursive:true});
fs.writeFileSync(path.join(root,'Work/Sahur.glb'),glb);
console.log(triangles,'triangles in',gltf.nodes.length-1,'parts');
