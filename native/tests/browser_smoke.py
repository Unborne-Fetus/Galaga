#!/usr/bin/env python3
"""Exercise the actual WebAssembly player, keyboard input and browser audio."""
import argparse
import json
from urllib.parse import urlsplit, parse_qs, urljoin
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
        assert not page.locator('#enable-audio').count(), 'An extra sound control exists before play'
        page.locator('#play').click()
        page.wait_for_function("testAudioContexts.some(c => c.state === 'running')", timeout=10000)
        page.wait_for_function('Module._galaga_get_frame()>200',timeout=10000)
        page.keyboard.press('Enter')
        page.wait_for_function('Module._galaga_get_stage()>=1 && Module._galaga_get_player_x()>0 && Module._galaga_get_frame()>650',timeout=20000)
        running_at=page.evaluate('Module._galaga_get_frame()')
        page.keyboard.press('KeyN')
        page.wait_for_function('(before)=>Module._galaga_get_frame()>before+2',arg=running_at,timeout=3000)
        assert page.locator('#pause').is_hidden()
        assert not page.get_by_role('dialog', name='Report issue').count()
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
        score_requests=[]
        def mock_scores(route):
            assert route.request.url=='https://project-desk-game-api.r4f86c2gzg.chatgpt.site/api/galaga/scores'
            method=route.request.method
            score_requests.append((method,route.request.post_data_json if method=='POST' else None))
            cors={'Access-Control-Allow-Origin':'*','Access-Control-Allow-Headers':'content-type',
                  'Access-Control-Allow-Methods':'GET, POST, OPTIONS'}
            if method=='OPTIONS':
                route.fulfill(status=204,headers=cors)
            elif method=='POST':
                attempt=sum(m=='POST' for m,_ in score_requests)
                route.fulfill(status=201,json={'accepted':attempt!=1},headers=cors)
            else:
                route.fulfill(json={'scores':[{'initials':'ZAB','score':1950,'mode':'cockpit'},
                                             {'initials':'QXZ','score':1350,'mode':'classic'}]},headers=cors)
        page.route('**/api/galaga/scores',mock_scores)
        page.get_by_role('button',name='Scores',exact=True).click()
        board=page.get_by_role('dialog',name='Scores',exact=True)
        board.wait_for(state='visible')
        assert board.evaluate("e=>e.closest('#screen')!==null")
        assert board.locator('#board-raster-title').evaluate("""canvas => {
          const pixels=canvas.getContext('2d').getImageData(0,0,224,16).data;
          return pixels.some((v,i)=>i%4===3 && v===255);
        }"""), 'The cabinet title was not rasterized'
        assert board.locator('#leaderboard-rows li canvas').count()==5
        picker=board.get_by_role('combobox',name='Board')
        assert picker.input_value()=='local'
        assert picker.get_by_role('option').all_text_contents()==['Local','Global']
        assert not score_requests
        assert board.get_by_role('button',name='Share score').count()==0
        assert page.evaluate('Module._galaga_get_frame()')==paused_at
        page.screenshot(path=str(args.output/'local-scores.png'))
        picker.select_option('global')
        board.get_by_text('ZAB',exact=True).wait_for()
        board.get_by_text('QXZ',exact=True).wait_for()
        assert [m for m,_ in score_requests]==['GET']
        page.keyboard.press('Escape')
        board.wait_for(state='hidden')
        assert page.evaluate('document.activeElement.id')=='pause-scores'
        for view in (1,0):
            page.locator('#pause-view').click()
            page.wait_for_function('(view)=>Module._galaga_get_view()===view',arg=view)
            page.keyboard.press('F5')
            board.wait_for(state='visible')
            assert picker.input_value()=='global'
            board.get_by_text('ZAB',exact=True).wait_for()
            board.get_by_text('QXZ',exact=True).wait_for()
            page.keyboard.press('Escape')
            board.wait_for(state='hidden')
        assert [m for m,_ in score_requests]==['GET','GET','GET']
        page.keyboard.press('F4')
        board.wait_for(state='visible')
        page.keyboard.press('F4')
        board.wait_for(state='hidden')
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
        assert not page.get_by_role('button',name='Check for updates',exact=True).count()
        assert not page.get_by_role('button',name='Report issue',exact=True).count()
        page.get_by_role('button',name='Resume',exact=True).click()
        page.wait_for_function('(before)=>Module._galaga_get_frame()>before+2',arg=frozen,timeout=2000)
        page.get_by_role('dialog',name='Paused').wait_for(state='hidden')
        requested={name:next(url for url in runtime_requests if urlsplit(url).path.endswith('/'+name))
                   for name in ('galaga.js','galaga.wasm')}
        tokens=[parse_qs(urlsplit(url).query)['build'][0] for url in requested.values()]
        assert len(tokens[0])==64 and tokens[0]==tokens[1],f'Unmatched build cache tokens: {requested}'
        state=page.evaluate('({frame:Module._galaga_get_frame(),stage:Module._galaga_get_stage(),shots:Module._galaga_get_shots(),audio:testAudioContexts.map(c=>c.state)})')
        assert not page.locator('#enable-audio').count(), 'An extra sound control exists during play'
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
        # Legacy links and preexisting scores never upload retroactively.
        for suffix in ('cockpit','classic','global'):
            page.goto(urljoin(args.url,f'?scores={suffix}#initials=ZAB&points=1950'))
            board.wait_for(state='visible')
            assert picker.input_value()=='global'
            board.get_by_text('ZAB',exact=True).wait_for()
            assert not urlsplit(page.url).fragment
            assert board.get_by_role('button',name='Share score').count()==0
            assert not [post for method,post in score_requests if method=='POST']
        with page.expect_response(lambda res: res.request.method=='POST' and res.status==201):
            page.evaluate('Module.galagaScoreEarned(2370,0x42415a,true)')
        page.wait_for_function("JSON.parse(localStorage.getItem('galaga.pendingScores.v1')).length===1")
        board.get_by_text('Waiting to post 1 score.').wait_for()
        # Simulate reopening after a response with no accepted receipt. The same fresh score
        # must be retried and removed only after the server acknowledges it.
        with page.expect_response(lambda res: res.request.method=='POST' and res.status==201):
            page.reload()
        page.wait_for_function("JSON.parse(localStorage.getItem('galaga.pendingScores.v1')).length===0")
        posts=[post for method,post in score_requests if method=='POST']
        assert len(posts)==2 and posts[0]==posts[1]
        assert posts[1]['score']==2370 and posts[1]['initials']=='ZAB' and posts[1]['mode']=='cockpit'
        duo=browser.new_page(viewport={'width':1050,'height':850})
        duo.on('pageerror',lambda error: errors.append(str(error)))
        duo.goto(args.url,wait_until='networkidle')
        duo.locator('#play:not([disabled])').wait_for(timeout=30000)
        duo.locator('#play').click()
        duo.wait_for_function('Module._galaga_get_frame()>140',timeout=12000)
        duo.keyboard.press('2')
        duo.wait_for_function('Module._galaga_get_two_player()===1 && Module._galaga_get_stage()===1',timeout=16000)
        duo.locator('#start-two').wait_for(state='hidden')
        assert page.get_by_role('button',name='Pause game',exact=True).count()==0
        phone=browser.new_page(viewport={'width':390,'height':844},is_mobile=True,has_touch=True)
        phone.on('pageerror',lambda error: errors.append(str(error)))
        phone.goto(args.url,wait_until='networkidle')
        phone.locator('#play:not([disabled])').tap(timeout=30000)
        phone.wait_for_function('Module._galaga_get_frame()>180',timeout=15000)
        phone.locator('#canvas').tap()
        mobile_pause=phone.get_by_role('button',name='Pause game',exact=True)
        mobile_pause.wait_for()
        assert mobile_pause.evaluate('(b)=>b.offsetWidth>=44 && b.offsetHeight>=44')
        mobile_pause.tap()
        phone.get_by_role('dialog',name='Paused').wait_for()
        assert mobile_pause.count()==0
        still=phone.evaluate('Module._galaga_get_frame()')
        phone.wait_for_timeout(180)
        assert phone.evaluate('Module._galaga_get_frame()')==still
        phone.get_by_role('button',name='Resume',exact=True).tap()
        phone.wait_for_function('(still)=>Module._galaga_get_frame()>still+2',arg=still)
        mobile_pause.wait_for()
        phone.set_viewport_size({'width':844,'height':390})
        mobile_pause.tap()
        phone.get_by_role('dialog',name='Paused').wait_for()
        browser.close()
    severe=[m['text'] for m in console if m['type']=='error' and 'favicon.ico' not in m['text']]
    report={'state':state,'errors':errors,'console_errors':severe,'console':console}
    (args.output/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    if errors or severe: raise RuntimeError(f'Browser failed: {errors+severe}')
    print('BROWSER GALAGA PASS:',json.dumps(state))

if __name__=='__main__':main()
