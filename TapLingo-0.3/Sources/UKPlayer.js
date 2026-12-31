// Isolated WebKit content world. One entry per lookup. No saved audio or scraped definitions.
(function () {
  "use strict";
  if (location.origin !== "https://dictionary.cambridge.org") return;
  const wanted = __EXPECTED_WORD__;
  const slug = s => s.toLowerCase().trim().replace(/[’]/g, "'").replace(/[\s-]+/g, "-").replace(/'/g, "");
  const key = slug(wanted);
  const path = location.pathname.split('/').filter(Boolean);
  const index = path.indexOf("english");
  if (index === -1 || !["dictionary", "pronunciation"].includes(path[index-1])) return;
  const actual = slug(decodeURIComponent(path[index+1] || "")).replace(/_\d+$/, "");
  const send = s => window.webkit.messageHandlers.tapVoice.postMessage(s);
  if (actual !== key) {send("different");return;}
  let done = false, timer = null, media = null;
  function findUK() {
    if (done) return;
    const title = document.querySelector('.hw.dhw, .di-title .headword, .di-title .hw');
    if (title && title.textContent.trim() && slug(title.textContent) !== key) {
      done = true; clearInterval(timer); send("different"); return;
    }
    const sources=document.querySelectorAll('audio source[src], amp-audio source[src], audio[src], amp-audio[src]');
    for (const node of sources) {
      let url;
      try { url = new URL(node.getAttribute("src"), location.href); } catch { continue; }
      if (url.origin !== location.origin || url.username || url.password) continue;
      if (!/^\/media\/english\/uk_pron\/[A-Za-z0-9_./-]+\.mp3$/i.test(url.pathname)) continue;
      if (node.closest(".us.dpron-i, .us.dpron, .us.pron-info, .us.dpron-info")) continue;
      const box = node.closest(".entry-body__el, .di-body, .pr.di");
      const head = box && box.querySelector(".hw.dhw, .di-title .hw");
      if (!head && !(title && title.textContent.trim())) continue;
      if (head && slug(head.textContent) !== key) continue;
      if (node.closest(".phrase-block, .example, .examp, .xref, .related_entries")) continue;
      done = true; clearInterval(timer);
      // Some pages use AMP. Reuse the English entry's UK source in this page.
      media = new Audio(url.href);
      media.preload = "none";
      media.onplaying = () => send("playing");
      media.onended = () => send("ended");
      media.onerror = () => send("error");
      window.tapLingoReplay = () => { media.currentTime = 0; media.play().catch(() => send("error")); };
      media.play().catch(() => send("error"));
      return;
    }
    if(document.readyState === "complete"){
      done=true; clearInterval(timer); send("missing");
    }
  }
  timer=setInterval(findUK,65);
  document.addEventListener("DOMContentLoaded",findUK,{once:true});
  findUK();
})();
