#!/usr/bin/env python3
"""Exercise the actual WebAssembly player, keyboard input and browser audio."""
import argparse
import json
from pathlib import Path
from playwright.sync_api import sync_playwright

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('url')
    p.add_argument('--chromium')
    p.add_argument('--output',type=Path,default=Path('build/browser-check'))
    args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True)
    errors=[];console=[]
    with sync_playwright() as playwright:
        browser=playwright.chromium.launch(executable_path=args.chromium,headless=True,
            args=['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader'])
        page=browser.new_page(viewport={'width':1000,'height':1000})
        page.on('pageerror',lambda error: errors.append(str(error)))
        page.on('console',lambda message: console.append({'type':message.type,'text':message.text}))
        page.add_init_script('''window.testAudioContexts=[];const Audio=window.AudioContext||window.webkitAudioContext;
            if(Audio)window.AudioContext=class extends Audio{constructor(...args){super(...args);window.testAudioContexts.push(this);}};''')
        runtime_requests=[]
        page.on('request',lambda request:runtime_requests.append(request.url))
        page.goto(args.url,wait_until='networkidle')
        page.locator('#play:not([disabled])').wait_for(timeout=30000)
        page.locator('#play').click()
        page.wait_for_function('Module._galaga_get_frame()>200',timeout=10000)
        page.keyboard.press('Enter')
        page.wait_for_function('Module._galaga_get_stage()>=1 && Module._galaga_get_player_x()>0 && Module._galaga_get_frame()>650',timeout=20000)
        start=page.evaluate('Module._galaga_get_player_x()')
        page.keyboard.down('ArrowLeft')
        page.wait_for_function('(before)=>Module._galaga_get_player_x()<before-8',arg=start,timeout=3000)
        page.keyboard.up('ArrowLeft')
        left=page.evaluate('Module._galaga_get_player_x()')
        page.keyboard.down('KeyD')
        page.wait_for_function('(before)=>Module._galaga_get_player_x()>before+8',arg=left,timeout=3000)
        page.keyboard.up('KeyD')
        shots=page.evaluate('Module._galaga_get_shots()')
        page.keyboard.down('KeyX')
        page.wait_for_function('(before)=>Module._galaga_get_shots()>before+1',arg=shots,timeout=6000)
        page.keyboard.up('KeyX')
        assert page.evaluate('Module._galaga_get_view()')==0
        page.keyboard.press('Tab')
        page.wait_for_function('Module._galaga_get_view()===1',timeout=2000)
        assert page.evaluate('document.activeElement===document.querySelector("canvas")')
        page.screenshot(path=str(args.output/'cockpit.png'))
        page.keyboard.press('Tab')
        page.wait_for_function('Module._galaga_get_view()===0',timeout=2000)
        page.keyboard.press('Escape')
        page.get_by_role('dialog',name='Paused').wait_for(state='visible')
        assert page.evaluate('''async () => {
            const faces=await document.fonts.load('16px "Galaga Cabinet"', 'PAUSED');
            const card=document.querySelector('.pause-card');
            const heading=document.querySelector('#pause-title');
            return faces.length===1 && faces[0].status==='loaded' &&
                getComputedStyle(card).fontFamily.includes('Galaga Cabinet') &&
                getComputedStyle(heading).color==='rgb(255, 0, 0)' &&
                document.activeElement.id==='resume';
        }'''), 'Pause menu is missing the exact arcade font or initial focus'
        page.keyboard.press('ArrowDown')
        assert page.evaluate("document.activeElement.id")=='pause-view'
        page.keyboard.press('ArrowUp')
        assert page.evaluate("document.activeElement.id")=='resume'
        page.wait_for_function("""() => {
            const mesh=document.querySelector('#pause-mesh');
            return mesh && !mesh.hidden && +mesh.dataset.facets>80 && +mesh.dataset.glyphFaces>400;
        }""")
        assert page.locator('#pause-mesh').evaluate("""mesh => {
            const card=document.querySelector('.pause-card').getBoundingClientRect();
            const ratio=mesh.width/mesh.getBoundingClientRect().width;
            const color=mesh.getContext('2d').getImageData(
                Math.floor((card.width-4)*ratio), Math.floor((card.height/2)*ratio), 1, 1).data;
            return color[3]===0;
        }"""), 'Pause artwork draws a box behind the standalone lettering'
        page.screenshot(path=str(args.output/'pause-desktop.png'))
        paused_at=page.evaluate('Module._galaga_get_frame()')
        page.get_by_role('button',name='Local top scores',exact=True).click()
        page.get_by_role('button',name='Close scores',exact=True).wait_for(state='visible')
        assert page.evaluate('Module._galaga_get_frame()')==paused_at
        page.screenshot(path=str(args.output/'local-scores.png'))
        page.get_by_role('button',name='Close scores',exact=True).click()
        page.get_by_role('dialog',name='Paused').wait_for(state='visible')
        page.wait_for_timeout(100)
        frozen=page.evaluate('Module._galaga_get_frame()')
        page.wait_for_timeout(250)
        assert page.evaluate('Module._galaga_get_frame()')==frozen,'Pause did not stop game updates'
        view=page.evaluate('Module._galaga_get_view()')
        page.locator('#pause-view').click()
        page.wait_for_function('(before)=>Module._galaga_get_view()!=before',arg=view,timeout=2000)
        page.locator('#pause-style').click()
        page.get_by_role('button',name='Use voxel arcade',exact=True).wait_for()
        page.locator('#pause-audio').click()
        page.get_by_role('button',name='Use remastered audio',exact=True).wait_for()
        page.locator('#pause-mute').click()
        page.get_by_role('button',name='Unmute',exact=True).wait_for()
        page.evaluate("""() => {
          const actual=window.fetch;
          window.fetch=(url,params)=>String(url)==='galaga-build.json'&&window.deployedUpdate
            ?Promise.resolve(new Response(JSON.stringify(window.deployedUpdate),{status:200}))
            :String(url).includes('api.github.com/repos/Unborne-Fetus/Galaga/releases')
            ?new Promise((resolve,reject)=>{window.finishCheck=(reply)=>reply
              ?resolve(new Response(JSON.stringify(reply),{status:200})):reject(new TypeError('offline'));})
            :actual(url,params);
        }""")
        check=page.get_by_role('button',name='Check for updates',exact=True)
        status=page.locator('#update-status')
        check.click()
        assert status.text_content()=='Checking for updates…'
        page.wait_for_function("typeof window.finishCheck === 'function'")
        page.evaluate("""window.finishCheck([{tag_name:'v99.0.0'},
          {tag_name:'native-v90.0.0',draft:true},{tag_name:'native-v42.0.1-rc.10'}])""")
        page.get_by_text('Update available: v42.0.1-rc.10').wait_for()
        assert page.get_by_role('link',name='Download update ZIP').get_attribute('href')=='https://github.com/Unborne-Fetus/Galaga/releases/download/native-v42.0.1-rc.10/Galaga-Native-Web.zip'
        page.evaluate('window.finishCheck=null')
        check.click()
        page.wait_for_function("typeof window.finishCheck === 'function'")
        page.evaluate("window.finishCheck([{tag_name:'native-v0.0.1'}])")
        page.get_by_text('No newer public release.').wait_for()
        page.evaluate('window.finishCheck=null')
        check.click()
        page.wait_for_function("typeof window.finishCheck === 'function'")
        page.evaluate("window.finishCheck([{tag_name:'v99.0.0'}])")
        page.get_by_text('No public release found.').wait_for()
        page.evaluate('window.finishCheck=null')
        check.click()
        page.wait_for_function("typeof window.finishCheck === 'function'")
        page.evaluate("window.finishCheck(null)")
        page.get_by_text('Could not check for updates. Try again.').wait_for()
        page.evaluate("window.deployedUpdate={version:'42.0.3',build:'a'.repeat(64)}")
        check.click()
        page.get_by_text('Update ready. Restart the game to install it.').wait_for()
        restart=page.get_by_role('link',name='Restart to update',exact=True)
        assert restart.get_attribute('href').endswith('galaga-build='+'a'*64)
        assert restart.get_attribute('target') is None
        page.get_by_role('button',name='Resume',exact=True).click()
        page.wait_for_function('(before)=>Module._galaga_get_frame()>before+2',arg=frozen,timeout=2000)
        page.get_by_role('dialog',name='Paused').wait_for(state='hidden')
        from urllib.parse import urlsplit, parse_qs
        requested={name:next(url for url in runtime_requests if urlsplit(url).path.endswith('/'+name))
                   for name in ('galaga.js','galaga.wasm')}
        tokens=[parse_qs(urlsplit(url).query)['build'][0] for url in requested.values()]
        assert len(tokens[0])==64 and tokens[0]==tokens[1],f'Unmatched build cache tokens: {requested}'
        state=page.evaluate('({frame:Module._galaga_get_frame(),stage:Module._galaga_get_stage(),shots:Module._galaga_get_shots(),audio:testAudioContexts.map(c=>c.state)})')
        assert 'running' in state['audio'],f'Browser audio context is not running: {state}'
        page.set_viewport_size({'width':2560,'height':1080})
        page.wait_for_function('canvas.width/canvas.height > 2.5')
        ratio=page.evaluate('canvas.getBoundingClientRect().width/canvas.getBoundingClientRect().height')
        assert ratio>2.5,f'Ultrawide canvas is cropped: {ratio}'
        page.screenshot(path=str(args.output/'desktop.png'))
        page.set_viewport_size({'width':390,'height':844})
        page.wait_for_function('Math.abs(canvas.width/canvas.height - 224/288) < 0.006')
        ratio=page.evaluate('canvas.getBoundingClientRect().width/canvas.getBoundingClientRect().height')
        assert abs(ratio-224/288)<0.002,f'Incorrect mobile aspect: {ratio}'
        page.keyboard.press('Escape')
        page.get_by_role('dialog',name='Paused').wait_for(state='visible')
        assert page.locator('.pause-card').evaluate(
            '(card)=>card.scrollWidth<=card.clientWidth'), 'Phone pause menu overflows horizontally'
        assert page.locator('#resume').evaluate(
            '(button)=>button.getBoundingClientRect().height>=44'), 'Pause row has a small touch target'
        assert page.locator('#pause-mesh').evaluate(
            '(mesh)=>!mesh.hidden && +mesh.dataset.facets>80'), 'Phone did not render the 3D pause'
        page.screenshot(path=str(args.output/'pause-mobile.png'))
        page.locator('#resume').click()
        page.get_by_role('dialog',name='Paused').wait_for(state='hidden')
        before_touch=page.evaluate('Module._galaga_get_player_x()')
        left_button=page.locator('[data-key="1"]')
        left_button.scroll_into_view_if_needed()
        assert page.locator('nav button').evaluate_all(
            '(buttons)=>buttons.every(b=>{const r=b.getBoundingClientRect();return r.left>=0 && r.right<=innerWidth})'
        ), 'Phone controls overflow horizontally'
        button=left_button.bounding_box()
        assert page.evaluate('([x,y])=>document.elementFromPoint(x,y)?.closest("[data-key]")?.dataset.key==="1"',
                             [button['x']+button['width']/2,button['y']+button['height']/2]), 'Left control is not hittable'
        page.mouse.move(button['x']+button['width']/2,button['y']+button['height']/2)
        page.mouse.down()
        page.wait_for_function('(before)=>Module._galaga_get_player_x()<before-4',arg=before_touch,timeout=3000)
        page.mouse.up()
        page.screenshot(path=str(args.output/'mobile.png'))
        page.locator('[data-key="8"]').wait_for(state='visible')
        # Inject standard Gamepad API state, then verify the real game responds.
        page.evaluate("""() => {
            const pad={index:0,connected:true,mapping:'standard',axes:[0,0],
                  buttons:Array.from({length:17},()=>({pressed:false}))};
            navigator.getGamepads=()=>[pad];
            window.testPad=pad;
        }""")
        page.locator('#canvas').focus()
        page.wait_for_timeout(120)
        before_pad=page.evaluate('Module._galaga_get_player_x()')
        page.evaluate('testPad.axes[0]=0.85')
        page.wait_for_function('(before)=>Module._galaga_get_player_x()>before+6',arg=before_pad,timeout=3000)
        page.evaluate('testPad.axes[0]=0;testPad.buttons[9].pressed=true')
        page.get_by_role('dialog',name='Paused').wait_for(state='visible')
        page.evaluate('testPad.buttons[9].pressed=false')
        saved=page.evaluate("localStorage.getItem('galaga.profile.v1')").split()
        assert saved[:2]==['GALAGA','1'] and int(saved[2])>=20000 and saved[3:]==['1','1','1','1']
        # Seed the exact serialized format from the native initials regression
        # and verify the freshly loaded WebAssembly instance actually reads it.
        page.evaluate("""() => localStorage.setItem('galaga.scoreboard.v1',
            ['GALAGA BOARD 1','001950 ZAB','000000 ---','000000 ---','000000 ---',
            '000000 ---',''].join('\\n'))""")
        page.reload(wait_until='networkidle')
        page.locator('#play:not([disabled])').wait_for(timeout=30000)
        assert page.locator('#version').inner_text().startswith('V')
        page.locator('#play').click()
        page.wait_for_function('Module._galaga_get_frame()>12 && Module._galaga_get_view()===1')
        assert page.evaluate('Module._galaga_local_score_points(0)')==1950
        assert page.evaluate('Module._galaga_local_score_initials(0)')==0x42415a
        assert page.evaluate('Module._galaga_local_score_points(5)')==0
        page.keyboard.press('Escape')
        page.get_by_role('button',name='Unmute',exact=True).wait_for()
        page.get_by_role('button',name='Use voxel arcade',exact=True).wait_for()
        page.get_by_role('button',name='Use remastered audio',exact=True).wait_for()
        duo=browser.new_page(viewport={'width':1050,'height':850})
        duo.on('pageerror',lambda error: errors.append(str(error)))
        duo.goto(args.url,wait_until='networkidle')
        duo.locator('#play:not([disabled])').wait_for(timeout=30000)
        duo.locator('#play').click()
        duo.wait_for_function('Module._galaga_get_frame()>140',timeout=12000)
        duo.keyboard.press('2')
        duo.wait_for_function('Module._galaga_get_two_player()===1 && Module._galaga_get_stage()===1',timeout=16000)
        duo.locator('#start-two').wait_for(state='hidden')
        browser.close()
    severe=[m['text'] for m in console if m['type']=='error' and 'favicon.ico' not in m['text']]
    report={'state':state,'errors':errors,'console_errors':severe,'console':console}
    (args.output/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    if errors or severe: raise RuntimeError(f'Browser failed: {errors+severe}')
    print('BROWSER GALAGA PASS:',json.dumps(state))

if __name__=='__main__':main()
