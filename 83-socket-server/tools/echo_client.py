import socket
import sys
import time

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 7001


def connect():
    deadline = time.time() + 60
    while True:
        s = socket.socket()
        try:
            s.connect(("127.0.0.1", PORT))
            s.settimeout(30)
            return s
        except OSError:
            s.close()
            if time.time() > deadline:
                raise
            time.sleep(0.5)


s = connect()
print("echo_client: connected %s:%d" % s.getsockname(), flush=True)
s.sendall(b"hello server\n")
print("echo_client: recv %r" % s.recv(64), flush=True)
s.close()
