const assert = require('node:assert/strict');
const test = require('node:test');

globalThis.window = globalThis;
globalThis.document = {
  documentElement: { getAttribute: () => 'it' },
  getElementById: () => null,
  createElement(tag) {
    assert.equal(tag, 'textarea');
    let markup = '';
    return {
      set innerHTML(value) { markup = value; },
      get value() {
        return markup.replace(/&(#x[\da-f]+|#\d+|amp|lt|gt|quot|apos);/gi, (match, entity) => {
          if (entity[0] === '#') {
            return String.fromCodePoint(entity[1].toLowerCase() === 'x'
              ? parseInt(entity.slice(2), 16)
              : parseInt(entity.slice(1), 10));
          }
          return { amp: '&', lt: '<', gt: '>', quot: '"', apos: "'" }[entity.toLowerCase()];
        });
      }
    };
  }
};
globalThis.MutationObserver = class { observe() {} };
globalThis.DOMParser = class {
  parseFromString(xml) {
    const inner = xml.replace(/^<root>/, '').replace(/<\/root>$/, '');
    const invalid = /&(?!amp;|lt;|gt;|quot;|apos;|#\d+;|#x[\da-f]+;)/i.test(inner);
    const entities = { amp: '&', lt: '<', gt: '>', quot: '"', apos: "'" };
    return {
      querySelector: () => invalid ? {} : null,
      documentElement: {
        textContent: inner.replace(/&(amp|lt|gt|quot|apos);/g, (_, entity) => entities[entity])
      }
    };
  }
};

require('../js/quick-tools.js');
const suite = globalThis.CronoQuickTools;

test('registers 100 operations in ten categories and grouped tool families', () => {
  assert.equal(suite.tools.length, 100);
  assert.equal(new Set(suite.tools.map(tool => tool.id)).size, 100);
  assert.equal(suite.groups.length, 10);
  assert.equal(suite.families.length, 23);
  assert.equal(suite.families.reduce((total, family) => total + family.tools.length, 0), 100);
  assert.equal(suite.getFamily('text-transform').tools.length, 10);
  assert.equal(suite.getFamily('encoding-base64').tools.length, 2);
  assert.equal(suite.getFamily('dev-json').tools.length, 4);
  assert.equal(suite.getFamily('missing-family'), null);
  assert.ok(suite.tools.every(tool => suite.getFamily(tool.familyId)?.tools.includes(tool)));
  for (const group of suite.groups) {
    assert.equal(suite.tools.filter(tool => tool.group === group.id).length, 10, group.id);
  }
});

test('every tool completes its documented example', async () => {
  for (const tool of suite.tools) {
    const result = await suite.execute(tool.id, tool.sample);
    assert.equal(typeof result, 'string', tool.id);
    assert.ok(result.trim(), tool.id + ' returned an empty result');
  }
});

test('calculator respects precedence and rejects executable input', async () => {
  assert.equal(await suite.execute('math-calculator', '2 + (3 * 4) ^ 2'), '146');
  assert.equal(await suite.execute('math-calculator', '-2^2'), '-4');
  assert.equal(await suite.execute('math-calculator', '2^-2'), '0.25');
  await assert.rejects(suite.execute('math-calculator', '1 / 0'), /zero/);
  await assert.rejects(suite.execute('math-calculator', 'alert(1)'), /non valida/);
});

test('date tools preserve calendar days and reject impossible dates', async () => {
  assert.equal(await suite.execute('date-add-days', '2024-01-31\n1'), '2024-02-01');
  assert.equal(await suite.execute('date-add-months', '2024-01-31\n1'), '2024-02-29');
  await assert.rejects(suite.execute('date-add-days', '2024-02-30\n1'), /Data non valida/);
  assert.equal(await suite.execute('date-business-days', '2024-01-01\n2024-01-08'), 'Giorni lavorativi (lun–ven): 5');
});

test('CSV quoting and color contrast produce useful results', async () => {
  assert.match(await suite.execute('dev-csv-json', 'nome,descrizione\nAda,"Roma, Italia"'), /Roma, Italia/);
  await assert.rejects(suite.execute('dev-csv-json', 'nome,nota\nAda,"non chiusa'), /virgoletta di chiusura/);
  assert.match(await suite.execute('color-contrast', '#000000\n#ffffff'), /21\.00:1/);
  assert.match(await suite.execute('dev-regex-test', '/abc/\nabc ABC'), /"abc"/);
});

test('cryptographic tools return correctly shaped results', async () => {
  assert.equal(await suite.execute('security-sha256', 'CronoTools'), 'cacf2d585170fbf64d58416d21bea714582085b00cc96c501a198a20c6159d97');
  assert.match(await suite.execute('security-totp', 'JBSWY3DPEHPK3PXP'), /^\d{6}\nValido/);
  assert.match(await suite.execute('security-uuid', '1'), /^[\da-f-]{36}$/i);
});

test('invalid inputs report errors rather than success-shaped output', async () => {
  await assert.rejects(suite.execute('web-json-format', '{bad json'), /JSON non valido/);
  await assert.rejects(suite.execute('color-hex-rgb', 'not a color'), /Colore non valido/);
  await assert.rejects(suite.execute('tool-that-does-not-exist', ''), /non trovato/);
});
