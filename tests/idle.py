#!/usr/bin/env python3
# idle.py <ghost-prefs> <firefox>: the service for sleeping tabs does not run at all while the browser is closed, wakes up when it starts and rests again after it was closed.
import os, shutil, signal, subprocess, sys, tempfile, time
app, ff = sys.argv[1:3]
home = tempfile.mkdtemp(prefix='gp-idle.'); prof = home + '/.config/mozilla/firefox/i.default'; os.makedirs(prof)
open(prof + '/../profiles.ini', 'w').write('[Profile0]\nName=i\nIsRelative=1\nPath=i.default\n')
open(prof + '/compatibility.ini', 'w').write('[Compatibility]\nLastVersion=153.8.0_1/1\nLastPlatformDir=%s\n' % os.path.dirname(ff))
env = dict(os.environ, HOME=home, XDG_CONFIG_HOME=home + '/.config', XDG_DATA_HOME=home + '/.local/share', XDG_CACHE_HOME=home + '/.cache', MOZ_HEADLESS='1', GHOST_PREFS_AFTER='100000')
env.pop('DBUS_SESSION_BUS_ADDRESS', None)
def state(p):
    s = dict(l.split(':', 1) for l in open('/proc/%d/status' % p)); f = open('/proc/%d/stat' % p).read().split(')')[1].split()
    return int(s['voluntary_ctxt_switches']) + int(s['nonvoluntary_ctxt_switches']), int(f[11]) + int(f[12])
def wakes(p, sec): a = state(p); time.sleep(sec); b = state(p); return b[0] - a[0]
def until(f, sec):
    t = time.time()
    while time.time() - t < sec:
        if f(): return round(time.time() - t, 1)
        time.sleep(.2)
s = subprocess.Popen([app, '--sleep-tabs'], env=env); bad = []
try:
    time.sleep(2); closed = wakes(s.pid, 20)
    if closed: bad.append('runs while the browser is closed')
    a = state(s.pid)[0]; b = subprocess.Popen([ff, '--no-remote', '--profile', prof, 'about:blank'], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    woke = until(lambda: state(s.pid)[0] > a, 25)
    if woke is None: bad.append('does not notice the start')
    time.sleep(10); b.send_signal(signal.SIGTERM); b.wait(30)
    time.sleep(65); after = wakes(s.pid, 20)
    if after: bad.append('still runs after the browser was closed')
    print('service at rest:', 'BAD ' + ', '.join(bad) if bad else 'PASS', '| woken up while closed %d times in 20 s, start noticed after %s s, after closing %d times in 20 s' % (closed, woke, after))
finally:
    s.kill(); s.wait(); shutil.rmtree(home, ignore_errors=True)
