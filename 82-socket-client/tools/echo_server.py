import socket
import sys

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 7000

srv = socket.socket()
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("0.0.0.0", PORT))
srv.listen(4)
print("echo_server: listening on 0.0.0.0:%d" % PORT, flush=True)

while True:
    conn, addr = srv.accept()
    print("echo_server: accepted %s:%d" % addr, flush=True)
    while True:
        data = conn.recv(4096)
        if not data:
            break
        conn.sendall(data)
    print("echo_server: closed", flush=True)
    conn.close()
