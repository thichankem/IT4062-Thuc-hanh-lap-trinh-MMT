#include "protocol.h"

static int client_sock = -1;

/* Handler SIGIO: đọc cạn tin nhắn từ server và in ra stdout bằng write() */
static void sigio_handler(int signo) {
    (void)signo;
    int saved_errno = errno;
    char buf[BUFFER_SIZE];

    while (1) {
        ssize_t n = recvfrom(client_sock, buf, sizeof(buf), 0, NULL, NULL);
        if (n < 0) {
            if (errno == EINTR) continue;
            break; /* EWOULDBLOCK / EAGAIN: đã đọc cạn socket */
        }
        if (n == 0) continue;

        ssize_t r = write(STDOUT_FILENO, buf, (size_t)n);
        (void)r;
        if (buf[n - 1] != '\n') {
            r = write(STDOUT_FILENO, "\n", 1);
            (void)r;
        }
    }

    errno = saved_errno;
}

/* Khởi tạo socket, bật SIGIO, đọc bàn phím bằng fgets() và gửi lên server */
int main(int argc, char *argv[]) {
    struct in_addr ip_addr;
    int port;
    struct sockaddr_in server_addr;
    char line[1024];
    char msg[BUFFER_SIZE];

    /* Step 1: Kiểm tra tham số và khởi tạo UDP socket */
    if (argc != 4) {
        fprintf(stderr, "Usage: %s <IPAddress> <PortNumber> <Nick>\n", argv[0]);
        return 1;
    }
    if (!parse_and_validate_ip(argv[1], &ip_addr)) {
        fprintf(stderr, "Error: Invalid IP address '%s'.\n", argv[1]);
        return 1;
    }
    if (!parse_and_validate_port(argv[2], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s'.\n", argv[2]);
        return 1;
    }
    if (argv[3][0] == '\0') {
        fprintf(stderr, "Error: Nick cannot be empty.\n");
        return 1;
    }
    const char *nick = argv[3];

    if ((client_sock = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        perror("socket");
        return 1;
    }

    /* Step 2: Cấu hình địa chỉ server và bật SIGIO (SA_RESTART cho fgets) */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((uint16_t)port);
    server_addr.sin_addr = ip_addr;

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigio_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGIO, &sa, NULL) < 0) {
        perror("sigaction");
        close(client_sock);
        return 1;
    }

    if (fcntl(client_sock, F_SETOWN, getpid()) < 0) {
        perror("F_SETOWN");
        close(client_sock);
        return 1;
    }

    int flags = fcntl(client_sock, F_GETFL, 0);
    if (flags < 0 || fcntl(client_sock, F_SETFL, flags | O_ASYNC | O_NONBLOCK) < 0) {
        perror("F_SETFL");
        close(client_sock);
        return 1;
    }

    snprintf(msg, sizeof(msg), "* %s vao phong", nick);
    sendto(client_sock, msg, strlen(msg), 0,
           (struct sockaddr *)&server_addr, sizeof(server_addr));

    /* Step 3: Chờ bàn phím bằng fgets; tin đến do sigio_handler đọc cạn và in ra */
    while (fgets(line, sizeof(line), stdin) != NULL) {
        trim_crlf(line);
        if (line[0] == '\0') continue;
        if (strcmp(line, QUIT_CMD) == 0) break;

        snprintf(msg, sizeof(msg), "%s: %s", nick, line);
        sendto(client_sock, msg, strlen(msg), 0,
               (struct sockaddr *)&server_addr, sizeof(server_addr));
    }

    snprintf(msg, sizeof(msg), "* %s roi phong", nick);
    sendto(client_sock, msg, strlen(msg), 0,
           (struct sockaddr *)&server_addr, sizeof(server_addr));
    sendto(client_sock, QUIT_CMD, strlen(QUIT_CMD), 0,
           (struct sockaddr *)&server_addr, sizeof(server_addr));

    close(client_sock);
    return 0;
}
