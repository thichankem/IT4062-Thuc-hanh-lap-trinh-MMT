/**
 * @file server.c
 * @brief Chương trình UDP Server hỗ trợ Chat 2 Clients và lọc ký tự hợp lệ.
 *
 * Cấu trúc code mô phỏng theo chuẩn bài giảng UDP Server (Step 1, Step 2, Step 3).
 * Sinh viên: DoPhuHung - MSSV: 20235738
 */

#include "protocol.h"
#include <signal.h>

static volatile sig_atomic_t server_running = 1;

static void handle_signal(int sig) {
    (void)sig;
    server_running = 0;
}

int main(int argc, char *argv[]) {
    int server_sock;                /* Socket descriptor của server */
    int port;                       /* Cổng dịch vụ lắng nghe */
    struct sockaddr_in server;      /* Địa chỉ của server */
    struct sockaddr_in client;      /* Địa chỉ của client gửi gói tin đến */
    socklen_t sin_size;             /* Kích thước cấu trúc sockaddr_in */
    char buff[BUFFER_SIZE];         /* Bộ đệm nhận và gửi dữ liệu */
    ssize_t bytes_received;         /* Số byte thực tế nhận được */
    ClientSlot clients[MAX_CLIENTS];/* Danh sách quản lý 2 client slots */

    /* =========================================================================
     * Step 1: Kiểm tra tham số dòng lệnh và khởi tạo socket UDP
     * ========================================================================= */
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <PortNumber>\nExample: %s 5500\n", argv[0], argv[0]);
        return 1;
    }

    if (!parse_and_validate_port(argv[1], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s'. Port must be between 1 and 65535.\n", argv[1]);
        return 1;
    }

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    if ((server_sock = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        perror("Error creating UDP socket");
        return 1;
    }

    int optval = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));

    /* =========================================================================
     * Step 2: Gán (bind) địa chỉ IP và Port cho socket
     * ========================================================================= */
    memset(&server, 0, sizeof(server));
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = htonl(INADDR_ANY);
    server.sin_port = htons((uint16_t)port);

    if (bind(server_sock, (struct sockaddr *)&server, sizeof(server)) < 0) {
        perror("Error binding socket");
        close(server_sock);
        return 1;
    }

    printf("======================================================================\n");
    printf("[Server] UDP Server is running on port %d (supports 2 clients)...\n", port);
    printf("[Server] Receives string from one client, forwards to the other\n");
    printf("         (with sender's IP and Port) and vice versa.\n");
    printf("======================================================================\n");
    fflush(stdout);

    /* Khởi tạo 2 vị trí slot trống cho client */
    for (int i = 0; i < MAX_CLIENTS; i++) {
        memset(&clients[i].addr, 0, sizeof(clients[i].addr));
        clients[i].active = 0;
        clients[i].id = i + 1;
    }

    /* =========================================================================
     * Step 3: Lắng nghe, lọc ký tự và chuyển tiếp dữ liệu giữa 2 Clients
     * ========================================================================= */
    while (server_running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_sock, &readfds);

        struct timeval tv = { .tv_sec = 1, .tv_usec = 0 };
        if (select(server_sock + 1, &readfds, NULL, NULL, &tv) <= 0) {
            continue;
        }

        sin_size = sizeof(client);
        bytes_received = recvfrom(server_sock, buff, BUFFER_SIZE - 1, 0, (struct sockaddr *)&client, &sin_size);
        if (bytes_received < 0) continue;

        buff[bytes_received] = '\0';
        trim_crlf(buff);

        char sender_info[64];
        format_sockaddr(&client, sender_info, sizeof(sender_info));

        /* 3.1. Xác định Client đã kết nối trước đó hay chưa */
        int client_idx = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].active && are_sockaddrs_equal(&clients[i].addr, &client)) {
                client_idx = i;
                break;
            }
        }

        /* 3.2. Nếu là kết nối mới: Tìm slot trống để cấp phát */
        if (client_idx == -1) {
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (!clients[i].active) {
                    clients[i].addr = client;
                    clients[i].active = 1;
                    client_idx = i;
                    printf("[Server] Client %d connected from %s\n", clients[i].id, sender_info);
                    fflush(stdout);
                    break;
                }
            }

            /* Nếu cả 2 vị trí đều đã đầy: từ chối client thứ 3 */
            if (client_idx == -1) {
                sendto(server_sock, ERR_FULL, strlen(ERR_FULL), 0, (struct sockaddr *)&client, sin_size);
                continue;
            }
        }

        /* Bỏ qua nếu chỉ là gói tin khởi tạo kết nối (__CONNECT__) */
        if (strcmp(buff, CONNECT_TOKEN) == 0) continue;

        /* 3.3. Xử lý khi Client ngắt kết nối với token '@' hoặc '#' */
        if (strcmp(buff, "@") == 0 || strcmp(buff, "#") == 0) {
            printf("[Server] Client %d (%s) disconnected (exit token '%s').\n",
                   clients[client_idx].id, sender_info, buff);
            fflush(stdout);
            clients[client_idx].active = 0; /* Giải phóng slot */
            continue;
        }

        /* 3.4. Kiểm tra tính hợp lệ: Chỉ chấp nhận chữ cái và chữ số */
        if (!is_alphanumeric_str(buff)) {
            /* TUYỆT ĐỐI KHÔNG hiển thị kết quả lên màn hình server */
            sendto(server_sock, ERR_INVALID, strlen(ERR_INVALID), 0, (struct sockaddr *)&client, sin_size);
            continue;
        }

        /* 3.5. Chuỗi hợp lệ: Hiển thị lên server và chuyển tiếp sang Client kia */
        printf("[Client %d (%s)]: %s\n", clients[client_idx].id, sender_info, buff);
        fflush(stdout);

        int peer_idx = 1 - client_idx;
        if (clients[peer_idx].active) {
            char fwd_msg[BUFFER_SIZE + 128];
            snprintf(fwd_msg, sizeof(fwd_msg), "[%s]: %s", sender_info, buff);
            sendto(server_sock, fwd_msg, strlen(fwd_msg), 0,
                   (struct sockaddr *)&clients[peer_idx].addr, sizeof(clients[peer_idx].addr));
        }
    }

    /* Đóng socket khi kết thúc chương trình */
    printf("\n[Server] Shutting down server...\n");
    close(server_sock);
    return 0;
}
