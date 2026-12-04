#ifndef LILYGO_NET_FEED_H
#define LILYGO_NET_FEED_H
#include <stdbool.h>
#include <stddef.h>

void net_feed_init(void);
bool net_feed_set_ssid(const char *ssid);
bool net_feed_set_password(const char *password);
bool net_feed_start(const char *host, unsigned port);
void net_feed_stop(void);
bool net_feed_send(const char *avr);
bool net_feed_active(void);
const char *net_feed_wifi_state(void);
unsigned net_feed_frames(void);
unsigned net_feed_drops(void);
void net_feed_status(char *out, size_t capacity);

#endif
