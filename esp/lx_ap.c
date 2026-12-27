// SPDX-License-Identifier: Apache-2.0
#include "lx_ap.h"
#include "esp_random.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "esp_timer.h"
#include "lwip/sockets.h"
#include "lwip/tcp.h"
#include <stdatomic.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

// Exactly one owning task calls the I/O callbacks. Observers never read
// mutable socket or netif state. A different Wi-Fi owner is left alone.
static esp_netif_t *ap;
static int listener=-1, client=-1;
static bool initialized, started;
static atomic_bool in_use;
static atomic_uint deadline;
static unsigned channel;
static lx_ap_guard policy;

static uint64_t millis(void *unused) {
    (void)unused;
    return (uint64_t)esp_timer_get_time()/1000;
}
bool lx_ap_busy(void) { return in_use; }
bool lx_ap_overdue(void) {
    unsigned d=deadline;
    return d && (int32_t)((unsigned)millis(NULL)-d)>=0;
}

static lx_result check(void *unused,uint32_t mask) {
    (void)unused;
    return policy?policy(mask):LX_DENIED;
}
static void close_fd(int *fd) {
    if(*fd<0) return;
    close(*fd);
    *fd=-1;
}
static void finish(void *unused) {
    (void)unused;
    deadline=0;
    close_fd(&client);
    close_fd(&listener);
    if(started) {
        esp_wifi_stop();
        started=false;
    }
    if(initialized) {
        esp_wifi_deinit();
        initialized=false;
    }
    if(ap) {
        esp_netif_destroy_default_wifi(ap);
        ap=NULL;
    }
    in_use=false;
}

static bool nonblocking(int fd) {
    int flags=fcntl(fd,F_GETFL,0);
    return flags>=0 && fcntl(fd,F_SETFL,flags|O_NONBLOCK)==0;
}
static int no_data(void) {
    return (errno==EINTR || errno==EWOULDBLOCK || errno==EAGAIN)?0:-1;
}

static int ready(int fd,bool output) {
    if(fd<0) return -1;
    struct timeval timeout={.tv_usec=80000};
    fd_set set;
    FD_ZERO(&set);
    FD_SET(fd,&set);
    int n=select(fd+1,output?NULL:&set,output?&set:NULL,NULL,&timeout);
    return n<0?no_data():n;
}

static lx_result begin(void *unused,wifi_info_t *info) {
    (void)unused;
    wifi_mode_t mode;
    if(in_use || !policy || esp_wifi_get_mode(&mode)!=ESP_ERR_WIFI_NOT_INIT ||
       esp_netif_get_handle_from_ifkey("WIFI_AP_DEF") ||
       esp_netif_get_handle_from_ifkey("WIFI_STA_DEF")) return LX_BUSY;
    in_use=true;
    unsigned expires=(unsigned)millis(NULL)+LX_BULK_JOIN_SECONDS*1000u;
    deadline=expires?expires:1u;
    // Use the fallible forms. The convenience constructor asserts on OOM.
    esp_netif_config_t setup=ESP_NETIF_DEFAULT_WIFI_AP();
    ap=esp_netif_new(&setup);
    if(!ap) return LX_BUSY;
    if(esp_netif_attach_wifi_ap(ap)!=ESP_OK || esp_wifi_set_default_wifi_ap_handlers()!=ESP_OK)
        return LX_IO;
    wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
    init.nvs_enable=0;
    if(esp_wifi_init(&init)!=ESP_OK) return LX_BUSY;
    initialized=true;
    if(esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK || esp_wifi_set_mode(WIFI_MODE_AP)!=ESP_OK)
        return LX_IO;
    static uint32_t previous_name;
    uint8_t name[3], random[10];
    esp_fill_random(name, sizeof(name));
    wifi_fresh_ssid(info->ssid, name, &previous_name);
    esp_fill_random(random,sizeof random);
    wifi_make_pass(info->pass,random);
    esp_fill_random(info->token,sizeof info->token);
    info->port=WIFI_PORT;
    wifi_config_t cfg={0};
    cfg.ap.ssid_len=(uint8_t)strlen(info->ssid);
    memcpy(cfg.ap.ssid,info->ssid,cfg.ap.ssid_len);
    memcpy(cfg.ap.password,info->pass,WIFI_PASS_LEN);
    cfg.ap.channel=(uint8_t)channel;
    cfg.ap.authmode=WIFI_AUTH_WPA2_PSK;
    cfg.ap.pairwise_cipher=WIFI_CIPHER_TYPE_CCMP;
    cfg.ap.ssid_hidden=1;
    cfg.ap.max_connection=1;
    esp_err_t result=esp_wifi_set_config(WIFI_IF_AP,&cfg);
    memset(&cfg,0,sizeof cfg);
    if(result!=ESP_OK || esp_wifi_start()!=ESP_OK) return LX_IO;
    started=true;
    if(esp_wifi_set_max_tx_power(52)!=ESP_OK || esp_wifi_get_mac(WIFI_IF_AP,info->bssid)!=ESP_OK)
        return LX_IO;
    esp_netif_ip_info_t ip={0};
    if(esp_netif_get_ip_info(ap,&ip)!=ESP_OK || !ip.ip.addr) return LX_IO;
    memcpy(info->ip,&ip.ip.addr,4);
    struct sockaddr_in local={.sin_family=AF_INET,.sin_port=htons(info->port),
                              .sin_addr.s_addr=ip.ip.addr};
    listener=socket(AF_INET,SOCK_STREAM,0);
    int on=1;
    if(listener<0 || setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&on,sizeof on)<0 ||
       !nonblocking(listener) || bind(listener,(struct sockaddr *)&local,sizeof local)<0 ||
       listen(listener,1)<0) return LX_IO;
    return LX_OK;
}

static int accept_client(void *unused) {
    (void)unused;
    if(lx_ap_overdue()) return -1;
    int r=ready(listener,false);
    if(r<=0) return r;
    client=accept(listener,NULL,NULL);
    if(client<0) return no_data();
    deadline=0; // lx_bulk now enforces stall and absolute deadlines.
    close_fd(&listener);
    int on=1;
    if(!nonblocking(client) || setsockopt(client,IPPROTO_TCP,TCP_NODELAY,&on,sizeof on)<0)
        return -1;
    return 1;
}
static int receive_bytes(void *unused,uint8_t *p,size_t n) {
    (void)unused;
    int r=ready(client,false);
    if(r<=0) return r;
    int k=recv(client,p,n,0);
    return k<0?no_data():(k==0?-1:k);
}
static int send_bytes(void *unused,const uint8_t *p,size_t n) {
    (void)unused;
    int r=ready(client,true);
    if(r<=0) return r;
    int k=send(client,p,n,0);
    return k<0?no_data():(k==0?-1:k);
}
lx_network lx_ap_network(lx_ap_guard guard,unsigned band) {
    if(in_use || !guard || !band || band>11) return (lx_network){0};
    policy=guard;
    channel=band;
    return (lx_network){.begin=begin,.millis=millis,.check=check,.accept=accept_client,
                        .recv=receive_bytes,.send=send_bytes,.end=finish};
}
