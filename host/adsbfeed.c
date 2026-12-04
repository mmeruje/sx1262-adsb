/* Send AVR frames from the receiver's USB console to a dump1090/readsb
 * raw-input TCP port. */
#define _DEFAULT_SOURCE
#include "serial.h"
#include <errno.h>
#include <netdb.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t stop;

static long long milliseconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (long long)t.tv_sec*1000+t.tv_nsec/1000000;
}

static void on_signal(int signal_number) {
    (void)signal_number;
    stop=1;
}

static int connect_tcp(const char *host, const char *port) {
    struct addrinfo hints={.ai_socktype=SOCK_STREAM};
    struct addrinfo *result;
    if (getaddrinfo(host,port,&hints,&result)!=0) return -1;
    int fd=-1;
    for (struct addrinfo *ai=result; ai; ai=ai->ai_next) {
        fd=socket(ai->ai_family,ai->ai_socktype,ai->ai_protocol);
        if (fd<0) continue;
        if (connect(fd,ai->ai_addr,ai->ai_addrlen)==0) break;
        close(fd);
        fd=-1;
    }
    freeaddrinfo(result);
    return fd;
}

static bool write_all(int fd, const char *data, size_t size) {
    while (size) {
        ssize_t n=write(fd,data,size);
        if (n<0) {
            if (errno==EINTR) continue;
            return false;
        }
        data+=n;
        size-=(size_t)n;
    }
    return true;
}

int main(int argc, char **argv) {
    const char *port=NULL, *host="127.0.0.1", *tcp_port="30001";
    for (int i=1; i<argc; i++) {
        if (!strcmp(argv[i],"--port") && i+1<argc) port=argv[++i];
        else if (!strcmp(argv[i],"--host") && i+1<argc) host=argv[++i];
        else if (!strcmp(argv[i],"--tcp-port") && i+1<argc) tcp_port=argv[++i];
        else if (!strcmp(argv[i],"--help")) {
            printf("usage: adsbfeed --port PORT [--host HOST] [--tcp-port PORT]\n");
            return 0;
        } else {
            fprintf(stderr,"unknown argument: %s\n",argv[i]);
            return 2;
        }
    }
    if (!port) {
        fputs("usage: adsbfeed --port PORT [--host HOST] [--tcp-port PORT]\n",stderr);
        return 2;
    }

    signal(SIGINT,on_signal);
    signal(SIGTERM,on_signal);
    signal(SIGPIPE,SIG_IGN);

    int serial=serial_open(port);
    if (serial<0) { perror(port); return 1; }
    if (!write_all(serial,"feed avr\n",9)) {
        perror("serial write");
        close(serial);
        return 1;
    }

    int tcp=-1;
    long long next_connect=0;
    char line[4096];
    size_t used=0;
    bool truncated=false;
    while (!stop) {
        long long now=milliseconds();
        if (tcp<0 && now>=next_connect) {
            tcp=connect_tcp(host,tcp_port);
            if (tcp<0) {
                fprintf(stderr,"waiting for %s:%s\n",host,tcp_port);
                next_connect=now+2000;
            } else {
                fprintf(stderr,"connected to %s:%s\n",host,tcp_port);
            }
        }

        struct pollfd p={.fd=serial,.events=POLLIN};
        int ready=poll(&p,1,250);
        if (ready<0 && errno!=EINTR) break;
        if (ready<=0) continue;
        char buffer[2048];
        ssize_t n=read(serial,buffer,sizeof(buffer));
        if (n<0) {
            if (errno==EINTR || errno==EAGAIN) continue;
            perror("serial read");
            break;
        }
        if (n==0) break;
        for (ssize_t i=0; i<n; i++) {
            char ch=buffer[i];
            if (ch=='\r') continue;
            if (ch!='\n') {
                if (used+1<sizeof(line)) line[used++]=ch;
                else truncated=true;
                continue;
            }
            line[used]=0;
            if (!truncated && line[0]=='*' && line[used-1]==';') {
                if (tcp>=0 && !write_all(tcp,line,used)) {
                    fprintf(stderr,"feed connection lost\n");
                    close(tcp);
                    tcp=-1;
                    next_connect=milliseconds()+2000;
                } else if (tcp>=0) {
                    write_all(tcp,"\n",1);
                }
            } else if (!strncmp(line,"SXFEED",6)) {
                fprintf(stderr,"%s\n",line);
            }
            used=0;
            truncated=false;
        }
    }

    write_all(serial,"feed off\n",9);
    if (tcp>=0) close(tcp);
    close(serial);
    return 0;
}
