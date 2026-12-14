import { page } from './page.mjs';

const ORDER = 'points DESC, recorded_at ASC, attempt ASC';
const LIST = 'SELECT initials, points FROM submissions ORDER BY '+ORDER+' LIMIT 25';
const ADD = 'INSERT OR IGNORE INTO submissions (attempt, initials, points, recorded_at) VALUES (?, ?, ?, ?)';
const KEEP = 'DELETE FROM submissions WHERE attempt IN (SELECT attempt FROM submissions ORDER BY '+ORDER+' LIMIT -1 OFFSET 250)';
const LOOKUP = 'SELECT initials, points FROM submissions WHERE attempt = ? LIMIT 1';
const MAX_BYTES = 512;
const base = {'cache-control':'no-store','x-content-type-options':'nosniff','referrer-policy':'no-referrer'};
const json = (body,status=200,extra={}) => new Response(JSON.stringify(body),{status,
  headers:{...base,'content-type':'application/json; charset=utf-8',...extra}});

async function smallJson(req){
  const n=Number(req.headers.get('content-length')||0);
  if(n>MAX_BYTES||!req.body)throw Error('size');
  const r=req.body.getReader();
  let size=0;const bytes=new Uint8Array(MAX_BYTES);
  try{
    for(;;){
      const {value,done}=await r.read();
      if(done)break;
      if(size+value.length>MAX_BYTES){await r.cancel();throw Error('size');}
      bytes.set(value,size);size+=value.length;
    }
  }finally{r.releaseLock();}
  return JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes.subarray(0,size)));
}

export default {
  async fetch(req,env){
    const url=new URL(req.url);
    if(url.pathname==='/'&&['GET','HEAD'].includes(req.method))
      return new Response(req.method==='HEAD'?null:page,{headers:{...base,'content-type':'text/html; charset=utf-8',
        'content-security-policy':"default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'"}});
    if(url.pathname!=='/api/leaderboard')return json({error:'Not found'},404);
    if(req.method==='GET'){
      try{
        const result=await env.DB.prepare(LIST).all();
        return json({scope:'community',verification:'self-reported',entries:result.results});
      }catch{return json({error:'Scores are temporarily unavailable.'},503);}
    }
    if(req.method!=='POST')return json({error:'Method not allowed.'},405,{allow:'GET, POST'});
    // Submission occurs on our board page only, after an explicit click.
    if(req.headers.get('origin')!==url.origin)return json({error:'Open the scoreboard page to submit.'},403);
    if((req.headers.get('content-type')||'').split(';')[0]!=='application/json')
      return json({error:'Expected JSON.'},415);
    let v;try{v=await smallJson(req);}catch{return json({error:'Invalid submission.'},400);}
    if(!v || typeof v!=='object' || Array.isArray(v) || Object.keys(v).length!==3 ||
       typeof v.initials!=='string' || !/^[A-Z0-9]{1,3}$/.test(v.initials) ||
       !Number.isInteger(v.points) || v.points<1 || v.points>999999 ||
       typeof v.attempt!=='string'||!/^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$/.test(v.attempt))
      return json({error:'Use 1–3 arcade initials and a score from 1 to 999,999.'},400);
    try{
      const prev=await env.DB.prepare(LOOKUP).bind(v.attempt).first();
      if(prev&&(prev.initials!==v.initials||prev.points!==v.points))
        return json({error:'That submission ID already belongs to a different score.'},409);
      if(!prev)await env.DB.batch([
        env.DB.prepare(ADD).bind(v.attempt,v.initials,v.points,Date.now()),
        env.DB.prepare(KEEP)
      ]);
      const record=await env.DB.prepare(LOOKUP).bind(v.attempt).first();
      if(record&&(record.initials!==v.initials||record.points!==v.points))
        return json({error:'That submission ID already belongs to a different score.'},409);
      return json({ok:true,ranked:!!record,duplicate:!!prev},prev?200:201);
    }catch{return json({error:'Scores are temporarily unavailable.'},503);}
  }
};
