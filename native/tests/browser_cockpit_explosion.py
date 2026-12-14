"""Replay a real player death on the Pages frontend; no debug explosion trigger."""
from pathlib import Path
import sys
from playwright.sync_api import sync_playwright
root = Path("build/explosion-check")
root.mkdir(parents=True, exist_ok=True)
with sync_playwright() as api:
    browser = api.chromium.launch()
    for cockpit in (False, True):
        page=browser.new_page(viewport={"width":1100,"height":720})
        page.goto(sys.argv[1])
        canvas=page.locator("#canvas")
        page.wait_for_function("document.querySelector('#canvas').hasAttribute('data-ready')")
        canvas.click()
        page.wait_for_function("Module._galaga_get_stage() === 1",timeout=60000)
        blast=page.locator("#cockpit-blast")
        blast.wait_for(state="hidden")
        if cockpit:
            page.keyboard.press("Tab")
            page.wait_for_function("Module._galaga_get_view() === 1")
            blast.wait_for(state="visible",timeout=70000)
            bounds=page.locator("#screen").bounding_box()
            assert blast.bounding_box()==bounds
            assert page.evaluate("Module._galaga_get_frame()") >= 800
            page.screenshot(path=root/"real-cockpit-player-explosion.png")
            blast.wait_for(state="hidden")
        else:
            page.evaluate("""() => {
              window.explosionEvents=0;
              const e=document.querySelector('#cockpit-blast');
              new MutationObserver(() => {if(!e.hidden) ++window.explosionEvents;})
                .observe(e,{attributes:true,attributeFilter:['hidden']});
            }""")
            page.wait_for_function("Module._galaga_get_frame() >= 1680",timeout=70000)
            assert page.evaluate("window.explosionEvents")==0, "classic must remain unchanged"
        page.close()
    browser.close()
