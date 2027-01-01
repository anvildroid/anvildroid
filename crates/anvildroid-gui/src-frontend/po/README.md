# Translations

The interface is written in English. Each other language is one gettext file
here: `vi.po` for Vietnamese, `de.po` for German, `pt_BR.po` for Brazilian
Portuguese. Text without a translation stays in English, so a file can be
finished a little at a time.

## Translate

Open the `.po` file in Poedit, Lokalize, GNOME Translation Editor or a text
editor, and fill in `msgstr`:

    msgid "Cannot open %s: %s"
    msgstr "Không mở được %s: %s"

- `%s` stands for a name or a value. Keep every `%s`. To change their order,
  number them: `%2$s … %1$s`.
- Keep `…` and the punctuation at the end as in the English text.
- Some messages are parts of one sentence that has a link or a file name in the
  middle ("under", "and"). Read the neighbouring messages before translating.
- An entry marked `fuzzy` is not used until the mark is removed.
- Do not translate AnvilDroid, Waydroid or Android.

## Add a language

1. Add its code on a new line in `LINGUAS`.
2. Run `python3 scripts/update-po.py`. It creates the `.po` file.
3. Translate, then choose the language in Settings → Appearance → Language.

## After the interface text changes

Run `python3 scripts/update-po.py`. It rewrites `anvildroid.pot` from the
source and merges the new text into every `.po` file. It needs the gettext
tools (`msgmerge`, `msginit`). `node --test tests/test_i18n.cjs` fails when
this step was forgotten.

## How it works

`i18n.js` reads the `.po` file directly; there is no build step and no `.mo`
file. It translates text in the page after it is drawn, so the page code keeps
plain English strings. Text from Android or from the user (app names, logs,
paths) is left alone: mark such an element with `translate="no"`.

Not translated yet: messages that come from the controller service, text in the
Android window (menus, controls editor), and the launcher in the app menu.
