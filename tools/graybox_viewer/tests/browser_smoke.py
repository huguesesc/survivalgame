"""Optional live WebGL smoke. Requires installed Chrome, Playwright and CDN access."""
from pathlib import Path
import subprocess
import sys

from playwright.sync_api import sync_playwright

HERE = Path(__file__).resolve().parents[1]


def exercise(page, trace):
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.wait_for_selector("#status", state="hidden", timeout=20000)
    page.set_default_timeout(6000)
    press = page.keyboard.press

    def mode():
        return page.locator('#views button[aria-pressed=true]').get_attribute("value")

    def slider(selector, value):
        page.eval_on_selector(selector, """(e, value) => {
            e.value = value;
            e.dispatchEvent(new Event("input"));
        }""", value)

    page.check("#acoustic")
    assert page.locator("#surface-key span").count() == 7
    page.uncheck("#acoustic")
    page.check("#forage_pockets")
    page.locator('.site[title*="176802918"]').click()
    assert "field crops, fruit" in page.inner_text("#site-info")
    page.uncheck("#forage_pockets")
    page.check("#chokepoints")
    assert page.locator(".site.chokepoints").count() == 55
    page.select_option("#access", "vehicle")
    assert page.locator(".site.chokepoints").count() == 34
    page.select_option("#sites", label="Chokepoint · crossing/-155.158/-353.838")
    page.wait_for_timeout(1200)
    assert "Vehicle candidate" in page.inner_text("#site-info")
    page.click('[value="walk"]')
    page.wait_for_function("document.querySelector('#surface').value === 'Asphalt · 0 dB'")
    assert page.is_hidden("#ecology-markers")
    page.focus("#world")
    page.keyboard.down("a")
    page.wait_for_function("document.querySelector('#surface').value === 'Stream Bank · +2 dB'")
    page.keyboard.up("a")
    press("v")
    assert mode() == "chase" and "Stream Bank" in page.inner_text("#ground")
    page.keyboard.down("d")
    page.wait_for_function("document.querySelector('#surface').value === 'Asphalt · 0 dB'")
    page.keyboard.up("d")
    page.click('[value="orbit"]')
    assert page.is_hidden("#ground")
    page.uncheck("#chokepoints")
    assert page.locator(".site").count() == 0 and page.inner_text("#site-info") == ""
    page.click('[value="walk"]')
    page.click("#search")
    page.keyboard.type("villa")
    # Both villa and village_house contain this substring.
    assert mode() == "walk" and page.input_value("#search") == "villa"
    assert page.inner_text("#result") == "1 / 814"
    page.fill("#search", "zzzz")
    assert page.is_disabled("#next")
    page.focus("#weather")
    press("v")
    assert mode() == "walk"
    page.focus("#world")
    press("v")
    assert mode() == "chase"
    page.mouse.move(700, 400)
    page.mouse.down()
    page.mouse.move(780, 440, steps=4)
    page.mouse.up()
    page.click("#lock")
    page.wait_for_function("document.pointerLockElement === document.querySelector('#world')")
    page.mouse.move(900, 460)
    page.keyboard.down("Shift")
    page.keyboard.down("w")
    page.wait_for_timeout(450)
    page.keyboard.up("w")
    page.keyboard.up("Shift")
    page.keyboard.down("c")
    page.wait_for_timeout(250)
    page.keyboard.up("c")
    press("i")
    page.wait_for_selector("#inventory[open]")
    page.wait_for_function("!document.pointerLockElement")
    press("v")
    assert mode() == "chase"
    slider("#power", 100)
    physical = page.inner_html("#physical")
    slider("#power", 0)
    assert page.inner_html("#physical") == physical
    page.click("#item-1")
    page.click("#move-2")
    assert "Torch moved to Pouch" in page.inner_text("#feedback")
    press("Escape")
    page.focus("#world")
    press("Tab")
    page.wait_for_selector("#inventory[open]")
    press("Escape")

    for weather in ["Mistral Wind", "Rain", "Overcast", "Fog", "Clear"]:
        page.select_option("#weather", label=weather)
    slider("#time", 1440)
    assert page.inner_text("#clock") == "24:00"
    slider("#time", 720)
    page.fill("#search", "1589185565")
    press("Enter")
    assert mode() == "orbit"
    page.check("#colours")
    page.wait_for_timeout(1200)  # Let the inspector flight settle before picking.
    assert "0.670" in page.inner_text("#metadata")
    page.fill("#search", "xxxx")
    page.mouse.click(720, 453)
    page.wait_for_function("document.querySelector('#metadata').textContent.includes('1589185565')")

    page.click("#replay-tab")
    page.select_option("#event", label="18:20 · Encounter")
    assert page.inner_text("#elapsed") == "18:20" and page.inner_text("#load") == "4.928 kg"
    page.select_option("#speed", "60")
    page.click("#run")
    page.wait_for_function("Number(document.querySelector('#timeline').value) > 18.5")
    page.click("#run")
    slider("#timeline", 60)
    assert page.inner_text("#elapsed") == "60:00" and page.inner_text("#load") == "13.340 kg"
    page.set_input_files("#trace", trace)
    page.wait_for_function("document.querySelector('#source').textContent === 'Local trace'")
    page.set_input_files("#trace", {"name": "bad.json", "mimeType": "application/json", "buffer": b"{}"})
    page.wait_for_function("document.querySelector('#source').textContent.includes('Cannot load')")
    page.click("#sample")
    page.wait_for_function("document.querySelector('#source').textContent.includes('Sample')")
    assert page.locator("#event option").count() == 15
    for width in [1024, 800, 375]:
        page.set_viewport_size({"width": width, "height": 800})
        assert page.evaluate("document.documentElement.scrollWidth <= window.innerWidth")
    assert not errors, errors


if __name__ == "__main__":
    trace = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / "sample_trace_60m.json"
    with subprocess.Popen([sys.executable, HERE / "serve.py", "--port", "0", "--no-browser"],
                          stdout=subprocess.PIPE, text=True) as server:
        try:
            with sync_playwright() as pw:
                browser = pw.chromium.launch(channel="chrome", args=["--enable-unsafe-swiftshader"])
                page = browser.new_page(viewport={"width": 1440, "height": 900})
                page.goto(server.stdout.readline().strip())
                exercise(page, trace)
                print("Viewer smoke passed in Chrome", browser.version)
                browser.close()
        finally:
            server.terminate()
