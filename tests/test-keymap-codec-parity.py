"""Compare production native/Python keymap parsers without Android or a desktop.

Run from any directory: python3 /path/to/tests/test-keymap-codec-parity.py
The compiler output and executable live only in a TemporaryDirectory.
"""
import importlib.util
from pathlib import Path
import random
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('parity_worker', ROOT / 'services/runtime-worker.py')
worker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(worker)


def v4_corpus():
    """Retain the original 1,600 seeded mutations and six lexical cases."""
    rows = []
    for kind in range(10):
        row = [100, 32768, 32768, 0, kind, 49152, 32768, 250, 3] + [0] * 22
        if kind == 1:
            row[0] = 17
        if kind == 7:
            row[0] = 0
            row[9] = 2
        if kind == 8:
            row[13:17] = [8192, 8192, 100, 100]
        if kind == 9:
            row[0] = 273
            row[9] = 1
            row[11] = 8192
        rows.append(row)

    def profile(row):
        return 'ANVIL_KEYMAP 4 r-one com.game.test 1\n' + ' '.join(map(str, row)) + '\n'

    generator = random.Random(2)
    bounds = [0, 1, 2, 10, 17, 30, 60, 62, 63, 100, 256, 272, 273,
              767, 768, 1000, 32767, 32768, 65535, 65536]
    corpus = []
    for _ in range(1600):
        row = generator.choice(rows).copy()
        row[generator.randrange(31)] = generator.choice(bounds)
        corpus.append(profile(row))
    base = profile(rows[0])
    corpus.extend((base,
                   base.replace('100 ', '000000000000100 ', 1),
                   base.replace('100 ', '0000000000000100 ', 1),
                   base.replace('\n', '\r\r\n'),
                   ' ' + base,
                   base.replace('4 r-one', '4\nr-one')))
    return corpus


def zoom_corpus():
    """Kind 10 (Zoom) arrived after the corpus above, which stays untouched:
    400 seeded mutations of a Zoom row, alone and beside each older kind,
    plus the pairings the format allows or forbids by name."""
    zoom = [0, 20000, 30000, 0, 10, 36384, 30000, 250, 3, 2, 0, 0, 0, 0, 0, 100, 0, 0, 0] + [0] * 12
    partners = []
    for kind in range(10):
        row = [100, 32768, 32768, 0, kind, 49152, 32768, 250, 3] + [0] * 22
        if kind == 1:
            row[0] = 17
        if kind == 7:
            row[0] = 0
            row[9] = 2
        if kind == 8:
            row[13:17] = [8192, 8192, 100, 100]
        if kind == 9:
            row[0] = 273
            row[9] = 1
            row[11] = 8192
        partners.append(row)

    def profile(*rows):
        return (f'ANVIL_KEYMAP 4 r-one com.game.test {len(rows)}\n' +
                ''.join(' '.join(map(str, row)) + '\n' for row in rows))

    generator = random.Random(31)
    bounds = [0, 1, 2, 3, 9, 10, 11, 17, 30, 60, 100, 256, 272, 273,
              767, 768, 1000, 1001, 32767, 32768, 65535, 65536]
    corpus = []
    for index in range(400):
        row = zoom.copy()
        row[generator.randrange(31)] = generator.choice(bounds)
        partner = generator.choice(partners)
        corpus.append(profile(row) if index % 2 else profile(partner, row))
    spot = zoom.copy()
    spot[15:19] = [1000, 0, 1, 1]
    corpus.extend((profile(zoom), profile(spot), profile(zoom, zoom), profile(spot, zoom),
                   profile(partners[7], zoom), profile(zoom, partners[7]),
                   profile(partners[8], partners[7], zoom),
                   profile(zoom).replace('ANVIL_KEYMAP 4', 'ANVIL_KEYMAP 3'),
                   'ANVIL_KEYMAP 3 r-one com.game.test 1\n' + ' '.join(map(str, zoom[:19])) + '\n',
                   'ANVIL_KEYMAP 2 r-one com.game.test 1\n' + ' '.join(map(str, zoom[:9])) + '\n'))
    return corpus


def label_corpus():
    """V5: V4 rows followed by "hints" and "label" lines. Named cases with the
    expected verdict, then 600 seeded mutations of valid V5 profiles (one
    byte changed, removed, doubled, or one line dropped, repeated or moved)."""
    row_a = '30 100 200 0 0 0 0 50 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n'
    row_b = '57 300 400 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n'
    zoom = '0 20000 30000 0 10 36384 30000 250 3 2 0 0 0 0 0 100 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n'
    v5 = 'ANVIL_KEYMAP 5 r-one com.game.test 2\n' + row_a + row_b
    v4 = v5.replace('ANVIL_KEYMAP 5', 'ANVIL_KEYMAP 4')
    eleven = ('ANVIL_KEYMAP 5 r-one com.game.test 11\n' +
              ''.join(row_a.replace('30 ', f'{30 + n} ', 1) for n in range(11)))
    full = ('ANVIL_KEYMAP 5 r-one com.game.test 64\n' +
            ''.join(f'{100 + n} 65535 65535 0 2 65535 65535 5000 20' + ' 0' * 22 + '\n' for n in range(64)))
    good = (
        v5 + 'hints 60\nlabel 0 4a756d70\nlabel 1 52656c6f6164\n',
        v5 + 'hints 10\n', v5 + 'hints 99\n', v5 + 'hints 100\n',
        v5 + 'label 0 4a756d70\n', v5 + 'label 1 4a756d70\n',
        v5 + 'label 0 20\n', v5 + 'label 0 7e\n', v5 + 'label 0 202020202020202020202020\n',
        v5 + 'label 0 3c623e2622273b24287829\n',           # <b>&"';$(x)
        v5 + 'label 0 454e44\n', v5 + 'label 0 424547494e\n',  # the words END and BEGIN
        v5 + 'hints 100\nlabel 1 41\n',
        'ANVIL_KEYMAP 5 r-one com.game.test 0\nhints 50\n',
        'ANVIL_KEYMAP 5 r-one com.game.test 1\n' + zoom + 'label 0 5a6f6f6d\n',
        'ANVIL_KEYMAP\t5 r-one com.game.test 2\r\n' + row_a.replace('\n', '\r\n') + row_b + 'hints 60\n',
        eleven + 'label 9 41\nlabel 10 42\n',
        full + 'hints 10\n' + ''.join(f'label {n} ' + '7e' * 12 + '\n' for n in range(64)),
    )
    bad = (
        v5, 'ANVIL_KEYMAP 5 r-one com.game.test 0\n',       # V5 without extras
        v4 + 'hints 60\n', v4 + 'label 0 41\n',             # new lines in a V4 file
        v5.replace('ANVIL_KEYMAP 5', 'ANVIL_KEYMAP 3') + 'hints 60\n',
        v5.replace('ANVIL_KEYMAP 5', 'ANVIL_KEYMAP 6') + 'hints 60\n',
        v5.replace('ANVIL_KEYMAP 5', 'ANVIL_KEYMAP 05') + 'hints 60\n',
        'ANVIL_KEYMAP 5 r-one com.game.test 0\nlabel 0 41\n',
        'ANVIL_KEYMAP 5 r-one com.game.test 1\n30 100 200 1\nlabel 0 41\n',
        'ANVIL_KEYMAP 5 r-one com.game.test 2\n' + row_a + row_a + 'label 0 41\n',
        'ANVIL_KEYMAP 5 r-one com.game.test 2\n' + row_a + 'label 0 41\n' + row_b,
        'ANVIL_KEYMAP 5 r-one com.game.test 3\n' + row_a + row_b + 'hints 60\n',
        v5 + 'label 0 41\n' + row_a, v5 + row_a,
        # opacity out of range or misspelt
        v5 + 'hints 9\n', v5 + 'hints 101\n', v5 + 'hints 0\n', v5 + 'hints 050\n', v5 + 'hints 1000\n',
        v5 + 'hints 65536\n', v5 + 'hints\n', v5 + 'hints \n', v5 + 'hints 60 \n', v5 + 'hints  60\n',
        v5 + ' hints 60\n', v5 + 'hints\t60\n', v5 + 'hints 60\r\n', v5 + 'hints 60', v5 + 'hints -60\n',
        v5 + 'hints +60\n', v5 + 'hints 6o\n', v5 + 'hints 60.0\n', v5 + 'HINTS 60\n', v5 + 'hint 60\n',
        v5 + 'hints 60\nhints 60\n', v5 + 'hints 60\nhints 70\n', v5 + 'label 0 41\nhints 60\n',
        v5 + 'hints 60\n\n', v5 + '\nhints 60\n', v5 + 'hints 60\n \n',
        # label index out of range, repeated or out of order
        v5 + 'label 2 41\n', v5 + 'label 64 41\n', v5 + 'label 99 41\n', v5 + 'label 100 41\n',
        v5 + 'label 00 41\n', v5 + 'label 01 41\n', v5 + 'label -1 41\n', v5 + 'label +1 41\n',
        v5 + 'label 1x 41\n', v5 + 'label  41\n',
        v5 + 'label 0 41\nlabel 0 41\n', v5 + 'label 0 41\nlabel 0 42\n', v5 + 'label 1 41\nlabel 0 42\n',
        eleven + 'label 10 41\nlabel 9 42\n', eleven + 'label 11 41\n',
        # bad encodings and over-long labels
        v5 + 'label 0\n', v5 + 'label 0 \n', v5 + 'label 0 4\n', v5 + 'label 0 414\n', v5 + 'label 0 4A\n',
        v5 + 'label 0 4g\n', v5 + 'label 0 0x41\n', v5 + 'label 0 %41\n', v5 + 'label 0 Jump\n',
        v5 + 'label 0 1f\n', v5 + 'label 0 7f\n', v5 + 'label 0 0a\n', v5 + 'label 0 0d\n', v5 + 'label 0 00\n',
        v5 + 'label 0 09\n', v5 + 'label 0 80\n', v5 + 'label 0 c3a9\n', v5 + 'label 0 ff\n', v5 + 'label 0 411b\n',
        v5 + 'label 0 ' + '41' * 13 + '\n', v5 + 'label 0 ' + '41' * 12 + '4\n', v5 + 'label 0 ' + '41' * 64 + '\n',
        v5 + 'label 0 41 \n', v5 + 'label 0 41 42\n', v5 + 'label  0 41\n', v5 + 'label 0  41\n',
        v5 + 'label\t0 41\n', v5 + 'label 0\t41\n', v5 + ' label 0 41\n', v5 + 'label 0 41\r\n', v5 + 'label 0 41',
        v5 + 'LABEL 0 41\n', v5 + 'name 0 41\n', v5 + 'label 0 41\nEND\n', v5 + 'label 0 41\nBEGIN\n',
        v5 + 'label 0 41\n\n', v5 + 'label 0 4\u00e9\n', v5 + 'label 0 41\x7f\n',
        full + ''.join(f'label {n} ' + '7e' * 12 + '\n' for n in range(64)) + 'label 64 41\n',
        full + 'hints 10\n' + ' ' * 16384,
    )
    generator = random.Random(5)
    seeds = [text for text in good if len(text) < 2000]
    mutated = []
    for index in range(600):
        text = generator.choice(seeds)
        # The header is left alone (the probe is bound to one package); most
        # changes land after the first row, where the new lines are.
        first = text.index('\n') + 1
        tail = text.index('\n', first)
        choice = index % 6
        if choice < 3:
            at = generator.randrange(tail if index % 5 else first, len(text))
            replacement = generator.choice('0123456789abcdefg lh\n\r\tAZ~-')
            text = (text[:at] + replacement + text[at + 1:] if choice == 0 else
                    text[:at] + text[at + 1:] if choice == 1 else text[:at] + text[at] + text[at:])
        else:
            lines = text.splitlines(keepends=True)
            at = generator.randrange(1, len(lines))
            if choice == 3:
                del lines[at]
            elif choice == 4:
                lines.insert(at, lines[at])
            else:
                lines.insert(generator.randrange(1, len(lines)), lines.pop(at))
            text = ''.join(lines)
        mutated.append(text)
    return good, bad, mutated


def understood(text):
    """The opacity and labels the Python parser reports, in the probe's format."""
    result = worker.parse_keymaps('BEGIN\n' + text + 'END\n', 'r-one')
    if result['invalid_count'] or len(result['profiles']) != 1:
        return None
    profile = result['profiles'][0]
    return f"hints {profile['hint_opacity']}\n" + ''.join(
        f"label {index} {binding['label']}\n" for index, binding in enumerate(profile['bindings']) if binding['label'])


LEGACY_VALID = (
    'ANVIL_KEYMAP 1 r-one com.game.test 1\n30 100 200 1\n',
    'ANVIL_KEYMAP\t1 r-one com.game.test 1\r\n000000000000030 100 200 1\r\n',
    'ANVIL_KEYMAP 2 r-one com.game.test 1\n30 100 200 0 4 500 500 250 3\n',
    'ANVIL_KEYMAP 3 r-one com.game.test 1\n30 100 200 0 4 500 500 250 3 0 0 0 0 0 0 0 0 0 0\n',
)


def compare(probe, text):
    native = subprocess.run([str(probe)], input=text.encode(), check=False,
                            capture_output=True, timeout=5)
    if native.returncode not in (0, 1):
        raise RuntimeError(f'Native probe failed ({native.returncode}): {native.stderr!r}')
    result = worker.parse_keymaps('BEGIN\n' + text + 'END\n', 'r-one')
    python_accepts = result['invalid_count'] == 0 and len(result['profiles']) == 1
    return native.returncode == 0, python_accepts


def main():
    corpus = v4_corpus()
    if len(corpus) != 1606:
        raise RuntimeError('The deterministic V4 corpus size changed')
    failures = []
    accepted = 0
    with tempfile.TemporaryDirectory(prefix='anvil-keymap-codec-') as directory:
        probe = Path(directory) / 'keymap-codec-probe'
        subprocess.run(['cc', '-Wall', '-Wextra', '-Werror',
                        str(ROOT / 'tests/keymap-codec-probe.c'),
                        str(ROOT / 'native/ime/text-state.c'), '-ldl', '-pthread',
                        '-o', str(probe)], check=True)
        for index, text in enumerate(corpus):
            native, python = compare(probe, text)
            accepted += int(native)
            if native != python:
                failures.append(f'V4 case {index}: native={native}, python={python}, profile={text!r}')
        print(f'Compared {len(corpus)} deterministic V4 profiles; {len(failures)} divergences '
              f'({accepted} accepted, {len(corpus) - accepted} rejected)')
        zooms = zoom_corpus()
        if len(zooms) != 410:
            raise RuntimeError('The deterministic Zoom corpus size changed')
        zoom_accepted = 0
        for index, text in enumerate(zooms):
            native, python = compare(probe, text)
            zoom_accepted += int(native)
            if native != python:
                failures.append(f'Zoom case {index}: native={native}, python={python}, profile={text!r}')
        for index, expected in zip(range(400, 410), (True, True, False, False, True, True, True, False, False, False)):
            if compare(probe, zooms[index]) != (expected, expected):
                failures.append(f'Zoom case {index}: expected accepted={expected}, profile={zooms[index]!r}')
        print(f'Compared {len(zooms)} deterministic Zoom profiles '
              f'({zoom_accepted} accepted, {len(zooms) - zoom_accepted} rejected)')
        good, bad, mutated = label_corpus()
        if (len(good), len(bad), len(mutated)) != (18, 95, 600):
            raise RuntimeError('The deterministic label corpus size changed')
        label_accepted = 0
        for name, cases, expected in (('valid', good, True), ('invalid', bad, False), ('mutated', mutated, None)):
            for index, text in enumerate(cases):
                native = subprocess.run([str(probe)], input=text.encode(), check=False, capture_output=True, timeout=5)
                if native.returncode not in (0, 1):
                    raise RuntimeError(f'Native probe failed ({native.returncode}): {native.stderr!r}')
                python = understood(text)
                label_accepted += int(native.returncode == 0)
                if (native.returncode == 0) != (python is not None) or (expected is not None and (python is not None) != expected):
                    failures.append(f'Label {name} case {index}: native={native.returncode == 0}, '
                                    f'python={python is not None}, expected={expected}, profile={text!r}')
                # Both parsers must also read the same labels and opacity.
                elif python is not None and native.stdout.decode() != python:
                    failures.append(f'Label {name} case {index}: native read {native.stdout!r}, python read {python!r}')
        total = len(good) + len(bad) + len(mutated)
        print(f'Compared {total} deterministic V5 label and opacity profiles '
              f'({label_accepted} accepted, {total - label_accepted} rejected)')
        for index, text in enumerate(LEGACY_VALID):
            native, python = compare(probe, text)
            if not native or not python:
                failures.append(f'Legacy case {index}: native={native}, python={python}, profile={text!r}')
        print(f'Checked {len(LEGACY_VALID)} valid legacy V1/V2/V3 fixtures')
    for failure in failures[:12]:
        print(failure)
    if failures:
        raise SystemExit(1)
    print('Host keymap codec parity: PASS')


if __name__ == '__main__':
    main()
