import assert from 'node:assert/strict';
import { DatabaseSync } from 'node:sqlite';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import host from './game-host.mjs';

const base = 'https://galaga.invalid';
const request = path => new Request(base + path);
const database = () => {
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
};
test('serves the Galaga game at the root and redirects outdated play links',async()=>{
  const env={DB:database(), ASSETS:{fetch:r=>new Response('game asset '+new URL(r.url).pathname)}};
  assert.equal(await (await host.fetch(request('/'),env)).text(),'game asset /');
  assert.equal(await (await host.fetch(request('/galaga.wasm'),env)).text(),'game asset /galaga.wasm');
  const redirect=await host.fetch(request('/play/?foo=bar'),env);
  assert.equal(redirect.status,308);
  assert.equal(redirect.headers.get('location'),base+'/?foo=bar');
  assert.equal((await host.fetch(request('/other'),env)).status,404);
  assert.equal((await host.fetch(new Request(base+'/galaga.wasm',{method:'POST'}),env)).status,405);
});
test('two readers see the same opted-in scores without leaving the game origin',async()=>{
  const env={DB:database()};
  const api=base+'/api/leaderboard';
  const body=JSON.stringify({initials:'QA',points:2450,attempt:'aa000000-0000-4000-8000-000000000111'});
  const post=origin=>new Request(api,{method:'POST',headers:{origin,'content-type':'application/json'},body});
  assert.equal((await host.fetch(post('https://another.invalid'),env)).status,403);
  assert.deepEqual((await (await host.fetch(request('/api/leaderboard'),env)).json()).entries,[]);
  assert.equal((await host.fetch(post(base),env)).status,201);
  for (let i=0;i<2;i++){
    assert.deepEqual((await (await host.fetch(request('/api/leaderboard'),env)).json()).entries,[{initials:'QA',points:2450}]);
  }
  assert.equal((await host.fetch(request('/api/leaderboard'),{})).status,503);
});
