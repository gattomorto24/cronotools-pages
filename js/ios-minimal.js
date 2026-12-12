/* =========================================================
   CronoTools — Modalità minimale "iOS 18" (comportamento)
   ---------------------------------------------------------
   Caricato automaticamente da components/navbar.js insieme a
   css/ios-minimal.css. Si accende e si spegne da solo seguendo
   la classe .old-design-mode sul <body> (toggle "Modalità
   minimale" nella sidebar).

   Cosa fa quando è attivo:
   1. Crea il large title (34pt) sotto la nav bar, prendendo il
      testo dall'<h1> della pagina (che viene nascosto).
   2. In home sposta la barra di ricerca sotto il large title:
      scorrendo si chiude PRIMA la ricerca, POI il titolo.
   3. Il titolo scivola sotto la barra e viene ritagliato; il
      titolo piccolo al centro della barra appare in dissolvenza.
   4. La barra è trasparente in cima e diventa vetro sfocato con
      linea sottile solo quando i contenuti ci passano sotto.
   5. Se lasci lo scroll a metà, aggancia alla posizione più
      vicina (snap). Con l'elastico di Safari il titolo cresce
      fino a +12%, ancorato a sinistra.
   6. Su telefono aggiunge la tab bar in basso.
   Quando lo spegni rimette tutto com'era.
   ========================================================= */
(function () {
    'use strict';
    if (window.CronoIOS) return;

    var T = 52;   // altezza blocco large title
    var SEARCH = 52;  // altezza blocco ricerca

    var TITLES = {
        '': 'CronoTools',
        'converti': 'Converti',
        'ridimensiona': 'Ridimensiona',
        'qr': 'QR Code',
        'filtri': 'Filtri',
        'strumenti': 'Strumenti',
        'colora': 'Colora',
        'crop-immagini': 'Ritaglia',
        'taglia-video': 'Taglia video',
        'faq': 'FAQ',
        'terms': 'Termini',
        'info': 'Novità',
        'ruota-immagini': 'Ruota',
        'flip-immagini': 'Specchia',
        'base64': 'Base64'
    };

    var doc = document, html = doc.documentElement, body = doc.body;
    var clamp = function (v, a, b) { a = a == null ? 0 : a; b = b == null ? 1 : b; return Math.min(b, Math.max(a, v)); };

    var state = {
        on: false,
        header: null, title: null, slot: null, search: null, searchHome: null,
        src: null, srcObs: null, tabbar: null, navObs: null,
        S: 0, touching: false, idle: 0, ticking: false, snapping: false
    };
    /* cartella in cui è pubblicato il sito, ricavata dall'indirizzo di questo script */
    var ROOT = document.currentScript ? new URL('../', document.currentScript.src).pathname : '/';


    /* ---------- utilità pagina ---------- */

    function pageKey() {
        var p = location.pathname.slice(ROOT.length - 1).toLowerCase()
            .replace(/index\.html?$/, '')
            .replace(/\.html?$/, '')
            .replace(/\/+$/, '');
        var segs = p.split('/').filter(Boolean);
        var last = segs.pop() || '';
        return last === 'cronotools' ? '' : last;
    }

    function isHome() { return !!doc.querySelector('.apple-home'); }

    function findSourceTitle() {
        var list = doc.querySelectorAll('main h1, .content-wrapper h1, .page h1, body > h1, h1');
        for (var i = 0; i < list.length; i++) {
            var h = list[i];
            if (h.closest('crono-navbar, .sidebar, .ios-large, template, .apple-hero')) continue;
            return h;
        }
        return null;
    }

    function titleText() {
        if (isHome()) return 'CronoTools';
        var key = pageKey();
        var t = state.src ? state.src.textContent.replace(/\s+/g, ' ').trim() : '';
        if (t && t.length <= 22) return t;
        if (TITLES[key]) return TITLES[key];
        if (t) return t;
        return (doc.title.split(/\s[|\-–]\s/)[0] || 'CronoTools').trim();
    }

    function navHeight() {
        var n = doc.getElementById('global-navbar');
        return n ? n.getBoundingClientRect().height : 44;
    }

    /* ---------- titolo piccolo nella barra ---------- */

    function ensureNavTitle() {
        var host = doc.querySelector('#global-navbar .nav-content-normal');
        if (!host) return null;
        var el = host.querySelector('.ios-nav-title');
        if (!el) {
            el = doc.createElement('span');
            el.className = 'ios-nav-title';
            el.setAttribute('aria-hidden', 'true');
            host.appendChild(el);
        }
        el.textContent = titleText();
        return el;
    }

    /* allinea il large title alla colonna dei contenuti della pagina */
    function alignHeader() {
        if (!state.header) return;
        var ref = isHome()
            ? doc.querySelector('.apple-shell, .content-wrapper')
            : (state.src && state.src.parentElement);
        if (!ref || ref === body) { state.header.removeAttribute('style'); return; }
        var r = ref.getBoundingClientRect();
        if (!r.width) return;
        var cs = getComputedStyle(ref);
        var vw = doc.documentElement.clientWidth;
        var left = Math.max(0, r.left + parseFloat(cs.paddingLeft || 0));
        var right = Math.max(0, vw - r.right + parseFloat(cs.paddingRight || 0));
        state.header.style.maxWidth = 'none';
        state.header.style.paddingLeft = left + 'px';
        state.header.style.paddingRight = right + 'px';
    }

    function onResize() { alignHeader(); requestUpdate(); }

    function refreshTitles() {
        var t = titleText();
        if (state.title) state.title.textContent = t;
        ensureNavTitle();
        alignHeader();
        update();
    }

    /* ---------- tab bar ---------- */

    var ICONS = {
        home: '<svg viewBox="0 0 28 28"><path d="M14 3.2 3 12.3c-.5.4-.2 1.2.4 1.2H6v9.3c0 .8.6 1.4 1.4 1.4h4.4v-6.4c0-.4.3-.7.7-.7h3c.4 0 .7.3.7.7v6.4h4.4c.8 0 1.4-.6 1.4-1.4v-9.3h2.6c.6 0 .9-.8.4-1.2z"/></svg>',
        convert: '<svg viewBox="0 0 28 28"><path d="M19.6 3.4a1.1 1.1 0 0 1 1.6 0l4 4a1.1 1.1 0 0 1 0 1.6l-4 4a1.1 1.1 0 0 1-1.6-1.6l2.1-2.1H8.5a1.1 1.1 0 0 1 0-2.3h13.2l-2.1-2.1a1.1 1.1 0 0 1 0-1.5zM8.4 15.4a1.1 1.1 0 0 1 0 1.6l-2.1 2.1h13.2a1.1 1.1 0 0 1 0 2.3H6.3l2.1 2.1a1.1 1.1 0 0 1-1.6 1.6l-4-4a1.1 1.1 0 0 1 0-1.6l4-4a1.1 1.1 0 0 1 1.6-.1z"/></svg>',
        tools: '<svg viewBox="0 0 28 28"><rect x="4" y="4" width="9" height="9" rx="2.5"/><rect x="15" y="4" width="9" height="9" rx="2.5"/><rect x="4" y="15" width="9" height="9" rx="2.5"/><rect x="15" y="15" width="9" height="9" rx="2.5"/></svg>',
        info: '<svg viewBox="0 0 28 28"><path d="M14 3a11 11 0 1 1 0 22 11 11 0 0 1 0-22zm0 9.2a1.5 1.5 0 0 0-1.500 1.5v5.800a1.500 1.500 0 0 0 3 0v-5.800a1.500 1.500 0 0 0-1.500-1.500zm0-5a1.900 1.900 0 1 0 0 3.800 1.900 1.900 0 0 0 0-3.800z"/></svg>',
        more: '<svg viewBox="0 0 28 28"><circle cx="6.5" cy="14" r="2.4"/><circle cx="14" cy="14" r="2.4"/><circle cx="21.5" cy="14" r="2.4"/></svg>'
    };

    function buildTabbar() {
        var key = pageKey();
        var current = isHome() || key === '' ? 'home'
            : key === 'converti' ? 'convert'
            : ['strumenti', 'ridimensiona', 'crop-immagini', 'ruota-immagini', 'flip-immagini', 'filtri', 'colora', 'taglia-video', 'qr'].indexOf(key) > -1 ? 'tools'
            : key === 'info' ? 'info' : '';
        var items = [
            { id: 'home', label: 'CronoTools', href: ROOT + 'index.html' },
            { id: 'convert', label: 'Converti', href: ROOT + 'converti/index.html' },
            { id: 'tools', label: 'Strumenti', href: ROOT + 'strumenti/index.html' },
            { id: 'info', label: 'Info', href: ROOT + 'info/index.html' },
            { id: 'more', label: 'Altro', href: null }
        ];
        var nav = doc.createElement('nav');
        nav.className = 'ios-tabbar';
        nav.setAttribute('aria-label', 'Schede');
        nav.innerHTML = items.map(function (it) {
            var cls = 'ios-tab' + (it.id === current ? ' on' : '');
            var aria = it.id === current ? ' aria-current="page"' : '';
            return it.href
                ? '<a class="' + cls + '" data-tab="' + it.id + '" href="' + it.href + '"' + aria + '>' + ICONS[it.id] + it.label + '</a>'
                : '<button type="button" class="' + cls + '" data-tab="' + it.id + '">' + ICONS[it.id] + it.label + '</button>';
        }).join('');
        nav.addEventListener('click', function (e) {
            var t = e.target.closest('[data-tab]');
            if (!t) return;
            if (t.dataset.tab === 'more') {
                e.preventDefault();
                if (window.UI && typeof UI.toggleMenu === 'function') UI.toggleMenu('left');
            }
        });
        return nav;
    }

    /* ---------- cuore dell'effetto ---------- */

    function update() {
        if (!state.on || !state.header) return;
        var y = window.scrollY || window.pageYOffset || 0;
        var yc = Math.max(0, y);
        var S = state.S;
        var nh = navHeight();
        var y0 = Math.max(0, state.header.offsetTop - nh);
        var yy = Math.max(0, yc - y0);

        // 1. ricerca: si chiude per prima, il titolo resta fermo
        var off = S ? Math.min(yy, S) : 0;
        if (S && state.search) {
            var fh = clamp(S - off - 16, 0, 36);
            state.search.style.height = fh + 'px';
            state.search.style.opacity = clamp(fh / 10);
            state.search.style.setProperty('--io', clamp((fh - 20) / 16));
            state.slot.style.transform = off ? 'translate3d(0,' + off + 'px,0)' : '';
            state.slot.style.clipPath = off ? 'inset(0 0 ' + off + 'px 0)' : '';
        }

        // 2. large title: segue la ricerca, poi scivola sotto la barra
        var scale = y < 0 ? 1 + Math.min(-y / 700, 0.12) : 1;
        state.title.style.transform = (off || scale !== 1)
            ? 'translate3d(0,' + off + 'px,0) scale(' + scale + ')' : '';

        var r = state.title.getBoundingClientRect();
        var hidden = clamp(nh - r.top, 0, T);
        state.title.style.clipPath = hidden > 0 ? 'inset(' + hidden + 'px 0 0 0)' : '';

        // 3. titolo piccolo in dissolvenza
        var p = hidden / T;
        var navTitle = doc.querySelector('#global-navbar .ios-nav-title');
        if (navTitle) navTitle.style.opacity = clamp((p - 0.55) / 0.35);

        // 4. vetro della barra solo quando i contenuti ci passano sotto
        var hb = state.header.getBoundingClientRect().bottom;
        body.style.setProperty('--ios-m', clamp((nh - hb + 2) / 10).toFixed(3));
    }

    function requestUpdate() {
        if (state.ticking) return;
        state.ticking = true;
        requestAnimationFrame(function () { state.ticking = false; update(); });
    }

    function snap() {
        if (!state.on || state.touching || !state.header) return;
        if (body.classList.contains('no-scroll') || body.classList.contains('reduce-motion')) return;
        var y = window.scrollY;
        var nh = navHeight();
        var y0 = Math.max(0, state.header.offsetTop - nh);
        var yy = y - y0, S = state.S, target = null;
        if (S && yy > 0 && yy < S) target = yy < S / 2 ? 0 : S;
        else if (yy > S && yy < S + T) target = yy < S + T / 2 ? S : S + T;
        if (target === null) return;
        var max = doc.documentElement.scrollHeight - window.innerHeight;
        var to = Math.min(max, y0 + target);
        if (Math.abs(to - y) < 1) return;
        window.scrollTo({ top: to, behavior: 'smooth' });
    }

    function onScroll() {
        requestUpdate();
        clearTimeout(state.idle);
        state.idle = setTimeout(snap, 160);
    }
    function onTouchStart() { state.touching = true; clearTimeout(state.idle); }
    function onTouchEnd() {
        state.touching = false;
        clearTimeout(state.idle);
        state.idle = setTimeout(snap, 220);
    }

    /* ---------- accensione / spegnimento ---------- */

    function mount() {
        if (state.on) return;
        state.on = true;
        html.classList.add('ios-minimal-on');

        // large title
        state.src = findSourceTitle();
        var header = doc.createElement('header');
        header.className = 'ios-large';
        var h = doc.createElement('h1');
        h.className = 'ios-large-title';
        header.appendChild(h);
        state.header = header;
        state.title = h;
        if (state.src && !isHome()) state.src.classList.add('ios-src-title');

        // ricerca in home
        state.S = 0;
        var search = isHome() ? doc.querySelector('.hero-search') : null;
        if (search) {
            state.searchHome = doc.createComment('ios-search-home');
            search.parentNode.insertBefore(state.searchHome, search);
            var slot = doc.createElement('div');
            slot.className = 'ios-search-slot';
            slot.appendChild(search);
            header.appendChild(slot);
            state.slot = slot;
            state.search = search;
            state.S = SEARCH;
        }

        var anchor = doc.querySelector('crono-navbar');
        if (anchor && anchor.parentNode === body) anchor.after(header);
        else body.insertBefore(header, body.firstChild);

        // il titolo segue le traduzioni (data-i18n)
        if (state.src && 'MutationObserver' in window) {
            state.srcObs = new MutationObserver(refreshTitles);
            state.srcObs.observe(state.src, { childList: true, characterData: true, subtree: true });
        }

        // la navbar può ri-disegnarsi: rimetti il titolo piccolo
        var cn = doc.querySelector('crono-navbar');
        if (cn && 'MutationObserver' in window) {
            state.navObs = new MutationObserver(function () { ensureNavTitle(); update(); });
            state.navObs.observe(cn, { childList: true });
        }

        // tab bar
        state.tabbar = buildTabbar();
        body.appendChild(state.tabbar);
        body.classList.add('ios-has-tabbar');

        window.addEventListener('scroll', onScroll, { passive: true });
        window.addEventListener('resize', onResize, { passive: true });
        window.addEventListener('touchstart', onTouchStart, { passive: true });
        window.addEventListener('touchend', onTouchEnd, { passive: true });
        window.addEventListener('touchcancel', onTouchEnd, { passive: true });

        refreshTitles();
    }

    function unmount() {
        if (!state.on) return;
        state.on = false;
        html.classList.remove('ios-minimal-on');

        window.removeEventListener('scroll', onScroll);
        window.removeEventListener('resize', onResize);
        window.removeEventListener('touchstart', onTouchStart);
        window.removeEventListener('touchend', onTouchEnd);
        window.removeEventListener('touchcancel', onTouchEnd);
        clearTimeout(state.idle);

        if (state.srcObs) { state.srcObs.disconnect(); state.srcObs = null; }
        if (state.navObs) { state.navObs.disconnect(); state.navObs = null; }

        if (state.search && state.searchHome && state.searchHome.parentNode) {
            ['height', 'opacity', '--io'].forEach(function (p) { state.search.style.removeProperty(p); });
            state.searchHome.parentNode.insertBefore(state.search, state.searchHome);
            state.searchHome.remove();
        }
        if (state.src) state.src.classList.remove('ios-src-title');
        if (state.header) state.header.remove();
        if (state.tabbar) state.tabbar.remove();
        body.classList.remove('ios-has-tabbar');
        body.style.removeProperty('--ios-m');

        var nt = doc.querySelector('#global-navbar .ios-nav-title');
        if (nt) nt.style.opacity = '';

        state.header = state.title = state.slot = state.search = state.searchHome = state.src = state.tabbar = null;
        state.S = 0;
    }

    function sync() {
        if (body.classList.contains('old-design-mode')) mount(); else unmount();
    }

    function start() {
        body = doc.body;
        sync();
        new MutationObserver(sync).observe(body, { attributes: true, attributeFilter: ['class'] });
        // le traduzioni possono arrivare dopo il caricamento
        window.addEventListener('load', function () { if (state.on) refreshTitles(); });
    }

    window.CronoIOS = { refresh: refreshTitles, mount: mount, unmount: unmount };

    if (doc.readyState === 'loading') doc.addEventListener('DOMContentLoaded', start);
    else start();
})();
