// SPDX-License-Identifier: Apache-2.0
// Synthetic private-loopback fixture. Never listen on a non-loopback interface.
#pragma once
#include "lx_folder_bulk.h"
#include <arpa/inet.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/tcp.h>
#include <time.h>
#include <signal.h>
#include <poll.h>

static lx_bulk tunnel;
static uint8_t io_scratch[16384];
static int listener=-1,tcp=-1;
static uint64_t transferred;
static const char *fault_mode;
static uint64_t now_ms(void *ctx) {
    (void)ctx;
    struct timespec t={0};
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;
}
static lx_result begin_loop(void *ctx,wifi_info_t *details) {
    (void)ctx;
    transferred=0;
    struct sockaddr_in a={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    socklen_t len=sizeof a;
    listener=socket(AF_INET,SOCK_STREAM,0);
    if(listener<0 || bind(listener,(void*)&a,len) || listen(listener,1) ||
       getsockname(listener,(void*)&a,&len)) return LX_IO;
    *details=(wifi_info_t){.ssid="lx-000001",.bssid={2,0,0,0,0,1},.ip={127,0,0,1},.port=ntohs(a.sin_port)};
    uint8_t seed[10];
    as_random(seed,sizeof seed);
    as_random(details->token,sizeof details->token);
    wifi_make_pass(details->pass,seed);
    return LX_OK;
}
static lx_result allowed(void *ctx,uint32_t need) {
    (void)ctx;
    if(transferred>=4096) {
        if(!strcmp(fault_mode,"interrupt")) return LX_RECORDING;
        if(!strcmp(fault_mode,"flat")) return LX_POWER;
        if(!strcmp(fault_mode,"remove")) return LX_NO_MEDIA;
        if(!strcmp(fault_mode,"lost")) return LX_CANCELLED;
        if(!strcmp(fault_mode,"revoke")) return LX_DENIED;
    }
    return !connected || (grants&need)!=need?LX_DENIED:!media?LX_NO_MEDIA:recording?LX_RECORDING:LX_OK;
}
static int accept_loop(void *ctx) {
    (void)ctx;
    struct pollfd fd={.fd=listener,.events=POLLIN};
    int ready=poll(&fd,1,80);
    if(ready<1) return ready;
    tcp=accept(listener,NULL,NULL);
    if(tcp<0) return -1;
    struct timeval timeout={.tv_usec=80000};
    int one=1;
    if(setsockopt(tcp,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout) ||
       setsockopt(tcp,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout) ||
       setsockopt(tcp,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one)) return -1;
    return 1;
}
static int count_io(ssize_t n) {
    if(n<0 && (errno==EWOULDBLOCK||errno==EAGAIN||errno==EINTR)) return 0;
    if(n<=0) return -1;
    transferred+=(uint64_t)n;
    return (int)n;
}
static int loop_recv(void *ctx,uint8_t *buf,size_t n) {
    (void)ctx;
    return count_io(recv(tcp,buf,n>7981?7981:n,0));
}
static int loop_send(void *ctx,const uint8_t *buf,size_t n) {
    (void)ctx;
    return count_io(send(tcp,buf,n>11101?11101:n,0));
}
static void loop_end(void *ctx) {
    (void)ctx;
    if(tcp>=0) close(tcp);
    if(listener>=0) close(listener);
    tcp=listener=-1;
}
static void setup_loop(lx_folder *folder,const char *mode) {
    signal(SIGPIPE,SIG_IGN);
    fault_mode=mode;
    lx_storage storage=lx_folder_bulk(folder);
    lx_network net={.begin=begin_loop,.millis=now_ms,.check=allowed,.accept=accept_loop,
                    .recv=loop_recv,.send=loop_send,.end=loop_end};
    assert(lx_bulk_init(&tunnel,&net,&storage,io_scratch,sizeof io_scratch));
}
