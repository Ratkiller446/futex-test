/*
 * linux_sendfile_test.c
 *
 * Test program for Linux sendfile(2) compatibility on NetBSD.
 * Defines syscall numbers derived from NetBSD/linux compat.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/types.h>
/* Syscall numbers */
#ifdef __x86_64__
#define SYS_sendfile 40
typedef long linux_off_t;
#elif defined(__i386__)
#define SYS_sendfile 187
#define SYS_sendfile64 239
typedef long linux_off_t;
#else
#error "Unsupported architecture"
#endif
/* Linux sendfile signature: ssize_t sendfile(int out_fd, int in_fd, off_t *offset, size_t count); */
/* We use syscall() directly */
int main(int argc, char *argv[]) {
    int fd_in, fd_out;
    int sv[2]; /* Socket pair */
    char buf[1024];
    const char *test_data = "Hello Sendfile World!\n";
    size_t data_len = strlen(test_data);
    linux_off_t offset = 0;
    ssize_t ret;
    int status = 0;
    printf("Starting linux_sendfile_test...\n");
    /* Create input file */
    fd_in = open("test_in.txt", O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd_in < 0) {
        perror("open(test_in.txt)");
        return 1;
    }
    if (write(fd_in, test_data, data_len) != (ssize_t)data_len) {
        perror("write");
        return 1;
    }
    /* fsync(fd_in); */ /* Ensure data is on disk usually not needed for loopback fs */
    
    /* Reset offset for reading? sendfile takes explicit offset if provided */
    /* But if we use NULL offset, we need file pointer at 0? */
    /* Let's test explicit offset first */
    
    /* Create socket pair */
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) < 0) {
        perror("socketpair");
        return 1;
    }
    fd_out = sv[0]; /* Write to this one */
    
    /* Test 1: Explicit offset 0 */
    printf("Test 1: sendfile with explicit offset 0\n");
    offset = 0;
    ret = syscall(SYS_sendfile, fd_out, fd_in, &offset, data_len);
    if (ret < 0) {
        perror("syscall(sendfile)");
        if (errno == ENOSYS) {
             printf("FAIL: syscall not implemented (ENOSYS)\n");
             return 1;
        }
    } else {
        printf("syscall returned: %ld\n", (long)ret);
        if (ret != (ssize_t)data_len) {
            printf("FAIL: expected %zu bytes sent, got %ld\n", data_len, (long)ret);
            status = 1;
        } else {
            /* Verify data received on sv[1] */
            memset(buf, 0, sizeof(buf));
            ssize_t nrecv = read(sv[1], buf, sizeof(buf));
            if (nrecv < 0) {
                perror("read from socket");
                status = 1;
            } else {
                buf[nrecv] = '\0';
                printf("Received: '%s'\n", buf);
                if (strcmp(buf, test_data) != 0) {
                     printf("FAIL: Data mismatch\n");
                     status = 1;
                } else {
                     printf("PASS: Data matches\n");
                }
            }
            /* Verify offset updated */
            if (offset != (linux_off_t)data_len) {
                printf("FAIL: offset not updated correctly. Expected %zu, got %ld\n", data_len, (long)offset);
                /* Note: Implementation must update user's offset variable */
                status = 1;
            } else {
                printf("PASS: offset updated correctly\n");
            }
        }
    }
    /* Test 2: Implicit offset (NULL pointer) */
    printf("\nTest 2: sendfile with NULL offset (implicit)\n");
    /* Reset file offset using lseek */
    if (lseek(fd_in, 0, SEEK_SET) < 0) {
        perror("lseek");
        return 1;
    }
    
    /* Drain socket */
    /* Actually we can reuse socket or create new one. Reusing is fine if empty. */
    
    ret = syscall(SYS_sendfile, fd_out, fd_in, NULL, data_len);
    if (ret < 0) {
        perror("syscall(sendfile) NULL offset");
        status = 1;
    } else {
        printf("syscall returned: %ld\n", (long)ret);
         /* Verify data received on sv[1] */
        memset(buf, 0, sizeof(buf));
        ssize_t nrecv = read(sv[1], buf, sizeof(buf));
        if (nrecv < 0) {
            perror("read from socket");
             status = 1;
        } else {
             buf[nrecv] = '\0';
             printf("Received: '%s'\n", buf);
             if (strcmp(buf, test_data) != 0) {
                  printf("FAIL: Data mismatch\n");
                  status = 1;
             } else {
                  printf("PASS: Data matches\n");
             }
        }
    }
    close(fd_in);
    close(sv[0]);
    close(sv[1]);
    unlink("test_in.txt");
    return status;
}
