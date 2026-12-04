/* Shared serial-port setup for the host tools. The S3 USB line controls
 * double as boot and reset pins, so leave DTR and RTS alone. */
#define _DEFAULT_SOURCE
#include "serial.h"
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

int serial_open(const char *port) {
    int fd=open(port,O_RDWR|O_NOCTTY|O_NONBLOCK);
    if (fd<0) return -1;
    struct termios t;
    if (tcgetattr(fd,&t)<0) goto fail;
    cfmakeraw(&t);
    cfsetispeed(&t,B115200);
    cfsetospeed(&t,B115200);
    t.c_cflag|=CLOCAL|CREAD;
    t.c_cflag&=~HUPCL;
    if (tcsetattr(fd,TCSANOW,&t)<0) goto fail;
    return fd;
fail:
    close(fd);
    return -1;
}
