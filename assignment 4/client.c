/**
 * @file client.c
 * @brief Chương trình UDP Client gửi nhận dữ liệu và chat qua Server.
 *
 * Cấu trúc code mô phỏng theo chuẩn bài giảng UDP Client (Step 1, Step 2, Step 3).
 * Sinh viên: DoPhuHung - MSSV: 20235738
 */

#include "protocol.h"

int main(int argc, char *argv[]) { argument count 
    int client_sock;                 /* Socket descriptor của client */
    struct in_addr ip_addr;          /* Địa chỉ IP phân giải của server */
    int port;                        /* Cổng của server */
    struct sockaddr_in server_addr;  /* Cấu trúc lưu thông tin địa chỉ server đích */
    socklen_t sin_size;              /* Kích thước cấu trúc sockaddr_in */
    char buff[BUFFER_SIZE];          /* Bộ đệm lưu dữ liệu gửi và nhận */

    /* =========================================================================
     * Step 1: Kiểm tra tham số dòng lệnh và khởi tạo socket UDP
     * ========================================================================= */
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <IPAddress> <PortNumber>\nExample: %s 127.0.0.1 5500\n",
                argv[0], argv[0]);
        return 1;
    }

    if (!parse_and_validate_ip(argv[1], &ip_addr)) {
        fprintf(stderr, "Error: Invalid IP address '%s'.\n", argv[1]);
        return 1;
    }

    if (!parse_and_validate_port(argv[2], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s'. Port must be between 1 and 65535.\n", argv[2]);
        return 1;
    }

    if ((client_sock = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        perror("Error creating UDP socket");
        return 1;
    }

    /* =========================================================================
     * Step 2: Xác định thông tin địa chỉ của Server đích và gửi gói tin bắt tay
     * ========================================================================= */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((uint16_t)port);
    server_addr.sin_addr = ip_addr;
    sin_size = sizeof(server_addr);

    /* Gửi gói tin khởi tạo (__CONNECT__) để server ghi nhận vị trí slot */
    sendto(client_sock, CONNECT_TOKEN, strlen(CONNECT_TOKEN), 0,
           (struct sockaddr *)&server_addr, sin_size);

    printf("Connected to server %s at port %d\n[You]: ", argv[1], port);
    fflush(stdout);

    int is_terminal = isatty(STDIN_FILENO);

    /* =========================================================================
     * Step 3: Giao tiếp hai chiều với Server (Vừa nhập bàn phím, vừa lắng nghe)
     * ========================================================================= */
    while (1) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(STDIN_FILENO, &readfds);
        FD_SET(client_sock, &readfds);

        int maxfd = (client_sock > STDIN_FILENO) ? client_sock : STDIN_FILENO;
        if (select(maxfd + 1, &readfds, NULL, NULL, NULL) <= 0) continue;

        /* 3.1. Người dùng nhập dữ liệu từ bàn phím */
        if (FD_ISSET(STDIN_FILENO, &readfds)) {
            char sendbuf[BUFFER_SIZE];
            if (!fgets(sendbuf, sizeof(sendbuf), stdin)) break;

            trim_crlf(sendbuf);

            /* Ấn Enter trực tiếp: chỉ vẽ lại prompt */
            if (strlen(sendbuf) == 0) {
                printf("[You]: ");
                fflush(stdout);
                continue;
            }

            /* Nhập '@' hoặc '#': báo server và thoát an toàn sạch sẽ */
            if (strcmp(sendbuf, "@") == 0 || strcmp(sendbuf, "#") == 0) {
                sendto(client_sock, sendbuf, strlen(sendbuf), 0,
                       (struct sockaddr *)&server_addr, sin_size);
                break;
            }

            /* Gửi chuỗi lên server */
            sendto(client_sock, sendbuf, strlen(sendbuf), 0,
                   (struct sockaddr *)&server_addr, sin_size);
            printf("[You]: ");
            fflush(stdout);
        }

        /* 3.2. Có gói tin gửi đến từ server */
        if (FD_ISSET(client_sock, &readfds)) {
            struct sockaddr_in from;
            socklen_t from_len = sizeof(from);

            ssize_t n = recvfrom(client_sock, buff, BUFFER_SIZE - 1, 0,
                                 (struct sockaddr *)&from, &from_len);
            if (n <= 0) continue;
            buff[n] = '\0';

            /* Hiển thị tin nhắn nhận được và in lại prompt [You]: */
            if (is_terminal) {
                printf("\r\033[K%s\n[You]: ", buff);
            } else {
                printf("%s\n[You]: ", buff);
            }
            fflush(stdout);
        }
    }

    /* Đóng socket khi hoàn tất */
    close(client_sock);
    return 0;
}
