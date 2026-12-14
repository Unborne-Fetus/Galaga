from functools import partial
from pathlib import Path
from playwright.sync_api import sync_playwright,TimeoutError
import sys
d=Path('build/cabinet-check'); d.mkdir(parents=True,exist_ok=True)
url=sys.argv[1]
with sync_playwright() as p:
 b=p.chromium.launch(args=['--no-sandbox','--disable-dev-shm-usage'])
 for mobile in (True,False):
  ctx=b.new_context(viewport={'width':390 if mobile else 1050,'height':844 if mobile else 720},is_mobile=mobile,has_touch=mobile)
  page=ctx.new_page(); fail=[];page.on('pageerror',lambda exc:fail.append(str(exc)))
  page.goto(url)
  page.wait_for_function("document.querySelector('#canvas').hasAttribute('data-ready')&&Module._galaga_get_frame()>190",timeout=20000)
  page.wait_for_function('''() => {const c=document.querySelector('canvas'),p=c.getContext('2d').getImageData(0,0,c.width,c.height).data;
      let seen=0;for(let i=0;i<p.length;i+=16)if(p[i]+p[i+1]+p[i+2]>120&&++seen>70)return true;return false;}''')
  assert not page.locator('main>header').is_visible()
  assert not page.locator('main>nav').is_visible()
  assert not page.locator('body').evaluate("(b) => b.classList.contains('game-running')")
  page.screenshot(path=d/f'pre-input-{mobile}.png')
  if mobile:page.locator('#canvas').tap()
  else:page.keyboard.press('Enter')
  page.wait_for_function("document.body.classList.contains('game-running')",timeout=12000)
  page.wait_for_function("!Module.SDL2?.audioContext||Module.SDL2.audioContext.state==='running'",timeout=12000)
  if not mobile:
   page.keyboard.press('F11')
   page.wait_for_function("document.fullscreenElement===document.querySelector('main')",timeout=10000)
   page.keyboard.press('Escape')
   page.wait_for_function('!document.fullscreenElement',timeout=10000)
   assert page.evaluate("document.querySelector('#pause').hidden")
   page.wait_for_function("document.activeElement===document.querySelector('#canvas')",timeout=8000)
   page.keyboard.press('Escape')
   page.wait_for_selector('#pause:not([hidden])')
   page.locator('#resume').click();page.wait_for_function("document.querySelector('#pause').hidden")
   assert page.evaluate("document.body.classList.contains('game-running')")
  assert not fail, fail
  print('PASS', 'touch' if mobile else 'keyboard + fullscreen exit',flush=True)
  ctx.close()
