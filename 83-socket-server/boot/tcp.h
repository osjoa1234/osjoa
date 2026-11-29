#ifndef TCP_H
#define TCP_H

#include "console.h"
#include "ip.h"

enum {
    TCP_HDR_LEN = 20,
    TCP_MSS     = IP_MAX_PAYLOAD - TCP_HDR_LEN
};

typedef struct tcp_conn tcp_conn_t;
typedef struct tcp_listener tcp_listener_t;
typedef void (*tcp_established_t)(tcp_conn_t *conn);

tcp_listener_t *tcp_listen(u16 port, u32 backlog);
void tcp_unlisten(tcp_listener_t *listener);
tcp_conn_t *tcp_accept(tcp_listener_t *listener);
int  tcp_wait_acceptable(tcp_listener_t *listener);
int  tcp_port_in_use(u16 port);
tcp_conn_t *tcp_connect(const u8 *dst_ip, u16 dst_port, u16 src_port, tcp_established_t handler);
int  tcp_send(tcp_conn_t *conn, const u8 *data, u32 len);
u32  tcp_recv(tcp_conn_t *conn, u8 *buf, u32 max);
int  tcp_close(tcp_conn_t *conn);
int  tcp_eof(const tcp_conn_t *conn);
void tcp_release(tcp_conn_t *conn);
int  tcp_wait_connected(tcp_conn_t *conn);
void tcp_wait_readable(tcp_conn_t *conn);
void tcp_wait_writable(tcp_conn_t *conn);
u16  tcp_local_port(const tcp_conn_t *conn);
u16  tcp_remote_port(const tcp_conn_t *conn);
const u8 *tcp_remote_ip(const tcp_conn_t *conn);
void tcp_init(void);
void tcp_rx(const u8 *src_ip, const u8 *segment, u32 len);

#endif
