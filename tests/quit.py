#!/usr/bin/env python3
# quit.py <port>: closes a browser that was started with --marionette, the same way as Ctrl+Q does.
import socket, sys
s = socket.create_connection(('127.0.0.1', int(sys.argv[1])), 20); s.settimeout(20)
def answer():
    n = b''
    while not n.endswith(b':'): n += s.recv(1)
    n, b = int(n[:-1]), b''
    while len(b) < n: b += s.recv(n - len(b))
    return b.decode()
def ask(t): b = t.encode(); s.sendall(b'%d:' % len(b) + b); return answer()
answer(); ask('[0,1,"WebDriver:NewSession",{}]'); print(ask('[0,2,"Marionette:Quit",{"flags":["eAttemptQuit"]}]'))
