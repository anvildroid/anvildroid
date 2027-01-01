#!/usr/bin/python3
"""Collect interface text into po/anvildroid.pot and refresh every .po file.

The interface keeps English text in HTML and in JavaScript strings; i18n.js
translates it in the rendered page. This script finds that text:

* text between tags and title/placeholder/aria-label/alt values, in index.html
  and in HTML written inside JavaScript strings;
* plain JavaScript strings that read like a message.

A `${...}` in a template string becomes %s, which matches any text.

  scripts/update-po.py           rewrite the template, then msgmerge each language
  scripts/update-po.py --check   fail if the template is out of date
"""
import argparse
import html
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FRONTEND = ROOT / 'crates/anvildroid-gui/src-frontend'
PO = FRONTEND / 'po'
POT = PO / 'anvildroid.pot'
ATTRIBUTE = re.compile(r'\b(?:title|placeholder|aria-label|alt)\s*=\s*"([^"]*)"')
TEXT = re.compile(r'>([^<>]+)<')
# Read like text, but are key names, states compared in code, or brand names.
IGNORED = {'AnvilDroid', 'Android', 'Waydroid', 'Anvil', 'Droid', 'MIT', 'Intel', 'Wayland', 'GPU', 'Teto', 'Google',
           'English', 'Escape', 'Enter', 'Tab', 'Shift', 'Control', 'Alt', 'Meta',
           'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Home', 'End', 'Delete', 'Backspace',
           'Content-Type', 'Linux', 'GitHub', 'HUD'}
ESCAPES = {'n': '\n', 't': '\t', 'r': '\r', '0': '\0', 'b': '\b', 'f': '\f', 'v': '\v'}


def unescape(body):
    def one(match):
        code = match.group(1)
        if code[0] == 'u':
            return chr(int(code.strip('u{}'), 16))
        if code[0] == 'x':
            return chr(int(code[1:], 16))
        if code == '\n':
            return ''
        return ESCAPES.get(code, code)
    return re.sub(r'\\(u\{[0-9a-fA-F]+\}|u[0-9a-fA-F]{4}|x[0-9a-fA-F]{2}|[\s\S])', one, body)


def strings(source):
    """Yield the text of every string in JavaScript source; ${...} becomes %s."""
    out = []

    def scan(i, until):
        """Scan code from i to the closing brace of a ${...} (or to the end)."""
        depth = 0
        previous = ''
        while i < len(source):
            c = source[i]
            if c == '/' and source[i + 1:i + 2] == '/':
                end = source.find('\n', i)
                i = len(source) if end < 0 else end
                continue
            if c == '/' and source[i + 1:i + 2] == '*':
                end = source.find('*/', i + 2)
                i = len(source) if end < 0 else end + 2
                continue
            if c == '/' and (not previous or previous in '(,=:[!&|?{};\n' or
                             re.search(r'(?:return|typeof|case)\s*$', source[max(0, i - 8):i])):
                # Regular expression literal: skip it, minding classes.
                j, inside = i + 1, False
                while j < len(source) and source[j] != '\n':
                    if source[j] == '\\':
                        j += 2
                        continue
                    if source[j] == '[':
                        inside = True
                    elif source[j] == ']':
                        inside = False
                    elif source[j] == '/' and not inside:
                        break
                    j += 1
                if j < len(source) and source[j] == '/':
                    i = j + 1
                    previous = '/'
                    continue
            if c in '\'"':
                j = i + 1
                while j < len(source) and source[j] != c and source[j] != '\n':
                    j += 2 if source[j] == '\\' else 1
                out.append(unescape(source[i + 1:j]))
                i = j + 1
                previous = c
                continue
            if c == '`':
                i = template(i + 1)
                previous = c
                continue
            if c == '{':
                depth += 1
            elif c == '}':
                if until and depth == 0:
                    return i + 1
                depth -= 1
            if not c.isspace():
                previous = c
            i += 1
        return i

    def template(i):
        parts = []
        start = i
        while i < len(source) and source[i] != '`':
            if source[i] == '\\':
                i += 2
            elif source[i] == '$' and source[i + 1:i + 2] == '{':
                parts.append(unescape(source[start:i]))
                i = start = scan(i + 2, True)
            else:
                i += 1
        parts.append(unescape(source[start:i]))
        out.append('%s'.join(parts))
        return i + 1

    scan(0, False)
    return out


def squeeze(text):
    return re.sub(r'\s+', ' ', text).strip()


def worded(text):
    """True for text a person reads: it has a word besides the placeholders."""
    rest = text.replace('%s', ' ')
    if ' ' not in text and re.search(r'[/_]|\.\w|^lib', text):
        return False  # a URL, path or file name
    if '%s' in text and len(re.sub(r'[\W\d_]', '', rest)) < 3:
        return False  # i18n.js ignores a message that is nearly all placeholder
    return bool(re.search(r'[^\W\d_]{2}', rest)) and text not in IGNORED


def from_html(markup):
    found = []
    for match in ATTRIBUTE.finditer(markup):
        found.append(html.unescape(match.group(1)))
    # Remove tags' insides so attribute values are not read as text.
    for match in TEXT.finditer('>' + re.sub(r'<(script|style)\b[\s\S]*?</\1>', '', markup) + '<'):
        found.append(html.unescape(match.group(1)))
    return found


def message(text):
    """True for a plain JavaScript string that reads like interface text."""
    if not re.match(r'[A-Z][a-z]', text) and not re.match(r'%s [a-z]', text):
        return False
    if re.search(r'[<>{}=;\\_#]|\$\(|^\S+$', text) and ' ' not in text:
        # One word: accept a capitalized dictionary-like word only.
        return bool(re.fullmatch(r'[A-Z][a-z]{2,}(…|\.\.\.)?', text))
    if re.search(r'[<>{}=;\\]', text):
        return False
    return ' ' in text or bool(re.fullmatch(r'[A-Z][a-z]{2,}(…|\.\.\.)?', text))


def collect():
    """Return {msgid: [files]} in a stable order."""
    messages = {}

    def add(text, name):
        # Neighbouring placeholders are matched as one.
        text = re.sub(r'%s(?:%s)+', '%s', squeeze(text))
        if worded(text) and len(text) < 600:
            files = messages.setdefault(text, [])
            if name not in files:
                files.append(name)

    page = (FRONTEND / 'index.html').read_text(encoding='utf-8')
    for text in from_html(page):
        add(text, 'index.html')
    for path in sorted(FRONTEND.glob('*.js')):
        if path.name == 'contributors.js':
            continue
        for text in strings(path.read_text(encoding='utf-8')):
            if '<' in text and '>' in text:
                for part in from_html(text):
                    add(part, path.name)
            elif message(squeeze(text)):
                add(text, path.name)
    return messages


def quote(text):
    return '"' + text.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"'


def render(messages):
    lines = [
        '# Interface text of AnvilDroid.',
        '# Generated by scripts/update-po.py; do not edit by hand.',
        '#',
        'msgid ""',
        'msgstr ""',
        '"Project-Id-Version: AnvilDroid\\n"',
        '"MIME-Version: 1.0\\n"',
        '"Content-Type: text/plain; charset=UTF-8\\n"',
        '"Content-Transfer-Encoding: 8bit\\n"',
        '',
    ]
    for text, files in messages.items():
        lines.append('#: ' + ' '.join(files))
        if '%s' in text:
            lines.append('#. %s stands for a name or value; keep every %s in the translation.')
        lines += ['msgid ' + quote(text), 'msgstr ""', '']
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--check', action='store_true', help='only report whether the template is current')
    args = parser.parse_args()
    template = render(collect())
    if args.check:
        if not POT.is_file() or POT.read_text(encoding='utf-8') != template:
            print('po/anvildroid.pot is out of date; run scripts/update-po.py', file=sys.stderr)
            return 1
        return 0
    PO.mkdir(exist_ok=True)
    POT.write_text(template, encoding='utf-8')
    for code in (PO / 'LINGUAS').read_text(encoding='utf-8').split():
        target = PO / f'{code}.po'
        if not target.exists():
            subprocess.run(['msginit', '--no-translator', '-l', code, '-i', str(POT), '-o', str(target)], check=True)
        subprocess.run(['msgmerge', '--update', '--backup=none', '--no-fuzzy-matching', '--no-wrap', str(target), str(POT)], check=True)
    print(f'{len(collect())} messages')
    return 0


if __name__ == '__main__':
    sys.exit(main())
