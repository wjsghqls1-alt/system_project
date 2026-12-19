#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
int main(void) {
    int fds[256], n = 0, result = 1;
    while (n < 256) {
        int fd = open("/dev/null", O_RDONLY);
        if (fd < 0) { result = errno == EMFILE ? 0 : 1; perror("open"); break; }
        fds[n++] = fd;
    }
    printf("Opened descriptors: %d\n", n);
    while (n > 0) close(fds[--n]);
    return result;
}
