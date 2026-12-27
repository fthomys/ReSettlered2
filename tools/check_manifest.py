"""Checks recomplauncher.json, which RecompLauncher reads out of a release
(docs/launcher.md, RecompLauncher), against the code it describes: every
patch of runtime/patchlist.h with its default, its values and its parent,
and the folder each version of config/ saves in. A patch missing there
would be one that players of RecompLauncher cannot switch.

    python3 tools/check_manifest.py

Run it from the checkout; make tcc runs it."""
import glob
import json
import re
import sys

PATCH = re.compile(r'\[(P_\w+)\] = \{"(\w+)", \w+, (\w+), (\d+), (\d+), \{([\d, ]+)\}')

manifest = json.load(open('recomplauncher.json', encoding='utf-8'))
settings = {s['id']: s for s in manifest['settings']}
patches = PATCH.findall(open('runtime/patchlist.h', encoding='utf-8').read())
keys = {name: key for name, key, *_ in patches}
problems = [] if patches else ['no patches found in runtime/patchlist.h']

for name, key, parent, fallback, count, values in patches:
    s = settings.get(key)
    if not s:
        problems.append(f'{key} ({name}) is missing')
        continue
    wanted = values.replace(' ', '').split(',')[:int(count)] or ['0', '1']
    offered = [c['set'].get(key) for c in s['choices']]
    if sorted(wanted) != sorted(offered):
        problems.append(f'{key} offers {offered}, {name} has {wanted}')
    if s['defaults'] != {key: fallback}:
        problems.append(f'{key} defaults to {s["defaults"]}, {name} to {fallback}')
    if s.get('when') != ({keys[parent]: '1'} if parent in keys else None):
        problems.append(f'{key} applies when {s.get("when")}, the parent of {name} is {parent}')

saves = []
for path in sorted(glob.glob('config/*.json')):
    user = json.load(open(path, encoding='utf-8'))['user_data']
    saves.append(f'{user["dir"]}/{user["save"]}')
for field, start in ('saves', '{data}/'), ('android_saves', '{storage}/Documents/ReSettlered2/'):
    if sorted(manifest[field]) != sorted(start + s for s in saves):
        problems.append(f'{field} is {manifest[field]}, the configs save in {saves}')

if problems:
    sys.exit('\n'.join('recomplauncher.json: ' + p for p in problems))
