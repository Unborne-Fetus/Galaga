"""Mock only the report endpoint. Exercise the real built game, no inbox traffic."""
import hashlib
import json
import os
import re
import sys
from playwright.sync_api import sync_playwright

url = sys.argv[1]
endpoint = "https://crackshot-playtest-inbox.r4f86c2gzg.chatgpt.site/v1/game-reports/galaga"


def mobile_touch(session, box, second=False):
    x, y = box["x"], box["y"]
    points = [{"x": x + box["width"] * .28, "y": y + box["height"] * .58, "id": 1}]
    session.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": points})
    if second:
        points.append({"x": x + box["width"] * .7, "y": y + box["height"] * .58, "id": 2})
        session.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": points})


with sync_playwright() as p:
    browser = p.chromium.launch(executable_path=os.environ.get("GALAGA_REPORT_CHROMIUM"),
                                args=["--no-sandbox", "--disable-dev-shm-usage"])
    for mobile in (False, True):
        context = browser.new_context(viewport={"width": 390 if mobile else 1120,
                                                 "height": 844 if mobile else 720},
                                      has_touch=mobile, is_mobile=mobile)
        page = context.new_page()
        requests, errors = [], []
        page.on("pageerror", lambda error: errors.append(str(error)))

        def mock(route):
            headers = {"access-control-allow-origin": "*",
                       "access-control-allow-methods": "POST, OPTIONS",
                       "access-control-allow-headers": "authorization, content-type, x-playtest-sha256"}
            if route.request.method == "OPTIONS":
                route.fulfill(status=204, headers=headers)
                return
            assert route.request.method == "POST"
            body = route.request.post_data_buffer
            payload = json.loads(body)
            expected = hashlib.sha256(body).hexdigest()
            assert route.request.headers["x-playtest-sha256"] == expected
            assert route.request.headers["authorization"] == "Bearer mock-galaga-upload-token"
            assert route.request.headers.get("cookie") is None
            assert route.request.headers.get("referer") is None
            assert set(payload) == {"id", "format", "game_id", "type", "version", "platform",
                                    "category", "stage", "title", "description"}
            assert re.fullmatch(r"[0-9a-f]{32}", payload["id"])
            assert payload["platform"] == "Web" and payload["game_id"] == "galaga"
            assert payload["format"] == "marked-game-report-v1" and payload["type"] == "marked_report"
            assert payload["category"] == "controls" and re.fullmatch(r"\d+(\.\d+){2}", payload["version"])
            assert payload["stage"] == "1"
            assert payload["title"] == 'Test "controls"'
            assert payload["description"] == "Key N and key J\nWorks on local QA."
            requests.append(body)
            code = 503 if len(requests) == 1 else 201
            route.fulfill(status=code, headers=headers, json={"id": payload["id"], "sha256": expected})

        page.route(endpoint, mock)
        page.goto(url)
        page.wait_for_function("document.querySelector('canvas').hasAttribute('data-ready') && Module._galaga_get_frame()>=180")
        assert page.locator("#pause-report").is_hidden()
        assert not requests
        if mobile:
            page.locator("#canvas").tap()
        else:
            page.keyboard.press("Enter")
        page.wait_for_function("document.body.classList.contains('game-running') && Module._galaga_get_stage()===1")
        if mobile:
            box = page.locator("#canvas").bounding_box()
            session = context.new_cdp_session(page)
            mobile_touch(session, box)
            page.wait_for_function("Module._galaga_get_shots()>0")
            session.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
            mobile_touch(session, box, second=True)
            page.wait_for_selector("#pause:not([hidden])")
            session.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
            page.locator("#pause-report").tap()
        else:
            page.keyboard.press("n")
        page.wait_for_selector("#report-dialog[open]")
        paused_at = page.evaluate("Module._galaga_get_frame()")
        frozen_shots = page.evaluate("Module._galaga_get_shots()")
        page.locator("#report-description").press_sequentially("n j p ")
        assert page.locator("#report-dialog").is_visible() and not requests
        assert page.evaluate("Module._galaga_get_frame()") == paused_at
        assert page.evaluate("Module._galaga_get_shots()") == frozen_shots
        page.locator("#report-token").fill("mock-galaga-upload-token")
        if mobile:
            page.locator("#report-close").tap()
        else:
            page.keyboard.press("Escape")
        page.wait_for_selector("#report-dialog", state="hidden")
        assert page.locator("#report-token").input_value() == "" and not requests
        assert page.locator("#pause").is_visible()
        page.locator("#pause-report").click()
        page.locator("#report-token").fill("mock-galaga-upload-token")
        page.locator("#report-category").select_option("controls")
        page.locator("#report-summary").fill('Test "controls"')
        page.locator("#report-description").fill("Key N and key J\nWorks on local QA.")
        assert not requests
        page.locator("#report-send").click()
        page.get_by_text("Could not confirm delivery.", exact=False).wait_for()
        page.locator("#report-send").click()
        page.get_by_text("Report sent to the private inbox.").wait_for()
        assert len(requests) == 2 and requests[0] == requests[1]
        assert page.locator("#report-token").input_value() == ""
        assert "mock-galaga-upload-token" not in page.evaluate("JSON.stringify(localStorage)+JSON.stringify(sessionStorage)")
        assert page.evaluate("Module._galaga_get_frame()") == paused_at
        page.locator("#report-close").click()
        page.locator("#resume").click()
        page.wait_for_function("(prior) => Module._galaga_get_frame()>prior+3", arg=paused_at)
        assert page.locator("#pause-report").is_hidden()
        if not mobile:
            shots = page.evaluate("Module._galaga_get_shots()")
            page.wait_for_function("document.activeElement===document.querySelector('#canvas')")
            page.keyboard.down("KeyX")
            try:
                page.wait_for_function("(prior) => Module._galaga_get_shots()>prior+1", arg=shots)
            finally:
                page.keyboard.up("KeyX")
        assert not errors, errors
        print("PASS", "touch gesture" if mobile else "keyboard",
              "report entry/cancel, private receipt, same-ID retry, and game resume", flush=True)
        context.close()
