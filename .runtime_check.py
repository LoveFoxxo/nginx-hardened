from pathlib import Path
import shutil
import socket
import subprocess
import time

root = Path(__file__).resolve().parent
prefix = root / '.runtime-test'
if prefix.exists():
    shutil.rmtree(prefix)
shutil.copytree(root / 'build' / 'install', prefix)
config = '''daemon off;
master_process off;
worker_processes 1;
pid logs/nginx.pid;
error_log logs/error.log info;
events { worker_connections 64; }
http {
    include mime.types;
    default_type text/html;
    access_log logs/access.log;
    server {
        listen 127.0.0.1:18085;
        http2 on;
        root html;
    }
}
'''
(prefix / 'conf' / 'nginx.conf').write_text(config, encoding='ascii')
exe = prefix / 'sbin' / 'nginx.exe'
proc = subprocess.Popen([str(exe), '-p', str(prefix) + '/'],
                        cwd=prefix, stdout=subprocess.PIPE,
                        stderr=subprocess.PIPE)

def recv_frame(sock):
    header = b''
    while len(header) < 9:
        chunk = sock.recv(9 - len(header))
        if not chunk:
            raise RuntimeError('truncated HTTP/2 frame header')
        header += chunk
    length = int.from_bytes(header[:3], 'big')
    payload = b''
    while len(payload) < length:
        chunk = sock.recv(length - len(payload))
        if not chunk:
            raise RuntimeError('truncated HTTP/2 frame payload')
        payload += chunk
    return header[3], header[4], int.from_bytes(header[5:9], 'big'), payload

try:
    deadline = time.monotonic() + 10
    while True:
        if proc.poll() is not None:
            out, err = proc.communicate()
            raise RuntimeError(f'nginx exited: {proc.returncode}: {err!r}')
        try:
            with socket.create_connection(('127.0.0.1', 18085), timeout=1):
                break
        except OSError:
            if time.monotonic() >= deadline:
                raise
            time.sleep(0.05)

    with socket.create_connection(('127.0.0.1', 18085), timeout=3) as sock:
        sock.sendall(b'GET / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n')
        response = b''
        while True:
            chunk = sock.recv(65536)
            if not chunk:
                break
            response += chunk
        if not response.startswith(b'HTTP/1.1 200'):
            raise RuntimeError(f'unexpected HTTP/1.1 response: {response[:200]!r}')

    with socket.create_connection(('127.0.0.1', 18085), timeout=3) as sock:
        sock.sendall(b'PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n'
                     + b'\x00\x00\x00\x04\x00\x00\x00\x00\x00')
        frame_type, flags, sid, payload = recv_frame(sock)
        if frame_type != 4 or sid != 0 or len(payload) % 6:
            raise RuntimeError('invalid server HTTP/2 SETTINGS frame')
        block = b'\x82\x86\x84\x01\x09localhost'
        header = (len(block).to_bytes(3, 'big') + b'\x01\x05'
                  + (1).to_bytes(4, 'big'))
        sock.sendall(header + block
                     + b'\x00\x00\x00\x04\x01\x00\x00\x00\x00')
        for _ in range(20):
            frame_type, flags, sid, payload = recv_frame(sock)
            if frame_type == 1 and sid == 1:
                break
        else:
            raise RuntimeError('no HTTP/2 HEADERS response')
    print('HTTP/1.1 200 and HTTP/2 SETTINGS/HEADERS checks passed')
finally:
    if proc.poll() is None:
        subprocess.run([str(exe), '-p', str(prefix) + '/', '-s', 'quit'],
                       cwd=prefix, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                       timeout=5)
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=5)
    access = prefix / 'logs' / 'access.log'
    if not access.is_file() or b'GET / HTTP/' not in access.read_bytes():
        raise RuntimeError('access log was not written')
