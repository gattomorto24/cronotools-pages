/* Convertitore immagini: tutto nel browser */
(function () {
    var files = [];
    var fileList = Tool.$('#files'), results = Tool.$('#results'), box = Tool.$('#results-box'), go = Tool.$('#t-download');
    var MIME = { jpg: 'image/jpeg', png: 'image/png', webp: 'image/webp' };

    function el(tag, text, cls) {
        var node = document.createElement(tag);
        if (text) node.textContent = text;
        if (cls) node.className = cls;
        return node;
    }
    function size(bytes) { return bytes > 1048576 ? (bytes / 1048576).toFixed(1) + ' MB' : Math.max(1, Math.round(bytes / 1024)) + ' KB'; }
    function row(title, detail, thumb) {
        var li = el('li', '', 't-item');
        if (thumb) { var img = el('img'); img.src = thumb; img.alt = ''; li.appendChild(img); }
        var meta = el('div', '', 't-meta');
        meta.appendChild(el('b', title));
        meta.appendChild(el('span', detail));
        li.appendChild(meta);
        return li;
    }
    function clear() { results.textContent = ''; box.hidden = true; }

    Tool.picker(function (chosen) {
        files = chosen;
        fileList.textContent = '';
        files.forEach(function (f) { fileList.appendChild(row(f.name, size(f.size), URL.createObjectURL(f))); });
        Tool.$('#t-name').textContent = files.length === 1 ? files[0].name : files.length + ' immagini';
        Tool.$('#t-info').textContent = size(files.reduce(function (n, f) { return n + f.size; }, 0));
        clear();
        Tool.open();
    }, function (f) { return /^image\//.test(f.type); });

    Tool.choice('#t-type', clear);
    var wanted = new URLSearchParams(location.search).get('format');
    if (wanted && Tool.$('#t-type [data-value="' + wanted.replace(/\W/g, '') + '"]')) Tool.select('#t-type', wanted);

    async function convert(file, format) {
        var img = await Tool.loadImage(file);
        var canvas = document.createElement('canvas');
        canvas.width = img.width || 1024; canvas.height = img.height || 1024;
        canvas.getContext('2d').drawImage(img, 0, 0, canvas.width, canvas.height);
        var name = Tool.baseName(file.name);
        if (format === 'base64') {
            return { name: name + '.txt', text: canvas.toDataURL(file.type === 'image/jpeg' ? 'image/jpeg' : 'image/png') };
        }
        if (format === 'pdf') {
            var pdf = new window.jspdf.jsPDF({ unit: 'px', format: [canvas.width, canvas.height], orientation: canvas.width > canvas.height ? 'landscape' : 'portrait' });
            pdf.addImage(canvas.toDataURL('image/png'), 'PNG', 0, 0, pdf.internal.pageSize.getWidth(), pdf.internal.pageSize.getHeight());
            return { name: name + '.pdf', blob: pdf.output('blob') };
        }
        var blob = await Tool.toBlob(canvas, MIME[format]);
        var ext = blob.type === MIME[format] ? format : 'png';
        return { name: name + '.' + ext, blob: blob };
    }

    function show(out) {
        var li = row(out.name, out.blob ? size(out.blob.size) : size(out.text.length));
        var button = el('button', out.blob ? 'Scarica' : 'Copia', 't-link');
        button.type = 'button';
        li.appendChild(button);
        if (out.blob) {
            button.addEventListener('click', function () { Tool.save(out.blob, out.name); });
        } else {
            var area = el('textarea', '', 't-field');
            area.readOnly = true; area.value = out.text;
            li.appendChild(area);
            button.addEventListener('click', function () {
                navigator.clipboard.writeText(out.text).then(function () { button.textContent = 'Copiato'; }, function () { area.select(); });
            });
        }
        results.appendChild(li);
    }

    go.addEventListener('click', async function () {
        var format = Tool.pressed('#t-type');
        go.disabled = true; go.textContent = 'Conversione…';
        clear(); box.hidden = false;
        for (var i = 0; i < files.length; i++) {
            try { show(await convert(files[i], format)); }
            catch (e) { console.error(e); results.appendChild(row(files[i].name, 'Conversione non riuscita')); }
        }
        go.disabled = false; go.textContent = 'Converti';
        box.scrollIntoView({ behavior: document.body.classList.contains('reduce-motion') ? 'auto' : 'smooth', block: 'nearest' });
    });
})();
