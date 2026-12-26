#!/usr/bin/env python3
# search.py <ghost-prefs>: words a person would type, and the line that has to be among the first ones.
import os, subprocess, sys
WANT = [('crash submit', 'crash-reports', 1), ('crash report', 'crash-reports', 1), ('crash reporter', 'crash-reports', 1), ('crash sumbit', 'crash-reports', 1), ('CRASH', 'crash-reports', 1), ('crash banana', None, 0), ('refresh cookie', None, 0),
        ('pasword', 'signon.autofillForms', 3), ('autofill password', 'signon.autofillForms', 1), ('geolocaton', 'permissions.default.geo', 1), ('location', 'permissions.default.geo', 1), ('ads', 'start-page', 1), ('news start page', 'start-page', 1),
        ('microphone', 'microphone', 1), ('battery', 'battery', 1), ('sensors', 'motion', 1), ('controller', 'gamepad', 1), ('right click', 'context-menu', 1), ('copy paste', 'clipboard-events', 1), ('webrtc', 'webrtc', 2), ('camera', 'camera', 1), ('credit card', 'fill-cards', 1), ('fingerprinting', 'privacy.fingerprintingProtection', 2), ('turn off speech recognition', 'speech-input', 1), ('wifi', 'connection-tests', 1), ('Wi-Fi login', 'connection-tests', 1), ('third party cookies', 'iso-cookies', 3), ('tracker', 'strict', 2),
        ('pdf javascript', 'pdfjs.enableScripting', 1), ('duckduckgo', 'browser.search.suggest.enabled', 2), ('netflix', 'media.gmp-widevinecdm.allow-chromium-update', 1), ('dns', 'network.trr.mode', 1), ('ai', 'ai', 1), ('telemetrie', 'telemetry', 1),
        ('browser.ml.chat', 'browser.ml.chat.enabled', 2), ('app.shield', 'studies', 1), ('unsubmittedCheck', 'crash-reports', 1), ('notifications', 'permissions.default.desktop-notification', 2), ('xyzzyq', None, 0), ('', None, 0)]
bad = 0
for ask, line, top in WANT:
    o = subprocess.run([sys.argv[1], '--search', '--', *ask.split()], capture_output=True, text=True, env={**os.environ, 'GHOST_PREFS_DATA': os.path.dirname(os.path.abspath(__file__)) + '/../data'}).stdout
    ids = [x.split('\t')[0] for x in o.splitlines() if '\t' in x]
    if (line not in ids[:top]) if line else ids: bad += 1; print('BAD  search', repr(ask), 'expected', line, 'got', ids[:4])
print('search:', 'BAD' if bad else 'PASS', len(WANT), 'questions')
