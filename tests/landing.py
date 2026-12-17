"""Local smoke test. Run python tests/landing.py with Playwright and its isolated browsers."""
import argparse
import os
from pathlib import Path
from urllib.parse import urlparse

from playwright.sync_api import sync_playwright
from test_release import URL, WINDOWS, MAC, PREVIEW

ROOT = Path(__file__).resolve().parents[1]
PAGE = ROOT / "landing" / "index.html"


def exercise(browser, width, height, output, touch=False, reduced=False):
    context = browser.new_context(viewport={"width": width, "height": height},
                                  has_touch=touch, reduced_motion="reduce" if reduced else "no-preference",
                                  accept_downloads=False, service_workers="block")
    page = context.new_page()
    page.set_default_timeout(4000)
    errors = []
    page.on("pageerror", lambda exc: errors.append(str(exc)))

    def local_only(route):
        if urlparse(route.request.url).scheme == "file":
            route.continue_()
        else:
            errors.append("Unexpected remote request")
            route.abort()

    context.route("**/*", local_only)
    page.goto(PAGE.as_uri())
    page.evaluate("document.fonts.ready")
    assert page.evaluate("document.fonts.check('900 48px Outfit')")
    # Catch browsers that load a variable font but paint every weight as hairline.
    assert page.evaluate("""() => {
        const canvas = document.createElement('canvas');
        const ctx = canvas.getContext('2d');
        function ink(weight) {
            ctx.clearRect(0, 0, canvas.width, canvas.height);
            ctx.font = weight + ' 64px Outfit';
            ctx.fillText('Scrivi', 0, 80);
            return ctx.getImageData(0, 0, 250, 100).data
                .filter((_, i) => i % 4 === 3).reduce((a, b) => a + b, 0);
        }
        return ink(800) > 1.15 * ink(500);
    }"""), "Heading weight not rendered"
    assert page.locator("main > section").evaluate_all(
        "sections => sections.map(s => s.id)") == ["inizio-hero", "prova", "confronto", "progetto"]
    comparison = page.locator("#confronto")
    assert page.locator('a[href="#confronto"]').is_visible()
    assert comparison.get_by_role("heading", name="Perché OpenCorrect?").is_visible()
    table = comparison.get_by_role("table")
    assert table.get_by_role("columnheader").count() == 4
    rows = table.locator("tbody tr")
    assert rows.count() == 3
    for index, terms in enumerate((("OpenCorrect", "Gratis", "Sì", "computer"),
                                   ("Grammarly", "Gratis", "Pro", "No", "cloud"),
                                   ("LanguageTool", "Mac", "Premium", "avanzati", "cloud"))):
        row = rows.nth(index)
        assert row.get_by_role("rowheader").is_visible()
        assert all(term in row.inner_text() for term in terms), row.inner_text()
    assert not rows.nth(1).locator("a").count(), "Keep Grammarly as plain text"
    assert not page.locator('a[href*="grammarly.com" i]').count()
    for source in ("https://languagetool.org/it/premium",
                   "https://languagetool.org/mac-desktop",
                   "https://dev.languagetool.org/http-server"):
        assert comparison.locator(f'a[href="{source}"]').is_visible()
    assert "server locale" in comparison.inner_text()
    assert "un caffe" in comparison.inner_text() and "un caffè" in comparison.inner_text()
    assert table.evaluate("el => el.scrollWidth <= el.clientWidth + 1")
    author = page.locator("#autore")
    assert "Gabriele Pettenò" in author.inner_text()
    portrait = author.locator('img[src="assets/gabriele.png"]')
    assert portrait.is_visible()
    assert portrait.evaluate("""img => {
        const box = img.getBoundingClientRect();
        const text = img.parentElement.querySelectorAll('p, h2');
        return img.complete && img.naturalWidth >= 300 && box.width >= 90 &&
            box.left >= 0 && box.right <= innerWidth && [...text].every(el => {
                const r = el.getBoundingClientRect();
                return r.right <= box.left || r.top >= box.bottom;
            });
    }"""), "Author portrait missing, clipped or covering text"
    for profile in ("https://github.com/gabrielepetteno", "https://www.linkedin.com/in/gabrielepetteno/"):
        assert author.locator(f'a[href="{profile}"]').is_visible()
    assert not page.locator('a[href^="mailto:"], a[href^="tel:"]').count()
    assert page.locator('a[href="https://github.com/gabrielepetteno/OpenCorrect/issues/new"]').is_visible()
    questions = page.locator("#domande details")
    assert questions.count() >= 3
    assert page.locator("h1").evaluate("e => e.offsetHeight <= parseFloat(getComputedStyle(e).lineHeight) * 2 + 1")
    assert page.locator(".download").evaluate_all("""links => links.every(el => {
        const label = [...el.childNodes].find(n => n.nodeType === 3 && n.data.trim());
        const range = document.createRange();
        range.selectNodeContents(label);
        return range.getClientRects().length === 1;
    })""")
    assert page.locator(".mascot").evaluate("img => img.complete && img.naturalWidth > 500")
    for package in (WINDOWS, MAC):
        link = page.locator(f'a[href="{URL}{package}"]')
        assert link.count() == 1 and link.is_visible()
    assert page.locator(f'a[href="{URL}SHA256SUMS.txt"]').count()
    assert page.locator(f'a[href$="/releases/tag/v{PREVIEW}"]').count()
    assert page.locator("html").evaluate("e => e.scrollWidth <= e.clientWidth")

    def snapshot(name):
        if output:
            output.mkdir(parents=True, exist_ok=True)
            page.screenshot(path=output / f"{browser.browser_type.name}-{width}-{name}.png",
                            full_page=True, animations="disabled")

    def activate(selector):
        item = page.locator(selector)
        item.tap() if touch else item.click()

    def check(step, text):
        page.locator(f'#prova[data-step="{step}"]').wait_for()
        assert page.locator("#sentence").inner_text().strip() == text
        assert page.locator("html").evaluate("e => e.scrollWidth <= e.clientWidth")
        assert page.locator("#prova").evaluate("e => e.scrollWidth <= e.clientWidth + 1")

    plain = "Ci prendiamo un caffe"
    fixed = "Ci prendiamo un caffè"
    check(1, plain)
    snapshot("landing")
    activate("#guide-open")
    page.locator("dialog[open]").wait_for()
    activate("#mac")
    assert page.get_by_text("~/Library/Input Methods/", exact=True).is_visible()
    snapshot("guide")
    activate("#windows")
    assert page.get_by_text("Avvia OpenCorrect", exact=True).is_visible()
    page.keyboard.press("Escape")
    assert not page.locator("dialog").is_visible()
    check(1, plain)
    if width == 390:
        activate("#space")
        page.wait_for_function("document.querySelector('.response').getBoundingClientRect().bottom <= innerHeight")
        check(2, fixed)
        activate("#undo")
        activate("#accept")
        activate("#again")
    activate('a[href="#prova"]')
    if touch:
        activate("#space")
    else:
        page.keyboard.press("Space")
    check(2, fixed)
    if touch:
        activate("#undo")
    else:
        page.keyboard.press("Escape")
    check(3, plain)
    activate("#accept")
    check(4, fixed + "?")
    snapshot("done")
    activate("#again")
    check(1, plain)
    activate("#accept")
    check(2, fixed)
    activate("#undo")
    check(3, plain)
    page.keyboard.press("Space")
    check(3, plain)
    activate("#keep")
    assert page.locator("#hint").inner_text()
    activate("#other")
    assert "domanda" in page.locator("#hint").inner_text()
    check(3, plain)
    page.locator("#accept").focus()
    page.keyboard.press("Enter")
    check(4, fixed + "?")
    activate("#finish-guide")
    assert page.locator("dialog").is_visible()
    activate("#close")
    activate("#again")
    activate("#other")
    check(2, fixed + "?")
    for index in range(questions.count()):
        question = questions.nth(index)
        button = question.locator("summary")
        if question.evaluate("e => e.open"):
            button.click()
        if touch:
            button.tap()
        else:
            button.focus()
            page.keyboard.press("Space")
        assert question.locator("p").is_visible()
        assert page.locator("html").evaluate("e => e.scrollWidth <= e.clientWidth")
        button.click()
        assert not question.locator("p").is_visible()
    check(2, fixed + "?")
    activate('a[href="#confronto"]')
    assert page.url.endswith("#confronto")
    page.wait_for_function("Math.abs(document.getElementById('confronto').getBoundingClientRect().top) < 2")
    activate('footer a[href="#inizio"]')
    assert page.url.endswith("#inizio")
    assert not errors, errors
    print(f"PASS {browser.browser_type.name} {width}x{height} touch={touch} reduced={reduced}")
    context.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--screenshots", type=Path)
    args = parser.parse_args()
    assert PAGE.is_file(), "Missing landing/index.html"
    with sync_playwright() as pw:
        for engine, sizes in [(pw.webkit, [(1366, 850), (375, 812)]),
                              (pw.chromium, [(1440, 960), (1280, 720), (1024, 768), (820, 1024),
                                             (690, 850), (390, 844), (360, 800), (320, 640)])]:
            webkit_path = os.environ.get("OPEN_CORRECT_WEBKIT") if engine is pw.webkit else None
            browser = engine.launch(headless=True, executable_path=webkit_path)
            for w, h in sizes:
                exercise(browser, w, h, args.screenshots, w <= 820, w in (320, 1366))
            browser.close()
