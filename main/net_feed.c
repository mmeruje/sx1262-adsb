/* Optional WiFi TCP feed for ESP32 receivers. The device connects to a
 * dump1090/readsb raw-input port and sends AVR frames. */
#include "net_feed.h"
#include <stdio.h>
#include <string.h>

#if CONFIG_FEED_WIFI
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "nvs.h"
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <unistd.h>

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1
#define FRAME_QUEUE 64
#define FRAME_LEN 40

static QueueHandle_t frames;
static EventGroupHandle_t wifi_events;
static SemaphoreHandle_t config_lock;
static TaskHandle_t task;
static atomic_bool active, wifi_started, wifi_connected;
static atomic_uint frame_count, drop_count;
static char ssid[64], password[64], host[64];
static unsigned port=30001;

static void copy_text(char *dst, size_t capacity, const char *src) {
    if (!capacity) return;
    if (!src) src="";
    snprintf(dst,capacity,"%s",src);
}

static void copy_field(uint8_t *dst, size_t capacity, const char *src) {
    size_t length=strnlen(src,capacity-1);
    memcpy(dst,src,length);
    dst[length]=0;
}

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    (void)data;
    if (base==WIFI_EVENT && id==WIFI_EVENT_STA_DISCONNECTED) {
        atomic_store(&wifi_connected,false);
        xEventGroupSetBits(wifi_events,WIFI_FAIL_BIT);
    } else if (base==IP_EVENT && id==IP_EVENT_STA_GOT_IP) {
        atomic_store(&wifi_connected,true);
        xEventGroupSetBits(wifi_events,WIFI_CONNECTED_BIT);
    }
}

static bool wifi_setup(void) {
    if (atomic_load(&wifi_started)) return true;
    esp_err_t err=esp_netif_init();
    if (err!=ESP_OK && err!=ESP_ERR_INVALID_STATE) return false;
    err=esp_event_loop_create_default();
    if (err!=ESP_OK && err!=ESP_ERR_INVALID_STATE) return false;
    if (!esp_netif_create_default_wifi_sta()) return false;
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&cfg)!=ESP_OK) return false;
    esp_event_handler_instance_register(WIFI_EVENT,ESP_EVENT_ANY_ID,wifi_event,NULL,NULL);
    esp_event_handler_instance_register(IP_EVENT,IP_EVENT_STA_GOT_IP,wifi_event,NULL,NULL);
    if (esp_wifi_set_mode(WIFI_MODE_STA)!=ESP_OK) return false;
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (esp_wifi_start()!=ESP_OK) return false;
    atomic_store(&wifi_started,true);
    return true;
}

static bool wifi_connect(void) {
    char user[64], secret[64];
    xSemaphoreTake(config_lock,portMAX_DELAY);
    copy_text(user,sizeof(user),ssid);
    copy_text(secret,sizeof(secret),password);
    xSemaphoreGive(config_lock);
    if (!user[0]) return false;

    wifi_config_t cfg={0};
    copy_field(cfg.sta.ssid,sizeof(cfg.sta.ssid),user);
    copy_field(cfg.sta.password,sizeof(cfg.sta.password),secret);
    cfg.sta.threshold.authmode=WIFI_AUTH_OPEN;
    xEventGroupClearBits(wifi_events,WIFI_CONNECTED_BIT|WIFI_FAIL_BIT);
    esp_wifi_disconnect();
    if (esp_wifi_set_config(WIFI_IF_STA,&cfg)!=ESP_OK) return false;
    if (esp_wifi_connect()!=ESP_OK) return false;
    EventBits_t bits=xEventGroupWaitBits(wifi_events,WIFI_CONNECTED_BIT|WIFI_FAIL_BIT,
        pdTRUE,pdFALSE,pdMS_TO_TICKS(15000));
    atomic_store(&wifi_connected,(bits&WIFI_CONNECTED_BIT)!=0);
    return (bits&WIFI_CONNECTED_BIT)!=0;
}

static int tcp_connect(const char *address, unsigned tcp_port) {
    char service[8];
    snprintf(service,sizeof(service),"%u",tcp_port);
    struct addrinfo hints={.ai_family=AF_INET,.ai_socktype=SOCK_STREAM};
    struct addrinfo *result=NULL;
    if (getaddrinfo(address,service,&hints,&result)!=0) return -1;
    int fd=-1;
    for (struct addrinfo *ai=result; ai; ai=ai->ai_next) {
        fd=socket(ai->ai_family,ai->ai_socktype,ai->ai_protocol);
        if (fd<0) continue;
        int flags=fcntl(fd,F_GETFL,0);
        fcntl(fd,F_SETFL,flags|O_NONBLOCK);
        int rc=connect(fd,ai->ai_addr,ai->ai_addrlen);
        if (rc<0 && errno==EINPROGRESS) {
            fd_set writable, errors;
            FD_ZERO(&writable);
            FD_ZERO(&errors);
            FD_SET(fd,&writable);
            FD_SET(fd,&errors);
            struct timeval timeout={.tv_sec=5};
            rc=select(fd+1,NULL,&writable,&errors,&timeout);
            if (rc>0) {
                int error=0;
                socklen_t length=sizeof(error);
                if (getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&length)==0 && !error) rc=0;
                else rc=-1;
            } else {
                rc=-1;
            }
        }
        if (rc==0) {
            fcntl(fd,F_SETFL,flags);
            break;
        }
        close(fd);
        fd=-1;
    }
    freeaddrinfo(result);
    return fd;
}

static bool send_all(int fd, const char *data, size_t size) {
    while (size) {
        int sent=send(fd,data,size,0);
        if (sent<0) {
            if (errno==EINTR) continue;
            return false;
        }
        data+=sent;
        size-=(size_t)sent;
    }
    return true;
}

static void net_task(void *argument) {
    (void)argument;
    for (;;) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if (!atomic_load(&active)) continue;
        if (!wifi_setup()) {
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }
        while (atomic_load(&active)) {
            char address[64];
            unsigned tcp_port;
            xSemaphoreTake(config_lock,portMAX_DELAY);
            copy_text(address,sizeof(address),host);
            tcp_port=port;
            xSemaphoreGive(config_lock);
            if (!address[0]) {
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }
            if (!wifi_connect()) {
                vTaskDelay(pdMS_TO_TICKS(3000));
                continue;
            }
            int fd=tcp_connect(address,tcp_port);
            if (fd<0) {
                vTaskDelay(pdMS_TO_TICKS(3000));
                continue;
            }
            while (atomic_load(&active)) {
                char frame[FRAME_LEN];
                if (xQueueReceive(frames,frame,pdMS_TO_TICKS(1000))==pdTRUE) {
                    if (!send_all(fd,frame,strlen(frame))) break;
                    atomic_fetch_add(&frame_count,1);
                }
            }
            close(fd);
        }
        atomic_store(&wifi_connected,false);
    }
}

static void load_settings(void) {
    nvs_handle_t handle;
    if (nvs_open("adsb",NVS_READONLY,&handle)!=ESP_OK) return;
    size_t length=sizeof(ssid);
    if (nvs_get_str(handle,"wifi_ssid",ssid,&length)!=ESP_OK) ssid[0]=0;
    length=sizeof(password);
    if (nvs_get_str(handle,"wifi_password",password,&length)!=ESP_OK) password[0]=0;
    length=sizeof(host);
    if (nvs_get_str(handle,"feed_host",host,&length)!=ESP_OK) host[0]=0;
    uint32_t value;
    if (nvs_get_u32(handle,"feed_port",&value)==ESP_OK) port=value;
    nvs_close(handle);
}

static bool save_string(const char *key, const char *value) {
    nvs_handle_t handle;
    if (nvs_open("adsb",NVS_READWRITE,&handle)!=ESP_OK) return false;
    esp_err_t err=value && value[0] ? nvs_set_str(handle,key,value) : nvs_erase_key(handle,key);
    if (err==ESP_ERR_NVS_NOT_FOUND) err=ESP_OK;
    if (err==ESP_OK) err=nvs_commit(handle);
    nvs_close(handle);
    return err==ESP_OK;
}

static bool save_port(unsigned value) {
    nvs_handle_t handle;
    if (nvs_open("adsb",NVS_READWRITE,&handle)!=ESP_OK) return false;
    esp_err_t err=nvs_set_u32(handle,"feed_port",value);
    if (err==ESP_OK) err=nvs_commit(handle);
    nvs_close(handle);
    return err==ESP_OK;
}

void net_feed_init(void) {
    frames=xQueueCreate(FRAME_QUEUE,FRAME_LEN);
    wifi_events=xEventGroupCreate();
    config_lock=xSemaphoreCreateMutex();
    if (!frames || !wifi_events || !config_lock) return;
    load_settings();
    xTaskCreatePinnedToCore(net_task,"net_feed",6144,NULL,4,&task,1);
    if (ssid[0] && host[0]) {
        atomic_store(&active,true);
        xTaskNotifyGive(task);
    }
}

bool net_feed_set_ssid(const char *value) {
    if (!value || !value[0] || !config_lock) return false;
    xSemaphoreTake(config_lock,portMAX_DELAY);
    copy_text(ssid,sizeof(ssid),value);
    xSemaphoreGive(config_lock);
    return save_string("wifi_ssid",ssid);
}

bool net_feed_set_password(const char *value) {
    if (!config_lock) return false;
    xSemaphoreTake(config_lock,portMAX_DELAY);
    copy_text(password,sizeof(password),value ? value : "");
    xSemaphoreGive(config_lock);
    return save_string("wifi_password",password);
}

bool net_feed_start(const char *address, unsigned tcp_port) {
    if (!address || !address[0] || !tcp_port || !task) return false;
    xSemaphoreTake(config_lock,portMAX_DELAY);
    bool ready=ssid[0]!=0;
    if (ready) {
        copy_text(host,sizeof(host),address);
        port=tcp_port;
    }
    xSemaphoreGive(config_lock);
    if (!ready) return false;
    save_string("feed_host",host);
    save_port(port);
    atomic_store(&active,true);
    xTaskNotifyGive(task);
    return true;
}

void net_feed_stop(void) {
    atomic_store(&active,false);
    if (task) xTaskNotifyGive(task);
    if (frames) {
        char frame[FRAME_LEN];
        while (xQueueReceive(frames,frame,0)==pdTRUE) {}
    }
    save_string("feed_host","");
}

bool net_feed_send(const char *avr) {
    if (!avr || !frames || !atomic_load(&active)) return false;
    char frame[FRAME_LEN];
    copy_text(frame,sizeof(frame),avr);
    if (xQueueSend(frames,frame,0)!=pdTRUE) {
        atomic_fetch_add(&drop_count,1);
        return false;
    }
    return true;
}

bool net_feed_active(void) { return atomic_load(&active); }
unsigned net_feed_frames(void) { return atomic_load(&frame_count); }
unsigned net_feed_drops(void) { return atomic_load(&drop_count); }

const char *net_feed_wifi_state(void) {
    if (!atomic_load(&active)) return "off";
    return atomic_load(&wifi_connected) ? "connected" : "connecting";
}

void net_feed_status(char *out, size_t capacity) {
    if (!out || !capacity) return;
    if (!config_lock) {
        snprintf(out,capacity,"off");
        return;
    }
    xSemaphoreTake(config_lock,portMAX_DELAY);
    snprintf(out,capacity,"wifi=%s ssid=%s host=%s port=%u frames=%u drops=%u",
             net_feed_wifi_state(),ssid,host[0]?host:"-",port,
             net_feed_frames(),net_feed_drops());
    xSemaphoreGive(config_lock);
}

#else

void net_feed_init(void) {}
bool net_feed_set_ssid(const char *ssid) { (void)ssid; return false; }
bool net_feed_set_password(const char *password) { (void)password; return false; }
bool net_feed_start(const char *host, unsigned port) { (void)host; (void)port; return false; }
void net_feed_stop(void) {}
bool net_feed_send(const char *avr) { (void)avr; return false; }
bool net_feed_active(void) { return false; }
const char *net_feed_wifi_state(void) { return "off"; }
unsigned net_feed_frames(void) { return 0; }
unsigned net_feed_drops(void) { return 0; }
void net_feed_status(char *out, size_t capacity) {
    if (out && capacity) snprintf(out,capacity,"off");
}

#endif
