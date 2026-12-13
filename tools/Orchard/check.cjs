const fs=require('node:fs'), vm=require('node:vm'), assert=require('node:assert/strict');
const env={o2:{Component:class{}}};
vm.runInNewContext(fs.readFileSync(__dirname+'/../../Assets/Orchard/Orchard.js','utf8'),env);
const g=new env.Orchard();
g.OnStart();
const run=(n)=>{for(let j=0;j<Math.round(n*60);j++){g.Update(1/60); g._events.length=0;}};
const step=(x,y)=>{g._x=x;g._y=y;run(.43);g._x=g._y=0;run(.5)};
step(-1,1);step(-1,0);step(1,0);step(1,1);step(0,1);run(5);
console.log(g._team[0],g._money);
assert(g._sales>0);
for(let i of [0,1,2,1,0,2]){
    g._money+=g.price(i);
    g.buy(i);
    run(3);
}
run(15);
assert(g._won);g._won=false;
for(let i=0;i<240;i++){
    run(1);
    const held=g._team.reduce((total,v)=>total+v.load.length,0);
    assert.equal(g._picked,held+g._sales+g._stock.length);
    assert(g._stock.length<=24);
    for(let unit of g._team)assert(unit.load.length<=unit.capacity);
}
assert(g._team.every(u=>u.delivered>0));
console.log('Delivered',g._team.map(u=>u.delivered),'Sold',g._sales);
