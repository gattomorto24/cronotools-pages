/* Lingua: le pagine sono scritte in italiano; in inglese ogni testo viene
   sostituito con la voce di language/english.js (chiave = testo italiano). */
(function () {
    'use strict';
    if (window.CronoLang) return;

    var KEY = 'crono-lang';
    var ATTRS = ['placeholder', 'aria-label', 'title', 'alt', 'content'];
    var SKIP = 'script, style, code, textarea, [translate="no"]';
    var base = new URL('../', document.currentScript.src).href;
    var lang = 'it';
    try { if (localStorage.getItem(KEY) === 'en') lang = 'en'; } catch (e) {}
    var loading = null;

    /* frasi con parti variabili */
    var PATTERNS = [
        [/^(\d+) immagini$/, '$1 images'],
        [/^Colore (#[0-9a-f]{6})$/i, 'Color $1'],
        [/^(.+) \| CronoTools$/, function (all, name) { return translate(name) + ' | CronoTools'; }]
    ];

    function translate(text) {
        var dict = window.CronoLangEN || {};
        if (Object.prototype.hasOwnProperty.call(dict, text)) return dict[text];
        for (var i = 0; i < PATTERNS.length; i++) {
            if (PATTERNS[i][0].test(text)) return text.replace(PATTERNS[i][0], PATTERNS[i][1]);
        }
        return text;
    }

    /* mantiene gli spazi attorno al testo */
    function output(original) {
        if (lang !== 'en') return original;
        var m = original.match(/^(\s*)([\s\S]*?)(\s*)$/);
        if (!m[2]) return original;
        var key = m[2].replace(/\s+/g, ' ');
        var result = translate(key);
        return result === key ? original : m[1] + result + m[3];
    }

    /* se il valore non è quello che abbiamo scritto noi, è un nuovo originale */
    function update(store, name, current, write) {
        var rec = store[name];
        if (!rec || current !== rec.out) rec = store[name] = { it: current, out: current };
        rec.out = output(rec.it);
        if (rec.out !== current) write(rec.out);
    }

    function text(node) {
        var parent = node.parentElement;
        if (!parent || parent.closest(SKIP)) return;
        update(node.__lang || (node.__lang = {}), 'v', node.nodeValue, function (v) { node.nodeValue = v; });
    }

    function attributes(el) {
        if (el.closest('[translate="no"]')) return;
        ATTRS.forEach(function (name) {
            if (!el.hasAttribute(name)) return;
            if (name === 'content' && el.getAttribute('name') !== 'description') return;
            update(el.__langAttr || (el.__langAttr = {}), name, el.getAttribute(name), function (v) { el.setAttribute(name, v); });
        });
    }

    function walk(root) {
        if (root.nodeType === 3) return text(root);
        if (root.nodeType !== 1) return;
        attributes(root);
        var walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT | NodeFilter.SHOW_ELEMENT);
        var node;
        while ((node = walker.nextNode())) {
            if (node.nodeType === 3) text(node); else attributes(node);
        }
    }

    function syncSelectors() {
        document.querySelectorAll('[id="lang-switcher"]').forEach(function (s) { if (s.value !== lang) s.value = lang; });
    }

    function load() {
        if (window.CronoLangEN) return Promise.resolve();
        if (!loading) loading = new Promise(function (resolve, reject) {
            var s = document.createElement('script');
            s.src = base + 'language/english.js?v=18';
            s.onload = resolve;
            s.onerror = function () { loading = null; s.remove(); reject(); };
            document.head.appendChild(s);
        });
        return loading;
    }

    function apply() {
        document.documentElement.setAttribute('lang', lang);
        document.documentElement.setAttribute('data-lang', lang);
        walk(document.documentElement);
        syncSelectors();
    }

    function set(next) {
        lang = next === 'en' ? 'en' : 'it';
        try { localStorage.setItem(KEY, lang); } catch (e) {}
        return (lang === 'en' ? load() : Promise.resolve()).then(apply, apply);
    }

    window.CronoLang = { set: set, get: function () { return lang; }, t: function (s) { return output(s); } };

    document.addEventListener('change', function (e) {
        if (e.target && e.target.id === 'lang-switcher') set(e.target.value);
    }, true);
    window.addEventListener('storage', function (e) { if (e.key === KEY && e.newValue !== lang) set(e.newValue); });

    new MutationObserver(function (changes) {
        var added = false;
        changes.forEach(function (c) {
            if (c.type === 'characterData') text(c.target);
            else if (c.type === 'attributes') attributes(c.target);
            else c.addedNodes.forEach(function (n) { walk(n); added = true; });
        });
        if (added) syncSelectors();
    }).observe(document.documentElement, { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ATTRS });

    function start() { (lang === 'en' ? load() : Promise.resolve()).then(apply, apply); }
    if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', start);
    else start();
})();
