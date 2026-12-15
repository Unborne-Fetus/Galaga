from argparse import ArgumentParser
from pathlib import Path
from playwright.sync_api import sync_playwright

parser=ArgumentParser()
parser.add_argument('url')
parser.add_argument('--output',type=Path,default=Path('build/touch-browser'))
args=parser.parse_args()
args.output.mkdir(parents=True,exist_ok=True)

with sync_playwright() as p:
    browser=p.chromium.launch()
    page=browser.new_page(viewport={'width':390,'height':844},device_scale_factor=3,
                          has_touch=True,is_mobile=True)
    errors=[]
    page.on('pageerror',lambda error:errors.append(str(error)))
    page.goto(args.url, wait_until='domcontentloaded')
    canvas=page.locator('#canvas')
    page.wait_for_function('window.Module?._galaga_web_touch && document.querySelector("#canvas").hasAttribute("data-ready")')
    assert page.evaluate("matchMedia('(pointer:coarse)').matches")
    canvas.tap()
    page.wait_for_function('document.body.classList.contains("game-running")')
    assert not page.locator('nav').is_visible(), 'Gameplay button bar remains visible on mobile'
    assert page.locator('#pause').is_hidden()
    page.wait_for_function('Module._galaga_get_player_x()>40')
    page.wait_for_timeout(2600)
    cdp=page.context.new_cdp_session(page)
    box=canvas.bounding_box()
    assert box is not None
    def xy(u,v,id=0):
        return {'x':box['x']+box['width']*u,'y':box['y']+box['height']*v,'id':id}
    def touch(kind,points):
        cdp.send('Input.dispatchTouchEvent',{'type':kind,'touchPoints':points})
    touch('touchStart',[xy(.10,.74)])
    page.wait_for_function('Module._galaga_get_player_x()<60')
    touch('touchMove',[xy(.89,.74)])
    page.wait_for_function('Module._galaga_get_player_x()>170')
    page.wait_for_function('Module._galaga_get_active_mobile_shots()>2',timeout=8000)
    page.screenshot(path=str(args.output/'mobile-portrait.png'))
    touch('touchEnd',[])
    page.wait_for_timeout(160)
    released=page.evaluate('Module._galaga_get_shots()')
    page.wait_for_function('Module._galaga_get_active_mobile_shots()===0',timeout=3000)
    assert page.evaluate('Module._galaga_get_shots()')==released, 'Fire continued after finger lifted'
    touch('touchStart',[xy(.25,.75)])
    touch('touchStart',[xy(.25,.75),xy(.65,.65,1)])
    page.locator('#resume').wait_for(state='visible')
    touch('touchEnd',[])
    page.locator('#resume').tap()
    page.locator('#resume').wait_for(state='hidden')
    assert not page.locator('nav').is_visible()
    assert not errors, errors
    print('Mobile portrait drag, >2 live rockets, finger-up fire stop, two-finger pause and resume passed.')
    browser.close()
