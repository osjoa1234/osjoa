# custom-os — OS 개발 실습 프로젝트

직접 OS를 만들어보며 부트로더 → 보호모드 → 커널 → 드라이버 순서로 학습하는 실습 저장소.

## 환경

- **호스트**: Windows + WSL2
- **배포판**: Ubuntu 24.04.4 LTS (Noble) / 커널 `6.6.87.2-microsoft-standard-WSL2`
- **사용자 셸**: bash
- **작업 위치**: `~/workroot/src/custom-os/` (WSL 홈)
  - `/mnt/...` (Windows 드라이브 마운트) 경로는 컴파일이 느리고 권한·대소문자 이슈가 있어 피함.
  - 글/문서 작업은 `/mnt/f/workroot/articles/custom-os` 쪽에 별도로 존재할 수 있음.

## 툴체인

| 도구 | 상태 | 용도 |
|------|------|------|
| `gcc` 13.3 / `make` 4.3 | 기본 설치됨 | 호스트 컴파일러, 빌드 |
| `nasm` | **apt 설치 필요** | 어셈블리 (부트섹터 등) |
| `qemu-system-x86` | **apt 설치 필요** | 가상머신 (재부팅 없이 테스트) |
| `xorriso`, `grub-pc-bin`, `grub-common`, `mtools` | **apt 설치 필요** | ISO 이미지 / GRUB |
| `mtools`, `dosfstools` | **apt 설치 필요** | FAT 이미지 생성·복사 (`mkfs.fat`, `mcopy`) |
| `gcc-multilib`, `g++-multilib` | **apt 설치 필요** | 32비트 크로스 빌드 |
| `gdb` | **apt 설치 필요** | QEMU 원격 디버깅 (`-s -S`) |
| `e2fsprogs` | **apt 설치 필요** | ext2 디스크 이미지 생성 (`mkfs.ext2`), 51~56 파일시스템 실습 |
| `python3` | 기본 설치됨(Ubuntu) | 빌드 타임 테스트 데이터 생성 스크립트 (예: 53의 `tools/ext2_testgen.py`) — 커널/부트로더 코드와는 무관, 호스트 전용 |

일괄 설치:
```bash
sudo apt update
sudo apt install -y nasm qemu-system-x86 qemu-utils \
    xorriso grub-pc-bin grub-common mtools dosfstools gdb \
    gcc-multilib g++-multilib e2fsprogs
```

GUI: WSL2 + WSLg(Windows 11)면 QEMU 창이 자동으로 뜸. 안 뜨면 `-nographic` 또는 `-display none -serial mon:stdio`로 콘솔만 사용.

## 실습 진행 방식

- 각 실습은 **번호 prefix 디렉토리**로 분리 (`01-hello-boot`, `02-protected-mode`, ...).
- 다음 단계로 갈 때는 **이전 단계 폴더를 복사한 뒤 확장**. 진행 흔적이 남아 비교가 쉬움.
- 각 디렉토리에 자체 `Makefile`을 두어 `make` / `make run` / `make clean`이 동작하게 함.
- 단계별 의도와 다음 할 일은 그 디렉토리의 `CLAUDE.md`에 둠.
- 각 단계의 `CLAUDE.md`에는 **이전 단계 대비 달라진 파일 목록**을 표로 정리한다 (신규/수정/삭제 구분, 한 줄 설명 포함).

### 예정 로드맵

| 번호 | 디렉토리 | 내용 |
|------|----------|------|
| 01 | `01-hello-boot` | 16비트 부트섹터에서 BIOS로 글자 출력 |
| 02 | `02-protected-mode` | 32비트 보호모드 진입, GDT |
| 03 | `03-a20` | A20 게이트 활성화 + 검증(1MB wraparound 테스트) |
| 04 | `04-disk-load` | `int 0x13` 디스크 로드(재시도/에러체크) → 적재한 추가 섹터로 점프 |
| 05 | `05-fat-load` | 부트로더가 FAT16에서 `KERNEL.BIN`을 찾아 적재 (BPB/루트 디렉토리/클러스터 체인) |
| 06 | `06-bios-lba` | BIOS `int 0x13` 확장 `AH=42`로 CHS 없이 LBA 읽기 |
| 07 | `07-c-kernel` | payload를 C 커널로 교체 — `linker.ld` 레이아웃 + asm 진입 stub→C 점프 |
| 08 | `08-grub-multiboot` | 같은 C 커널을 GRUB(Multiboot)로 부팅 (ISO) |
| 09 | `09-vga-print` | VGA 텍스트 모드 / `printf` 구현 |
| 10 | `10-interrupts` | PIC 리맵 + IDT + 인터럽트 핸들러 |
| 11 | `11-keyboard` | 키보드 드라이버 |
| 12 | `12-paging` | E820 메모리 맵 + 페이징, 가상 메모리 |
| 13 | `13-phys-mem` | E820 기반 물리 페이지 프레임 할당기 |
| 14 | `14-kernel-heap` | `kmalloc`/`kfree`와 커널 가상 메모리 확장 |
| 15 | `15-pit-timer` | PIT 타이머 IRQ0, tick 카운터, 간단한 sleep |
| 16 | `16-kernel-monitor` | 키보드 입력 기반 커널 모니터와 간단한 명령 파서 |
| 17 | `17-kernel-threads` | 커널 태스크 구조체, 문맥 전환, 첫 커널 쓰레드 실행 |
| 18 | `18-scheduler` | 라운드 로빈 스케줄러와 sleep/wakeup, 선점 기반 태스크 전환 |
| 19 | `19-user-mode` | GDT/TSS 정리, ring 3 진입, 첫 사용자 코드 실행 |
| 20 | `20-syscall` | `int 0x80` 기반 시스템 콜 진입 |
| 21 | `21-initramfs` | GRUB 모듈로 initramfs 적재, 메모리 파일 접근 |
| 22 | `22-elf-loader` | ELF 사용자 프로그램 적재와 첫 `init` 이미지 준비 |
| 23 | `23-expand-paging` | e820 전체 RAM identity map, 4MB → 동적 다중 page_table |
| 24 | `24-proc-addr-space` | per-process 페이지 디렉토리 클론, ELF 격리 적재 |
| 25 | `25-proc-spawn-exit` | `process_t`, proc_table, `proc_spawn`, `proc_exit` |
| 26 | `26-proc-wait` | `proc_wait`, 부모-자식 wait 흐름 |
| 27 | `27-proc-exec` | `SYS_EXEC` — 현재 프로세스 이미지를 새 ELF로 교체 |
| 28 | `28-proc-fork` | `SYS_FORK` — eager copy로 자식 생성, fork+exec 패턴 완성 |
| 29 | `29-wait-queue` | wait queue를 연결 리스트로 교체, `waitpid(-1)` 임의 자식 대기 |
| 30 | `30-thread-clone` | `process_t` 1:N 스레드 구조, `SYS_CLONE`, 스레드별 독립 유저스택 |
| 31 | `31-clone-trampoline` | 유저 공간 스택 소유, `clone_trampoline` ASM 심, `thread_create(fn, arg)` 라이브러리 |
| 32 | `32-vfs-open` | `vfs_ops_t` vtable, 마운트 테이블, 프로세스별 fd 테이블, open/read/close |
| 33 | `33-fd-stdio` | `vfs_ops_t.write` 추가, console 백엔드, fd 0/1/2 초기화, write(fd) 라우팅, fork fd 상속 |
| 34 | `34-vfs-seek` | `vfs_file_t`에 pos 이동, SYS_LSEEK |
| 35 | `35-user-shell` | 사용자 모드 셸과 기본 명령 실행 |
| 36 | `36-linux-abi` | syscall 번호를 Linux i386 ABI에 맞게 정렬 (`write=4`, `fork=2`, `execve=11` 등) |
| 37 | `37-long-mode` | PAE + long mode 진입, 4-level 페이지 테이블, 64비트 GDT/TSS — 커널 64비트 전환 1/3 |
| 38 | `38-idt-64` | 64비트 IDT 재구성(16바이트 게이트), 인터럽트 프레임 u64 재설계 — 64비트 전환 2/3 (`syscall` MSR 진입은 39 유저모드 복원 때로 미룸) |
| 39 | `39-paging-thread-64` | paging(4단계 PML4/PDPT/PD/PT)+kheap 재배치+thread/context_switch 64비트 포팅 — 커널 쓰레드만, 유저모드 없음 — 64비트 전환 3/4 |
| 40 | `40-usermode-64` | gdt `iretq` 링3 진입 + ELF64 + process/syscall 포팅 + initrd u64 — `proc_spawn("init")`으로 유저 셸 부팅 — 64비트 전환 4/4 |
| 41 | `41-brk` | `process_t`에 heap_end 추가, `sys_brk(45)` 구현 — musl malloc 전제조건 |
| 42 | `42-mmap` | 익명 `mmap2(192)` + `mprotect`/`fstat` stub — musl mallocng의 mmap 기반 청크 할당 지원 |
| 43 | `43-tls` | `arch_prctl(172)` ARCH_SET_FS, FS.base MSR 설정, `getpid`/`getuid`/`uname` stub |
| 44 | `44-syscall64` | `syscall`/`sysret` MSR(EFER.SCE/STAR/LSTAR/FMASK) 진입 경로 신설, 모든 유저 프로그램과 syscall 번호 enum을 진짜 x86_64 관례로 통합 — `int 0x80` 경로 완전 제거 |
| 45 | `45-argv-auxv` | musl 없이 진짜 libc가 기대하는 초기 유저 스택(`argc`/`argv`/`envp`/`auxv`) 구성, `PROC_USTACK_TOP` 재배치, ELF 세그먼트 페이지 정렬 버그 수정, SSE(CR4.OSFXSR) 활성화, 셸의 다중 인자 파싱 + `execve` argv 배열 전달 |
| 46 | `46-musl-hello` | musl-static으로 빌드한 첫 외부 바이너리를 initrd에 넣어 실행 검증 — brk+mmap+tls+syscall64+argv-auxv 모두 갖춘 뒤 검증 |
| 47 | `47-signal` | per-process 시그널 핸들러 테이블, 유저 공간 트램폴린 + `sigreturn`, Ctrl+C→SIGINT |
| 48 | `48-pipe` | `pipe(22)`, `dup2(33)` — 셸 파이프(`\|`); 파일 `>` 리다이렉션은 쓰기 가능한 FS가 없어 다음 단계로 미룸 |
| 49 | `49-fork-clone-fix` | musl이 실제로 쓰는 `fork()`(raw `SYS_FORK`)+TLS+`wait4` 조합에서 드러난 커널 버그 3개 수정 — busybox 없이 자체 재현 프로그램으로 검증 |
| 50 | `50-busybox-sh` | `chdir`/`access`/`getcwd` 추가 — busybox.net의 musl 정적 바이너리로 `busybox sh`를 initrd에서 실행 |
| 51 | `51-ata-pio` | ATA PIO로 LBA 섹터 read/write — FS 파싱 없이 raw sector dump로 드라이버만 검증 |
| 52 | `52-ext2-probe` | ext2 온디스크 구조 파싱 검증(읽기 전용) — 슈퍼블록/블록 그룹 디스크립터 파싱 + 루트 디렉토리 엔트리 나열을 커널 로그로 검증, VFS 연결은 아직 없음 |
| 53 | `53-vfs-ext2-read` | 기존 VFS(`vfs_ops_t`)에 ext2 inode 기반 open/read/close 백엔드 연결 — initrd 백엔드와 나란히 동작 |
| 54 | `54-getdents` | `getdents` — `ls`가 디스크 ext2에서 동작 |
| 55 | `55-ext2-write` | ext2 쓰기 — 블록/inode 비트맵 할당기, 파일 생성/확장(direct 블록 포인터 갱신), 디렉토리 엔트리 추가 — `>` 리다이렉션의 전제조건 |
| 56 | `56-mkdir-unlink` | `mkdir`(디렉토리 inode + 블록 할당 + `.`/`..` 엔트리) / `unlink` |
| 57 | `57-symlink` | ext2에 `S_IFLNK` inode 타입 쓰기 지원 — `symlink(2)`로 생성, `readlink(2)`로 읽기, 경로 탐색이 심링크를 따라가도록 확장. `proc_exec`는 아직 안 건드림 — 커널 레벨 자체 검증만 |
| 58 | `58-envp` | 커널이 `execve` 시 유저 스택에 진짜 `envp`를 실어주고 유저공간이 `environ`/`getenv`로 접근하게 함 — `PATH` 등 환경변수를 실제로 활용하는 건 59로 미루고, 이번 단계는 환경변수 전달 배관 자체(스택 레이아웃, `SYS_EXECVE`의 `envp` 인자, `getenv`)만 검증 |
| 59 | `59-exec-vfs-symlink` | `proc_exec`를 initrd 직접 조회에서 VFS 경유로 리팩터링해 심링크를 따라가는 실행 경로 완성 + 58의 `envp`로 진짜 `PATH` 환경변수 기반 명령 탐색 구현 — `busybox`를 `cat`/`ls`/`sh`/`touch`/`mkdir`/`rm` 등으로 심링크해 멀티콜 바이너리로 동작 검증, `busybox sh`(ash) 내부에서도 짧은 이름으로 동작하는지까지 확인(`54-getdents`에서 발견한 "ash가 `$PATH`에서 `cat` 실행 파일을 못 찾는" 한계의 진짜 해결책) |
| 60 | `60-redirect` | 셸에 `>` 파일 리다이렉션 추가 — ext2 `O_TRUNC` 구현 + `split_pipeline`의 `>` 토큰 파싱 + fork 자식에서의 `dup2` 배선 (`48-pipe`가 "쓰기 가능한 FS가 없어서" 미뤄뒀던 것을 55/59 이후 마무리) |
| 61 | `61-io-lock` | ext2/ATA 동시 접근에 락 없음 버그 수정 — 디스크 I/O 경로(ATA PIO 컨트롤러 접근, ext2 스캐치 버퍼)에 스핀락 또는 요청 직렬화 큐 도입 (`60-redirect`에서 발견) |
| 62 | `62-fcntl` | 셸에 `<` 입력 리다이렉션 추가(`redirect_out`/`redirect_append`와 나란히 `redirect_in` 파싱, fork 자식에서 `O_RDONLY` open 후 fd 0으로 `dup2`) — 검증 중 busybox ash의 `<`가 `fcntl` 미구현으로 깨지는 걸 발견해 `F_DUPFD`/`F_DUPFD_CLOEXEC`/`F_GETFD`/`F_SETFD` 구현과 `proc_exec`의 exec-time fd 정리를 진짜 `FD_CLOEXEC` 기반으로 바꾸는 쪽으로 단계 범위를 다시 잡음 |
| 63 | `63-multiboot2` | GRUB Multiboot1 → Multiboot2 업그레이드 — ACPI RSDP 태그(구버전 14/신버전 15) 수신, `08-grub-multiboot`가 넘겨받던 boot info 구조를 Multiboot2 태그 순회로 교체 — Multiboot1엔 ACPI 태그가 없어 RSDP를 EBDA/0xE0000~0xFFFFF 수동 스캔으로 찾아야 했는데 이걸 없애는 게 목적 |
| 64 | `64-apic` | IOAPIC(MMIO)으로 `10-interrupts`의 PIC 리맵 대체 + Local APIC도 xAPIC(MMIO)로 접근 — `63-multiboot2`로 받은 RSDP에서 MADT를 파싱해 IOAPIC/LAPIC 주소 확보, MSI-X 전제조건 마련. x2APIC(MSR)은 QEMU/TCG가 CPUID 비트를 지원하지 않아 시도하지 않음 |
| 65 | `65-pcie-enum` | PCIe 버스 스캔 — legacy config space I/O 포트(0xCF8/0xCFC)로 vendor/device ID·BAR·capability list 나열; PCIe도 첫 256바이트는 PCI와 호환이라 legacy 메커니즘으로 충분하고, extended config space(ECAM/MCFG)는 이번 범위(MSI-X capability는 legacy 256바이트 안에 있음)에서 필요 없어 보류 |
| 66 | `66-nvme-admin` | PCIe 기반 NVMe 컨트롤러 admin queue 초기화 + Identify Controller/Namespace 커맨드 — `51-ata-pio`의 후속으로 AHCI는 건너뜀; 완료는 CQ phase bit polling으로 확인, 인터럽트는 아직 안 씀 |
| 67 | `67-nvme-io` | NVMe I/O submission/completion queue 생성 + read/write 커맨드(PRP 리스트) — `51-ata-pio`가 ext2에 제공하던 sector read/write를 대체해 `52`~`62` ext2/셸 스택이 NVMe 경유로도 동작하는지 재검증; 완료 통지는 여전히 polling |
| 68 | `68-msi-x` | PCI capability list에서 MSI-X 캐퍼빌리티 구조체(메시지 테이블/PBA) 파싱 + 프로그래밍 + IDT 핸들러 등록 — `67-nvme-io`의 NVMe 컨트롤러를 그대로 재사용해 **admin CQ(IV 0) 하나만** polling 대신 MSI-X 인터럽트로 완료 통지가 들어오는지 검증, I/O 경로(폴링)는 그대로 둠, 새 디바이스 드라이버는 추가하지 않음; destination은 `64-apic`의 xAPIC ID |
| 69 | `69-msi-x-nvme-io` | NVMe I/O CQ를 MSI-X로 전환 — create IO CQ의 CDW11에서 인터럽트 활성화 + IV 1(테이블 엔트리 2번째), I/O 완료 polling 제거, `52`~`62` ext2/셸 스택이 인터럽트 경로로도 동작하는지 재검증 |
| 70 | `70-virtio-pci` | virtio-net PCI 장치 탐색 — vendor/device ID(`0x1AF4`/`0x1041`)로 찾고, vendor capability를 순회해 common/notify/device cfg 영역을 BAR에서 찾아 MMIO로 매핑, common cfg 읽기(`num_queues`)로 매핑 확인; `disable-legacy=on` NIC를 QEMU에 추가. rtl8139는 MSI 미지원이라 제외. 초기화·큐는 71 |
| 71 | `71-virtio-queue` | `device_status` 초기화 순서 + feature 협상(`VERSION_1`, `MAC`) + receiveq/transmitq virtqueue 세팅(연속 물리 페이지 할당) + 큐별 MSI-X 완료 통지 + receiveq에 빈 패킷 버퍼 올리고 `DRIVER_OK` — 수신 대기 상태까지 |
| 72 | `72-virtio-arp` | transmitq 송신 + 박아둔 raw ARP 요청 프레임으로 QEMU user 게이트웨이(10.0.2.2) 응답 수신 — 드라이버만 검증; loopback이 없어 이렇게 확인 |
| 73 | `73-ethernet-arp` | 이더넷 프레임 파싱 + ARP 요청/응답 |
| 74 | `74-ip-icmp` | IPv4 헤더 처리 + ICMP — `ping` 응답으로 검증 |
| 75 | `75-net-rx-queue` | 수신 경로를 인터럽트 핸들러 밖으로 + ARP 보류 큐 — MSI-X 핸들러는 프레임을 고정 크기 링 큐에 넣고 수신 스레드를 깨우기만 하고 `ethernet_rx` 이후는 스레드에서 처리(리눅스의 hardirq→softirq 분리), MAC을 모르는 송신 패킷은 고정 배열 슬롯에 맡겨두고 ARP 요청만 보낸 뒤 reply가 오면 내보냄(리눅스 neighbour `arp_queue`) — `ip_send`/`ip_send_cached`를 `ip_send` 하나로 통합, 74에서 실행 못 한 캐시 miss 경로를 pcap으로 검증; `kheap`에 잠금이 없어 두 큐 모두 동적 할당 없이 고정 배열 |
| 76 | `76-udp` | UDP 송수신 |
| 77 | `77-tcp` | TCP 헤더·체크섬(의사 헤더 공용화) + TCB/연결 테이블 + 3-way handshake(능동/수동 open, 닫힌 포트에 RST) — ESTABLISHED 진입까지만, 데이터는 아직 무시 |
| 78 | `78-tcp-data` | 정상 경로 데이터 송수신(손실 없음·순서대로 도착 가정) — 송신 버퍼, MSS 분할 송신, ack 처리(`snd_una` 전진), 수신 버퍼, 받은 데이터에 대한 ack 송신과 window 광고, 송신이 상대 window를 지키며 보내기. 파이썬 일반 소켓 상대로 양방향 검증 |
| 79 | `79-tcp-close` | FIN 종료(FIN_WAIT_1/2·CLOSE_WAIT·CLOSING·LAST_ACK·TIME_WAIT) — `tcp_close`/`tcp_eof`, TIME_WAIT 타이머 스레드. 손실 복구(재전송 타이머·순서 밖 세그먼트 보관·중복 ack)는 QEMU user 네트워크가 게스트 쪽 TCP를 자기 안에서 끝내고 호스트와는 별도 소켓으로 중계해 게스트가 손실·재배치를 볼 수 없으므로 구현하지 않음(개념만) |
| 80 | `80-net-cleanup` | 네트워크 스택 정리 — 새 기능 없음. 부팅 시 `arp_test`/`icmp_test`/`udp_test`/`tcp_test`와 `tools/tcp_peer.py`/`udp_peer.py`를 제거하고, 네트워크 스택의 상세 디버그 로그를 초기화 결과 한 줄 수준으로 축소(`79-tcp-close`는 글 164의 근거라 그대로 둠) |
| 81 | `81-socket` | 소켓 객체와 fd 백엔드 — `socket(AF_INET, SOCK_STREAM)`이 fd 반환, `close`로 해제, `fork`/`dup2`로 fd 상속·복제, 미지원 도메인/타입/프로토콜은 에러, 연결 안 된 소켓의 `read`는 `ENOTCONN`, `write`는 `EPIPE`(리눅스에서 확인한 값). `vfs_ops_t` 슬롯 중 소켓에 의미 있는 것(`read`/`write`/`close`/`dup`/`mode`)만 채우고 나머지는 0. `socket_t`가 `tcp_conn_t *`를 갖고 `read`/`write`/`close`가 `tcp_recv`/`tcp_send`/`tcp_close`로 위임 — 포인터를 채우는 `connect`가 없어 이 경로의 검증은 82로 미룸 |
| 82 | `82-socket-client` | 능동 open 경로 — `connect`, 소켓 fd의 `read`/`write`(`sendto`/`recvfrom`은 UDP용이라 구현하지 않음 — musl `send`/`recv`는 이 시스콜을 부르므로 `send`/`recv`를 쓰는 외부 바이너리를 올릴 때 필요), `shutdown`, `getsockname`/`getpeername` — 게스트 echo 클라이언트가 호스트 파이썬 echo 서버(10.0.2.2)에 접속해 검증 |
| 83 | `83-socket-server` | 수동 open 경로 — `bind`, `listen`, `accept4`, `setsockopt(SO_REUSEADDR)`, accept 대기를 wait queue로 블로킹 — 게스트 echo 서버에 호스트 파이썬 echo 클라이언트가 포트 포워딩으로 붙어 검증. 이 단계가 프로젝트의 마지막 단계. UDP 소켓(`SOCK_DGRAM`), DNS, `poll`/`select`, busybox `nc`/`wget`은 범위 밖 |
| 84 | `84-threaded-echo` | 83의 echo 서버를 연결마다 워커 스레드로 처리 — 커널 변경 없이 musl 위에서 `SYS_CLONE`을 직접 호출(`clone_trampoline` + mmap 스택), 워커는 `fs_base`가 0이라 musl 함수 대신 raw `syscall`만 사용, join은 공유 카운터. `pthread_create`는 `clone` flags/`futex`가 없어 범위 밖 |

12 이후는 메모리 관리 → 타이머/커널 모니터 → 커널 쓰레드/스케줄링 → 사용자 모드/시스템 콜 → 사용자 프로그램 적재/프로세스 → 파일 시스템/셸 → Linux ABI 호환 → **37~40에서 64비트 전환** → 외부 바이너리 실행 → **61~62에서 60의 미해결 항목 마무리** → **63~72에서 Multiboot2/APIC/PCIe/NVMe/MSI-X/virtio-net으로 하드웨어 확장**(63 Multiboot2로 ACPI RSDP를 받아 64 APIC의 MADT 파싱 전제조건으로 삼고, PCI는 legacy 대신 처음부터 PCIe로, AHCI는 건너뛰고 66~67 NVMe로 `51-ata-pio`를 대체한 뒤 68~69에서 그 NVMe 컨트롤러의 완료 통지를 polling에서 MSI-X로 전환(68 admin CQ, 69 I/O CQ)) → **73~79에서 네트워크 스택 → 80 정리 → 81~83에서 TCP 소켓 syscall**(이 프로젝트의 종착점: 유저 공간 echo 서버/클라이언트가 직접 만든 OS 위에서 호스트 파이썬과 TCP로 통신) 순서로 기반을 쌓는다. 네임스페이스/cgroup 기반 컨테이너와 VT-x 기반 하드웨어 가상화(하이퍼바이저)는 OS 기초가 아니라 리눅스 고유 기능/별도 주제이므로 이 로드맵의 범위 밖이다(컨테이너는 필요하면 별도 시리즈로 분리).

순서·이름은 진행 중 자유롭게 조정 가능.

## 협업 규칙

- 사용자와의 대화 언어: **한국어**.
- 새 실습 단계를 만들 때는 폴더 생성 → `Makefile` → 소스 → `make run`까지 검증 후 마무리. **`make run` 검증은 이번 단계가 추가한 기능이 지금 관찰 가능한 범위 안에서 올바르게 동작하는지 확인하는 것이지, 그 구현의 모든 불변식을 이번 단계 안에서 증명하라는 뜻은 아니다.** 어떤 불변식이 아직 존재하지 않는 이후 단계의 개념(예: 쓰기 경로)이 갖춰져야만 검증 가능하다면, 구현은 한 단계 한 개념 원칙에 따라 지금 컴팩트하게 끝내고 **검증만** 그 개념이 갖춰지는 이후 단계로 미룬다. 미룬 검증은 반드시 그 단계의 "다음 단계 힌트"에 명시해 추적되게 한다.
- **`make run` 검증 뒤, 이번 단계가 새로 만들거나 바꾼 것이 이미 살아있는 다른 서브시스템(할당기, 인터럽트 핸들러, 스케줄러, VFS 등)의 기존 전제조건을 깨뜨리지 않는지 짚어본다.** 이건 미래에 생길 문제를 지금 미리 처리하라는 게 아니라(그건 스코프 위반), **지금 단계 자신이 건드리는 대상을 올바르게 끝냈는지**를 확인하는 것이다 — 예: 새 물리 메모리 영역을 도입하면 그 시점에 이미 존재하는 물리 할당기가 그 영역을 알게 해야 한다. 이 확인에서 걸러지는 항목이 있으면 그 단계 안에서 바로 고치고, 정말 스코프 밖이라 다음 단계로 미룰 경우엔 그 단계의 "다음 단계 힌트"에 명시적으로 남긴다. (기능 구현 **범위**에 대한 규칙이며, 그 범위 안을 얼마나 완결되게 짜느냐는 바로 아래 항목을 볼 것.)
- **인터페이스 구현 일관성 확인**: 여러 백엔드가 같은 인터페이스(예: `vfs_ops_t`)를 구현할 때는 단계를 마무리하기 전에 그 구현들이 서로 같은 의미론으로 동작하는지 짚어본다. 기준은 추상적 원칙이 아니라 **실제 OS(리눅스)가 그 인터페이스를 실제로 어떻게 구현하는지**다. 한 백엔드가 리눅스/다른 백엔드와 다르게 동작해도 되는 유일한 경우는 그 차이 자체가 교육적으로 더 탐구할 지점일 때뿐이다 — 그 외에는 발견 즉시 그 단계 안에서 맞춘다. (이 확인 자체는 위 전제조건 확인과 같은 시점에 하지만, 대상이 "다른 서브시스템의 가정"이 아니라 "같은 인터페이스의 형제 구현들 사이의 의미론"이라는 점이 다르다.)
- **이 프로젝트는 리눅스 호환 OS(Linux ABI, musl/busybox 실행)를 목표로 하므로, 세부 설계 판단은 "전역은 나쁘다" 같은 추상 원칙이 아니라 리눅스가 같은 문제를 실제로 어떻게, 왜 그렇게 풀었는지를 기준으로 삼는다.** 리눅스가 컨텍스트를 구조체로 관통시키는 부분(예: `struct super_block *`)은 우리도 그렇게 하고, 리눅스가 정말 전역으로 두는 부분은 우리도 전역으로 둔다.
- **코드는 항상 이전 단계에서 "이어지는" 형태로 작성한다.** 새 단계를 백지에서 다시 쓰지 말 것:
  - 이전 단계의 코드 구조·레이블/식별자 이름·출력 메시지를 출발점으로 그대로 가져와 유지하고, 새 내용은 그 위에 *확장*으로 얹는다.
  - 출력 메시지도 학습 흐름이 드러나게 이어간다(예: 01의 `Hello world`를 02에서 `Hello world -- protected mode`로 발전시키는 식).
  - **연속성은 코드 자체(구조·이름·메시지)로 드러낸다. "이전 단계에서 이어짐", "01과 동일", "02에서 추가" 같은 연속성·유사성을 설명하는 주석은 달지 않는다.**
- **코드에는 주석을 하나도 달지 않는다.** 연속성 설명도, "왜 이 매직넘버/주소인지" 같은 비자명한 기술적 이유도 코드에 적지 말 것. 그런 근거·의도는 모두 그 단계의 `CLAUDE.md` 문서에 적는다.
