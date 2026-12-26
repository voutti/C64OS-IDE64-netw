#!/usr/bin/env python3
"""Check a CNP server the way C64 OS uses it.
   check.py [host] [login-file]   needs the file written by setup.sh"""
import functools, os, socket, sys, time
host = sys.argv[1] if len(sys.argv) > 1 else '127.0.0.1'
path = sys.argv[2] if len(sys.argv) > 2 else os.path.expanduser('~/.config/cnp-server/login')
login = dict(l.strip().split(': ', 1) for l in open(path) if ': ' in l)
bad = 0

def xor(b): return functools.reduce(lambda a, c: a ^ c, b, 0)
def pkt(t, port, d): return bytes([ord(t), port, len(d) & 255, xor(d)]) + d
def connect(user, pw):
    s = socket.create_connection((host, 6400), 5); s.settimeout(8)
    s.sendall(user.encode() + b'\r' + pw.encode() + b'\r'); return s
def need(s, n):
    b = b''
    while len(b) < n:
        c = s.recv(n - len(b))
        if not c: raise EOFError
        b += c
    return b
def recv(s):
    t = need(s, 1).decode()
    if t != 'D': return t, need(s, 1)[0], b''
    port, size, csum = need(s, 3); d = need(s, size or 256)
    assert xor(d) == csum, 'checksum'
    return t, port, d
def show(name, ok):
    global bad; bad += not ok; print('%-34s %s' % (name, 'ok' if ok else 'FAILED'))

try: recv(connect(login['username'], 'wrong')); show('wrong password refused', False)
except (EOFError, ConnectionResetError): show('wrong password refused', True)
s = connect(login['username'], login['password'])
time.sleep(1)   # the server drops requests that arrive before it has checked the login
s.sendall(pkt('O', 9, b'example.com:80')); show('login and open example.com:80', recv(s)[0] == 'A')
s.sendall(pkt('D', 9, b'GET / HTTP/1.0\r\nHost: example.com\r\n\r\n')); show('request accepted', recv(s)[0] == 'A')
page = b''
while True:
    t, port, d = recv(s)
    if t != 'D': break
    page += d; s.sendall(b'A\x09')
show('page received (%d bytes), then close' % len(page), t == 'C' and b'Example Domain' in page)
s.sendall(b'A\x09')
s.sendall(pkt('O', 10, b'no-such-host.invalid:80')); show('unknown host reported', recv(s)[0] in 'CT')
sys.exit(bad > 0)
