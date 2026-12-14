import assert from 'node:assert/strict';
import { DatabaseSync } from 'node:sqlite';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import worker from './worker.mjs';

function store(){
  const db=new DatabaseSync(':memory:');
  db.exec(readFileSync(new URL('./drizzle/0000_scores.sql',import.meta.url),'utf8'));
  return {prepare(sql){
    function prepared(args=[]){
      const q=db.prepare(sql);
      return {bind:(...a)=>prepared(a),all:()=>({results:q.all(...args)}),
        first:()=>q.get(...args)||null,run:()=>q.run(...args)};
    }
    return prepared();
  },batch(qs){
    db.exec('BEGIN');
    try{const result=qs.map(x=>x.run());db.exec('COMMIT');return result;}
    catch(e){db.exec('ROLLBACK');throw e;}
  }};
}
const origin='https://scoreboard.invalid';
const post=(value,from=origin)=>new Request(origin+'/api/leaderboard',{
  method:'POST',headers:{origin:from,'content-type':'application/json'},body:JSON.stringify(value)
});
const attempt=n=>`a0000000-0000-4000-8000-${String(n).padStart(12,'0')}`;
test('separate readers see a ranked shared board and duplicate requests are idempotent',async()=>{
  const env={DB:store()}, first={initials:'ABC',points:4200,attempt:attempt(1)};
  const r=await worker.fetch(post(first),env);
  assert.equal(r.status,201);
  const repeat=await worker.fetch(post(first),env);
  assert.equal(repeat.status,200);assert.equal((await repeat.json()).duplicate,true);
  assert.equal((await worker.fetch(post({...first,points:999999}),env)).status,409);
  await worker.fetch(post({initials:'XYZ',points:8000,attempt:attempt(2)}),env);
  const result=await worker.fetch(new Request(origin+'/api/leaderboard'),env);
  assert.deepEqual((await result.json()).entries.map(({initials,points})=>[initials,points]),[['XYZ',8000],['ABC',4200]]);
});
test('reject cross-site submits, invalid initials, impossible scores and oversized requests',async()=>{
  const env={DB:store()},first={initials:'ABC',points:4200,attempt:attempt(1)};
  assert.equal((await worker.fetch(post(first,'https://other.invalid'),env)).status,403);
  for(const value of [{...first,initials:'<P>'},{...first,points:1000000},{...first,points:0},
                      {...first,initials:'A'.repeat(1000)},{...first,attempt:'0000'},{...first,name:'private'}]){
    assert.equal((await worker.fetch(post(value),env)).status,400);
  }
  const page=await worker.fetch(new Request(origin+'/'),env);
  assert.equal(page.status,200);
  const html=await page.text();
  assert.match(html,/Nothing is shared until you choose Share score/);
  assert.match(html,/addEventListener\('submit'/);
});
test('a lower score cannot displace a stored better score',async()=>{
  const env={DB:store()};
  for(let i=1;i<=250;++i) await worker.fetch(post({initials:'G',points:2*i,attempt:attempt(i)}),env);
  const d=await worker.fetch(post({initials:'Z',points:1,attempt:attempt(400)},origin),env);
  assert.equal((await d.json()).ranked,false);
  const a=await worker.fetch(new Request(origin+'/api/leaderboard'),env);
  const rows=(await a.json()).entries;
  assert.equal(rows.length,25);assert.equal(rows[0].points,500);
  assert.equal(rows.some(x=>x.initials==='Z'),false);
});
