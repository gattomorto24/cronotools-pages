/* Quick tools: 100 client-side utilities shared by the tools catalog and runner. */
(function () {
  'use strict';

  var groups = [
    { id: 'testo', it: 'Testo', en: 'Text', hintEn: 'Clean up and transform text.', icon: 'Aa', color: '#007aff' },
    { id: 'scrittura', it: 'Scrittura', en: 'Writing', hintEn: 'Measure and reshape written content.', icon: 'T', color: '#5856d6' },
    { id: 'web', it: 'Web e codifica', en: 'Web and encoding', hintEn: 'Encode, decode and format web data.', icon: '</>', color: '#0a84ff' },
    { id: 'sviluppo', it: 'Sviluppo', en: 'Development', hintEn: 'Inspect and transform developer data.', icon: '{ }', color: '#34c759' },
    { id: 'numeri', it: 'Numeri e calcoli', en: 'Numbers and math', hintEn: 'Calculate and analyze numeric values.', icon: '123', color: '#ff9500' },
    { id: 'date', it: 'Date e tempo', en: 'Dates and time', hintEn: 'Calculate dates, durations and timestamps.', icon: '◷', color: '#ff3b30' },
    { id: 'colori', it: 'Colori', en: 'Colors', hintEn: 'Convert colors and check contrast.', icon: '◉', color: '#af52de' },
    { id: 'codici', it: 'Codici e testo', en: 'Codes and text', hintEn: 'Convert text to common code formats.', icon: '⌘', color: '#00a6fb' },
    { id: 'sicurezza', it: 'Sicurezza e casualità', en: 'Security and random', hintEn: 'Use browser cryptography and secure randomness.', icon: '◆', color: '#34c759' },
    { id: 'dati', it: 'Dati strutturati', en: 'Structured data', hintEn: 'Convert and inspect structured data.', icon: 'CSV', color: '#ff2d55' }
  ];

  var tools = [];
  function add(group, id, it, en, description, sample, run) {
    tools.push({ group: group, id: id, it: it, en: en, description: description, sample: sample, run: run });
  }
  function need(value, message) {
    if (!String(value).trim()) throw new Error(message || 'Inserisci un valore prima di procedere.');
    return String(value);
  }
  function lines(value) { return need(value).replace(/\r\n?/g, '\n').split('\n'); }
  function words(value) { return need(value).trim().split(/\s+/u).filter(Boolean); }
  function numbers(value) {
    var result = need(value, 'Inserisci uno o più numeri.').split(/[\s,;]+/).filter(Boolean).map(Number);
    if (!result.length || result.some(function (n) { return !Number.isFinite(n); })) throw new Error('Inserisci solo numeri validi, separati da spazi, virgole o punti e virgola.');
    return result;
  }
  function parseDate(value) {
    var date = new Date(need(value, 'Inserisci una data valida.'));
    if (!Number.isFinite(date.getTime())) throw new Error('Data non riconosciuta. Usa ad esempio AAAA-MM-GG.');
    return date;
  }
  function parseCalendarDate(value) {
    var raw = need(value, 'Inserisci una data valida.').trim(), match = raw.match(/^(\d{4})-(\d{2})-(\d{2})$/);
    if (!match) return parseDate(raw);
    var date = new Date(0);
    date.setHours(0, 0, 0, 0);
    date.setFullYear(Number(match[1]), Number(match[2]) - 1, Number(match[3]));
    if (date.getFullYear() !== Number(match[1]) || date.getMonth() !== Number(match[2]) - 1 || date.getDate() !== Number(match[3])) {
      throw new Error('Data non valida. Usa il formato AAAA-MM-GG.');
    }
    return date;
  }
  function calendarDateString(date) {
    return date.getFullYear() + '-' + String(date.getMonth() + 1).padStart(2, '0') + '-' + String(date.getDate()).padStart(2, '0');
  }
  function utf8Base64(value) {
    var bytes = new TextEncoder().encode(value), binary = '';
    for (var i = 0; i < bytes.length; i += 0x8000) binary += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
    return btoa(binary);
  }
  function fromBase64(value) {
    var clean = need(value).replace(/\s/g, '');
    if (!/^(?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=)?$/.test(clean)) throw new Error('La stringa non è Base64 valida.');
    var binary = atob(clean), bytes = Uint8Array.from(binary, function (c) { return c.charCodeAt(0); });
    try { return new TextDecoder('utf-8', { fatal: true }).decode(bytes); }
    catch (_) { throw new Error('Il contenuto Base64 non rappresenta testo UTF-8 valido.'); }
  }
  function csvParse(text, delimiter) {
    text = need(text, 'Incolla i dati da leggere.');
    delimiter = delimiter || ',';
    var rows = [], row = [], cell = '', quoted = false;
    for (var i = 0; i < text.length; i++) {
      var c = text[i];
      if (quoted) {
        if (c === '"' && text[i + 1] === '"') { cell += '"'; i++; }
        else if (c === '"') quoted = false;
        else cell += c;
      } else if (c === '"' && cell === '') quoted = true;
      else if (c === delimiter) { row.push(cell); cell = ''; }
      else if (c === '\n' || c === '\r') {
        if (c === '\r' && text[i + 1] === '\n') i++;
        row.push(cell); rows.push(row); row = []; cell = '';
      } else if (c === '"') throw new Error('Virgolette CSV non valide: racchiudi l’intero campo tra virgolette.');
      else cell += c;
    }
    if (quoted) throw new Error('CSV non valido: manca la virgoletta di chiusura.');
    if (cell !== '' || row.length || !/[\r\n]$/.test(text)) { row.push(cell); rows.push(row); }
    return rows.filter(function (r) { return r.some(function (v) { return v !== ''; }); });
  }
  function csvStringify(rows, delimiter) {
    delimiter = delimiter || ',';
    return rows.map(function (row) {
      return row.map(function (value) {
        var cell = value == null ? '' : String(value);
        return /["\r\n]/.test(cell) || cell.indexOf(delimiter) !== -1 ? '"' + cell.replace(/"/g, '""') + '"' : cell;
      }).join(delimiter);
    }).join('\r\n');
  }
  function jsonRecords(value) {
    var data;
    try { data = JSON.parse(need(value)); } catch (e) { throw new Error('JSON non valido: ' + e.message); }
    if (!Array.isArray(data) || data.some(function (item) { return !item || typeof item !== 'object' || Array.isArray(item); })) {
      throw new Error('Inserisci un array JSON di oggetti, per esempio [{"nome":"Ada","eta":36}].');
    }
    return data;
  }
  function flattenObject(obj, prefix, out) {
    Object.keys(obj).forEach(function (key) {
      var path = prefix ? prefix + '.' + key : key, value = obj[key];
      if (value && typeof value === 'object' && !Array.isArray(value)) flattenObject(value, path, out);
      else out[path] = Array.isArray(value) ? JSON.stringify(value) : value;
    });
    return out;
  }
  function parseColor(value) {
    value = need(value, 'Inserisci un colore esadecimale (#336699) o RGB (51, 102, 153).').trim();
    var hex = value.match(/^#?([0-9a-f]{3}|[0-9a-f]{6})$/i);
    if (hex) {
      var h = hex[1];
      if (h.length === 3) h = h.split('').map(function (c) { return c + c; }).join('');
      return [parseInt(h.slice(0, 2), 16), parseInt(h.slice(2, 4), 16), parseInt(h.slice(4, 6), 16)];
    }
    var rgb = value.match(/^rgba?\(\s*([\d.]+)\s*,\s*([\d.]+)\s*,\s*([\d.]+)(?:\s*,\s*[\d.]+\s*)?\)$/i) || value.match(/^([\d.]+)\s*,\s*([\d.]+)\s*,\s*([\d.]+)$/);
    if (!rgb) throw new Error('Colore non valido. Usa #RRGGBB o rgb(255, 0, 0).');
    var values = rgb.slice(1, 4).map(Number);
    if (values.some(function (n) { return !Number.isFinite(n) || n < 0 || n > 255; })) throw new Error('I canali RGB devono essere compresi tra 0 e 255.');
    return values.map(Math.round);
  }
  function rgbHex(rgb) { return '#' + rgb.map(function (n) { return Math.round(n).toString(16).padStart(2, '0'); }).join('').toUpperCase(); }
  function rgbHsl(rgb) {
    var r = rgb[0] / 255, g = rgb[1] / 255, b = rgb[2] / 255, max = Math.max(r, g, b), min = Math.min(r, g, b), h = 0, s = 0, l = (max + min) / 2;
    if (max !== min) {
      var d = max - min;
      s = l > .5 ? d / (2 - max - min) : d / (max + min);
      if (max === r) h = (g - b) / d + (g < b ? 6 : 0);
      else if (max === g) h = (b - r) / d + 2;
      else h = (r - g) / d + 4;
      h *= 60;
    }
    return [Math.round(h), Math.round(s * 100), Math.round(l * 100)];
  }
  function hslRgb(h, s, l) {
    h = ((h % 360) + 360) % 360 / 360; s /= 100; l /= 100;
    if (!Number.isFinite(h + s + l) || s < 0 || s > 1 || l < 0 || l > 1) throw new Error('HSL non valido: tonalità 0–360, saturazione e luminosità 0–100.');
    if (!s) return [l, l, l].map(function (v) { return Math.round(v * 255); });
    var q = l < .5 ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
    function hue(t) {
      if (t < 0) t += 1;
      if (t > 1) t -= 1;
      if (t < 1 / 6) return p + (q - p) * 6 * t;
      if (t < 1 / 2) return q;
      if (t < 2 / 3) return p + (q - p) * (2 / 3 - t) * 6;
      return p;
    }
    return [hue(h + 1 / 3), hue(h), hue(h - 1 / 3)].map(function (v) { return Math.round(v * 255); });
  }
  function relativeLuminance(rgb) {
    var channels = rgb.map(function (v) { v /= 255; return v <= .04045 ? v / 12.92 : Math.pow((v + .055) / 1.055, 2.4); });
    return .2126 * channels[0] + .7152 * channels[1] + .0722 * channels[2];
  }
  function parsePair(value, label) {
    var list = lines(value);
    if (list.length !== 2 || !list[0].trim() || !list[1].trim()) throw new Error('Inserisci ' + label + ' su due righe separate.');
    return list;
  }
  function gcd(a, b) { while (b) { var t = b; b = a % b; a = t; } return Math.abs(a); }
  function randomInt(min, max) {
    var range = max - min + 1;
    if (range < 1 || range > 0x100000000) throw new Error('Intervallo casuale non valido (massimo 2³² valori).');
    var ceiling = Math.floor(0x100000000 / range) * range, sample;
    do { sample = cryptoApi().getRandomValues(new Uint32Array(1))[0]; } while (sample >= ceiling);
    return min + sample % range;
  }
  function cryptoApi() {
    if (!window.crypto || !window.crypto.getRandomValues) throw new Error('Generatore crittografico non disponibile in questo browser.');
    return window.crypto;
  }
  function xmlDecode(value) {
    var doc = new DOMParser().parseFromString('<root>' + need(value) + '</root>', 'application/xml');
    if (doc.querySelector('parsererror')) throw new Error('Entità XML non valida.');
    return doc.documentElement.textContent;
  }
  function deepSort(value) {
    if (Array.isArray(value)) return value.map(deepSort);
    if (value && typeof value === 'object') {
      return Object.keys(value).sort().reduce(function (result, key) { result[key] = deepSort(value[key]); return result; }, {});
    }
    return value;
  }

  var arithmetic;
  arithmetic = function (source) {
    var tokens = source.match(/\s*(?:(?:\d+(?:\.\d*)?|\.\d+)(?:e[+-]?\d+)?|[()+\-*/%^])/igy) || [], index = 0, consumed = tokens.join('').replace(/\s/g, '');
    if (consumed !== source.replace(/\s/g, '')) throw new Error('Espressione non valida: usa numeri, parentesi e + − × ÷ % ^.');
    function take() { return tokens[index++] && tokens[index - 1].trim(); }
    function peek() { return tokens[index] && tokens[index].trim(); }
    function primary() {
      var t = take();
      if (t === '(') { var inside = expression(); if (take() !== ')') throw new Error('Parentesi non bilanciate.'); return inside; }
      if (t == null || !/^(?:\d+(?:\.\d*)?|\.\d+)(?:e[+-]?\d+)?$/i.test(t)) throw new Error('Numero o parentesi mancanti.');
      return Number(t);
    }
    function power() { var left = primary(); if (peek() === '^') { take(); left = Math.pow(left, factor()); } return left; }
    function factor() { if (peek() === '+') { take(); return factor(); } if (peek() === '-') { take(); return -factor(); } return power(); }
    function term() {
      var left = factor();
      while (['*', '/', '%'].indexOf(peek()) !== -1) {
        var op = take(), right = factor();
        if ((op === '/' || op === '%') && right === 0) throw new Error('Non è possibile dividere per zero.');
        left = op === '*' ? left * right : op === '/' ? left / right : left % right;
      }
      return left;
    }
    function expression() {
      var left = term();
      while (peek() === '+' || peek() === '-') { var op = take(), right = term(); left = op === '+' ? left + right : left - right; }
      return left;
    }
    var result = expression();
    if (index !== tokens.length || !Number.isFinite(result)) throw new Error('Espressione incompleta o risultato fuori intervallo.');
    return result;
  };

  var morse = {
    A: '.-', B: '-...', C: '-.-.', D: '-..', E: '.', F: '..-.', G: '--.', H: '....', I: '..', J: '.---', K: '-.-', L: '.-..', M: '--',
    N: '-.', O: '---', P: '.--.', Q: '--.-', R: '.-.', S: '...', T: '-', U: '..-', V: '...-', W: '.--', X: '-..-', Y: '-.--', Z: '--..',
    '0': '-----', '1': '.----', '2': '..---', '3': '...--', '4': '....-', '5': '.....', '6': '-....', '7': '--...', '8': '---..', '9': '----.',
    '.': '.-.-.-', ',': '--..--', '?': '..--..', '!': '-.-.--', '/': '-..-.', '-': '-....-', '(': '-.--.', ')': '-.--.-'
  };
  var nato = ['Alfa', 'Bravo', 'Charlie', 'Delta', 'Echo', 'Foxtrot', 'Golf', 'Hotel', 'India', 'Juliett', 'Kilo', 'Lima', 'Mike', 'November', 'Oscar', 'Papa', 'Quebec', 'Romeo', 'Sierra', 'Tango', 'Uniform', 'Victor', 'Whiskey', 'X-ray', 'Yankee', 'Zulu'];
  var romanTable = [['M', 1000], ['CM', 900], ['D', 500], ['CD', 400], ['C', 100], ['XC', 90], ['L', 50], ['XL', 40], ['X', 10], ['IX', 9], ['V', 5], ['IV', 4], ['I', 1]];

  // 1. Text transformations
  add('testo', 'text-uppercase', 'Maiuscolo', 'Uppercase', 'Converte tutte le lettere in maiuscolo.', 'Ciao CronoTools', function (v) { return need(v).toLocaleUpperCase('it'); });
  add('testo', 'text-lowercase', 'Minuscolo', 'Lowercase', 'Converte tutte le lettere in minuscolo.', 'CIAO CronoTools', function (v) { return need(v).toLocaleLowerCase('it'); });
  add('testo', 'text-title-case', 'Iniziali maiuscole', 'Title case', 'Mette in maiuscolo l’iniziale di ogni parola.', 'la grafica del web', function (v) { return need(v).toLocaleLowerCase('it').replace(/(^|[\s([{])([\p{L}\p{N}])/gu, function (_, before, letter) { return before + letter.toLocaleUpperCase('it'); }); });
  add('testo', 'text-reverse', 'Inverti testo', 'Reverse text', 'Inverte l’ordine dei caratteri Unicode.', 'Crono', function (v) { return Array.from(need(v)).reverse().join(''); });
  add('testo', 'text-trim-lines', 'Pulisci righe', 'Trim lines', 'Rimuove gli spazi all’inizio e alla fine di ogni riga.', '  prima  \n  seconda ', function (v) { return lines(v).map(function (line) { return line.trim(); }).join('\n'); });
  add('testo', 'text-collapse-spaces', 'Compatta spazi', 'Collapse spaces', 'Sostituisce sequenze di spazi e righe vuote con un singolo spazio.', '  parole   con\n\n spazi ', function (v) { return need(v).replace(/\s+/gu, ' ').trim(); });
  add('testo', 'text-remove-empty', 'Rimuovi righe vuote', 'Remove blank lines', 'Elimina le righe che contengono solo spazi.', 'uno\n\n  \ndue', function (v) { return lines(v).filter(function (line) { return line.trim(); }).join('\n'); });
  add('testo', 'text-sort-lines', 'Ordina righe', 'Sort lines', 'Ordina le righe in ordine alfabetico italiano.', 'pera\narancia\nbanana', function (v) { return lines(v).sort(function (a, b) { return a.localeCompare(b, 'it', { sensitivity: 'base' }); }).join('\n'); });
  add('testo', 'text-unique-lines', 'Righe uniche', 'Unique lines', 'Rimuove le righe duplicate mantenendo il primo ordine.', 'uno\ndue\nuno', function (v) { return Array.from(new Set(lines(v))).join('\n'); });
  add('testo', 'text-number-lines', 'Numera righe', 'Number lines', 'Aggiunge un numero progressivo a ogni riga.', 'prima\nseconda\nterza', function (v) { return lines(v).map(function (line, i) { return (i + 1) + '. ' + line; }).join('\n'); });

  // 2. Writing and text analysis
  add('scrittura', 'writing-char-count', 'Conta caratteri', 'Character count', 'Conta caratteri, caratteri senza spazi e byte UTF-8.', 'Crono Tools', function (v) { v = need(v); return 'Caratteri: ' + Array.from(v).length + '\nSenza spazi: ' + Array.from(v.replace(/\s/gu, '')).length + '\nByte UTF-8: ' + new TextEncoder().encode(v).length; });
  add('scrittura', 'writing-word-count', 'Conta parole', 'Word count', 'Conta le parole riconosciute nel testo.', 'Un piccolo strumento utile.', function (v) { return 'Parole: ' + words(v).length; });
  add('scrittura', 'writing-sentence-count', 'Conta frasi', 'Sentence count', 'Stima il numero di frasi in base alla punteggiatura.', 'Ciao! Come stai? Bene.', function (v) { var found = need(v).match(/[^.!?]+[.!?]+|[^.!?]+$/gu) || []; return 'Frasi: ' + found.filter(function (s) { return s.trim(); }).length; });
  add('scrittura', 'writing-reading-time', 'Tempo di lettura', 'Reading time', 'Stima la lettura a 200 parole al minuto.', 'Questo breve testo contiene otto parole circa.', function (v) { var count = words(v).length, seconds = Math.max(1, Math.ceil(count / 200 * 60)); return count + ' parole · circa ' + Math.floor(seconds / 60) + ' min ' + seconds % 60 + ' s'; });
  add('scrittura', 'writing-sentence-case', 'Stile frase', 'Sentence case', 'Rende minuscolo il testo e maiuscole le iniziali delle frasi.', 'CIAO MONDO. SECONDA FRASE!', function (v) { return need(v).toLocaleLowerCase('it').replace(/(^|[.!?]\s+)([\p{L}])/gu, function (_, before, letter) { return before + letter.toLocaleUpperCase('it'); }); });
  add('scrittura', 'writing-alternating-case', 'Maiuscole alternate', 'Alternating case', 'Alterna maiuscole e minuscole sulle lettere.', 'CronoTools', function (v) { var upper = true; return Array.from(need(v)).map(function (c) { if (!/\p{L}/u.test(c)) return c; var out = upper ? c.toLocaleUpperCase('it') : c.toLocaleLowerCase('it'); upper = !upper; return out; }).join(''); });
  add('scrittura', 'writing-remove-accents', 'Rimuovi accenti', 'Remove accents', 'Traslittera le lettere accentate nella forma di base.', 'Città, perché, più', function (v) { return need(v).normalize('NFD').replace(/\p{Diacritic}/gu, ''); });
  add('scrittura', 'writing-camel-case', 'camelCase', 'camelCase', 'Converte parole separate in camelCase.', 'nome del file', function (v) { var list = need(v).toLocaleLowerCase('it').split(/[^\p{L}\p{N}]+/u).filter(Boolean); return list.map(function (x, i) { return i ? x.charAt(0).toLocaleUpperCase('it') + x.slice(1) : x; }).join(''); });
  add('scrittura', 'writing-snake-case', 'snake_case', 'snake_case', 'Converte parole separate in snake_case.', 'Nome del file', function (v) { return need(v).toLocaleLowerCase('it').split(/[^\p{L}\p{N}]+/u).filter(Boolean).join('_'); });
  add('scrittura', 'writing-kebab-case', 'kebab-case', 'kebab-case', 'Converte parole separate in kebab-case.', 'Nome del file', function (v) { return need(v).toLocaleLowerCase('it').split(/[^\p{L}\p{N}]+/u).filter(Boolean).join('-'); });

  // 3. Web and encoding
  add('web', 'web-base64-encode', 'Testo in Base64', 'Text to Base64', 'Codifica testo UTF-8 in Base64.', 'Ciao 🌍', function (v) { return utf8Base64(need(v)); });
  add('web', 'web-base64-decode', 'Base64 in testo', 'Base64 to text', 'Decodifica Base64 come testo UTF-8.', 'SGVsbG8gV29ybGQ=', fromBase64);
  add('web', 'web-url-encode', 'Codifica URL', 'URL encode', 'Codifica una stringa per un parametro URL.', 'ciao mondo & Crono', function (v) { return encodeURIComponent(need(v)); });
  add('web', 'web-url-decode', 'Decodifica URL', 'URL decode', 'Decodifica una stringa precedentemente codificata.', 'ciao%20mondo%20%26%20Crono', function (v) { try { return decodeURIComponent(need(v).replace(/\+/g, ' ')); } catch (_) { throw new Error('Sequenza URL percent-encoded non valida.'); } });
  add('web', 'web-html-escape', 'Proteggi HTML', 'Escape HTML', 'Converte i caratteri speciali in entità HTML.', '<titolo>Tom & Ada</titolo>', function (v) { return need(v).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;').replace(/'/g, '&#39;'); });
  add('web', 'web-html-unescape', 'Decodifica entità HTML', 'Decode HTML entities', 'Converte le entità HTML nei relativi caratteri.', '&lt;b&gt;Tom &amp; Ada&lt;/b&gt;', function (v) { var area = document.createElement('textarea'); area.innerHTML = need(v); return area.value; });
  add('web', 'web-json-format', 'Formatta JSON', 'Format JSON', 'Valida e formatta JSON con indentazione leggibile.', '{"nome":"Ada","attivo":true}', function (v) { try { return JSON.stringify(JSON.parse(need(v)), null, 2); } catch (e) { throw new Error('JSON non valido: ' + e.message); } });
  add('web', 'web-json-minify', 'Compatta JSON', 'Minify JSON', 'Valida JSON e rimuove spazi di formattazione.', '{\n  "nome": "Ada",\n  "attivo": true\n}', function (v) { try { return JSON.stringify(JSON.parse(need(v))); } catch (e) { throw new Error('JSON non valido: ' + e.message); } });
  add('web', 'web-xml-escape', 'Proteggi XML', 'Escape XML', 'Codifica i caratteri riservati in XML.', '<nome>Ada & Bob</nome>', function (v) { return need(v).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;').replace(/'/g, '&apos;'); });
  add('web', 'web-xml-unescape', 'Decodifica entità XML', 'Decode XML entities', 'Decodifica entità XML e segnala sequenze non valide.', 'Ada &amp; Bob', xmlDecode);

  // 4. Developer helpers
  add('sviluppo', 'dev-json-validate', 'Verifica JSON', 'Validate JSON', 'Controlla la sintassi JSON e restituisce il tipo e la dimensione.', '{"items":[1,2],"ok":true}', function (v) { try { var data = JSON.parse(need(v)); var kind = Array.isArray(data) ? 'array (' + data.length + ' elementi)' : data === null ? 'null' : typeof data; return 'JSON valido · tipo: ' + kind; } catch (e) { throw new Error('JSON non valido: ' + e.message); } });
  add('sviluppo', 'dev-json-csv', 'JSON in CSV', 'JSON to CSV', 'Esporta array JSON di oggetti come CSV con intestazioni.', '[{"nome":"Ada","eta":36},{"nome":"Lin","eta":28}]', function (v) { var rows = jsonRecords(v).map(function (obj) { return flattenObject(obj, '', {}); }), headers = Array.from(new Set(rows.reduce(function (all, row) { return all.concat(Object.keys(row)); }, []))); return csvStringify([headers].concat(rows.map(function (row) { return headers.map(function (h) { return row[h] == null ? '' : row[h]; }); }))); });
  add('sviluppo', 'dev-csv-json', 'CSV in JSON', 'CSV to JSON', 'Converte un CSV con intestazione in un array di oggetti JSON.', 'nome,eta\nAda,36\nLin,28', function (v) { var rows = csvParse(v); if (rows.length < 2) throw new Error('Servono una riga di intestazioni e almeno una riga di dati.'); var headers = rows[0].map(function (x) { return x.trim(); }); if (headers.some(function (h) { return !h; }) || new Set(headers).size !== headers.length) throw new Error('Le intestazioni CSV devono essere univoche e non vuote.'); return JSON.stringify(rows.slice(1).map(function (row) { var obj = {}; headers.forEach(function (h, i) { obj[h] = row[i] == null ? '' : row[i]; }); return obj; }), null, 2); });
  add('sviluppo', 'dev-csv-transpose', 'Trasponi CSV', 'Transpose CSV', 'Scambia righe e colonne in un CSV.', 'a,b,c\n1,2,3\n4,5,6', function (v) { var rows = csvParse(v), width = Math.max.apply(null, rows.map(function (r) { return r.length; })); return csvStringify(Array.from({ length: width }, function (_, i) { return rows.map(function (r) { return r[i] || ''; }); })); });
  add('sviluppo', 'dev-css-minify', 'Compatta CSS', 'Minify CSS', 'Compatta spazi e commenti CSS semplici.', 'h1 {\n  color: red;\n  margin: 0;\n}', function (v) { return need(v).replace(/\/\*[\s\S]*?\*\//g, '').replace(/\s+/g, ' ').replace(/\s*([{}:;,])\s*/g, '$1').replace(/;}/g, '}').trim(); });
  add('sviluppo', 'dev-css-format', 'Formatta CSS', 'Format CSS', 'Dispone selettori e proprietà CSS su righe separate.', 'h1{color:red;margin:0}', function (v) { return need(v).replace(/\s*([{};])\s*/g, '$1\n').split('\n').map(function (line) { line = line.trim(); return line && line !== '}' && line.indexOf('{') === -1 ? '  ' + line : line; }).filter(Boolean).join('\n'); });
  add('sviluppo', 'dev-regex-test', 'Prova espressione regolare', 'Test regular expression', 'Mostra corrispondenze. Prima riga: /pattern/flags; le successive: testo.', '/[A-Z]+/g\nHello WORLD', function (v) { var list = lines(v), spec = list.shift().match(/^\/([\s\S]*)\/([dgimsuvy]*)$/); if (!spec) throw new Error('Prima riga: /espressione/flags, ad esempio /\\d+/g.'); var re; try { re = new RegExp(spec[1], spec[2].includes('g') ? spec[2] : spec[2] + 'g'); } catch (e) { throw new Error('Espressione regolare non valida: ' + e.message); } var text = list.join('\n'), matches = Array.from(text.matchAll(re)); return matches.length ? matches.map(function (m, i) { return (i + 1) + '. posizione ' + m.index + ': ' + JSON.stringify(m[0]); }).join('\n') : 'Nessuna corrispondenza.'; });
  add('sviluppo', 'dev-json-path', 'Leggi valore JSON', 'Read JSON path', 'Estrae un valore usando un percorso semplice come $.utente.nome. Prima riga percorso, poi JSON.', '$.utente.nome\n{"utente":{"nome":"Ada"}}', function (v) { var i = v.indexOf('\n'); if (i < 0) throw new Error('Inserisci il percorso JSON nella prima riga e il JSON dalla seconda.'); var path = v.slice(0, i).trim().replace(/^\$\.?/, ''), data; try { data = JSON.parse(v.slice(i + 1)); } catch (e) { throw new Error('JSON non valido: ' + e.message); } var parts = path ? path.split(/[.[\]]+/).filter(Boolean) : []; for (var p = 0; p < parts.length; p++) { if (data == null || !Object.prototype.hasOwnProperty.call(Object(data), parts[p])) throw new Error('Percorso non trovato: ' + parts.slice(0, p + 1).join('.')); data = data[parts[p]]; } return typeof data === 'string' ? data : JSON.stringify(data, null, 2); });
  add('sviluppo', 'dev-json-dedupe', 'Rimuovi duplicati JSON', 'Remove JSON duplicates', 'Rimuove elementi JSON duplicati mantenendo il primo ordine.', '[{"id":1},{"id":1},{"id":2}]', function (v) { var data; try { data = JSON.parse(need(v)); } catch (e) { throw new Error('JSON non valido: ' + e.message); } if (!Array.isArray(data)) throw new Error('Inserisci un array JSON.'); var seen = new Set(); return JSON.stringify(data.filter(function (item) { var key = JSON.stringify(item); if (seen.has(key)) return false; seen.add(key); return true; }), null, 2); });
  add('sviluppo', 'dev-json-sort-keys', 'Ordina chiavi JSON', 'Sort JSON keys', 'Ordina alfabeticamente le chiavi degli oggetti JSON, anche annidati.', '{"z":1,"profilo":{"b":2,"a":1},"a":3}', function (v) { try { return JSON.stringify(deepSort(JSON.parse(need(v))), null, 2); } catch (e) { throw new Error('JSON non valido: ' + e.message); } });

  // 5. Numbers and math
  add('numeri', 'math-calculator', 'Calcolatrice', 'Calculator', 'Calcola espressioni con parentesi, +, −, ×, ÷, %, ^ e segni unari.', '2 + (3 * 4) ^ 2', function (v) { return String(arithmetic(need(v))); });
  add('numeri', 'math-percent', 'Calcola percentuale', 'Calculate percentage', 'Inserisci quantità e percentuale su due righe.', '80\n15', function (v) { var p = parsePair(v, 'la quantità e la percentuale'), amount = Number(p[0]), percent = Number(p[1]), result = amount * percent / 100; if (!Number.isFinite(amount) || !Number.isFinite(percent) || !Number.isFinite(result)) throw new Error('Quantità o percentuale non valida o fuori intervallo.'); return percent + '% di ' + amount + ' = ' + result; });
  add('numeri', 'math-percent-change', 'Variazione percentuale', 'Percentage change', 'Confronta valore iniziale e finale, uno per riga.', '80\n100', function (v) { var p = parsePair(v, 'valore iniziale e valore finale'), a = Number(p[0]), b = Number(p[1]), change; if (!Number.isFinite(a) || !Number.isFinite(b) || a === 0) throw new Error('Inserisci due numeri finiti; il valore iniziale non può essere zero.'); change = (b / Math.abs(a) - a / Math.abs(a)) * 100; if (!Number.isFinite(change)) throw new Error('La variazione è fuori intervallo.'); return change.toFixed(2) + '%'; });
  add('numeri', 'math-average', 'Media aritmetica', 'Arithmetic mean', 'Calcola la media dei numeri inseriti.', '4, 8, 12', function (v) { var n = numbers(v), result = n.reduce(function (a, b) { return a + b / n.length; }, 0); if (!Number.isFinite(result)) throw new Error('La media non è rappresentabile come numero finito.'); return 'Media: ' + result; });
  add('numeri', 'math-median', 'Mediana', 'Median', 'Calcola il valore centrale dei numeri inseriti.', '9, 2, 7, 4, 5', function (v) { var n = numbers(v).sort(function (a, b) { return a - b; }), mid = Math.floor(n.length / 2); return 'Mediana: ' + (n.length % 2 ? n[mid] : n[mid - 1] / 2 + n[mid] / 2); });
  add('numeri', 'math-standard-deviation', 'Deviazione standard', 'Standard deviation', 'Calcola la deviazione standard della popolazione.', '2, 4, 4, 4, 5, 5, 7, 9', function (v) { var n = numbers(v), avg = n.reduce(function (a, b) { return a + b / n.length; }, 0), deviation = Math.sqrt(n.reduce(function (sum, x) { return sum + Math.pow(x - avg, 2); }, 0) / n.length); if (!Number.isFinite(deviation)) throw new Error('La deviazione standard non è rappresentabile come numero finito.'); return 'Deviazione standard (popolazione): ' + deviation; });
  add('numeri', 'math-min-max', 'Minimo e massimo', 'Minimum and maximum', 'Trova minimo, massimo e intervallo dei valori.', '12, -3, 5, 20', function (v) { var n = numbers(v), min = Math.min.apply(null, n), max = Math.max.apply(null, n), range = max - min; if (!Number.isFinite(range)) throw new Error('Intervallo troppo grande per essere rappresentato.'); return 'Minimo: ' + min + '\nMassimo: ' + max + '\nIntervallo: ' + range; });
  add('numeri', 'math-prime', 'Verifica numero primo', 'Prime number check', 'Verifica se un intero è primo.', '97', function (v) { var n = Number(need(v)); if (!Number.isSafeInteger(n) || n < 0 || n > 1000000000000) throw new Error('Inserisci un intero compreso tra 0 e 1.000.000.000.000.'); if (n < 2) return n + ' non è un numero primo.'; for (var i = 2; i <= Math.sqrt(n); i++) if (n % i === 0) return n + ' non è un numero primo (divisibile per ' + i + ').'; return n + ' è un numero primo.'; });
  add('numeri', 'math-gcd-lcm', 'MCD e mcm', 'GCD and LCM', 'Calcola massimo comune divisore e minimo comune multiplo di due interi.', '24\n36', function (v) { var p = parsePair(v, 'due interi'), a = Number(p[0]), b = Number(p[1]); if (!Number.isSafeInteger(a) || !Number.isSafeInteger(b)) throw new Error('Inserisci due interi sicuri.'); var g = gcd(a, b), lcm = g ? Math.abs(a / g * b) : 0; if (!Number.isSafeInteger(lcm)) throw new Error('Il minimo comune multiplo supera l’intervallo degli interi sicuri.'); return 'MCD: ' + g + '\nmcm: ' + lcm; });
  add('numeri', 'math-decimal-bases', 'Converti base numerica', 'Convert number base', 'Converte un intero decimale in binario, ottale ed esadecimale.', '255', function (v) { var n = Number(need(v)); if (!Number.isSafeInteger(n)) throw new Error('Inserisci un intero sicuro.'); return 'Binario: ' + n.toString(2) + '\nOttale: ' + n.toString(8) + '\nEsadecimale: ' + n.toString(16).toUpperCase(); });

  // 6. Dates and time
  add('date', 'date-timestamp-date', 'Timestamp in data', 'Timestamp to date', 'Converte timestamp Unix in secondi o millisecondi in data ISO.', '1704067200', function (v) { var n = Number(need(v)), ms = Math.abs(n) < 1e12 ? n * 1000 : n; if (!Number.isFinite(ms) || Math.abs(ms) > 8640000000000000) throw new Error('Timestamp fuori intervallo.'); return new Date(ms).toISOString() + '\nUnix (s): ' + Math.floor(ms / 1000); });
  add('date', 'date-date-timestamp', 'Data in timestamp', 'Date to timestamp', 'Converte una data in timestamp Unix, secondi e millisecondi.', '2024-01-01T00:00:00Z', function (v) { var ms = parseDate(v).getTime(); return 'Secondi: ' + Math.floor(ms / 1000) + '\nMillisecondi: ' + ms; });
  add('date', 'date-difference', 'Differenza tra date', 'Date difference', 'Inserisci due date ISO su righe separate.', '2024-01-01\n2024-01-31', function (v) { var p = parsePair(v, 'due date'), a = parseCalendarDate(p[0]), b = parseCalendarDate(p[1]), days = Math.round(Math.abs(b - a) / 86400000); return 'Differenza: ' + days + ' giorni\nDirezione: ' + (b >= a ? 'la seconda data è successiva' : 'la seconda data è precedente'); });
  add('date', 'date-add-days', 'Aggiungi giorni', 'Add days', 'Inserisci una data e il numero di giorni da aggiungere.', '2024-01-31\n1', function (v) { var p = parsePair(v, 'una data e il numero di giorni'), d = parseCalendarDate(p[0]), amount = Number(p[1]); if (!Number.isSafeInteger(amount) || Math.abs(amount) > 1000000) throw new Error('Inserisci un numero di giorni intero compreso tra -1.000.000 e 1.000.000.'); d.setDate(d.getDate() + amount); if (!Number.isFinite(d.getTime())) throw new Error('La data risultante è fuori intervallo.'); return calendarDateString(d); });
  add('date', 'date-add-months', 'Aggiungi mesi', 'Add months', 'Aggiunge mesi mantenendo il giorno valido nel mese di arrivo.', '2024-01-31\n1', function (v) { var p = parsePair(v, 'una data e il numero di mesi'), d = parseCalendarDate(p[0]), amount = Number(p[1]), day = d.getDate(); if (!Number.isSafeInteger(amount) || Math.abs(amount) > 120000) throw new Error('Inserisci un numero di mesi intero compreso tra -120.000 e 120.000.'); d.setDate(1); d.setMonth(d.getMonth() + amount); if (!Number.isFinite(d.getTime())) throw new Error('La data risultante è fuori intervallo.'); d.setDate(Math.min(day, new Date(d.getFullYear(), d.getMonth() + 1, 0).getDate())); return calendarDateString(d); });
  add('date', 'date-age', 'Calcola età', 'Calculate age', 'Calcola l’età in anni e mesi a partire dalla data di nascita.', '2000-01-01', function (v) { var birth = parseCalendarDate(v), now = new Date(); if (birth > now) throw new Error('La data di nascita non può essere nel futuro.'); var years = now.getFullYear() - birth.getFullYear(), months = now.getMonth() - birth.getMonth(); if (now.getDate() < birth.getDate()) months--; if (months < 0) { years--; months += 12; } return years + ' anni e ' + months + ' mesi'; });
  add('date', 'date-business-days', 'Giorni lavorativi', 'Business days', 'Conta i giorni dal giorno successivo alla prima data fino alla seconda, esclusi sabato e domenica.', '2024-01-01\n2024-01-08', function (v) { var p = parsePair(v, 'data iniziale e finale'), start = parseCalendarDate(p[0]), end = parseCalendarDate(p[1]); if (end < start) throw new Error('La data finale deve essere uguale o successiva alla data iniziale.'); var total = Math.round((Date.UTC(end.getFullYear(), end.getMonth(), end.getDate()) - Date.UTC(start.getFullYear(), start.getMonth(), start.getDate())) / 86400000), count = Math.floor(total / 7) * 5, remainder = total % 7; for (var i = 1; i <= remainder; i++) { var day = (start.getDay() + i) % 7; if (day !== 0 && day !== 6) count++; } return 'Giorni lavorativi (lun–ven): ' + count; });
  add('date', 'date-iso-week', 'Numero settimana ISO', 'ISO week number', 'Trova settimana ISO e anno della settimana per una data.', '2024-01-01', function (v) { var d = parseCalendarDate(v), utc = new Date(Date.UTC(d.getFullYear(), d.getMonth(), d.getDate())); utc.setUTCDate(utc.getUTCDate() + 4 - (utc.getUTCDay() || 7)); var yearStart = new Date(Date.UTC(utc.getUTCFullYear(), 0, 1)), week = Math.ceil((((utc - yearStart) / 86400000) + 1) / 7); return 'Settimana ISO: ' + String(week).padStart(2, '0') + '\nAnno ISO: ' + utc.getUTCFullYear(); });
  add('date', 'date-countdown', 'Conto alla rovescia', 'Countdown', 'Calcola il tempo rimanente fino alla data indicata.', '2030-01-01T00:00:00Z', function (v) { var diff = parseDate(v).getTime() - Date.now(); if (diff <= 0) return 'La data è trascorsa.'; var days = Math.floor(diff / 86400000), hours = Math.floor(diff / 3600000) % 24, minutes = Math.floor(diff / 60000) % 60; return days + ' giorni, ' + hours + ' ore, ' + minutes + ' minuti'; });
  add('date', 'date-duration', 'Formatta durata', 'Format duration', 'Converte una durata in secondi nel formato giorni, ore, minuti e secondi.', '93784', function (v) { var sec = Number(need(v)); if (!Number.isSafeInteger(sec) || sec < 0) throw new Error('Inserisci un numero intero di secondi non negativo.'); var days = Math.floor(sec / 86400), hours = Math.floor(sec / 3600) % 24, mins = Math.floor(sec / 60) % 60, seconds = sec % 60; return days + 'g ' + String(hours).padStart(2, '0') + ':' + String(mins).padStart(2, '0') + ':' + String(seconds).padStart(2, '0'); });

  // 7. Color conversions and calculations
  add('colori', 'color-hex-rgb', 'HEX in RGB', 'HEX to RGB', 'Converte un colore esadecimale in canali RGB.', '#336699', function (v) { var rgb = parseColor(v); return 'RGB: ' + rgb.join(', ') + '\nCSS: rgb(' + rgb.join(', ') + ')'; });
  add('colori', 'color-rgb-hex', 'RGB in HEX', 'RGB to HEX', 'Converte tre canali RGB nel formato esadecimale.', '51, 102, 153', function (v) { var rgb = parseColor(v); return rgbHex(rgb); });
  add('colori', 'color-rgb-hsl', 'RGB in HSL', 'RGB to HSL', 'Converte RGB in tonalità, saturazione e luminosità.', '#336699', function (v) { var hsl = rgbHsl(parseColor(v)); return 'HSL: ' + hsl[0] + '°, ' + hsl[1] + '%, ' + hsl[2] + '%\nhsl(' + hsl.join(', ') + ')'; });
  add('colori', 'color-hsl-rgb', 'HSL in RGB', 'HSL to RGB', 'Inserisci tonalità, saturazione e luminosità, separati da virgole.', '210, 50, 40', function (v) { var a = numbers(v); if (a.length !== 3) throw new Error('Inserisci esattamente tre valori: tonalità, saturazione, luminosità.'); var rgb = hslRgb(a[0], a[1], a[2]); return 'RGB: ' + rgb.join(', ') + '\nHEX: ' + rgbHex(rgb); });
  add('colori', 'color-complement', 'Colore complementare', 'Complementary color', 'Trova il colore opposto nella ruota cromatica.', '#336699', function (v) { var hsl = rgbHsl(parseColor(v)); hsl[0] = (hsl[0] + 180) % 360; return rgbHex(hslRgb(hsl[0], hsl[1], hsl[2])); });
  add('colori', 'color-invert', 'Inverti colore', 'Invert color', 'Inverte ogni canale RGB.', '#336699', function (v) { return rgbHex(parseColor(v).map(function (n) { return 255 - n; })); });
  add('colori', 'color-blend', 'Miscela colori', 'Blend colors', 'Miscela in parti uguali due colori esadecimali, uno per riga.', '#ff0000\n#0000ff', function (v) { var p = parsePair(v, 'due colori'), a = parseColor(p[0]), b = parseColor(p[1]); return rgbHex(a.map(function (n, i) { return (n + b[i]) / 2; })); });
  add('colori', 'color-contrast', 'Rapporto di contrasto', 'Contrast ratio', 'Calcola il rapporto di contrasto WCAG fra due colori, uno per riga.', '#000000\n#ffffff', function (v) { var p = parsePair(v, 'due colori'), a = relativeLuminance(parseColor(p[0])), b = relativeLuminance(parseColor(p[1])), ratio = (Math.max(a, b) + .05) / (Math.min(a, b) + .05); return 'Contrasto: ' + ratio.toFixed(2) + ':1\nWCAG AA testo normale: ' + (ratio >= 4.5 ? 'superato' : 'non superato') + '\nWCAG AA testo grande: ' + (ratio >= 3 ? 'superato' : 'non superato'); });
  add('colori', 'color-palette', 'Palette cromatica', 'Color palette', 'Genera cinque tonalità correlate al colore di partenza.', '#336699', function (v) { var hsl = rgbHsl(parseColor(v)); return [-40, -20, 0, 20, 40].map(function (delta) { return rgbHex(hslRgb(hsl[0], hsl[1], Math.max(0, Math.min(100, hsl[2] + delta)))); }).join('\n'); });
  add('colori', 'color-lighten-darken', 'Schiarisci o scurisci', 'Lighten or darken', 'Inserisci un colore e una variazione di luminosità da -100 a 100.', '#336699\n20', function (v) { var p = parsePair(v, 'colore e variazione'), rgb = parseColor(p[0]), amount = Number(p[1]); if (!Number.isFinite(amount) || amount < -100 || amount > 100) throw new Error('La variazione deve essere compresa tra -100 e 100.'); var hsl = rgbHsl(rgb); return rgbHex(hslRgb(hsl[0], hsl[1], Math.max(0, Math.min(100, hsl[2] + amount)))); });

  // 8. Codes and text representations
  add('codici', 'code-morse-encode', 'Testo in Morse', 'Text to Morse', 'Codifica lettere e numeri in codice Morse.', 'SOS 123', function (v) { return need(v).toUpperCase().split(/\s+/).map(function (word) { return Array.from(word).map(function (c) { if (!morse[c]) throw new Error('Carattere Morse non supportato: ' + c); return morse[c]; }).join(' '); }).join(' / '); });
  add('codici', 'code-morse-decode', 'Morse in testo', 'Morse to text', 'Decodifica Morse: separa lettere con spazi e parole con /.', '... --- ... / .- -.. .-', function (v) { var reverse = Object.keys(morse).reduce(function (o, k) { o[morse[k]] = k; return o; }, {}); return need(v).trim().split(/\s*\/\s*/).map(function (word) { return word.trim().split(/\s+/).filter(Boolean).map(function (c) { if (!reverse[c]) throw new Error('Codice Morse non riconosciuto: ' + c); return reverse[c]; }).join(''); }).join(' '); });
  add('codici', 'code-rot13', 'Cifrario ROT13', 'ROT13 cipher', 'Applica ROT13 alle lettere latine.', 'CronoTools', function (v) { return need(v).replace(/[a-z]/gi, function (c) { return String.fromCharCode(c.charCodeAt(0) + (c.toLowerCase() <= 'm' ? 13 : -13)); }); });
  add('codici', 'code-caesar', 'Cifrario di Cesare', 'Caesar cipher', 'Prima riga: spostamento da 0 a 25; poi il testo da cifrare.', '3\nAttacco alle 9', function (v) { var p = lines(v), shift = Number(p.shift()); if (!Number.isInteger(shift)) throw new Error('La prima riga deve contenere lo spostamento numerico.'); shift = ((shift % 26) + 26) % 26; return p.join('\n').replace(/[a-z]/gi, function (c) { var base = c <= 'Z' ? 65 : 97; return String.fromCharCode((c.charCodeAt(0) - base + shift) % 26 + base); }); });
  add('codici', 'code-text-binary', 'Testo in binario', 'Text to binary', 'Rappresenta i byte UTF-8 come gruppi binari di otto bit.', 'Hi', function (v) { return Array.from(new TextEncoder().encode(need(v))).map(function (b) { return b.toString(2).padStart(8, '0'); }).join(' '); });
  add('codici', 'code-binary-text', 'Binario in testo', 'Binary to text', 'Decodifica byte UTF-8 scritti come gruppi binari da otto bit.', '01001000 01101001', function (v) { var clean = need(v).replace(/\s/g, ''); if (!/^[01]+$/.test(clean) || clean.length % 8) throw new Error('Inserisci gruppi di otto bit, ad esempio 01001000 01101001.'); var bytes = new Uint8Array(clean.match(/.{8}/g).map(function (b) { return parseInt(b, 2); })); try { return new TextDecoder('utf-8', { fatal: true }).decode(bytes); } catch (_) { throw new Error('I byte non rappresentano testo UTF-8 valido.'); } });
  add('codici', 'code-text-hex', 'Testo in esadecimale', 'Text to hexadecimal', 'Codifica il testo in byte UTF-8 esadecimali.', 'Ciao', function (v) { return Array.from(new TextEncoder().encode(need(v))).map(function (b) { return b.toString(16).padStart(2, '0'); }).join(' '); });
  add('codici', 'code-hex-text', 'Esadecimale in testo', 'Hexadecimal to text', 'Decodifica byte esadecimali come testo UTF-8.', '43 69 61 6f', function (v) { var hex = need(v).replace(/0x/gi, '').replace(/[\s,:-]/g, ''); if (!/^(?:[0-9a-f]{2})+$/i.test(hex)) throw new Error('Inserisci byte esadecimali in coppie, ad esempio 43 69 61 6f.'); var bytes = new Uint8Array(hex.match(/.{2}/g).map(function (b) { return parseInt(b, 16); })); try { return new TextDecoder('utf-8', { fatal: true }).decode(bytes); } catch (_) { throw new Error('I byte non rappresentano testo UTF-8 valido.'); } });
  add('codici', 'code-unicode', 'Codici Unicode', 'Unicode code points', 'Mostra il codice Unicode di ogni carattere.', 'Ciao 🌍', function (v) { return Array.from(need(v)).map(function (c) { return c + '  U+' + c.codePointAt(0).toString(16).toUpperCase().padStart(4, '0'); }).join('\n'); });
  add('codici', 'code-url-domain', 'Estrai dominio URL', 'Extract URL domain', 'Estrae protocollo, dominio e percorso da un indirizzo web.', 'https://www.example.com/percorso?q=1', function (v) { var raw = need(v).trim(), url; try { url = new URL(/^[a-z][a-z\d+.-]*:/i.test(raw) ? raw : 'https://' + raw); } catch (_) { throw new Error('Indirizzo URL non valido.'); } if (!/^https?:$/.test(url.protocol)) throw new Error('Sono supportati solo indirizzi HTTP e HTTPS.'); return 'Protocollo: ' + url.protocol.slice(0, -1) + '\nDominio: ' + url.hostname + '\nPorta: ' + (url.port || 'predefinita') + '\nPercorso: ' + url.pathname; });

  // 9. Security and randomness
  function hashTool(algorithm) {
    return async function (v) {
      var api = cryptoApi();
      if (!api.subtle) throw new Error('Hash non disponibile in questo contesto: apri il sito via HTTPS o localhost.');
      var digest = await api.subtle.digest(algorithm, new TextEncoder().encode(need(v))), bytes = new Uint8Array(digest);
      return Array.from(bytes).map(function (b) { return b.toString(16).padStart(2, '0'); }).join('');
    };
  }
  add('sicurezza', 'security-sha1', 'Hash SHA-1', 'SHA-1 hash', 'Calcola SHA-1 per compatibilità; non usare per proteggere password o firme.', 'CronoTools', hashTool('SHA-1'));
  add('sicurezza', 'security-sha256', 'Hash SHA-256', 'SHA-256 hash', 'Calcola l’impronta SHA-256 del testo inserito.', 'CronoTools', hashTool('SHA-256'));
  add('sicurezza', 'security-sha384', 'Hash SHA-384', 'SHA-384 hash', 'Calcola l’impronta SHA-384 del testo inserito.', 'CronoTools', hashTool('SHA-384'));
  add('sicurezza', 'security-sha512', 'Hash SHA-512', 'SHA-512 hash', 'Calcola l’impronta SHA-512 del testo inserito.', 'CronoTools', hashTool('SHA-512'));
  add('sicurezza', 'security-password', 'Genera password', 'Generate password', 'Genera password casuali con sorgente crittograficamente sicura. Inserisci la lunghezza (8–128).', '20', function (v) { var length = Number(need(v)); if (!Number.isInteger(length) || length < 8 || length > 128) throw new Error('La lunghezza deve essere un intero tra 8 e 128.'); cryptoApi(); var chars = 'ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789!@#$%&*+-=?', out = ''; for (var i = 0; i < length; i++) out += chars[randomInt(0, chars.length - 1)]; return out; });
  add('sicurezza', 'security-random-integer', 'Intero casuale sicuro', 'Secure random integer', 'Inserisci minimo e massimo inclusi, uno per riga.', '1\n100', function (v) { var p = parsePair(v, 'minimo e massimo'), min = Number(p[0]), max = Number(p[1]); if (!Number.isSafeInteger(min) || !Number.isSafeInteger(max) || max < min) throw new Error('Inserisci due interi sicuri e assicurati che il massimo non sia inferiore al minimo.'); return String(randomInt(min, max)); });
  add('sicurezza', 'security-random-bytes', 'Byte casuali', 'Random bytes', 'Genera byte casuali crittograficamente sicuri in esadecimale.', '16', function (v) { var count = Number(need(v)); if (!Number.isInteger(count) || count < 1 || count > 4096) throw new Error('Inserisci un numero di byte tra 1 e 4096.'); var bytes = cryptoApi().getRandomValues(new Uint8Array(count)); return Array.from(bytes).map(function (b) { return b.toString(16).padStart(2, '0'); }).join(' '); });
  add('sicurezza', 'security-password-strength', 'Stima robustezza password', 'Password strength estimate', 'Stima entropia e varietà caratteri localmente; non invia la password.', 'Vento!Blu2026', function (v) { var p = need(v), pool = 0; if (/[a-z]/.test(p)) pool += 26; if (/[A-Z]/.test(p)) pool += 26; if (/\d/.test(p)) pool += 10; if (/[^A-Za-z0-9]/.test(p)) pool += 33; var entropy = p.length * Math.log2(Math.max(pool, 1)), label = entropy < 28 ? 'molto debole' : entropy < 36 ? 'debole' : entropy < 60 ? 'discreta' : entropy < 80 ? 'forte' : 'molto forte'; return 'Stima: ' + label + '\nLunghezza: ' + p.length + '\nEntropia teorica: ' + entropy.toFixed(1) + ' bit\nNota: è una stima indicativa, non un test di sicurezza.'; });
  add('sicurezza', 'security-totp', 'Codice TOTP', 'TOTP code', 'Genera un codice TOTP corrente da un segreto Base32 (RFC 6238).', 'JBSWY3DPEHPK3PXP', async function (v) { var api = cryptoApi(); if (!api.subtle) throw new Error('TOTP non disponibile in questo contesto: apri il sito via HTTPS o localhost.'); var alphabet = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ234567', secret = need(v).toUpperCase().replace(/[\s=-]/g, ''), bits = ''; for (var i = 0; i < secret.length; i++) { var n = alphabet.indexOf(secret[i]); if (n < 0) throw new Error('Il segreto deve essere Base32 (A–Z e 2–7).'); bits += n.toString(2).padStart(5, '0'); } var bytes = new Uint8Array(Math.floor(bits.length / 8)); for (var j = 0; j < bytes.length; j++) bytes[j] = parseInt(bits.slice(j * 8, j * 8 + 8), 2); if (!bytes.length) throw new Error('Segreto Base32 troppo corto.'); var counter = Math.floor(Date.now() / 30000), msg = new Uint8Array(8); for (var k = 7; k >= 0; k--) { msg[k] = counter & 255; counter = Math.floor(counter / 256); } var key = await api.subtle.importKey('raw', bytes, { name: 'HMAC', hash: 'SHA-1' }, false, ['sign']), mac = new Uint8Array(await api.subtle.sign('HMAC', key, msg)), offset = mac[mac.length - 1] & 15, code = ((mac[offset] & 127) << 24 | mac[offset + 1] << 16 | mac[offset + 2] << 8 | mac[offset + 3]) % 1000000; return String(code).padStart(6, '0') + '\nValido per circa ' + (30 - Math.floor(Date.now() / 1000) % 30) + ' secondi.'; });
  add('sicurezza', 'security-uuid', 'Genera UUID', 'Generate UUID', 'Genera UUID versione 4 usando il generatore crittografico del browser.', '3', function (v) { var api = cryptoApi(), count = Number(need(v)); if (!Number.isInteger(count) || count < 1 || count > 100) throw new Error('Inserisci un numero di UUID tra 1 e 100.'); return Array.from({ length: count }, function () { if (api.randomUUID) return api.randomUUID(); var b = api.getRandomValues(new Uint8Array(16)); b[6] = b[6] & 15 | 64; b[8] = b[8] & 63 | 128; var h = Array.from(b).map(function (x) { return x.toString(16).padStart(2, '0'); }).join(''); return h.slice(0, 8) + '-' + h.slice(8, 12) + '-' + h.slice(12, 16) + '-' + h.slice(16, 20) + '-' + h.slice(20); }).join('\n'); });

  // 10. Structured data
  add('dati', 'data-csv-tsv', 'CSV in TSV', 'CSV to TSV', 'Converte CSV in TSV rispettando campi tra virgolette.', 'nome,descrizione\nAda,"Roma, Italia"', function (v) { return csvStringify(csvParse(v), '\t'); });
  add('dati', 'data-tsv-csv', 'TSV in CSV', 'TSV to CSV', 'Converte valori separati da tabulazione in CSV.', 'nome\tcittà\nAda\tRoma', function (v) { return csvStringify(csvParse(v, '\t')); });
  add('dati', 'data-csv-summary', 'Riepilogo CSV', 'CSV summary', 'Conta righe, colonne, celle vuote e valori distinti per colonna.', 'nome,eta\nAda,36\nLin,28\nAda,36', function (v) { var rows = csvParse(v); if (!rows.length) throw new Error('CSV vuoto.'); var width = Math.max.apply(null, rows.map(function (r) { return r.length; })); return 'Righe dati: ' + Math.max(0, rows.length - 1) + '\nColonne: ' + width + '\n' + Array.from({ length: width }, function (_, col) { var title = rows[0][col] || 'Colonna ' + (col + 1), values = rows.slice(1).map(function (r) { return r[col] || ''; }); return title + ': ' + values.filter(Boolean).length + ' celle piene, ' + new Set(values.filter(Boolean)).size + ' valori distinti'; }).join('\n'); });
  add('dati', 'data-json-flatten', 'Appiattisci JSON', 'Flatten JSON', 'Appiattisce oggetti annidati in coppie chiave-percorso e valore.', '{"utente":{"nome":"Ada","id":7},"attivo":true}', function (v) { var data; try { data = JSON.parse(need(v)); } catch (e) { throw new Error('JSON non valido: ' + e.message); } if (!data || typeof data !== 'object' || Array.isArray(data)) throw new Error('Inserisci un oggetto JSON.'); return JSON.stringify(flattenObject(data, '', {}), null, 2); });
  add('dati', 'data-array-unique', 'Valori unici JSON', 'Unique JSON values', 'Rimuove valori ripetuti da un array JSON preservando l’ordine.', '["rosso","blu","rosso","verde"]', function (v) { var data; try { data = JSON.parse(need(v)); } catch (e) { throw new Error('JSON non valido: ' + e.message); } if (!Array.isArray(data)) throw new Error('Inserisci un array JSON.'); var seen = new Set(); return JSON.stringify(data.filter(function (x) { var key = JSON.stringify(x); if (seen.has(key)) return false; seen.add(key); return true; }, null), null, 2); });
  add('dati', 'data-array-sort', 'Ordina array JSON', 'Sort JSON array', 'Ordina valori stringa o numerici in un array JSON.', '[8,2,15,4]', function (v) { var data; try { data = JSON.parse(need(v)); } catch (e) { throw new Error('JSON non valido: ' + e.message); } if (!Array.isArray(data) || data.some(function (x) { return !['number', 'string'].includes(typeof x); })) throw new Error('Inserisci un array JSON di numeri oppure di stringhe.'); if (data.every(function (x) { return typeof x === 'number'; })) data.sort(function (a, b) { return a - b; }); else data.sort(function (a, b) { return a.localeCompare(b, 'it', { sensitivity: 'base' }); }); return JSON.stringify(data, null, 2); });
  add('dati', 'data-array-chunk', 'Dividi array JSON', 'Chunk JSON array', 'Prima riga: dimensione dei gruppi; poi inserisci un array JSON.', '2\n[1,2,3,4,5]', function (v) { var i = v.indexOf('\n'); if (i < 0) throw new Error('Inserisci la dimensione del gruppo nella prima riga e l’array JSON dopo.'); var size = Number(v.slice(0, i).trim()), data; try { data = JSON.parse(v.slice(i + 1)); } catch (e) { throw new Error('JSON non valido: ' + e.message); } if (!Number.isInteger(size) || size < 1 || size > 10000) throw new Error('La dimensione deve essere un intero positivo.'); if (!Array.isArray(data)) throw new Error('Il valore JSON deve essere un array.'); var chunks = []; for (var n = 0; n < data.length; n += size) chunks.push(data.slice(n, n + size)); return JSON.stringify(chunks, null, 2); });
  add('dati', 'data-key-value-json', 'Chiavi-valori in JSON', 'Key-value to JSON', 'Converte una coppia chiave=valore per riga in un oggetto JSON.', 'nome=Ada\ncittà=Roma', function (v) { var obj = {}; lines(v).forEach(function (line, i) { if (!line.trim()) return; var at = line.indexOf('='); if (at < 1) throw new Error('Riga ' + (i + 1) + ': usa il formato chiave=valore.'); var key = line.slice(0, at).trim(); if (Object.prototype.hasOwnProperty.call(obj, key)) throw new Error('Chiave duplicata alla riga ' + (i + 1) + '.'); obj[key] = line.slice(at + 1).trim(); }); return JSON.stringify(obj, null, 2); });
  add('dati', 'data-json-keys', 'Elenca chiavi JSON', 'List JSON keys', 'Elenca le chiavi di primo livello di un oggetto JSON.', '{"nome":"Ada","eta":36,"attivo":true}', function (v) { var data; try { data = JSON.parse(need(v)); } catch (e) { throw new Error('JSON non valido: ' + e.message); } if (!data || typeof data !== 'object' || Array.isArray(data)) throw new Error('Inserisci un oggetto JSON.'); return Object.keys(data).join('\n') || 'L’oggetto non contiene chiavi.'; });
  add('dati', 'data-json-type', 'Ispeziona tipo JSON', 'Inspect JSON type', 'Mostra il tipo e le informazioni essenziali di un valore JSON.', '{"items":[1,2,3],"ok":true}', function (v) { var data; try { data = JSON.parse(need(v)); } catch (e) { throw new Error('JSON non valido: ' + e.message); } var type = data === null ? 'null' : Array.isArray(data) ? 'array' : typeof data, info = type === 'array' ? data.length + ' elementi' : type === 'object' ? Object.keys(data).length + ' chiavi' : String(data); return 'Tipo: ' + type + '\nDettaglio: ' + info; });

  var byId = new Map(tools.map(function (item) { return [item.id, item]; }));
  if (tools.length !== 100 || byId.size !== 100) throw new Error('Suite strumenti incoerente: attesi 100 ID univoci, trovati ' + tools.length + '.');

  var familyDefinitions = [
    { id: 'text-transform', group: 'testo', it: 'Trasforma testo', en: 'Transform text', description: 'Maiuscole, spazi, righe e ordinamento.', ids: ['text-uppercase', 'text-lowercase', 'text-title-case', 'text-reverse', 'text-trim-lines', 'text-collapse-spaces', 'text-remove-empty', 'text-sort-lines', 'text-unique-lines', 'text-number-lines'] },
    { id: 'writing-analysis', group: 'scrittura', it: 'Analisi del testo', en: 'Text analysis', description: 'Conteggi e stime di lettura.', ids: ['writing-char-count', 'writing-word-count', 'writing-sentence-count', 'writing-reading-time'] },
    { id: 'writing-format', group: 'scrittura', it: 'Formato e stile', en: 'Text style and case', description: 'Stili di frase, accenti e convenzioni di scrittura.', ids: ['writing-sentence-case', 'writing-alternating-case', 'writing-remove-accents', 'writing-camel-case', 'writing-snake-case', 'writing-kebab-case'] },
    { id: 'encoding-base64', group: 'web', it: 'Codifica Base64', en: 'Base64 encoder', description: 'Codifica e decodifica testo Base64.', ids: ['web-base64-encode', 'web-base64-decode'] },
    { id: 'encoding-url', group: 'web', it: 'Codifica URL', en: 'URL encoder', description: 'Codifica o decodifica componenti URL.', ids: ['web-url-encode', 'web-url-decode'] },
    { id: 'encoding-markup', group: 'web', it: 'Entità HTML e XML', en: 'HTML and XML entities', description: 'Codifica e decodifica entità HTML o XML.', ids: ['web-html-escape', 'web-html-unescape', 'web-xml-escape', 'web-xml-unescape'] },
    { id: 'encoding-json', group: 'web', it: 'Formatta JSON', en: 'Format JSON', description: 'Formatta o compatta JSON valido.', ids: ['web-json-format', 'web-json-minify'] },
    { id: 'dev-json', group: 'sviluppo', it: 'Strumenti JSON', en: 'JSON tools', description: 'Verifica, cerca e riordina dati JSON.', ids: ['dev-json-validate', 'dev-json-path', 'dev-json-dedupe', 'dev-json-sort-keys'] },
    { id: 'dev-csv', group: 'sviluppo', it: 'Conversioni CSV', en: 'CSV conversions', description: 'Converti JSON e CSV o trasponi righe e colonne.', ids: ['dev-json-csv', 'dev-csv-json', 'dev-csv-transpose'] },
    { id: 'dev-css', group: 'sviluppo', it: 'Formatta CSS', en: 'Format CSS', description: 'Compatta o formatta fogli di stile CSS.', ids: ['dev-css-minify', 'dev-css-format'] },
    { id: 'regex-tester', group: 'sviluppo', it: 'Tester regex', en: 'Regex tester', description: 'Verifica le corrispondenze di un’espressione regolare.', ids: ['dev-regex-test'] },
    { id: 'math-tools', group: 'numeri', it: 'Calcoli e numeri', en: 'Math and numbers', description: 'Calcolatrice, statistiche e conversioni numeriche.', ids: ['math-calculator', 'math-percent', 'math-percent-change', 'math-average', 'math-median', 'math-standard-deviation', 'math-min-max', 'math-prime', 'math-gcd-lcm', 'math-decimal-bases'] },
    { id: 'date-tools', group: 'date', it: 'Date e tempo', en: 'Date and time', description: 'Conversioni, calcoli e formati di data e durata.', ids: ['date-timestamp-date', 'date-date-timestamp', 'date-difference', 'date-add-days', 'date-add-months', 'date-age', 'date-business-days', 'date-iso-week', 'date-countdown', 'date-duration'] },
    { id: 'color-tools', group: 'colori', it: 'Strumenti colore', en: 'Color tools', description: 'Conversioni, palette e verifiche di contrasto.', ids: ['color-hex-rgb', 'color-rgb-hex', 'color-rgb-hsl', 'color-hsl-rgb', 'color-complement', 'color-invert', 'color-blend', 'color-contrast', 'color-palette', 'color-lighten-darken'] },
    { id: 'text-encoding', group: 'codici', it: 'Codifica testo', en: 'Text encoding', description: 'Converti testo in Morse, binario o esadecimale e viceversa.', ids: ['code-morse-encode', 'code-morse-decode', 'code-text-binary', 'code-binary-text', 'code-text-hex', 'code-hex-text', 'code-unicode'] },
    { id: 'text-ciphers', group: 'codici', it: 'Cifrari classici', en: 'Classic ciphers', description: 'Applica o annulla ROT13 e cifrario di Cesare.', ids: ['code-rot13', 'code-caesar'] },
    { id: 'url-inspector', group: 'codici', it: 'Analizza URL', en: 'Inspect URL', description: 'Estrai protocollo, dominio e percorso da un URL.', ids: ['code-url-domain'] },
    { id: 'hash-tools', group: 'sicurezza', it: 'Calcola hash', en: 'Hash tools', description: 'Calcola hash SHA-1, SHA-256, SHA-384 o SHA-512.', ids: ['security-sha1', 'security-sha256', 'security-sha384', 'security-sha512'] },
    { id: 'password-tools', group: 'sicurezza', it: 'Password', en: 'Password tools', description: 'Genera password casuali o valuta una stima della robustezza.', ids: ['security-password', 'security-password-strength'] },
    { id: 'random-tools', group: 'sicurezza', it: 'Generatore casuale', en: 'Random generator', description: 'Genera numeri, byte o UUID casuali con sorgente sicura.', ids: ['security-random-integer', 'security-random-bytes', 'security-uuid'] },
    { id: 'totp-tool', group: 'sicurezza', it: 'Codice autenticatore TOTP', en: 'TOTP authenticator code', description: 'Genera un codice TOTP corrente da un segreto Base32.', ids: ['security-totp'] },
    { id: 'csv-tools', group: 'dati', it: 'Strumenti CSV', en: 'CSV tools', description: 'Converti CSV e TSV o analizza una tabella.', ids: ['data-csv-tsv', 'data-tsv-csv', 'data-csv-summary'] },
    { id: 'json-data-tools', group: 'dati', it: 'Strumenti dati JSON', en: 'JSON data tools', description: 'Appiattisci, ordina, dividi e ispeziona strutture JSON.', ids: ['data-json-flatten', 'data-array-unique', 'data-array-sort', 'data-array-chunk', 'data-key-value-json', 'data-json-keys', 'data-json-type'] }
  ];
  var assigned = new Set();
  var families = familyDefinitions.map(function (definition) {
    var familyTools = definition.ids.map(function (id) {
      var item = byId.get(id);
      if (!item || assigned.has(id) || item.group !== definition.group) throw new Error('Famiglia strumenti incoerente: ' + id);
      assigned.add(id);
      item.familyId = definition.id;
      return item;
    });
    return Object.assign({}, definition, { tools: familyTools });
  });
  var familyById = new Map(families.map(function (family) { return [family.id, family]; }));
  if (assigned.size !== tools.length || familyById.size !== families.length) throw new Error('Ogni operazione deve appartenere a una sola famiglia.');

  function language() { return document.documentElement.getAttribute('data-lang') === 'en'; }
  function label(it, en) { return language() ? en : it; }
  function familyHint(family) {
    var group = groups.find(function (item) { return item.id === family.group; });
    var hint = language() ? group.hintEn : family.description;
    return family.tools.length > 1 ? family.tools.length + (language() ? ' variants · ' : ' varianti · ') + hint : hint;
  }
  function element(tag, text, className) {
    var node = document.createElement(tag);
    if (text) node.textContent = text;
    if (className) node.className = className;
    return node;
  }
  function renderCatalog(host) {
    host.textContent = '';
    groups.forEach(function (group) {
      var section = element('section', '', 'hub-section hub-tool-category');
      section.id = 'extra-' + group.id;
      section.dataset.toolCategory = group.id;
      var heading = element('h2', label(group.it, group.en));
      heading.setAttribute('translate', 'no');
      heading.dataset.groupId = group.id;
      section.appendChild(heading);
      var list = element('div', '', 'hub-list');
      families.filter(function (family) { return family.group === group.id; }).forEach(function (family) {
        var row = element('a', '', 'hub-row');
        var firstVariant = family.tools[0];
        row.href = 'kit.html?tool=' + encodeURIComponent(family.id) + '&variant=' + encodeURIComponent(firstVariant.id);
        row.dataset.toolFamily = family.id;
        row.dataset.words = [family.it, family.en].concat(family.tools.reduce(function (all, item) {
          return all.concat(item.it, item.en, item.description, item.sample);
        }, [])).join(' ');
        var icon = element('span', group.icon, 'hub-ico');
        icon.setAttribute('aria-hidden', 'true');
        icon.style.backgroundColor = group.color;
        var text = element('span', '', 'hub-text');
        var title = element('strong', label(family.it, family.en));
        title.setAttribute('translate', 'no');
        text.appendChild(title);
        text.appendChild(element('small', familyHint(family)));
        row.append(icon, text, element('i', '', 'hub-chev'));
        list.appendChild(row);
      });
      section.appendChild(list);
      host.appendChild(section);
    });
  }
  function updateCatalogLanguage(host) {
    host.querySelectorAll('.hub-tool-category').forEach(function (section) {
      var group = groups.find(function (item) { return item.id === section.dataset.toolCategory; });
      if (!group) return;
      section.querySelector('h2').textContent = label(group.it, group.en);
      section.querySelectorAll('.hub-row').forEach(function (row) {
        var family = familyById.get(row.dataset.toolFamily);
        if (family) {
          row.querySelector('.hub-text strong').textContent = label(family.it, family.en);
          row.querySelector('.hub-text small').textContent = familyHint(family);
        }
      });
    });
  }
  var activeFamily = null;
  var activeTool = null;
  function resolveSelection() {
    var params = new URLSearchParams(location.search), toolParam = params.get('tool'), family = familyById.get(toolParam);
    var legacyTool = byId.get(toolParam);
    if (!family && legacyTool) family = familyById.get(legacyTool.familyId);
    if (!family) return null;
    var variantId = legacyTool ? legacyTool.id : params.get('variant');
    var item = family.tools.find(function (tool) { return tool.id === variantId; }) || family.tools[0];
    return { family: family, tool: item };
  }
  function renderRunner(root, preserve) {
    var selection = resolveSelection();
    var title = root.querySelector('#quick-title'), description = root.querySelector('#quick-description');
    var category = root.querySelector('#quick-category'), input = root.querySelector('#quick-input');
    var variantPicker = root.querySelector('#quick-variant-picker'), variant = root.querySelector('#quick-variant');
    var variantLabel = root.querySelector('#quick-variant-label');
    var runButton = root.querySelector('#quick-run'), error = root.querySelector('#quick-error');
    var output = root.querySelector('#quick-output'), resultActions = root.querySelector('#quick-result-actions');
    var previous = preserve ? {
      input: input.value,
      output: output.value,
      error: error.textContent,
      errorHidden: error.hidden,
      actionsHidden: resultActions.hidden
    } : null;
    if (!selection) {
      activeFamily = null;
      activeTool = null;
      title.textContent = language() ? 'Tool not found' : 'Strumento non trovato';
      description.textContent = language() ? 'Choose a tool from the catalog.' : 'Scegli uno strumento dal catalogo.';
      category.hidden = true;
      variantPicker.hidden = true;
      input.disabled = true;
      runButton.disabled = true;
      error.textContent = language() ? 'The link is invalid or the tool no longer exists.' : 'Il collegamento non è valido o lo strumento non esiste più.';
      error.hidden = false;
      return;
    }
    activeFamily = selection.family;
    activeTool = selection.tool;
    var group = groups.find(function (g) { return g.id === activeFamily.group; });
    title.textContent = label(activeFamily.it, activeFamily.en);
    description.textContent = language() ? group.hintEn : activeTool.description;
    category.textContent = label(group.it, group.en);
    category.href = 'index.html#extra-' + group.id;
    category.hidden = false;
    variant.textContent = '';
    activeFamily.tools.forEach(function (tool) {
      var option = element('option', label(tool.it, tool.en));
      option.value = tool.id;
      variant.appendChild(option);
    });
    variant.value = activeTool.id;
    variantPicker.hidden = activeFamily.tools.length < 2;
    variantLabel.textContent = language() ? 'Variant' : 'Variante';
    input.disabled = false;
    runButton.disabled = false;
    input.value = previous ? previous.input : activeTool.sample;
    output.value = previous ? previous.output : '';
    resultActions.hidden = previous ? previous.actionsHidden : true;
    error.hidden = previous ? previous.errorHidden : true;
    error.textContent = previous ? previous.error : '';
    runButton.textContent = language() ? 'Run tool' : 'Esegui strumento';
  }
  async function execute(id, input) {
    var item = byId.get(id);
    if (!item) throw new Error('Strumento non trovato: ' + id);
    var result = await item.run(String(input == null ? '' : input));
    if (typeof result !== 'string') throw new Error('Lo strumento non ha restituito un risultato testuale.');
    return result;
  }

  var host = document.getElementById('quick-tool-catalog');
  if (host) renderCatalog(host);
  var runner = document.getElementById('quick-tool-runner');
  if (runner) {
    renderRunner(runner);
    var input = runner.querySelector('#quick-input');
    var output = runner.querySelector('#quick-output');
    var error = runner.querySelector('#quick-error');
    var actions = runner.querySelector('#quick-result-actions');
    var button = runner.querySelector('#quick-run');
    button.addEventListener('click', async function () {
      error.hidden = true;
      button.disabled = true;
      button.textContent = language() ? 'Working…' : 'Elaborazione…';
      try {
        output.value = await execute(activeTool.id, input.value);
        actions.hidden = false;
        output.focus();
      } catch (e) {
        error.textContent = e instanceof Error ? e.message : String(e);
        error.hidden = false;
        actions.hidden = true;
      } finally {
        button.disabled = false;
        button.textContent = language() ? 'Run tool' : 'Esegui strumento';
      }
    });
    runner.querySelector('#quick-variant').addEventListener('change', function (event) {
      if (!activeFamily) return;
      var params = new URLSearchParams(location.search);
      params.set('tool', activeFamily.id);
      params.set('variant', event.target.value);
      history.replaceState(null, '', location.pathname + '?' + params.toString() + location.hash);
      renderRunner(runner);
    });
    runner.querySelector('#quick-example').addEventListener('click', function () {
      if (!activeTool) return;
      input.value = activeTool.sample;
      input.focus();
    });
    input.addEventListener('keydown', function (e) {
      if ((e.metaKey || e.ctrlKey) && e.key === 'Enter') { e.preventDefault(); button.click(); }
    });
    runner.querySelector('#quick-copy').addEventListener('click', async function () {
      if (!output.value) return;
      try {
        await navigator.clipboard.writeText(output.value);
        runner.querySelector('#quick-copy-status').textContent = language() ? 'Copied' : 'Copiato';
      } catch (e) {
        error.textContent = language() ? 'Clipboard access was denied. Select and copy the result manually.' : 'Accesso agli appunti negato. Seleziona e copia il risultato manualmente.';
        error.hidden = false;
        output.focus();
        output.select();
      }
    });
    runner.querySelector('#quick-download').addEventListener('click', function () {
      if (!output.value) return;
      var url = URL.createObjectURL(new Blob([output.value], { type: 'text/plain;charset=utf-8' }));
      var a = document.createElement('a');
      a.href = url;
      a.download = (activeTool ? activeTool.id : 'risultato') + '.txt';
      a.click();
      setTimeout(function () { URL.revokeObjectURL(url); }, 1000);
    });
  }
  new MutationObserver(function (records) {
    if (!records.some(function (record) { return record.attributeName === 'data-lang'; })) return;
    if (host) updateCatalogLanguage(host);
    if (runner) renderRunner(runner, true);
  }).observe(document.documentElement, { attributes: true, attributeFilter: ['data-lang'] });

  window.CronoQuickTools = {
    groups: groups,
    families: families,
    tools: tools,
    execute: execute,
    getTool: function (id) { return byId.get(id) || null; },
    getFamily: function (id) { return familyById.get(id) || null; }
  };
})();
