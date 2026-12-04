#ifndef LILYGO_LAUNCHER_H
#define LILYGO_LAUNCHER_H
#include <stdbool.h>

/* True when this app was started from an OTA slot by a firmware that keeps a
 * factory/test home partition, which is how Pirata Launcher arranges things. */
bool launcher_available(void);

/* Erase otadata and restart into the home partition. Returns false only when
 * there is no OTA metadata to clear; success never returns. */
bool launcher_exit(void);

#endif
