/* CronoGlass: accende il design di vetro e fa da lente agli elementi che galleggiano
   sulla pagina (CronoBar e barra delle azioni). Stessa ottica di CronoBlur (bordo a
   rettangolo arrotondato che rifrange, dispersione dei colori), qui come filtro SVG
   perché il WebGL non può leggere il contenuto della pagina. */
(function () {
    'use strict';
    if (window.CronoGlass) return;
    var NS = 'http://www.w3.org/2000/svg';
    /* backdrop-filter con url() funziona solo nei browser basati su Chromium */
    var lens = !!window.chrome && CSS.supports('backdrop-filter', 'url(#a)');
    var root = document.documentElement;

    /* mappa di spostamento: rosso = orizzontale, verde = verticale, 128 = fermo */
    function draw(w, h) {
        var k = 0.5, cw = Math.max(2, Math.round(w * k)), ch = Math.max(2, Math.round(h * k));
        var canvas = document.createElement('canvas');
        canvas.width = cw; canvas.height = ch;
        var ctx = canvas.getContext('2d'), image = ctx.createImageData(cw, ch), data = image.data;
        var radius = Math.min(h / 2, 42), bevel = Math.min(26, h / 2);
        for (var j = 0; j < ch; j++) {
            for (var i = 0; i < cw; i++) {
                var x = (i + 0.5) / k - w / 2, y = (j + 0.5) / k - h / 2;
                var qx = Math.abs(x) - (w / 2 - radius), qy = Math.abs(y) - (h / 2 - radius);
                var ax = Math.max(qx, 0), ay = Math.max(qy, 0), len = Math.sqrt(ax * ax + ay * ay);
                var inside = radius - len - Math.min(Math.max(qx, qy), 0);
                var t = Math.max(0, 1 - Math.max(inside, 0) / bevel);
                var nx = 0, ny = 0;
                if (len > 0) { nx = ax / len; ny = ay / len; } else if (qx > qy) nx = 1; else ny = 1;
                /* ai bordi pesca verso l'interno (rifrazione), al centro ingrandisce appena */
                var dx = -(x < 0 ? -nx : nx) * t * t - (x / (w / 2)) * 0.08;
                var dy = -(y < 0 ? -ny : ny) * t * t - (y / (h / 2)) * 0.08;
                var p = (j * cw + i) * 4;
                data[p] = 128 + Math.max(-1, Math.min(1, dx)) * 127;
                data[p + 1] = 128 + Math.max(-1, Math.min(1, dy)) * 127;
                data[p + 2] = 128;
                data[p + 3] = 255;
            }
        }
        ctx.putImageData(image, 0, 0);
        return canvas.toDataURL();
    }

    function makeLens(el, id) {
        var svg = document.createElementNS(NS, 'svg');
        svg.setAttribute('aria-hidden', 'true');
        svg.style.cssText = 'position:fixed;width:0;height:0;overflow:hidden';
        var channel = function (name, scale, matrix) {
            return '<feDisplacementMap in="SourceGraphic" in2="map" scale="' + scale + '" xChannelSelector="R" yChannelSelector="G" result="d' + name + '"/>' +
                   '<feColorMatrix in="d' + name + '" type="matrix" values="' + matrix + '" result="' + name + '"/>';
        };
        svg.innerHTML = '<filter id="' + id + '" x="0" y="0" filterUnits="userSpaceOnUse" primitiveUnits="userSpaceOnUse" color-interpolation-filters="sRGB">' +
            '<feImage x="0" y="0" preserveAspectRatio="none" result="map"/>' +
            channel('r', 46, '1 0 0 0 0  0 0 0 0 0  0 0 0 0 0  0 0 0 1 0') +
            channel('g', 40, '0 0 0 0 0  0 1 0 0 0  0 0 0 0 0  0 0 0 1 0') +
            channel('b', 34, '0 0 0 0 0  0 0 0 0 0  0 0 1 0 0  0 0 0 1 0') +
            '<feBlend in="r" in2="g" mode="screen" result="rg"/><feBlend in="rg" in2="b" mode="screen"/>' +
            '<feGaussianBlur stdDeviation="0.7"/><feColorMatrix type="saturate" values="1.5"/></filter>';
        document.body.appendChild(svg);
        var filter = svg.querySelector('filter'), map = svg.querySelector('feImage'), last = '', queued = 0;
        el.setAttribute('data-lens', '');
        function resize() {
            queued = 0;
            if (el.closest('#global-navbar.expanded')) return;   // il menu aperto usa la sola sfocatura
            var w = el.offsetWidth, h = el.offsetHeight;
            if (!root.classList.contains('crono-glass') || !w || !h || w + 'x' + h === last) return;
            last = w + 'x' + h;
            [filter, map].forEach(function (n) { n.setAttribute('width', w); n.setAttribute('height', h); });
            map.setAttribute('href', draw(w, h));
        }
        /* durante le animazioni aspetta che la forma si fermi */
        function schedule() { clearTimeout(queued); queued = setTimeout(resize, 90); }
        el.style.setProperty('--lens', 'url(#' + id + ')');
        if (window.ResizeObserver) new ResizeObserver(schedule).observe(el, { box: 'border-box' });
        el.addEventListener('transitionend', schedule);
        return schedule;
    }

    function start() {
        var bar = document.getElementById('global-navbar');
        var pill = bar && bar.querySelector('.nav-pill');
        var lenses = [];
        if (lens) {
            if (pill) lenses.push(makeLens(pill, 'crono-lens-bar'));
            document.querySelectorAll('.t-actions').forEach(function (el, i) { lenses.push(makeLens(el, 'crono-lens-' + i)); });
        }

        function sync() {
            var c = document.body.classList;
            var on = c.contains('glass-design') && !c.contains('old-design-mode') && !c.contains('no-transparency') && !c.contains('high-contrast');
            if (root.classList.contains('crono-glass') === on) return;
            root.classList.toggle('crono-glass', on);
            root.classList.toggle('crono-lens', on && lens);
            if (on) lenses.forEach(function (run) { run(); });
        }
        sync();
        new MutationObserver(sync).observe(document.body, { attributes: true, attributeFilter: ['class'] });
        if (!pill) return;

        /* la luce dentro il vetro segue il puntatore (tasti e voci dei menu) */
        bar.addEventListener('pointermove', function (e) {
            var item = e.target.closest && e.target.closest('.nav-btn, .dyn-close-btn, .dyn-link, .menu-item, .ios-toggle-wrapper');
            if (!item) return;
            var r = item.getBoundingClientRect();
            item.style.setProperty('--mx', (e.clientX - r.left) + 'px');
            item.style.setProperty('--my', (e.clientY - r.top) + 'px');
        }, { passive: true });

        /* la goccia "rimbalza" quando cambia forma */
        var scrolled = bar.classList.contains('scrolled');
        new MutationObserver(function () {
            var now = bar.classList.contains('scrolled');
            if (now === scrolled) return;
            scrolled = now;
            bar.classList.remove('drop-wobble');
            void bar.offsetWidth;
            bar.classList.add('drop-wobble');
        }).observe(bar, { attributes: true, attributeFilter: ['class'] });

        document.addEventListener('pointermove', function (e) {
            if (!root.classList.contains('crono-glass') || document.body.classList.contains('reduce-motion')) return;
            var r = pill.getBoundingClientRect();
            if (!r.width) return;
            pill.style.setProperty('--drop-x', Math.max(0, Math.min(100, (e.clientX - r.left) / r.width * 100)) + '%');
            pill.style.setProperty('--drop-y', Math.max(0, Math.min(100, (e.clientY - r.top) / r.height * 100)) + '%');
        }, { passive: true });
    }

    /* ---- vetro liquido: ogni elemento di vetro si allunga se lo trascini ----
       L'elemento viene tirato verso il puntatore (si allunga in quella direzione e si
       stringe di lato); al rilascio una molla lo riporta a posto, rimbalzando. */
    var JELLY = '.nav-pill, .nav-btn, .dyn-close-btn, .dyn-link, .menu-item, .ios-toggle-wrapper, .glass-card, .t-group, .t-drop, .t-actions, ' +
        '.hub-list, .hub-search, .f-tile, .f-q, .tool-card, .panel, .t-opt, .t-second, .t-link, .t-item, .f-btn, .f-kicker, ' +
        '.t-primary, .t-pick, .f-card, .f-news, .t-swatch';
    /* qui il trascinamento serve a fare altro: scrivere, regolare, ritagliare */
    var KEEP = 'input, textarea, select, canvas, video, [contenteditable="true"], .t-stage, [data-no-jelly]';

    function jelly() {
        var live = new Map(), held = null, frame = 0, before = 0;

        function paint(j) {
            /* si allunga lungo gli assi dell'elemento: mai inclinato, anche se è largo e basso */
            var w = j.el.offsetWidth || 1, h = j.el.offsetHeight || 1;
            var c = Math.cos(j.angle), s = Math.sin(j.angle);
            var clamp = function (v) { return Math.max(-0.22, Math.min(0.32, v)); };
            var kx = clamp(j.a * Math.abs(c) / w), ky = clamp(j.a * Math.abs(s) / h);
            var sx = 1 + kx - Math.sign(ky) * Math.min(Math.abs(ky) * 0.55, 16 / w);
            var sy = 1 + ky - Math.sign(kx) * Math.min(Math.abs(kx) * 0.55, 16 / h);
            j.el.style.setProperty('transform',
                'translate(' + (c * j.a * 0.55).toFixed(2) + 'px,' + (s * j.a * 0.55).toFixed(2) + 'px) ' +
                'scale(' + sx.toFixed(4) + ',' + sy.toFixed(4) + ')' + (j.base === 'none' ? '' : ' ' + j.base), 'important');
        }

        function tick(now) {
            var dt = Math.min(0.032, (now - before) / 1000 || 0.016);
            before = now;
            live.forEach(function (j, el) {
                var down = j === held;
                for (var i = 0; i < 4; i++) {          // molla: rigida mentre tiri, gommosa al rilascio
                    var step = dt / 4;
                    j.v += ((down ? 520 : 330) * (j.target - j.a) - (down ? 34 : 11) * j.v) * step;
                    j.a += j.v * step;
                }
                if (!down && Math.abs(j.a) < 0.15 && Math.abs(j.v) < 3) {
                    el.style.removeProperty('transform');
                    el.style.removeProperty('transition');
                    live.delete(el);
                    return;
                }
                paint(j);
            });
            frame = live.size ? requestAnimationFrame(tick) : 0;
        }

        function wake() { if (!frame) { before = performance.now(); frame = requestAnimationFrame(tick); } }

        function release() {
            if (!held) return;
            var moved = held.moved;
            held.target = 0;
            held = null;
            root.classList.remove('jelly-drag');
            if (moved) {                               // era un trascinamento: niente clic
                var swallow = function (e) { e.preventDefault(); e.stopPropagation(); };
                window.addEventListener('click', swallow, true);
                setTimeout(function () { window.removeEventListener('click', swallow, true); }, 80);
            }
            wake();
        }

        document.addEventListener('pointerdown', function (e) {
            if (e.button !== 0 || !root.classList.contains('crono-glass') || document.body.classList.contains('reduce-motion')) return;
            if (!e.target.closest || e.target.closest(KEEP)) return;
            var el = e.target.closest(JELLY);
            if (!el) return;
            release();
            var j = live.get(el);
            if (!j) {
                j = { el: el, a: 0, v: 0, angle: 0, base: getComputedStyle(el).transform };
                live.set(el, j);
            }
            j.target = 0; j.x = e.clientX; j.y = e.clientY; j.id = e.pointerId; j.moved = false;
            held = j;
        }, true);

        window.addEventListener('pointermove', function (e) {
            if (!held || e.pointerId !== held.id) return;
            var dx = e.clientX - held.x, dy = e.clientY - held.y, d = Math.hypot(dx, dy);
            if (!held.moved) {
                if (d < 6) return;
                held.moved = true;
                root.classList.add('jelly-drag');
                if (window.getSelection) window.getSelection().removeAllRanges();
                held.el.style.setProperty('transition', 'none', 'important');
            }
            held.angle = Math.atan2(dy, dx);
            held.target = 60 * (1 - Math.exp(-d / 130));   // più tiri, più resiste
            wake();
        }, { passive: true });

        window.addEventListener('pointerup', release);
        window.addEventListener('pointercancel', release);
        window.addEventListener('blur', release);
        document.addEventListener('dragstart', function (e) {
            if (root.classList.contains('crono-glass') && e.target.closest && e.target.closest(JELLY) && !e.target.closest(KEEP)) e.preventDefault();
        });
    }

    window.CronoGlass = { lens: lens };
    if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', jelly);
    else jelly();
    if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', start);
    else start();
})();
