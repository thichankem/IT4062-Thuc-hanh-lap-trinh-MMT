#include "protocol.h"

static int server_sock = -1;
static ClientSlot clients[MAX_CLIENTS];
static int sigio_count = 0;

/* Ghi len byte ra stdout bằng write() (an toàn trong signal handler) */
static void write_bytes(const char *buf, size_t len) {
    ssize_t r = write(STDOUT_FILENO, buf, len);
    (void)r;
}

/* In chuỗi ký tự ra stdout bằng write() */
static void write_str(const char *s) {
    size_t len = 0;
    while (s[len]) len++;
    write_bytes(s, len);
}

/* Chuyển số nguyên >= 0 sang chuỗi và in ra stdout bằng write() */
static void write_int(int n) {
    char buf[16];
    int i = sizeof(buf);
    if (n == 0) {
        write_bytes("0", 1);
        return;
    }
    while (n > 0) {
        buf[--i] = (char)('0' + (n % 10));
        n /= 10;
    }
    write_bytes(buf + i, sizeof(buf) - (size_t)i);
}

/* Handler SIGIO: đọc cạn socket, quản lý thành viên và chuyển tiếp tin */
static void sigio_handler(int signo) {
    (void)signo;
    int saved_errno = errno;
    char buf[BUFFER_SIZE];
    struct sockaddr_in cli;
    socklen_t len;
    int count = 0;

    while (1) {
        len = sizeof(cli);
        ssize_t n = recvfrom(server_sock, buf, sizeof(buf), 0,
                             (struct sockaddr *)&cli, &len);
        if (n < 0) {
            if (errno == EINTR) continue;
            break; /* EWOULDBLOCK / EAGAIN: đã đọc cạn socket */
        }
        if (n == 0) continue; /* Gói rỗng (0 byte): bỏ qua, đọc tiếp */

        count++;

        int idx = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].active && are_sockaddrs_equal(&clients[i].addr, &cli)) {
                idx = i;
                break;
            }
        }

        /* Gói đúng 5 byte /quit: xóa người gửi, không chuyển tiếp */
        if (n == 5 && memcmp(buf, QUIT_CMD, 5) == 0) {
            if (idx != -1) clients[idx].active = 0;
            continue;
        }

        /* Thành viên mới: thêm vào slot trống (tối đa 50) */
        if (idx == -1) {
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (!clients[i].active) {
                    clients[i].addr = cli;
                    clients[i].active = 1;
                    idx = i;
                    break;
                }
            }
            if (idx == -1) {
                sendto(server_sock, MSG_FULL, sizeof(MSG_FULL) - 1, 0,
                       (struct sockaddr *)&cli, len);
                continue;
            }
        }

        /* In tin ra màn hình và chuyển nguyên văn cho các thành viên khác */
        write_bytes(buf, (size_t)n);
        if (buf[n - 1] != '\n') write_bytes("\n", 1);

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].active && i != idx) {
                sendto(server_sock, buf, (size_t)n, 0,
                       (struct sockaddr *)&clients[i].addr, sizeof(clients[i].addr));
            }
        }
    }

    if (count > 0) {
        sigio_count++;
        write_str("[SIGIO] lan #");
        write_int(sigio_count);
        write_str(": doc ");
        write_int(count);
        write_str(" goi\n");
    }

    errno = saved_errno;
}

/* Khởi tạo UDP socket, bind cổng, bật SIGIO và chờ bằng pause() */
int main(int argc, char *argv[]) {
    int port;
    struct sockaddr_in server;

    /* Step 1: Kiểm tra tham số và khởi tạo UDP socket */
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <PortNumber>\n", argv[0]);
        return 1;
    }
    if (!parse_and_validate_port(argv[1], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s'.\n", argv[1]);
        return 1;
    }

    if ((server_sock = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        perror("socket");
        return 1;
    }

    int optval = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));

    /* Step 2: Bind địa chỉ IP và Port */
    memset(&server, 0, sizeof(server));
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = htonl(INADDR_ANY);
    server.sin_port = htons((uint16_t)port);

    if (bind(server_sock, (struct sockaddr *)&server, sizeof(server)) < 0) {
        perror("bind");
        close(server_sock);
        return 1;
    }

    memset(clients, 0, sizeof(clients));
    printf("Chat server dang chay o cong %d (toi da %d thanh vien)\n", port, MAX_CLIENTS);
    fflush(stdout);

    /* Step 3: Đăng ký SIGIO, F_SETOWN, O_ASYNC | O_NONBLOCK và chờ bằng pause() */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigio_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGIO, &sa, NULL) < 0) {
        perror("sigaction");
        close(server_sock);
        return 1;
    }

    if (fcntl(server_sock, F_SETOWN, getpid()) < 0) {
        perror("F_SETOWN");
        close(server_sock);
        return 1;
    }

    int flags = fcntl(server_sock, F_GETFL, 0);
    if (flags < 0 || fcntl(server_sock, F_SETFL, flags | O_ASYNC | O_NONBLOCK) < 0) {
        perror("F_SETFL");
        close(server_sock);
        return 1;
    }

    while (1) {
        pause();
    }

    close(server_sock);
    return 0;
}
