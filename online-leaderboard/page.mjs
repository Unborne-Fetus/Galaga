export const page = `<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Community high scores</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#060b12;color:#dedeff;font:16px ui-monospace,monospace}
main{max-width:540px;margin:auto;padding:24px 16px}h1{font-size:clamp(24px,6vw,34px);color:#ff6a71;margin:0 0 8px}
p{line-height:1.45}ol{font-variant-numeric:tabular-nums;padding-left:36px}
li{padding:9px 0;border-bottom:1px solid #243549}.entry{display:flex;justify-content:space-between;padding-right:7px;gap:12px}
button,input{font:inherit;background:#121f31;border:1px solid #49648a;border-radius:3px;color:#e9f2ff;padding:9px;min-height:44px;max-width:100%}
button{cursor:pointer;color:#ffff86}button:hover{background:#20304a}button:disabled{cursor:wait;opacity:.65}
form{display:flex;flex-wrap:wrap;gap:10px;align-items:end;margin:22px 0 10px}
label{display:grid;gap:4px}#initials{width:7ch;text-transform:uppercase}#points{width:12ch}
#status{min-height:23px;color:#69dbef}small{color:#aaaeca}input:focus-visible,button:focus-visible{outline:2px solid #fafa81}
</style>
<main><h1>GLOBAL HIGH SCORES</h1>
<p>Galaga community board. These runs are self-reported, not verified arcade records.</p>
<form id="submit" aria-label="Share a score"><label>Initials<input id="initials" maxlength="3" pattern="[A-Za-z0-9]{1,3}" required autocomplete="off"></label>
<label>Score<input id="points" type="number" min="1" max="999999" step="1" required inputmode="numeric"></label>
<button id="publish">Share score</button></form><small>Only your initials and score appear publicly. Nothing is shared until you choose Share score.</small>
<p id="status" role="status"></p><ol id="entries"></ol><button id="refresh" type="button">Refresh scores</button></main>
<script>
const initials=document.getElementById('initials'),points=document.getElementById('points'),status=document.getElementById('status');
const rows=document.getElementById('entries'),publish=document.getElementById('publish'),refresh=document.getElementById('refresh');
const input=new URLSearchParams(location.hash.slice(1));
if(/^[A-Z0-9]{1,3}$/.test(input.get('initials')||''))initials.value=input.get('initials');
if(/^[0-9]{1,6}$/.test(input.get('points')||''))points.value=input.get('points');
if(location.hash)history.replaceState(null,'',location.pathname+location.search);
let draft=null;
async function load(){
  refresh.disabled=true;
  try{
    const res=await fetch('/api/leaderboard',{signal:AbortSignal.timeout(8000)});
    if(!res.ok)throw Error('load');
    const data=await res.json();rows.replaceChildren();
    for(const item of data.entries){
      const li=document.createElement('li'),wrap=document.createElement('div');
      const key=document.createElement('strong'),val=document.createElement('span');
      wrap.className='entry';key.textContent=item.initials;val.textContent=item.points.toLocaleString();
      wrap.append(key,val);li.append(wrap);rows.append(li);
    }
    if(!data.entries.length&&!status.textContent)status.textContent='No scores yet.';
  }catch{status.textContent='Scores are unavailable. Please try Refresh.';}
  finally{refresh.disabled=false;}
}
document.getElementById('submit').addEventListener('submit',async e=>{
  e.preventDefault();if(publish.disabled)return;
  const i=initials.value.trim().toUpperCase(),p=Number(points.value);
  if(!draft||draft.initials!==i||draft.points!==p)draft={initials:i,points:p,attempt:crypto.randomUUID()};
  publish.disabled=true;status.textContent='Sharing score…';
  try{
    const res=await fetch('/api/leaderboard',{method:'POST',headers:{'Content-Type':'application/json'},
      body:JSON.stringify(draft),signal:AbortSignal.timeout(8000)});
    const data=await res.json();if(!res.ok)throw Error(data.error||'Could not share the score.');
    status.textContent=data.duplicate?'This score is already on the board.':data.ranked?'Score shared.':'Score received, but it did not make the board.';
    if(data.ranked)await load();
  }catch(e){status.textContent=e.message||'Could not share the score.';}
  finally{publish.disabled=false;}
});
refresh.addEventListener('click',load);load();
</script></html>`;
