# 83 — socket server

**목표**: 수동 open 경로. `bind`/`listen`/`accept`/`accept4`/`setsockopt(SO_REUSEADDR)`를 추가하고, `accept` 대기를 82의 `tcp_wait` 패턴(wait queue + `thread_park`)으로 블로킹한다. 게스트 echo 서버(`user/echo_server.c`)가 7001번 포트에서 듣고, 호스트 파이썬 echo 클라이언트(`tools/echo_client.py`)가 QEMU user 네트워크 포트 포워딩(`hostfwd=tcp::7001-:7001`)으로 붙어 검증한다. 이 단계가 프로젝트의 마지막 단계다. UDP 소켓(`SOCK_DGRAM`), DNS, `poll`/`select`, busybox `nc`/`wget`은 범위 밖.

## 1) TCP 쪽 변경 (`boot/tcp.c`, `boot/tcp.h`)

- **리스너가 accept 큐를 가진다.** 기존 `tcp_listener_t`는 포트와 콜백만 들고 있었다. 이제 `backlog`, 고정 크기 원형 큐(`queue[TCP_BACKLOG_MAX=4]`, `head`, `count`), `wait_queue_t wait`를 갖는다. 콜백 방식(`tcp_listen(port, handler)`)은 호출하는 곳이 없어 없앴고 `tcp_listen(port, backlog)`가 `tcp_listener_t *`(0이면 실패 — 같은 포트 중복이거나 슬롯 4개 소진)를 돌려준다. `backlog`는 1~4로 자른다(리눅스의 `listen` 백로그와 같은 역할이지만 큐가 고정 배열이라 상한이 있다).
- **큐에 들어가는 시점은 3-way handshake 완료(`SYN_RECEIVED → ESTABLISHED`)다.** `tcp_rx_syn_received`가 `tcp_listener_enqueue`를 불러 그 연결을 리스너 큐에 넣고 `held = 1`을 걸고 대기자를 깨운다. 리눅스에서 완료된 연결이 accept 큐(`icsk_accept_queue`)로 옮겨지는 순서와 같다. `SYN_RECEIVED` 중에 RST로 닫힌 연결은 `held`가 없어 슬롯이 그대로 재사용된다.
- **백로그 초과는 SYN 단계에서 거른다.** `tcp_rx_listen`이 (큐에 쌓인 연결 수 + 같은 포트의 `SYN_RECEIVED` 수)가 `backlog` 이상이면 SYN을 조용히 버린다(리눅스도 accept 큐가 차면 SYN을 버린다). 이렇게 막아 두므로 `ESTABLISHED`가 됐을 때 큐 자리는 항상 있다. 그래도 리스너가 그 사이 닫혔다면 `tcp_abort`가 RST를 보내고 슬롯을 `CLOSED`로 돌린다.
- **새 함수 5개**:
  - `tcp_accept(listener)`: 큐 앞에서 `tcp_conn_t *`를 꺼낸다(비었으면 0). 꺼낸 연결은 이미 `held`라 소켓이 곧바로 소유한다.
  - `tcp_wait_acceptable(listener)`: 큐가 비지 않았거나 리스너가 닫힐 때까지 `cli` 상태에서 검사 → `wq_add` → `thread_park`(82의 `tcp_wait`와 같은 lost-wakeup 방지 패턴). 반환 0=큐에 연결 있음, -1=리스너가 닫힘.
  - `tcp_unlisten(listener)`: 리스너를 비활성화하고, 아직 accept되지 않은 연결은 `tcp_close` + `tcp_release`로 정리하며, 대기 중인 스레드를 깨운다.
  - `tcp_port_in_use(port)`: `CLOSED`가 아닌 연결이 그 로컬 포트를 쓰고 있는지(`TIME_WAIT`·`FIN_WAIT`·`ESTABLISHED` 포함). `bind`의 `EADDRINUSE` 판정에 쓴다.

## 2) 소켓 백엔드 (`boot/socket.c`, `boot/socket.h`)

- `socket_t`에 `listener`, `bound`, `reuse`, `port`, `addr[4]`가 늘었다. 슬롯 확보 부분을 `socket_alloc`으로 빼서 `socket_create`와 `socket_accept`가 같이 쓴다(accept가 만드는 소켓도 같은 8칸 풀에서 나온다).

| 호출 | 83 동작 | 리눅스 대응 |
|------|---------|-------------|
| `bind` | `addrlen < 16` → `EINVAL`, `family != AF_INET` → `EAFNOSUPPORT`, 이미 bind됨 → `EINVAL`, 주소가 `0.0.0.0`/`ip_local`이 아님 → `EADDRNOTAVAIL`(99), 포트 충돌 → `EADDRINUSE`(98). 포트 0이면 임시 포트를 골라 준다 | `inet_bind` |
| `listen` | 연결된 소켓 → `EINVAL`. bind 안 됐으면 임시 포트로 자동 bind. 이미 듣는 중이면 0. `tcp_listen` 실패 → `EADDRINUSE` | `inet_listen`(bind 없이 listen하면 자동 bind) |
| `accept`/`accept4` | 듣지 않는 소켓 → `EINVAL`. 새 소켓 슬롯과 fd 슬롯을 **블록 전에** 먼저 확보하고(없으면 `ENFILE`/`EMFILE`), `tcp_wait_acceptable`로 블록. 깨어나면 `tcp_accept`한 연결을 새 소켓의 `conn`에 건다. 새 소켓은 리스너의 `reuse`를 물려받는다 | `inet_csk_accept`(accept 소켓은 리스너의 `sk_reuse`를 물려받는다) |
| `setsockopt` | `SOL_SOCKET`/`SO_REUSEADDR`만. 그 외 레벨·옵션은 `ENOPROTOOPT`(92), `optlen < 4`는 `EINVAL` | `sock_setsockopt` |
| `connect` | 듣는 소켓이면 `EISCONN`. bind된 소켓이면 그 포트를 로컬 포트로 쓴다 | `inet_stream_connect` |
| `getsockname` | 연결 전이라도 bind됐다면 bind된 주소·포트를 돌려준다. accept된 소켓은 `ip_local:포트` / 상대 주소 | |
| `read`/`write` | 듣는 소켓은 `conn`이 없으므로 82 그대로 `read` → `ENOTCONN`, `write` → `EPIPE` | 리눅스 `recv`/`send`가 `LISTEN` 상태에서 주는 값과 같다 |

- **`bind` 충돌 규칙(`socket_port_taken`)**: 다른 소켓이 같은 포트에 bind돼 있으면, 그쪽이 듣는 중이거나 둘 다 `SO_REUSEADDR`가 아닐 때 충돌이다. 그 뒤 `SO_REUSEADDR`가 없는 소켓이면 `tcp_port_in_use`까지 본다 — 이전에 그 포트를 쓰던 연결이 `FIN_WAIT`/`TIME_WAIT`로 남아 있으면 `EADDRINUSE`, `SO_REUSEADDR`를 켰으면 통과한다. 리눅스의 `inet_csk_bind_conflict`가 같은 포트의 기존 소켓(`TIME_WAIT` 포함)을 보고 양쪽 `sk_reuse`로 판정하는 흐름을 줄인 것이다. 우리 `TIME_WAIT`는 1초로 짧아서 이 차이가 눈에 보이는 시간도 짧다.
- `socket_close`는 듣는 소켓이면 `tcp_unlisten`을 먼저 부른다.

## 3) 시스콜 (`boot/syscall.c`, `boot/syscall.h`)

- `SYS_ACCEPT = 43`, `SYS_BIND = 49`, `SYS_LISTEN = 50`, `SYS_SETSOCKOPT = 54`, `SYS_ACCEPT4 = 288`. musl의 `accept()`는 `SYS_accept`(43)를, `accept4()`는 `flags`가 0이 아닐 때 288을 부른다. 두 번호가 `sys_accept` 하나로 모인다(`flags`는 43에서 0).
- `accept4`의 `flags`는 `SOCK_CLOEXEC`만 받고(그 fd를 `fd_cloexec`에 반영), 그 외(`SOCK_NONBLOCK` 포함)는 `EINVAL`이다. `addr`가 NULL이 아니면 새 소켓에 `socket_getname(..., peer=1)`로 상대 주소를 채운다.

## 4) 검증 프로그램

- `user/echo_server.c`(initrd의 `echoserver`): musl-static 평범한 리눅스 C 프로그램. `socket` → `setsockopt(SO_REUSEADDR)` → `bind`(0.0.0.0:7001, 인자로 포트 변경) → `listen` → `accept` → `read`/`write` echo를 상대 EOF까지 → `close` → 다시 `accept`를 무한 반복한다. 연결을 하나씩 순차로 처리한다.
- `tools/echo_client.py`: 호스트에서 `127.0.0.1:7001`에 접속(서버가 뜨기 전이면 재시도)해 메시지 하나를 보내고 echo를 받은 뒤 닫는다.
- `Makefile`: `QEMUNET`에 `hostfwd=tcp::7001-:7001` 추가, `echoserver`를 `musl-gcc -static`으로 빌드해 initrd에 복사.

## 검증

`make run`으로 부팅해 셸에서 `echoserver`를 입력하고, 호스트에서 `python3 tools/echo_client.py`를 실행한다(`hostfwd`는 접속이 오면 게스트로 넘기고 게스트가 아직 듣지 않으면 연결이 거부되므로 스크립트가 재시도한다).

```
$ echoserver
echoserver: socket fd=3
echoserver: listening on 0.0.0.0:7001
echoserver: accepted fd=4 from 10.0.2.2:49456
echoserver: client closed
echoserver: accepted fd=4 from 10.0.2.2:49472
echoserver: client closed
```

호스트 쪽은 다음과 같다(두 번 실행).

```
echo_client: connected 127.0.0.1:49456
echo_client: recv b'hello server\n'
```

- 서버는 종료하지 않고 계속 떠 있다. 두 번째 `accept`의 `fd=4`가 첫 번째와 같은 것은 첫 연결의 fd를 `close`한 자리가 재사용됐기 때문이다.
- 82의 `echoclient`를 호스트 `tools/echo_server.py`(7000)에 대해 다시 돌려 82 출력 그대로 통과한다(회귀 없음).
- `rm -rf build` 뒤 전체 빌드가 끝나고 `grub-file --is-x86-multiboot2`가 exit 0이다. 경고는 82와 같은 기존 경고뿐이다.
- 이 환경에서는 QEMU 모니터 `sendkey`(`-monitor unix:...`)로 셸에 입력해 자동화해 확인했다.
- **에러 경로와 일부 동작은 이번 단계에서 검증하지 않는다.** 듣기 전 `accept`(`EINVAL`), `bind` 중복(`EINVAL`), 듣는 소켓 `read`(`ENOTCONN`), 같은 포트 `bind`(`EADDRINUSE`), `SO_REUSEADDR` 재바인드, 서버가 먼저 닫는 경로(`FIN_WAIT`), accept 큐에 쌓인 연결의 순서, 6000바이트 echo는 구현만 되어 있고 검증 프로그램이 다루지 않는다(글의 분량을 위해 정상 경로만 남겼다).

### 기존 서브시스템과의 정합 확인

- **TCB 슬롯 수명**: accept 큐에 들어간 연결은 그 시점부터 `held`라, 소켓이 가져가기 전에 `CLOSED`가 돼도(RST 수신) 슬롯이 재사용되지 않고 `read`가 `ECONNRESET`을 낸다. 소켓이 `close`에서 `tcp_close` 뒤 `tcp_release`로 푸는 82 규칙을 accept된 소켓도 그대로 따른다.
- **`socket_alloc` 인덱스 버그**: 슬롯 초기화 뒤 같은 변수 `i`로 주소 배열을 지우는 바람에 `backend_fd`가 틀어졌던 것을 `s - sockets`로 계산하도록 고쳤다(이 버그로 `accept`가 `EINVAL`을 냈다).
- **`vfs_ops_t` 형제 백엔드**: accept된 소켓은 82의 `read`/`write`/`close`/`dup`/`mode`를 그대로 쓰므로 `fork`/`dup2`로 fd를 상속·복제해도 같은 `refs` 규칙을 따른다. `fd_cloexec`는 `socket()`과 `accept4()`가 같은 방식으로 반영한다.

## 이전 단계(82) 대비 변경 파일

| 파일 | 상태 | 설명 |
|------|------|------|
| `boot/tcp.h`, `boot/tcp.c` | 수정 | 리스너 accept 큐/`wait`, `tcp_listen(port, backlog)`, `tcp_accept`/`tcp_wait_acceptable`/`tcp_unlisten`/`tcp_port_in_use`, `tcp_abort`, SYN 백로그 검사 |
| `boot/socket.h`, `boot/socket.c` | 수정 | `socket_bind`/`socket_listen`/`socket_accept`/`socket_setsockopt`, `socket_alloc`, `socket_t` 확장, `connect`/`getsockname`/`close` 보강 |
| `boot/syscall.h`, `boot/syscall.c` | 수정 | `SYS_ACCEPT`/`SYS_ACCEPT4`/`SYS_BIND`/`SYS_LISTEN`/`SYS_SETSOCKOPT` |
| `user/echo_server.c` | 신규 | musl-static C echo 서버(검증용) |
| `tools/echo_client.py` | 신규 | 호스트 echo 클라이언트(포트 포워딩으로 접속) |
| `Makefile` | 수정 | `QEMUNET`에 `hostfwd=tcp::7001-:7001`, `echoserver` 빌드·initrd 복사·clean |
| `initrd/.gitignore` | 수정 | `echoserver` 추가 |
| 나머지 전부 | 변경 없음 | 82의 파일 그대로(`user/echo_client.c`, `tools/echo_server.py` 포함) |

## 완료 기준

`make run`이 빌드되고 부팅해 `$` 프롬프트까지 가며, 셸에서 `echoserver`를 띄운 상태에서 호스트 `tools/echo_client.py`가 위 출력으로 끝나고 서버가 계속 떠 있다. `grub-file --is-x86-multiboot2`가 exit 0이어야 한다.

## 남은 한계 (이 프로젝트의 마지막 단계라 다음 단계는 없다)

- **`accept` 중인 소켓을 다른 스레드가 `close`하면** 소켓 슬롯이 먼저 풀려 대기자가 깨어난 뒤 같은 슬롯을 다른 소켓이 쓰고 있을 수 있다(블록 중 스레드가 죽는 82의 한계와 같은 계열).
- **SYN 재전송이 없다.** 백로그가 차서 SYN이 버려지면 상대 쪽 클라이언트가 재시도하지 않고(79에서 의도적으로 제외) 연결이 안 된다. `SYN_RECEIVED` 상태의 타임아웃도 없다.
- **`SO_REUSEADDR` 단순화**: 새로 bind하는 소켓이 `SO_REUSEADDR`를 켜면 남은 TCP 연결의 `reuse` 여부는 보지 않는다(리눅스는 그 연결들도 `sk_reuse`가 켜져 있어야 허용).
- **듣는 소켓의 `shutdown`**은 82대로 `ENOTCONN`이다(리눅스는 `SHUT_WR`이면 0, `SHUT_RD`이면 리스너를 닫는다).
- 범위 밖으로 둔 것: `getsockopt`, `SO_REUSEPORT`/`TCP_NODELAY` 등 다른 소켓 옵션, `SOCK_NONBLOCK`, `poll`/`select`/`epoll`, `SIGPIPE`, 시그널로 `accept`를 깨우는 `EINTR`, `sendto`/`recvfrom`, UDP 소켓, DNS, busybox `nc`/`wget`(82 힌트의 `setitimer`/`clock_gettime`도 그대로).
