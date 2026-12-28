// ==UserScript==
// @name         Structy: simple solved modal
// @namespace    http://tampermonkey.net/
// @version      2026-12-20.2
// @description  A dark, LeetCode-style theme for Structy that fits the window, a small solved modal, and an [algorithms] terminal prompt.
// @author       You
// @match        https://www.structy.net/*
// @match        https://structy.net/*
// @icon         https://www.google.com/s2/favicons?sz=64&domain=structy.net
// @run-at       document-start
// @grant        none
// ==/UserScript==

(function () {
    'use strict';

    // ---- Dark theme: LeetCode-style rounded panels on a near-black page. Set to false for Structy's own look.
    const DARK_THEME = true;
    // The approach videos are drawn on a cream whiteboard. With the dark theme they're shown inverted
    // (dark board, light lines, colors kept). Walkthrough videos (a dark editor and a webcam) stay as they are.
    const DARK_WHITEBOARD = true;

    // Structy is built on Tailwind with a named palette (--color-white003, --color-grey001, ...), so
    // turning that palette around re-themes the whole site. Its whites become the surfaces and its
    // blacks the text; the few places it puts light text on a dark fill are pinned below.
    const THEME_CSS = `
      :root {
        --st-page: #0f0f11; --st-panel: #1a1a1e; --st-head: #222227; --st-raised: #2a2a30; --st-line: #2c2c33;
        --st-text: #e7e7ea; --st-soft: #b4b4bc; --st-muted: #8b8b95; --st-faint: #66666f;
        --st-green: #2cbb5d; --st-green-hi: #3fd170; --st-orange: #ffa116; --st-code: #141417;
        --color-white003: var(--st-panel) !important;  --color-white002: var(--st-head) !important;
        --color-white001: var(--st-raised) !important; --color-white000: var(--st-line) !important;
        --color-grey004: #3a3a42 !important;           --color-grey003: var(--st-faint) !important;
        --color-grey002: var(--st-muted) !important;   --color-grey001: var(--st-soft) !important;
        --color-grey000: #d2d2d8 !important;
        --color-black002: #dcdce1 !important; --color-black001: #e7e7ea !important; --color-black000: #f4f4f6 !important;
        --color-accent000: var(--st-green-hi) !important; --color-accent001: var(--st-green) !important;
        --color-accent002: #4fd383 !important; --color-accent003: #9be8b8 !important; --color-accent004: var(--st-soft) !important;
        --color-green: var(--st-green) !important; --color-yellow002: var(--st-orange) !important;
        color-scheme: dark;
      }
      .text-white000 { color: #d7d7dc !important; }
      .text-white001 { color: #e4e4e8 !important; }
      .text-white002, .text-white003 { color: #f4f4f6 !important; }
      .bg-black000 { background-color: #0b0b0d !important; }
      .bg-black001 { background-color: #141417 !important; }
      .bg-black002 { background-color: #1f1f24 !important; }
      .border-black000 { border-color: #0b0b0d !important; }

      html, body { background: var(--st-page) !important; color: var(--st-text); }
      body, button, input, textarea, select { font-family: Inter, "Segoe UI Variable Text", "Segoe UI", system-ui, -apple-system, sans-serif !important; }
      code, pre, kbd, samp, .font-fira-code, .cm-editor, .cm-content { font-family: "Fira Code", "JetBrains Mono", Consolas, monospace !important; }
      ::selection { background: rgba(80,140,255,.35); }
      * { scrollbar-width: thin; scrollbar-color: #3a3a42 transparent; }

      /* The workspace behind the panels (Structy's is a dotted cream pattern). */
      div.box-border.absolute.h-full.w-full.flex.flex-col.overflow-x-hidden { background: var(--st-page) !important; }

      /* Top bar: on the page itself. */
      div.box-border.flex-col.overflow-x-hidden > div.bg-white003:first-child { background: var(--st-page) !important; border: 0 !important; }
      div.box-border.flex-col.overflow-x-hidden > div.bg-white003:first-child .border-b { border-bottom-color: transparent !important; }
      div.box-border.flex-col.overflow-x-hidden > div.bg-white003:first-child .border-r { border-right-color: var(--st-line) !important; }
      div.box-border.flex-col.overflow-x-hidden > div.bg-white003:first-child .bg-accent001 { background: transparent !important; border-radius: 0 !important; }

      /* Panels: rounded cards with a gap between them. */
      div.inline-block.absolute.overflow-hidden[class*="shadow-"] {
        box-shadow: none !important; border: 4px solid var(--st-page) !important; border-radius: 14px !important;
        background-clip: padding-box !important; box-sizing: border-box !important;
      }
      div.inline-block.absolute.overflow-hidden[class*="shadow-"] > div { border-radius: 10px; overflow: hidden; }
      div.h-10.shrink-0 { border-bottom: 1px solid var(--st-line); }

      /* The editor and terminal panels, which set their own dark fills. */
      [class*="bg-[#292A2B]"], [class*="bg-[#292a2b]"] { background-color: var(--st-panel) !important; }
      div.h-10[class*="bg-[#292a2b]"], div.h-10[class*="bg-[#292A2B]"],
      div.h-10[class*="bg-[#1D1E18]"], div.h-10[class*="bg-[#1d1e18]"] { background-color: var(--st-head) !important; }
      div:not(.h-10)[class*="bg-[#1D1E18]"], div:not(.h-10)[class*="bg-[#1d1e18]"] { background-color: var(--st-code) !important; }
      div.h-full.box-border.pb-2.pl-3.flex.flex-col { background-color: var(--st-code) !important; color: #d4d4d8 !important; }

      /* The code editor (CodeMirror). */
      .cm-editor, .cm-editor .cm-scroller { background-color: var(--st-panel) !important; }
      .cm-editor .cm-gutters { background-color: var(--st-panel) !important; border-right: 0 !important; color: var(--st-faint) !important; }
      .cm-editor .cm-activeLine { background-color: rgba(255,255,255,.035) !important; }
      .cm-editor .cm-activeLineGutter { background-color: transparent !important; color: var(--st-soft) !important; }
      .cm-editor .cm-selectionBackground, .cm-editor.cm-focused .cm-selectionBackground { background: rgba(80,140,255,.28) !important; }
      .cm-editor .cm-cursor { border-left-color: var(--st-text) !important; }

      /* Test cases in the prompt: a tab-shaped label over a code card. */
      pre .cm-theme { background: var(--st-code) !important; border: 1px solid var(--st-line); border-radius: 0 10px 10px 10px !important; }
      pre .cm-editor, pre .cm-editor .cm-scroller, pre .cm-editor .cm-gutters { background: transparent !important; }
      div[style*="border-radius: 4px 4px 0px 0px"][style*="Fira Code"] {
        background: var(--st-code) !important; color: var(--st-soft) !important; border: 1px solid var(--st-line); border-bottom: 0;
        border-radius: 10px 10px 0 0 !important; position: relative; top: 1px; font-size: 14px;
      }

      /* Buttons: "test" solid green, "run" quiet grey. */
      button, [role="button"] { border-radius: 8px; transition: background-color .12s, border-color .12s, color .12s; }
      button.bg-green { background: var(--st-green) !important; border-color: var(--st-green) !important; color: #fff !important; font-weight: 600; }
      button.bg-green:hover { background: var(--st-green-hi) !important; border-color: var(--st-green-hi) !important; }
      button.bg-green i { color: #fff !important; }
      button.border-green.bg-transparent { background: var(--st-raised) !important; border-color: var(--st-raised) !important; color: var(--st-text) !important; font-weight: 600; }
      button.border-green.bg-transparent:hover { background: #34343b !important; border-color: #34343b !important; }

      /* Course Contents: a dark header, an orange progress bar. */
      [class*="bg-[#00b28b]"] { background-color: var(--st-head) !important; box-shadow: none !important; border-bottom: 1px solid var(--st-line); }
      [class*="text-[#00b28b]"] { color: var(--st-green-hi) !important; }
      i[class*="bg-accent001/40"] { background-color: var(--st-raised) !important; color: var(--st-text) !important; }
      .h-3.bg-accent002 { background-color: var(--st-raised) !important; }
      .h-3.bg-accent002 > div[style*="background"] { background: var(--st-orange) !important; box-shadow: none !important; }
      [style*="text-shadow: rgba(250, 250, 50"] { text-shadow: none !important; }`;

    // ---- The page fits the window and never scrolls. Structy's workspace is a full window tall even when
    // a banner (a sale, a notice) sits above it, so its bottom hangs below the window; and its layout box is
    // a header's height taller than its space. The workspace is sized to the room under any banner
    // (--st-fit-top, kept current by fitWorkspace), so the panels end at the window's bottom edge.
    // Only the workspace page is held still: Structy's other pages scroll as usual.
    const WORKSPACE = 'div.box-border.absolute.h-full.w-full.flex.flex-col.overflow-x-hidden';
    const FIT_CSS = `
      html:has(${WORKSPACE}),
      html:has(${WORKSPACE}) body { height: 100% !important; overflow: hidden !important; overscroll-behavior: none; }
      ${WORKSPACE} { overflow: clip !important; height: calc(100vh - var(--st-fit-top, 0px)) !important; }
      div.flex-1 > div.w-full.h-full:has(> div.box-border.absolute.w-full.h-full) { position: relative !important; overflow: clip !important; }`;

    function addStyle(css) {
        const s = document.createElement('style');
        s.textContent = css;
        (document.head || document.documentElement).appendChild(s);
    }
    addStyle(FIT_CSS);
    if (DARK_THEME) addStyle(THEME_CSS);

    // ---- Dark whiteboard: the video is another site's frame, so its picture can't be restyled, only
    // filtered as a whole. invert(.9) turns the cream board into the panel's dark grey and the black ink
    // light; hue-rotate(180deg) puts the colors back. Only frames under a selected "approach" tab get it.
    if (DARK_THEME && DARK_WHITEBOARD) {
        addStyle(`iframe[data-st-whiteboard] { filter: invert(.9) hue-rotate(180deg) !important; }`);
        let boardQueued = false;
        const markBoards = () => {
            boardQueued = false;
            for (const f of document.querySelectorAll('iframe[src*="player.vimeo.com"]')) {
                const panel = f.closest('div.inline-block.absolute') || document;
                const tab = [...panel.querySelectorAll('div.cursor-pointer.bg-white003')]
                    .find(t => /^(problem|approach|walkthrough|solution|submissions)$/i.test(t.textContent.trim()));
                const board = !!tab && /^approach$/i.test(tab.textContent.trim());
                if (board !== f.hasAttribute('data-st-whiteboard')) f.toggleAttribute('data-st-whiteboard', board);
            }
        };
        new MutationObserver(() => { if (!boardQueued) { boardQueued = true; requestAnimationFrame(markBoards); } })
            .observe(document.documentElement, { childList: true, subtree: true, attributes: true, attributeFilter: ['class', 'src'] });
    }

    // Structy's solved popup is a full-screen floating layer holding a "next task" button. The script
    // spots it inside the page-change callback, which runs before the browser draws: so the old popup
    // is never on screen. Class names aren't relied on, since they change when Structy updates.
    const seen = new WeakSet();
    let ours = null;     // our card
    let theirs = null;   // Structy's popup, hidden while ours shows
    let shownAt = 0;

    const NEXT = "translate(normalize-space(.),'NEXTASK','nextask')='next task'";
    function nextTaskIn(root) {
        const r = document.evaluate('.//text()[' + NEXT + ']', root, null, XPathResult.FIRST_ORDERED_NODE_TYPE, null);
        const t = r.singleNodeValue;
        return t && t.parentElement ? (t.parentElement.closest('button, a, [role="button"]') || t.parentElement) : null;
    }

    // The outermost floating (fixed) layer an element sits in, or null.
    function floatingRoot(el) {
        let root = null;
        for (let e = el; e && e !== document.body && e !== document.documentElement; e = e.parentElement) {
            if (getComputedStyle(e).position === 'fixed') root = e;
        }
        return root;
    }

    // Is this floating layer the solved popup? Structy adds it whole, "next task" button included.
    // (Its Course Contents page is the same kind of full-screen layer, so the button is what tells them apart.)
    function isSolvedPopup(root) {
        if (closed(root) || getComputedStyle(root).visibility === 'hidden') return false;   // still on the page, but not showing
        return !!nextTaskIn(root);
    }

    // A dimmed backdrop can be a separate full-screen layer next to the popup.
    function backdrops(root) {
        const out = [];
        for (const el of (root.parentElement || document.body).children) {
            if (el === root || el === ours) continue;
            const s = getComputedStyle(el), r = el.getBoundingClientRect();
            if (s.position === 'fixed' && r.width >= innerWidth * 0.9 && r.height >= innerHeight * 0.9) out.push(el);
        }
        return out;
    }

    // What we hid, with its own styles to put back. Structy may reuse the same popup for the next
    // problem, so once a hidden layer closes, its styles go back and it counts as new again.
    let hidden = [];
    function hide(el) {
        hidden.push({ el, o: el.style.getPropertyValue('opacity'), op: el.style.getPropertyPriority('opacity'),
                      p: el.style.getPropertyValue('pointer-events'), pp: el.style.getPropertyPriority('pointer-events') });
        el.style.setProperty('opacity', '0', 'important');
        el.style.setProperty('pointer-events', 'none', 'important');
    }
    function restore(h) {
        h.el.style.setProperty('opacity', h.o, h.op);
        h.el.style.setProperty('pointer-events', h.p, h.pp);
        seen.delete(h.el);
    }
    const closed = el => !el.isConnected || (el.offsetWidth === 0 && el.offsetHeight === 0);
    function releaseClosed() {
        if (!hidden.length) return;
        hidden = hidden.filter(h => { if (h.el !== theirs && closed(h.el)) { restore(h); return false; } return true; });
    }
    function unhideAll() {   // only if it turns out not to be the solved popup: shown again, ignored while it's up
        for (const h of hidden) { h.el.style.setProperty('opacity', h.o, h.op); h.el.style.setProperty('pointer-events', h.p, h.pp); }
        const keep = theirs;
        hidden = [];
        if (keep) watchUntilClosed(keep);
    }
    function watchUntilClosed(el) {
        const t = setInterval(() => { if (closed(el)) { seen.delete(el); clearInterval(t); } }, 1000);
    }

    function problemName() {
        const t = document.title.replace(/\s*[|\-–·]\s*Structy.*$/i, '').trim();
        if (t && !/^structy$/i.test(t)) return t;
        const slug = location.pathname.split('/').filter(Boolean).pop() || '';
        return slug.replace(/-/g, ' ') || 'Problem';
    }

    function closeOurs() {
        if (ours) { ours.remove(); ours = null; }
        theirs = null;
        document.removeEventListener('keydown', onKey, true);
    }

    // Close: also closes Structy's hidden popup with its own X, so nothing invisible stays up.
    function closeBoth() {
        const root = theirs;
        closeOurs();
        if (!root || !root.isConnected) return;
        // Structy's X is an icon: <i class="far fa-times">.
        const x = root.querySelector('.fa-times, .fa-xmark, .fa-close, [aria-label*="close" i], [aria-label*="dismiss" i]') ||
            [...root.querySelectorAll('button, [role="button"]')].find(el => /^[×✕✖xX]$/.test((el.textContent || '').trim()));
        if (x) x.dispatchEvent(new MouseEvent('click', { bubbles: true }));
    }

    // Next task: Structy's own button, waiting for it if its animation hasn't shown it yet.
    function goNext() {
        const root = theirs;
        closeOurs();
        if (!root) return;
        const started = Date.now();
        (function tryClick() {
            const b = root.isConnected && nextTaskIn(root);
            if (b) b.click();
            else if (Date.now() - started < 5000) setTimeout(tryClick, 100);
        })();
    }

    function onKey(e) {
        if (!ours) return;
        if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); closeBoth(); }
        if (e.key === 'Enter') { e.preventDefault(); e.stopPropagation(); goNext(); }
    }

    // "6/6 tests passed" from the terminal's last test run, if there is one.
    function testsPassed() {
        const m = [...(document.body.innerText || '').matchAll(/(\d+)\s*\/\s*(\d+)\s+tests?\s+passed/gi)].pop();
        return m ? { got: m[1], of: m[2] } : null;
    }

    const MODAL_CSS = `
      @keyframes st-in { from { opacity: 0; transform: translateY(8px) scale(.97); } to { opacity: 1; transform: none; } }
      @keyframes st-fade { from { opacity: 0; } to { opacity: 1; } }
      .st-veil { position: fixed; inset: 0; z-index: 2147483647; display: flex; align-items: center; justify-content: center;
                 background: rgba(5,5,7,.55); backdrop-filter: blur(3px); animation: st-fade .15s ease-out;
                 font-family: Inter, "Segoe UI Variable Text", "Segoe UI", system-ui, sans-serif; }
      .st-card { width: 360px; background: #1a1a1e; border: 1px solid #2c2c33; border-radius: 16px; padding: 22px 22px 18px; color: #e7e7ea;
                 box-shadow: 0 24px 64px rgba(0,0,0,.55); animation: st-in .2s cubic-bezier(.2,.8,.2,1); }
      .st-top { display: flex; align-items: center; gap: 12px; }
      .st-badge { width: 38px; height: 38px; border-radius: 50%; background: rgba(44,187,93,.14); display: grid; place-items: center; flex: none; }
      .st-badge svg { width: 20px; height: 20px; }
      .st-title { font-size: 19px; font-weight: 650; color: #2cbb5d; letter-spacing: -.01em; line-height: 1.2; }
      .st-name { font-size: 13.5px; color: #8b8b95; margin-top: 2px; }
      .st-stat { margin-top: 16px; padding: 10px 12px; border-radius: 10px; background: #141417; border: 1px solid #26262c;
                 display: flex; align-items: center; gap: 8px; font-size: 13px; color: #b4b4bc; }
      .st-stat[hidden] { display: none; }
      .st-dot { width: 7px; height: 7px; border-radius: 50%; background: #2cbb5d; box-shadow: 0 0 0 3px rgba(44,187,93,.18); }
      .st-stat b { color: #e7e7ea; font-weight: 600; }
      .st-row { display: flex; gap: 10px; margin-top: 18px; }
      .st-btn { flex: 1; display: inline-flex; align-items: center; justify-content: center; gap: 8px; height: 38px; border-radius: 10px; border: 0;
                font-family: inherit; font-size: 14px; font-weight: 600; cursor: pointer; transition: background-color .12s, transform .06s; }
      .st-btn:active { transform: translateY(1px); }
      .st-close { background: #2a2a30; color: #e7e7ea; }
      .st-close:hover { background: #34343b; }
      .st-next { background: #2cbb5d; color: #fff; }
      .st-next:hover { background: #3fd170; }
      .st-key { font-size: 11px; font-weight: 500; padding: 2px 6px; border-radius: 5px; background: rgba(255,255,255,.12); opacity: .85; }
      @media (prefers-reduced-motion: reduce) { .st-veil, .st-card { animation: none; } }`;

    function showOurs() {
        ours = document.createElement('div');
        ours.innerHTML = `
          <style>${MODAL_CSS}</style>
          <div class="st-veil">
            <div class="st-card" role="dialog" aria-modal="true" aria-labelledby="st-title">
              <div class="st-top">
                <div class="st-badge"><svg viewBox="0 0 24 24" fill="none" stroke="#2cbb5d" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"><path d="M5 12.5l4.2 4.2L19 7"/></svg></div>
                <div><div class="st-title" id="st-title">Solved</div><div class="st-name" data-name></div></div>
              </div>
              <div class="st-stat" data-stat hidden><span class="st-dot"></span><span><b data-count></b> tests passed</span></div>
              <div class="st-row">
                <button class="st-btn st-close" data-close>Close <span class="st-key">Esc</span></button>
                <button class="st-btn st-next" data-next>Next task <span class="st-key">Enter</span></button>
              </div>
            </div>
          </div>`;
        ours.querySelector('[data-name]').textContent = problemName();
        const t = testsPassed();
        if (t) { ours.querySelector('[data-count]').textContent = `${t.got} / ${t.of}`; ours.querySelector('[data-stat]').hidden = false; }
        ours.querySelector('[data-close]').onclick = closeBoth;
        ours.querySelector('[data-next]').onclick = goNext;
        const veil = ours.querySelector('.st-veil');
        veil.addEventListener('mousedown', e => { if (e.target === veil) closeBoth(); });
        document.body.appendChild(ours);
        document.addEventListener('keydown', onKey, true);
    }

    function take(root) {
        seen.add(root);
        if (ours) closeOurs();
        theirs = root;
        shownAt = Date.now();
        hide(root);
        backdrops(root).forEach(hide);
        showOurs();
    }

    // Looks at what just changed. Code editors change constantly, so their insides are skipped.
    const EDITOR = '.monaco-editor, .cm-editor, .CodeMirror, .ace_editor, .xterm';
    function onChanges(records) {
        if (!document.body) return;
        releaseClosed();
        const checked = new Set();
        for (const rec of records) {
            const nodes = rec.type === 'childList' ? rec.addedNodes : [rec.target];
            for (const n of nodes) {
                const el = n.nodeType === 1 ? n : n.parentElement;
                if (!el || checked.has(el) || (ours && ours.contains(el)) || el.closest(EDITOR)) continue;
                checked.add(el);
                const root = floatingRoot(el);
                if (!root || seen.has(root) || (root !== el && checked.has(root))) continue;
                checked.add(root);
                if (isSolvedPopup(root)) { take(root); return; }
            }
        }
        if (ours && theirs && closed(theirs)) { closeOurs(); releaseClosed(); }   // Structy's popup went away: ours goes too
    }

    // The terminal's prompt reads "[algorithms]$" instead of "[structy]$", on the live line and in its
    // history. It's plain text on the page, so the text is swapped as it appears; code editors are left alone.
    const PROMPT = /\[structy\]/gi;
    function rename(node) {
        if (node.nodeType === 3) {
            if (!/\[structy\]/i.test(node.data)) return;
            const p = node.parentElement;
            if (p && !p.closest(EDITOR) && !(ours && ours.contains(p))) node.data = node.data.replace(PROMPT, '[algorithms]');
            return;
        }
        if (node.nodeType !== 1 || node.closest(EDITOR) || !/\[structy\]/i.test(node.textContent)) return;
        const walk = document.createTreeWalker(node, NodeFilter.SHOW_TEXT);
        for (let t; (t = walk.nextNode());) rename(t);
    }
    new MutationObserver(records => {
        for (const rec of records) {
            if (rec.type === 'characterData') rename(rec.target);
            else for (const n of rec.addedNodes) rename(n);
        }
    }).observe(document.documentElement, { childList: true, subtree: true, characterData: true });
    const renameAll = () => document.body && rename(document.body);
    if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', renameAll); else renameAll();

    // Keeps --st-fit-top equal to the workspace's distance from the top of the page (0 with no banner).
    // When it changes, Structy is told the window resized, so it sizes its panels to the new room.
    let fitQueued = false;
    function fitWorkspace() {
        fitQueued = false;
        const ws = document.querySelector(WORKSPACE);
        if (!ws) return;
        const top = Math.max(0, Math.round(ws.getBoundingClientRect().top + window.scrollY));
        const html = document.documentElement;
        if (html.style.getPropertyValue('--st-fit-top') === top + 'px') return;
        html.style.setProperty('--st-fit-top', top + 'px');
        window.scrollTo(0, 0);
        window.dispatchEvent(new Event('resize'));
    }
    const queueFit = () => { if (!fitQueued) { fitQueued = true; requestAnimationFrame(fitWorkspace); } };
    new MutationObserver(queueFit).observe(document.documentElement, { childList: true, subtree: true });
    window.addEventListener('resize', queueFit);
    queueFit();

    // Safety: if what we hid never grows a "next task" button, it wasn't the solved popup.
    setInterval(() => {
        if (ours && theirs && Date.now() - shownAt > 6000 && !nextTaskIn(theirs)) { unhideAll(); closeOurs(); }
        else if (ours && theirs && closed(theirs)) closeOurs();
        releaseClosed();
    }, 1000);

    new MutationObserver(onChanges).observe(document.documentElement, {
        childList: true, subtree: true, characterData: true,
        attributes: true, attributeFilter: ['class', 'style', 'hidden', 'open', 'aria-hidden', 'data-state']
    });
})();
