#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <sys/types.h>

int main(void){
    const char* path="old.bin";
    int fd;
    off_t size;
    ssize_t r;
    char *buf;

    fd = open(path, O_RDONLY, 0);
    printf("open=%d errno=%d %s\n", fd, errno, strerror(errno));
    if (fd<0) return 1;
    size = lseek(fd, 0, SEEK_END);
    printf("lseek end=%lld errno=%d %s\n", (long long)size, errno, strerror(errno));
    if (size==-1) return 2;
    if (lseek(fd, 0, SEEK_SET)!=0){
        printf("lseek set errno=%d %s\n", errno, strerror(errno));
        return 3;
    }
    buf = malloc((size_t)size+1);
    if (!buf){ printf("malloc fail\n"); return 4; }
    r = read(fd, buf, (size_t)size);
    printf("read returned=%lld errno=%d %s\n", (long long)r, errno, strerror(errno));
    if (r!=(ssize_t)size){ printf("read mismatch: expected %lld got %lld\n", (long long)size, (long long)r); }
    if (close(fd)==-1){ printf("close failed errno=%d %s\n", errno, strerror(errno)); }
    free(buf);
    return 0;
}
