/* Ricerca in Home e Strumenti */
(function () {
    var input = document.getElementById('tool-search');
    if (!input) return;
    var sections = document.querySelectorAll('.hub-section');
    var empty = document.getElementById('hub-empty');
    input.addEventListener('input', function () {
        var term = input.value.toLowerCase().trim();
        var total = 0;
        sections.forEach(function (section) {
            var found = 0;
            section.querySelectorAll('.hub-row').forEach(function (row) {
                var text = (row.querySelector('.hub-text').textContent + ' ' + row.dataset.words).toLowerCase();
                row.hidden = term !== '' && text.indexOf(term) === -1;
                if (!row.hidden) found++;
            });
            section.hidden = found === 0;
            total += found;
        });
        empty.hidden = total > 0;
    });
})();
