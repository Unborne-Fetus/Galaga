"""Isolated Web preview smoke; no source deployment or public scores."""
from pathlib import Path
import sys
from playwright.sync_api import sync_playwright
p = Path("build/pointer-check")
p.mkdir(parents=True, exist_ok=True)
base = sys.argv[1]
with sync_playwright() as api:
    browser = api.chromium.launch()
    for touch in [False, True]:
        page = browser.new_page(
            viewport={"width":390 if touch else 1100, "height":844 if touch else 720},
            has_touch=touch, is_mobile=touch,
        )
        page.on("pageerror",lambda exc: print("page error:",exc,flush=True))
        print("touch" if touch else "desktop",flush=True)
        page.goto(base)
        canvas = page.locator("#canvas")
        canvas.wait_for(state="visible")
        page.wait_for_function("typeof Module._galaga_web_point_fire === 'function' && document.querySelector('#canvas').hasAttribute('data-ready')")
        if touch:
            canvas.tap()
        else:
            page.keyboard.press("Enter")
        page.wait_for_function("Module._galaga_get_stage() === 1 && Module._galaga_get_frame() >= 800")
        box = canvas.bounding_box()
        x = box["x"] + .68 * box["width"]
        y = box["y"] + .34 * box["height"]
        # A classic-mode click/tap should not spawn a shot.
        shot = page.evaluate("Module._galaga_get_shots()")
        page.touchscreen.tap(x, y) if touch else page.mouse.click(x, y)
        page.wait_for_function("Module._galaga_get_frame() >= 805")
        assert page.evaluate("Module._galaga_get_shots()") == shot
        camera=page.locator("#camera")
        if touch:
            camera.tap()
        else:
            page.keyboard.press("Tab")
        cross=page.locator("#crosshair")
        cross.wait_for(state="visible")
        box = canvas.bounding_box()
        x = box["x"] + .68 * box["width"]
        y = box["y"] + .34 * box["height"]
        if not touch:
            page.mouse.move(x,y)
            assert 67 < cross.evaluate("n => parseFloat(n.style.left)") < 69
            assert 33 < cross.evaluate("n => parseFloat(n.style.top)") < 35
        page.touchscreen.tap(x, y) if touch else page.mouse.click(x, y)
        page.wait_for_function("() => { const x=parseFloat(document.querySelector('#crosshair').style.left);return x>67&&x<69; }",timeout=5000)
        page.screenshot(path=p/("touch-click.png" if touch else "desktop-click.png"))
        page.wait_for_function("prior => Module._galaga_get_shots() > prior",arg=shot,timeout=10000)
        page.wait_for_function("() => { const x=parseFloat(document.querySelector('#crosshair').style.left);return x>67&&x<69; }",timeout=5000)
        fired=page.evaluate("Module._galaga_get_shots()")
        after=page.evaluate("Module._galaga_get_frame()")+35
        page.wait_for_function("after => Module._galaga_get_frame() > after",arg=after)
        assert fired==shot+1 and page.evaluate("Module._galaga_get_shots()")==fired, "one press must launch only one shot"
        page.screenshot(path=p/("touch-aim.png" if touch else "desktop-aim.png"))
        if touch:
            page.locator("#pause-button").tap()
        else:
            page.keyboard.press("Escape")
        page.locator("#pause").wait_for(state="visible")
        cross.wait_for(state="hidden")
        page.close()
    browser.close()
