#!/usr/bin/env python3
# tabs.py <sessionstore file>: addresses of the open tabs, the one in front marked with *.
import json, sys
def lz4(b):
    o=bytearray(); i=12
    while i<len(b):
        t=b[i]; i+=1; n=t>>4
        if n==15:
            while True:
                x=b[i]; i+=1; n+=x
                if x!=255: break
        o+=b[i:i+n]; i+=n
        if i>=len(b): break
        d=b[i]|b[i+1]<<8; i+=2; m=t&15
        if m==15:
            while True:
                x=b[i]; i+=1; m+=x
                if x!=255: break
        for _ in range(m+4): o.append(o[-d])
    return o
for w in json.loads(lz4(open(sys.argv[1], 'rb').read()))['windows']:
    for i, t in enumerate(w['tabs']): print(('* ' if i + 1 == w.get('selected') else '  ') + (t['entries'][-1]['url'] if t['entries'] else '-'))
