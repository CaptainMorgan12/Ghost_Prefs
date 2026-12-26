#!/usr/bin/env python3
"""new.py <ghost-prefs> <all settings: name, type, default>: does the comparison find new settings? Every 5th setting of our list is taken out of the list and out of the known names;
the rest of the browser stays the same. A good comparison shows them again, with the right value, in the right topic. No browser needed."""
import os, subprocess, sys, tempfile, shutil
exe, allf = map(os.path.abspath, sys.argv[1:3]); data = os.path.abspath(os.path.dirname(__file__) + '/../data')
rows = [l for l in open(data + '/settings.tsv')]; L = [l.rstrip('\n').split('\t') for l in rows if not l.startswith('#')]; full = {l[6] for l in L if l[10] and l[9] != 'show'}
scan = [l.rstrip('\n').split('\t') for l in open(allf)]; scan = [l for l in scan if len(l) > 2]
found = right = topic = total = 0; missed = []; extra = 0; bad = 0; T3 = {t: dict(out=0, found=0, proposed=0, written=0) for t in ('bool', 'string', 'int')}
def run(env, *a):          # never without a command: that would open the window
    return subprocess.run([exe, *(a or ('--status',))], env=env, capture_output=True, text=True, timeout=60)
for k in range(5):
    out = {l[6]: l for i, l in enumerate(x for x in L if x[10] and x[6] in full) if i % 5 == k}
    T = tempfile.mkdtemp(prefix='gpnew.'); d = T + '/data'; p = T + '/.mozilla/firefox/a.b'; os.makedirs(d); os.makedirs(p); os.makedirs(T + '/.local/share/ghost-prefs')
    open(d + '/settings.tsv', 'w').writelines(r for r in rows if r.startswith('#') or r.split('\t')[6] not in out); open(d + '/known.tsv', 'w').writelines(r for r in open(data + '/known.tsv') if r.split('\t')[0] not in out)
    shutil.copy(data + '/protected.tsv', d)
    open(p + '/../profiles.ini', 'w').write('[Profile0]\nName=a\nIsRelative=1\nPath=a.b\n'); open(p + '/compatibility.ini', 'w').write('LastVersion=1_1/1\nLastPlatformDir=/x\n'); open(p + '/prefs.js', 'w').write('')
    env = dict({k: v for k, v in os.environ.items() if k not in ('DISPLAY', 'WAYLAND_DISPLAY')}, QT_QPA_PLATFORM='offscreen', HOME=T, XDG_CONFIG_HOME=T + '/.config', XDG_DATA_HOME=T + '/.local/share', GHOST_PREFS_DATA=d)
    open(T + '/.local/share/ghost-prefs/scan-Firefox-1-1_1.tsv', 'w').writelines('\t'.join([l[0], l[1], '' if l[2] == '"?"' else l[2], '']) + '\n' for l in scan)
    r = run(env, '--new').stdout; got = {l[5:].split('\t')[0]: l.split('\t') for l in r.splitlines() if l.startswith('new: ')}
    total += len(out); extra += len(set(got) - set(out))
    for n, l in out.items():
        t = T3[l[7]]; t['out'] += 1; t['found'] += n in got; t['proposed'] += n in got and got[n][1].split(' -> ')[1] == l[8]
        if n not in got: missed.append(n); continue
        found += 1; right += got[n][1].split(' -> ')[1] == l[8]; topic += got[n][2] == l[1]
        if got[n][1].split(' -> ')[1] not in (l[8], '?'): print('other value:', n, got[n][1], 'list:', l[8])
    mine = [n for n in out if n in got]
    run(env, '--override'); w = open(p + '/user.js').read() + open(p + '/prefs.js').read(); undecided = [n for n in got if '"%s"' % n in w]     # nothing without a decision
    if undecided: bad += 1; print('BAD: written without a decision', undecided)
    run(env, '--revert')
    if not mine: bad += 1; print('BAD: nothing found again'); shutil.rmtree(T); continue
    if mine[1:]:                                    # ignored: not written, not asked again, no line in the app
        run(env, '--ignore', mine[-1]); run(env, '--override'); w = open(p + '/user.js').read() + open(p + '/prefs.js').read()
        if '"%s"' % mine[-1] in w or mine[-1] + '\t' in run(env, '--new').stdout or 'own:' + mine[-1] in run(env, '--status').stdout: bad += 1; print('BAD: ignored one came back', mine[-1])
        run(env, '--revert'); mine.pop()
    for n in mine:                                  # wrong kinds of value must be refused, whatever the type
        for w in {'bool': ['1', '"true"', 'yes'], 'int': ['true', '"5"', '1.5', '5x'], 'string': ['blocked', 'true', '"open', 'a"b']}[out[n][7]]:
            if run(env, '--take', n + '=' + w).returncode == 0: bad += 1; print('BAD: wrong value accepted', n, w)
    r = run(env, *[a for n in mine for a in ('--take', n + '=' + out[n][8])]); st = run(env, '--status').stdout; left = run(env, '--new').stdout
    for n in mine:
        if 'own:' + n not in st or n + '\t' in left: bad += 1; print('BAD: decision not kept', n, r.stderr)
    run(env, '--override', *['own:' + n for n in mine]); u = open(p + '/user.js').read().splitlines()
    for n in mine:
        if 'user_pref("%s", %s);' % (n, out[n][8]) in u: T3[out[n][7]]['written'] += 1
        else: bad += 1; print('BAD: not written as it should be', n, [x for x in u if n in x])
    run(env, '--revert')
    if os.path.exists(p + '/user.js') or open(p + '/prefs.js').read(): bad += 1; print('BAD: not everything taken back')
    shutil.rmtree(T)
T = tempfile.mkdtemp(prefix='gpnew.'); d = T + '/data'; p = T + '/.mozilla/firefox/a.b'; os.makedirs(p); os.makedirs(T + '/.local/share/ghost-prefs'); shutil.copytree(data, d)
open(d + '/known.tsv', 'w').write('# nothing known\n'); open(p + '/../profiles.ini', 'w').write('[Profile0]\nName=a\nIsRelative=1\nPath=a.b\n'); open(p + '/compatibility.ini', 'w').write('LastVersion=1_1/1\nLastPlatformDir=/x\n'); open(p + '/prefs.js', 'w').write('')
env.update(HOME=T, XDG_CONFIG_HOME=T + '/.config', XDG_DATA_HOME=T + '/.local/share', GHOST_PREFS_DATA=d); open(T + '/.local/share/ghost-prefs/scan-Firefox-1-1_1.tsv', 'w').writelines('\t'.join([l[0], l[1], '' if l[2] == '"?"' else l[2], '']) + '\n' for l in scan)
n = run(env, '--new').stdout.count('new: '); m = run(env, '--new', '--all').stdout.count('new: '); shutil.rmtree(T); print('how much would be shown if every setting were new: %d of %d (%d %%)' % (n, m, 100 * n / max(1, m)))
print('taken out %d, found again %d, proposed value right %d, topic right %d; other settings shown by mistake %d' % (total, found, right, topic, extra)); print('missed:', ' '.join(missed))
for t, x in T3.items(): print('%-7s taken out %3d, found again %3d, right value proposed %3d, written correctly %3d' % (t, x['out'], x['found'], x['proposed'], x['written']))
print('RESULT', 'PASS' if not bad else '%d BAD' % bad); sys.exit(bool(bad))
