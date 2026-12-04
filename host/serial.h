#ifndef RECEIVER_SERIAL_H
#define RECEIVER_SERIAL_H

/* Open the receiver console without touching DTR/RTS. */
int serial_open(const char *port);

#endif
