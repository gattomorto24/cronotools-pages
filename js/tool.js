/* Logica comune delle pagine strumento (tutto resta nel browser) */
(function () {
    var $ = function (s) { return document.querySelector(s); };

    function message(text) {
        var el = $('#t-error');
        el.textContent = text || '';
        el.hidden = !text;
    }

    /* Caricamento: clic, trascinamento, incolla. "Cambia" riapre la scelta file. */
    function picker(onFiles, accepts) {
        var input = $('#t-file'), drop = $('#t-drop');
        function take(list) {
            var files = Array.prototype.slice.call(list || []).filter(accepts);
            if (!files.length) { if (list && list.length) message('Questo tipo di file non è supportato.'); return; }
            message('');
            onFiles(input.multiple ? files : [files[0]]);
        }
        drop.addEventListener('click', function () { input.click(); });
        input.addEventListener('change', function () { take(input.files); input.value = ''; });
        var change = $('#t-change');
        if (change) change.addEventListener('click', function () { input.click(); });
        document.addEventListener('dragover', function (e) { e.preventDefault(); drop.classList.add('over'); });
        document.addEventListener('dragleave', function (e) { if (!e.relatedTarget) drop.classList.remove('over'); });
        document.addEventListener('drop', function (e) { e.preventDefault(); drop.classList.remove('over'); take(e.dataTransfer.files); });
        document.addEventListener('paste', function (e) { if (e.clipboardData.files.length) take(e.clipboardData.files); });
    }

    function open() {
        $('#t-drop').hidden = true;
        var note = $('#t-note'); if (note) note.hidden = true;
        $('#t-work').hidden = false;
    }

    function save(blob, name) {
        var a = document.createElement('a');
        a.href = URL.createObjectURL(blob);
        a.download = name;
        a.click();
        setTimeout(function () { URL.revokeObjectURL(a.href); }, 4000);
    }

    function baseName(name) { return name.replace(/\.[^.]+$/, ''); }

    function loadImage(file) {
        return new Promise(function (resolve, reject) {
            var img = new Image();
            img.onload = function () { resolve(img); };
            img.onerror = reject;
            img.src = URL.createObjectURL(file);
        });
    }

    /* Esporta il canvas; il JPG non ha trasparenza, quindi va su sfondo bianco */
    function toBlob(canvas, type) {
        var source = canvas;
        if (type === 'image/jpeg') {
            source = document.createElement('canvas');
            source.width = canvas.width; source.height = canvas.height;
            var ctx = source.getContext('2d');
            ctx.fillStyle = '#fff';
            ctx.fillRect(0, 0, source.width, source.height);
            ctx.drawImage(canvas, 0, 0);
        }
        return new Promise(function (resolve, reject) {
            source.toBlob(function (b) { b ? resolve(b) : reject(new Error('export')); }, type, 0.92);
        });
    }

    function saveCanvas(canvas, base, suffix) {
        var type = pressed('#t-format') || 'image/png';
        toBlob(canvas, type).then(function (blob) {
            var ext = { 'image/jpeg': 'jpg', 'image/webp': 'webp' }[blob.type] || 'png';
            save(blob, base + '-' + suffix + '.' + ext);
        }).catch(function () { message('Esportazione non riuscita: l’immagine potrebbe essere troppo grande.'); });
    }

    /* Gruppo di pulsanti a scelta singola (data-value) */
    function choice(selector, onPick) {
        var box = $(selector);
        if (!box) return;
        box.addEventListener('click', function (e) {
            var button = e.target.closest('[data-value]');
            if (!button) return;
            select(selector, button.dataset.value);
            if (onPick) onPick(button.dataset.value);
        });
    }
    function select(selector, value) {
        document.querySelectorAll(selector + ' [data-value]').forEach(function (b) {
            b.setAttribute('aria-pressed', String(b.dataset.value === String(value)));
        });
    }
    function pressed(selector) {
        var b = $(selector + ' [aria-pressed="true"]');
        return b ? b.dataset.value : null;
    }

    /* Strumento immagine: draw(canvas, ctx, img) ridisegna sempre dall'originale */
    function imageTool(options) {
        var canvas = $('#t-canvas'), ctx = canvas.getContext('2d');
        var state = { img: null, name: 'immagine' };
        var queued = false;
        function render() {
            if (!state.img || queued) return;
            queued = true;
            requestAnimationFrame(paint);
        }
        function paint() {
            queued = false;
            options.draw(canvas, ctx, state.img);
            $('#t-info').textContent = canvas.width + ' × ' + canvas.height + ' px';
        }
        picker(function (files) {
            loadImage(files[0]).then(function (img) {
                state.img = img; state.name = baseName(files[0].name);
                $('#t-name').textContent = files[0].name;
                open();
                if (options.load) options.load(img);
                paint();
            }).catch(function () { message('Impossibile leggere questa immagine.'); });
        }, function (f) { return /^image\//.test(f.type); });
        choice('#t-format');
        $('#t-download').addEventListener('click', function () {
            if (!state.img) return;
            paint();
            saveCanvas(canvas, state.name, options.suffix);
        });
        var reset = $('#t-reset');
        if (reset) reset.addEventListener('click', function () { options.reset(state.img); render(); });
        return { render: render, state: state };
    }

    window.Tool = { $: $, picker: picker, open: open, save: save, saveCanvas: saveCanvas, toBlob: toBlob, loadImage: loadImage, baseName: baseName, choice: choice, select: select, pressed: pressed, message: message, imageTool: imageTool };
})();
