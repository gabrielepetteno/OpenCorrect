(() => {
  "use strict";
  const byId = id => document.getElementById(id);
  const demo = byId("prova");
  const guide = byId("guide");
  const suggestions = demo.querySelector(".suggestions");
  const response = demo.querySelector(".response");
  const word = byId("word");
  const steps = ["one", "two", "three", "four"].map(byId);
  let step = 1;

  function choosePlatform(isMac) {
    byId("windows").setAttribute("aria-pressed", String(!isMac));
    byId("mac").setAttribute("aria-pressed", String(isMac));
    byId("mac-steps").hidden = !isMac;
    byId("win-steps").hidden = isMac;
  }

  function showGuide(event) {
    if (!guide.showModal) return;
    event.preventDefault();
    guide.showModal();
  }
  choosePlatform(/Mac/.test(navigator.platform) && navigator.maxTouchPoints < 2);
  byId("guide-open").addEventListener("click", showGuide);
  byId("finish-guide").addEventListener("click", showGuide);
  byId("close").addEventListener("click", () => guide.close());
  byId("mac").addEventListener("click", () => choosePlatform(true));
  byId("windows").addEventListener("click", () => choosePlatform(false));

  function celebrate() {
    if (matchMedia("(prefers-reduced-motion: reduce)").matches) return;
    const colors = ["#ffcd1b", "#078132", "#e33128"];
    const width = response.parentElement.clientWidth;
    for (let i = 0; i < 16; ++i) {
      const spark = document.createElement("span");
      spark.className = "sprinkle";
      const angle = Math.PI * i / 8;
      spark.style.setProperty("--color", colors[i % 3]);
      spark.style.setProperty("--dy", Math.round(96 * Math.sin(angle)) + "px");
      spark.style.setProperty("--dx", Math.round(width * .45 * Math.cos(angle)) + "px");
      response.parentElement.append(spark);
      setTimeout(() => spark.remove(), 800);
    }
  }

  function display(next, text) {
    step = next;
    demo.dataset.step = String(step);
    steps.forEach((element, index) => { element.hidden = index !== step - 1; });
    const done = step === 4;
    word.textContent = text;
    byId("demo-title").textContent = done ? "Ora tocca a te!" : "Provalo in tre mosse.";
    byId("hint").textContent = "";
    suggestions.hidden = step === 2 || done;
    byId("accept").textContent = step === 3 ? "caffè?" : "caffè";
    byId("other").textContent = step === 3 ? "caffè" : "caffè?";
    response.hidden = !suggestions.hidden;
    response.querySelector("b").textContent = done ? "Tutte e tre le mosse!" : "Accento corretto";
    const visible = suggestions.hidden ? response : suggestions;
    visible.classList.remove("pop");
    requestAnimationFrame(() => visible.classList.add("pop"));
    const progress = done ? "Prova completata." : "Passaggio " + step + " di 3.";
    byId("status").textContent = [progress, byId("sentence").textContent, steps[step - 1].innerText].join(" ");
    demo.focus({preventScroll: true});
    if (visible.getBoundingClientRect().bottom > window.innerHeight) {
      demo.scrollIntoView({block: "nearest"});
    }
    if (done) celebrate();
  }

  function correct(withQuestion = false) {
    if (step === 1) display(2, withQuestion ? "caffè?" : "caffè");
    else if (step === 3 && withQuestion) display(4, "caffè?");
    else if (step === 3) byId("hint").textContent = "Manca solo il punto di domanda. Prova al centro!";
  }
  function undo() {
    if (step === 2) display(3, "caffe");
  }
  byId("space").addEventListener("click", () => correct());
  byId("undo").addEventListener("click", undo);
  byId("keep").addEventListener("click", () => {
    byId("hint").textContent = "Hai tenuto l’originale. Prova la parola al centro.";
  });
  byId("accept").addEventListener("click", () => correct(step === 3));
  byId("other").addEventListener("click", () => correct(step === 1));
  byId("again").addEventListener("click", () => display(1, "caffe"));
  document.querySelector('a[href="#prova"]').addEventListener("click", () => demo.focus({preventScroll: true}));

  // Leave native keys alone in the guide, links and buttons. Only the displayed
  // example changes. No text is captured, persisted or transmitted.
  document.addEventListener("keydown", event => {
    if (guide.open || event.defaultPrevented || event.altKey || event.ctrlKey ||
        event.metaKey || event.shiftKey || event.isComposing || event.repeat) return;
    if (event.key === "Escape" && step === 2 && demo.contains(event.target)) {
      event.preventDefault();
      undo();
    } else if (event.key === " " && step === 1 &&
               (event.target === demo || (event.target === document.body && demo.getBoundingClientRect().bottom > 0))) {
      event.preventDefault();
      correct();
    }
  });
})();
