"""Checks the text tables of every language against the English ones: the
launcher's (runtime/launcher_<code>.c), the overlay's (runtime/overlay.c)
and the patches' (patches/s2/lang_<code>.c). A text that takes other printf
arguments (it would crash) or that English does not have stops the build. A
text a language lacks is only listed, and only when another language words
it differently: the English one is shown until somebody translates it, and
names written the same way everywhere ("FM") stay in the English table alone.

    python3 tools/check_texts.py

Run it from the checkout; make runs it before it compiles the texts."""
import glob
import re
import sys

TABLE = re.compile(r'const char \*const (\w+)_([a-z]{2})\[\w+\] = \{\n(.*?)\n\};', re.S)
ENTRY = re.compile(r'\[(\w+)\]\s*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+)')
PIECE = re.compile(r'"((?:[^"\\]|\\.)*)"')
# %% takes no argument, so it may come and go with the wording
ARGUMENT = re.compile(r'%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?[a-zA-Z]')


def arguments(text):
    return ARGUMENT.findall(text.replace('%%', ''))


# family ("launcher", "ov", "lang") -> language -> (file, texts)
families = {}
for path in sorted(glob.glob('runtime/*.c') + glob.glob('patches/s2/*.c')):
    for family, code, body in TABLE.findall(open(path, encoding='utf-8').read()):
        texts = {key: ''.join(PIECE.findall(value)) for key, value in ENTRY.findall(body)}
        families.setdefault(family, {})[code] = (path, texts)

problems, untranslated = [], []
for family, tables in sorted(families.items()):
    if 'en' not in tables:
        problems.append(f'{family}: no English table')
        continue
    english = tables['en'][1]
    translated = {key for code, (_, texts) in tables.items() if code != 'en'
                  for key, text in texts.items() if text != english.get(key)}
    for code, (path, texts) in sorted(tables.items()):
        if code == 'en':
            continue
        for key, text in english.items():
            if key not in texts:
                if key in translated:
                    untranslated.append(f'{path}: {key} is not in {family}_{code} yet')
            elif arguments(texts[key]) != arguments(text):
                problems.append(f'{path}: {key} in {family}_{code} takes {arguments(texts[key])}, '
                                f'English takes {arguments(text)}')
        problems += [f'{path}: {key} of {family}_{code} is not in {family}_en' for key in texts if key not in english]

if untranslated:
    print('\n'.join(untranslated), file=sys.stderr)
if problems:
    sys.exit('\n'.join(problems))
