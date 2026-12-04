#ifndef LILYGO_FEED_H
#define LILYGO_FEED_H
#include "receiver.h"
#include <stdbool.h>
#include <stddef.h>

/* Standard AVR frames for dump1090/readsb raw input. */
bool feed_eligible(const Result *result);
size_t feed_format_avr(const Result *result, char *out, size_t capacity);

#endif
