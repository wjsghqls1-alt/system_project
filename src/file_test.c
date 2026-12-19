#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
int main(void) {
    char buf[512] = {0};
    int fd = open("test_output.bin", O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) { perror("open"); return 1; }
    for (int i = 0; i < 8; i++) {
        if (write(fd, buf, sizeof buf) != sizeof buf) { perror("write"); close(fd); return 1; }
    }
    close(fd); return 0;
}
