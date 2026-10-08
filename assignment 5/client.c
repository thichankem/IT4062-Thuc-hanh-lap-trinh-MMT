/**
 * @file client.c
 * @brief Chương trình UDP Client đăng nhập và yêu cầu mã hóa mật khẩu SHA-256.
 *        Sinh viên: DoPhuHung - MSSV: 20235738
 */

#include "protocol.h"

// Nhập dữ liệu từ bàn phím (hỗ trợ cả gõ tay lẫn script tự động)
static int get_input(const char *prompt, char *buf, size_t size) {
    if (prompt) { printf("%s", prompt); fflush(stdout); }
    if (!fgets(buf, size, stdin)) return 0;
    if (prompt && !isatty(fileno(stdin))) printf("%s", buf);
    trim_newline(buf);
    return 1;
}

// Gửi thông điệp và nhận phản hồi từ Server qua UDP
static int send_and_recv(int sock, const struct sockaddr_in *srv, const char *msg, char *res, size_t size) {
    if (sendto(sock, msg, strlen(msg), 0, (struct sockaddr *)srv, sizeof(*srv)) < 0) return -1;
    ssize_t n = recvfrom(sock, res, size - 1, 0, NULL, NULL);
    if (n < 0) return -1;
    res[n] = '\0';
    trim_newline(res);
    return 0;
}

int main(int argc, char *argv[]) {
    struct in_addr server_ip;
    int port;

    if (argc != 3 || !validate_ip(argv[1], &server_ip) || !validate_port(argv[2], &port)) {
        fprintf(stderr, "Usage: %s <IPAddress> <PortNumber>\n", argv[0]);
        return 1;
    }

    int client_sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (client_sock < 0) {
        perror("socket error");
        return 1;
    }

    struct timeval tv = { .tv_sec = 5, .tv_usec = 0 };
    setsockopt(client_sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in srv_addr = {
        .sin_family = AF_INET,
        .sin_port = htons((uint16_t)port),
        .sin_addr = server_ip
    };

    char buff[BUFFER_SIZE], res[BUFFER_SIZE];
    int is_logged_in = 0;

    // 1. Giai đoạn đăng nhập
    while (!is_logged_in) {
        if (!get_input("username: ", buff, sizeof(buff))) break;
        if (buff[0] == '\0') continue;

        if (send_and_recv(client_sock, &srv_addr, buff, res, sizeof(res)) < 0) {
            fprintf(stderr, "Error: Khong nhan duoc phan hoi tu Server.\n");
            break;
        }

        if (strcmp(res, "Insert password") == 0) {
            if (!get_input("password: ", buff, sizeof(buff))) break;
            if (send_and_recv(client_sock, &srv_addr, buff, res, sizeof(res)) < 0) break;
            printf("%s\n", res); fflush(stdout);
            if (strcmp(res, "OK") == 0) is_logged_in = 1;
        } else {
            printf("%s\n", res); fflush(stdout);
        }
    }

    // 2. Giai đoạn mã hóa mật khẩu SHA-256 (sau khi đăng nhập)
    while (is_logged_in) {
        if (!get_input(NULL, buff, sizeof(buff))) strcpy(buff, "bye");
        int is_exit = (buff[0] == '\0' || strcasecmp(buff, "bye") == 0);

        if (send_and_recv(client_sock, &srv_addr, is_exit ? "bye" : buff, res, sizeof(res)) < 0) break;
        printf("%s\n", res); fflush(stdout);

        if (is_exit) break;
    }

    close(client_sock);
    return 0;
}
