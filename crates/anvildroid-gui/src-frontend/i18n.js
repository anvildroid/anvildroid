/* Interface translations from gettext .po files.
 *
 * The pages keep their English text. This module reads po/<language>.po and
 * replaces text and a few attributes in the document after it is rendered,
 * so page code needs no changes. A message with %s matches any text in that
 * place: "Cannot open %s" also translates "Cannot open Calculator".
 *
 * Text that comes from the user or from Android (app names, logs, paths) must
 * not be translated: put translate="no" on its element, or add the element to
 * SKIP below.
 *
 * Translators: see po/README.md.
 */
(function (root, factory) {
  const api = factory(root);
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.AnvilI18n = api;
})(typeof window !== 'undefined' ? window : globalThis, root => {
  'use strict';

  const KEY = 'anvildroid.language';
  const ATTRIBUTES = ['title', 'placeholder', 'aria-label', 'alt'];
  const SKIP = 'script, style, textarea, code, pre, [translate="no"], .app-name, .notification-app-name, [contenteditable]';
  const ESCAPES = {n: '\n', t: '\t', r: '\r', '"': '"', '\\': '\\'};

  function unquote(text) {
    return text.replace(/\\(.)/g, (_, c) => ESCAPES[c] ?? c);
  }

  /** Returns [{msgid, msgstr}] for the translated, non-fuzzy entries. */
  function parsePo(source) {
    const entries = [];
    let entry = null, field = null, fuzzy = false;
    const flush = () => {
      if (entry && entry.msgid && entry.msgstr && !entry.fuzzy && !entry.obsolete) entries.push({msgid: entry.msgid, msgstr: entry.msgstr});
      entry = null; field = null;
    };
    for (const raw of String(source).split(/\r?\n/)) {
      const line = raw.trim();
      if (!line) { flush(); fuzzy = false; continue; }
      if (line.startsWith('#')) {
        if (entry && field === 'msgstr') flush();
        if (line.startsWith('#,') && /\bfuzzy\b/.test(line)) fuzzy = true;
        continue;
      }
      const start = /^(msgid|msgstr|msgctxt|msgid_plural|msgstr\[\d+\])\s+"(.*)"$/.exec(line);
      if (start) {
        if (start[1] === 'msgid' || start[1] === 'msgctxt') {
          if (entry && field !== 'msgctxt') flush();
          entry = entry || {msgid: '', msgstr: '', fuzzy};
          fuzzy = false;
        }
        if (!entry) continue;
        // Plural forms are not used by the interface; keep the first form only.
        field = start[1] === 'msgstr[0]' ? 'msgstr' : start[1];
        if (field === 'msgid' || field === 'msgstr') entry[field] = unquote(start[2]);
        continue;
      }
      const more = /^"(.*)"$/.exec(line);
      if (more && entry && (field === 'msgid' || field === 'msgstr')) entry[field] += unquote(more[1]);
    }
    flush();
    return entries;
  }

  const squeeze = text => text.replace(/\s+/g, ' ').trim();
  const literal = text => text.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');

  /** Builds the lookup tables for one language. */
  function compile(entries) {
    const exact = new Map(), patterns = [];
    for (const {msgid, msgstr} of entries) {
      const id = squeeze(msgid);
      if (!id.includes('%s')) { exact.set(id, msgstr); continue; }
      const parts = id.split('%s');
      // A message that is nearly all placeholder would match unrelated text.
      if (parts.join('').replace(/[^\p{L}]/gu, '').length < 3) continue;
      patterns.push({regex: new RegExp('^' + parts.map(literal).join('([\\s\\S]+?)') + '$'), msgstr, weight: parts.join('').length});
    }
    // Try the most specific message first.
    patterns.sort((a, b) => b.weight - a.weight);
    return {exact, patterns, misses: new Map()};
  }

  function fill(template, values, catalog, depth) {
    let next = 0;
    return template.replace(/%(?:(\d+)\$)?s/g, (_, position) => {
      const value = values[position ? Number(position) - 1 : next++] ?? '';
      return lookup(catalog, value, depth + 1) ?? value;
    });
  }

  /** Translation of text with surrounding spaces removed, or null. */
  function lookup(catalog, text, depth = 0) {
    const id = squeeze(text);
    if (!id || !/\p{L}{2}/u.test(id)) return null;
    const direct = catalog.exact.get(id);
    if (direct !== undefined) return direct;
    // Long text is a log or a document, never one message with a placeholder.
    if (depth > 2 || id.length > 400 || catalog.misses.has(id)) return null;
    for (const pattern of catalog.patterns) {
      const match = pattern.regex.exec(id);
      if (match) return fill(pattern.msgstr, match.slice(1), catalog, depth);
    }
    if (catalog.misses.size > 4000) catalog.misses.clear();
    catalog.misses.set(id, true);
    return null;
  }

  /** Translates text and keeps the spaces around it. */
  function translate(catalog, text) {
    if (!catalog) return text;
    const found = lookup(catalog, text);
    if (found === null) return text;
    const lead = /^\s*/.exec(text)[0], tail = /\s*$/.exec(text)[0];
    return lead + found + tail;
  }

  /** Picks the best available language for the desktop's preferences. */
  function match(preferred, available) {
    const lower = available.map(code => code.toLowerCase().replace('-', '_'));
    for (const want of preferred) {
      const code = String(want).toLowerCase().replace('-', '_');
      if (code === 'en' || code.startsWith('en_')) return 'en';
      let index = lower.indexOf(code);
      if (index < 0) index = lower.indexOf(code.split('_')[0]);
      if (index >= 0) return available[index];
    }
    return 'en';
  }

  let catalog = null, languages = [], active = 'en';
  const shown = new WeakMap();

  function saved() {
    try { return root.localStorage.getItem(KEY) || 'system'; } catch (_) { return 'system'; }
  }

  function skipped(element) { return !element || Boolean(element.closest?.(SKIP)); }

  function translateTextNode(node) {
    const before = shown.get(node), value = node.nodeValue;
    if (before?.shown === value || skipped(node.parentElement)) return;
    let source = value, next = translate(catalog, value);
    // Page code may append English to text that is already translated.
    if (before && before.shown !== before.source && value.startsWith(before.shown)) {
      const added = value.slice(before.shown.length);
      source = before.source + added;
      next = lookup(catalog, source) === null ? before.shown + translate(catalog, added) : translate(catalog, source);
    }
    shown.set(node, {source, shown: next});
    if (next !== value) node.nodeValue = next;
  }

  function translateAttributes(element) {
    if (skipped(element)) return;
    for (const name of ATTRIBUTES) {
      const value = element.getAttribute(name);
      if (!value) continue;
      const next = translate(catalog, value);
      if (next !== value) element.setAttribute(name, next);
    }
  }

  function translateTree(node) {
    if (node.nodeType === 3) { translateTextNode(node); return; }
    if (node.nodeType !== 1 || skipped(node)) return;
    translateAttributes(node);
    const document = node.ownerDocument;
    const walker = document.createTreeWalker(node, 5);
    for (let current = walker.nextNode(); current; current = walker.nextNode()) {
      if (current.nodeType === 3) translateTextNode(current);
      else translateAttributes(current);
    }
  }

  function observe(document) {
    new root.MutationObserver(records => {
      for (const record of records) {
        if (record.type === 'childList') record.addedNodes.forEach(translateTree);
        else if (record.type === 'characterData') translateTextNode(record.target);
        else translateAttributes(record.target);
      }
    }).observe(document.documentElement, {subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ATTRIBUTES});
  }

  function languageName(code) {
    try { return new Intl.DisplayNames([code.replace('_', '-')], {type: 'language'}).of(code.replace('_', '-')) || code; }
    catch (_) { return code; }
  }

  function fillChooser(document) {
    const select = document.getElementById('language-choice');
    if (!select) return;
    const choice = saved();
    select.textContent = '';
    const add = (value, label, fixed) => {
      const option = document.createElement('option');
      option.value = value; option.textContent = label;
      if (fixed) option.setAttribute('translate', 'no');
      select.append(option);
    };
    add('system', 'System language', false);
    add('en', 'English', true);
    for (const code of languages) add(code, languageName(code), true);
    select.value = [...select.options].some(option => option.value === choice) ? choice : 'system';
    select.addEventListener('change', () => api.set(select.value));
  }

  async function text(path) {
    const response = await root.fetch(path);
    if (!response.ok) throw new Error(`${path}: ${response.status}`);
    return response.text();
  }

  async function start() {
    const document = root.document;
    try {
      languages = (await text('po/LINGUAS')).split(/\s+/).filter(code => /^[a-z]{2,3}(_[A-Z]{2})?$/.test(code));
    } catch (_) { languages = []; }
    const choice = saved();
    active = choice === 'system' ? match(root.navigator.languages || [root.navigator.language], languages)
      : (choice === 'en' || languages.includes(choice) ? choice : 'en');
    if (active !== 'en') {
      try { catalog = compile(parsePo(await text(`po/${active}.po`))); }
      catch (error) { console.warn('Translation not loaded', error); active = 'en'; }
    }
    document.documentElement.lang = active.replace('_', '-');
    const ready = () => {
      fillChooser(document);
      if (!catalog) return;
      translateTree(document.documentElement);
      observe(document);
    };
    if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', ready, {once: true});
    else ready();
  }

  const api = {
    parsePo, compile, match,
    translate: (value, table = catalog) => translate(table, value),
    /** For page code that builds text outside the document (window titles…). */
    t: value => translate(catalog, value),
    language: () => active,
    choice: saved,
    set(choice) {
      try { root.localStorage.setItem(KEY, choice); } catch (_) {}
      // Pages hold rendered English text; reloading is the only complete switch.
      root.location.reload();
    },
  };
  if (root.document && root.fetch) api.ready = start();
  return api;
});
