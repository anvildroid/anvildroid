const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {execFileSync} = require('node:child_process');

const root = path.join(__dirname, '..');
const po = path.join(root, 'crates/anvildroid-gui/src-frontend/po');
const i18n = require('../crates/anvildroid-gui/src-frontend/i18n.js');

const sample = `
msgid ""
msgstr "Content-Type: text/plain; charset=UTF-8\\n"

#: main.js
msgid "Settings"
msgstr "Cài đặt"

msgid "Cannot open %s: %s"
msgstr "Không mở được %s: %s"

msgid "%s of %s apps"
msgstr "%2$s ứng dụng, xong %1$s"

msgid "A long "
"message with \\"quotes\\""
msgstr "Câu dài "
"có \\"nháy\\""

#, fuzzy
msgid "Stopped"
msgstr "Sai"

msgid "Untranslated"
msgstr ""

msgid "%s"
msgstr "!!%s"
`;

test('reads translated entries and skips fuzzy, empty and header entries', () => {
  const entries = i18n.parsePo(sample);
  assert.deepEqual(entries.map(entry => entry.msgid), ['Settings', 'Cannot open %s: %s', '%s of %s apps', 'A long message with "quotes"', '%s']);
  assert.equal(entries[3].msgstr, 'Câu dài có "nháy"');
});

test('translates exact text, keeps surrounding spaces and leaves the rest', () => {
  const table = i18n.compile(i18n.parsePo(sample));
  assert.equal(i18n.translate('  Settings\n', table), '  Cài đặt\n');
  assert.equal(i18n.translate('Stopped', table), 'Stopped');
  assert.equal(i18n.translate('Calculator', table), 'Calculator');
  assert.equal(i18n.translate('42', table), '42');
});

test('a placeholder matches any text, and its value is translated too', () => {
  const table = i18n.compile(i18n.parsePo(sample));
  assert.equal(i18n.translate('Cannot open Calculator: Settings', table), 'Không mở được Calculator: Cài đặt');
  assert.equal(i18n.translate('2 of 5 apps', table), '5 ứng dụng, xong 2');
  // A message that is only a placeholder must never match.
  assert.equal(i18n.translate('Some app name', table), 'Some app name');
});

test('picks the language from the desktop preferences', () => {
  assert.equal(i18n.match(['vi-VN', 'en-US'], ['vi', 'pt_BR']), 'vi');
  assert.equal(i18n.match(['pt-BR'], ['vi', 'pt_BR']), 'pt_BR');
  assert.equal(i18n.match(['en-GB', 'vi'], ['vi']), 'en');
  assert.equal(i18n.match(['ja'], ['vi']), 'en');
});

test('every listed language has a file whose placeholders match the English text', () => {
  const count = text => (text.match(/%(?:\d+\$)?s/g) || []).length;
  for (const code of fs.readFileSync(path.join(po, 'LINGUAS'), 'utf8').split(/\s+/).filter(Boolean)) {
    const entries = i18n.parsePo(fs.readFileSync(path.join(po, `${code}.po`), 'utf8'));
    assert.ok(entries.length > 0, `${code}.po has no translations`);
    for (const {msgid, msgstr} of entries) assert.equal(count(msgstr), count(msgid), `${code}.po: ${msgid}`);
  }
});

test('the template matches the interface text', () => {
  execFileSync('python3', [path.join(root, 'scripts/update-po.py'), '--check'], {stdio: 'pipe'});
});

test('the page loads translations before the other scripts', () => {
  const page = fs.readFileSync(path.join(root, 'crates/anvildroid-gui/src-frontend/index.html'), 'utf8');
  assert.ok(page.indexOf('<script src="i18n.js"></script>') < page.indexOf('<script src="select-menu.js"'));
  assert.match(page, /<select id="language-choice"/);
});
