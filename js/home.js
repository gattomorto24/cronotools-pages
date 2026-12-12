/* Home: strumenti più usati, saluto e piccole animazioni */
(function () {
    var TOOLS = {
        'converti': ['Converti', 'Convert', '#007aff', '<path d="M17 3l4 4-4 4M3 7h18M7 21l-4-4 4-4M21 17H3"/>'],
        'ridimensiona': ['Ridimensiona', 'Resize', '#34c759', '<path d="M15 3h6v6M9 21H3v-6M21 3l-7 7M3 21l7-7"/>'],
        'qr': ['QR Code', 'QR Code', '#636366', '<path d="M3 3h7v7H3zM14 3h7v7h-7zM14 14h7v7h-7zM3 14h7v7H3z"/>'],
        'crop-immagini': ['Ritaglia', 'Crop', '#0a84ff', '<path d="M6 2v14a2 2 0 0 0 2 2h14M18 22V8a2 2 0 0 0-2-2H2"/>'],
        'ruota-immagini': ['Ruota', 'Rotate', '#ff3b30', '<path d="M2.5 2v6h6M2.66 15.57a10 10 0 1 0 .57-8.38"/>'],
        'flip-immagini': ['Specchia', 'Flip', '#5856d6', '<path d="M16 3h5v5M4 20L21 3M21 16v5h-5"/>'],
        'filtri': ['Filtri', 'Filters', '#af52de', '<path d="M12 2.7l5.7 5.6a8 8 0 1 1-11.4 0z"/>'],
        'colora': ['Colora', 'Color', '#ff2d55', '<circle cx="12" cy="12" r="10"/><path d="M12 2a4 4 0 0 1 4 4c0 2-2 3-2 5"/>'],
        'taglia-video': ['Taglia video', 'Trim video', '#ff9500', '<path d="M23 7l-7 5 7 5zM1 5h15v14H1z"/>']
    };
    var DEFAULTS = ['converti', 'ridimensiona', 'qr'];

    function en() { return document.documentElement.getAttribute('data-lang') === 'en'; }
    function icon(id) { return '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' + TOOLS[id][3] + '</svg>'; }
    function all(s) { return document.querySelectorAll(s); }

    function usage() {
        try { return JSON.parse(localStorage.getItem('crono-usage') || '{}') || {}; } catch (e) { return {}; }
    }

    function render() {
        var u = usage(), lang = en() ? 1 : 0;
        var used = Object.keys(u).filter(function (id) { return TOOLS[id]; })
            .sort(function (a, b) { return u[b].n - u[a].n || u[b].t - u[a].t; });
        var top = used.concat(DEFAULTS.filter(function (id) { return used.indexOf(id) < 0; })).slice(0, 3);

        all('.js-top-title').forEach(function (h) {
            h.textContent = used.length >= 3 ? (lang ? 'Your 3 most used tools' : 'I tuoi 3 strumenti più usati')
                : used.length ? (lang ? 'Your tools' : 'I tuoi strumenti')
                : (lang ? 'Start here' : 'Per iniziare');
        });
        function note(id) {
            var n = u[id] ? u[id].n : 0;
            if (!n) return lang ? 'Suggested' : 'Consigliato';
            if (n === 1) return lang ? 'Used once' : 'Usato 1 volta';
            return lang ? 'Used ' + n + ' times' : 'Usato ' + n + ' volte';
        }
        all('.js-top-min').forEach(function (box) {
            box.innerHTML = top.map(function (id) {
                return '<a href="' + id + '/index.html"><i style="background:' + TOOLS[id][2] + '">' + icon(id) + '</i><strong>' + TOOLS[id][lang] + '</strong><small>' + note(id) + '</small></a>';
            }).join('');
        });
        all('.js-top-full').forEach(function (box) {
            box.innerHTML = top.map(function (id, i) {
                return '<a class="f-card" href="' + id + '/index.html" style="--c:' + TOOLS[id][2] + '"><b>0' + (i + 1) + '</b><i>' + icon(id) + '</i><strong>' + TOOLS[id][lang] + '</strong><small>' + note(id) + '</small><span>→</span></a>';
            }).join('');
        });
        all('.js-ticker').forEach(function (box) {
            var row = Object.keys(TOOLS).map(function (id) { return '<span>' + icon(id) + TOOLS[id][lang] + '</span>'; }).join('');
            box.innerHTML = row + row;
        });

        var h = new Date().getHours();
        var greet = h >= 5 && h < 13 ? ['Buongiorno', 'Good morning'] : h >= 13 && h < 18 ? ['Buon pomeriggio', 'Good afternoon'] : ['Buonasera', 'Good evening'];
        all('.js-greet').forEach(function (el) { el.textContent = greet[lang]; });
    }

    render();
    new MutationObserver(render).observe(document.documentElement, { attributes: true, attributeFilter: ['data-lang'] });
    window.addEventListener('pageshow', render);

    /* Sezioni che compaiono scorrendo */
    var blocks = all('.reveal');
    if ('IntersectionObserver' in window) {
        document.documentElement.classList.add('can-reveal');
        var io = new IntersectionObserver(function (entries) {
            entries.forEach(function (e) { if (e.isIntersecting) { e.target.classList.add('in'); io.unobserve(e.target); } });
        }, { rootMargin: '0px 0px -8% 0px' });
        blocks.forEach(function (b) { io.observe(b); });
    }

    /* Inclinazione delle card con il mouse */
    var still = window.matchMedia('(prefers-reduced-motion: reduce)');
    document.addEventListener('pointermove', function (e) {
        if (e.pointerType !== 'mouse' || still.matches || document.body.classList.contains('reduce-motion')) return;
        var card = e.target.closest && e.target.closest('.f-card');
        all('.f-card').forEach(function (c) { if (c !== card) c.style.transform = ''; });
        if (!card) return;
        var r = card.getBoundingClientRect();
        var x = (e.clientX - r.left) / r.width - 0.5, y = (e.clientY - r.top) / r.height - 0.5;
        card.style.transform = 'perspective(700px) rotateX(' + (-y * 7).toFixed(2) + 'deg) rotateY(' + (x * 7).toFixed(2) + 'deg) translateY(-4px)';
    });
})();
