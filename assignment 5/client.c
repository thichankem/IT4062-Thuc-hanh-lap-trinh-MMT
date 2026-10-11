/**
 * @file client.c
 * @brief Chương trình UDP Client đăng nhập và yêu cầu mã hóa mật khẩu SHA-256.
 *
 * Cấu trúc code được thiết kế cực kỳ ngắn gọn, dễ hiểu và tự nhiên:
 * - Bước 1: Kiểm tra IP, Port và khởi tạo socket UDP
 * - Bước 2: Vòng lặp đăng nhập (nhập username -> nhận "Insert password" -> nhập password -> nhận kết quả)
 * - Bước 3: Vòng lặp mã hóa SHA-256 (nhập chuỗi -> nhận mã hash) cho tới khi nhập xâu rỗng hoặc 'bye'
 */

#include "protocol.h"

int main(int argc, char *argv[]) {
    struct in_addr server_ip;
    int port;

    /* =========================================================================
     * BƯỚC 1: Kiểm tra tham số dòng lệnh và khởi tạo UDP Socket
     * ========================================================================= */
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <IPAddress> <PortNumber>\nExample: %s 127.0.0.1 5500\n", argv[0], argv[0]);
        return 1;
    }

    if (!validate_ip(argv[1], &server_ip)) {
        fprintf(stderr, "Error: Invalid IP address '%s'.\n", argv[1]);
        return 1;
    }

    if (!validate_port(argv[2], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s'. Port must be between 1 and 65535.\n", argv[2]);
        return 1;
    }

    int client_sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (client_sock < 0) {
        perror("Error creating UDP socket");
        return 1;
    }

    /* Đặt thời gian chờ nhận phản hồi 5s để tránh treo tiến trình */
    struct timeval tv = { .tv_sec = 5, .tv_usec = 0 };
    setsockopt(client_sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((uint16_t)port);
    server_addr.sin_addr = server_ip;
    socklen_t server_len = sizeof(server_addr);

    char send_buff[BUFFER_SIZE];
    char recv_buff[BUFFER_SIZE];
    int is_logged_in = 0;

    /* =========================================================================
     * BƯỚC 2: Giai đoạn xác thực đăng nhập
     * ========================================================================= */
    while (!is_logged_in) {
        printf("username: ");
        fflush(stdout);

        if (!fgets(send_buff, sizeof(send_buff), stdin)) break;
        if (!isatty(fileno(stdin))) printf("%s", send_buff);
        trim_newline(send_buff);
        if (strlen(send_buff) == 0) continue;

        /* Gửi username lên Server */
        sendto(client_sock, send_buff, strlen(send_buff), 0,
               (struct sockaddr *)&server_addr, server_len);

        /* Nhận phản hồi yêu cầu mật khẩu ("Insert password") */
        ssize_t n = recvfrom(client_sock, recv_buff, sizeof(recv_buff) - 1, 0, NULL, NULL);
        if (n < 0) {
            fprintf(stderr, "Error: Khong nhan duoc phan hoi tu Server (kiem tra Server da chay dung Port %d chua!)\n", port);
            break;
        }
        recv_buff[n] = '\0';
        trim_newline(recv_buff);

        if (strcmp(recv_buff, "Insert password") == 0) {
            printf("password: ");
            fflush(stdout);

            if (!fgets(send_buff, sizeof(send_buff), stdin)) break;
            if (!isatty(fileno(stdin))) printf("%s", send_buff);
            trim_newline(send_buff);

            /* Gửi password lên Server */
            sendto(client_sock, send_buff, strlen(send_buff), 0,
               (struct sockaddr *)&server_addr, server_len);

            /* Nhận kết quả xác thực (OK / Not OK / Account is blocked / Account not ready) */
            n = recvfrom(client_sock, recv_buff, sizeof(recv_buff) - 1, 0, NULL, NULL);
            if (n < 0) {
                fprintf(stderr, "Error: Khong nhan duoc phan hoi tu Server\n");
                break;
            }
            recv_buff[n] = '\0';
            trim_newline(recv_buff);

            printf("%s\n", recv_buff);
            fflush(stdout);

            if (strcmp(recv_buff, "OK") == 0) {
                is_logged_in = 1; /* Chuyển sang trạng thái đã đăng nhập */
            }
        } else {
            printf("%s\n", recv_buff);
            fflush(stdout);
        }
    }

    /* =========================================================================
     * BƯỚC 3: Giai đoạn sau đăng nhập (Mã hóa SHA-256 hoặc Thoát)
     * ========================================================================= */
    if (is_logged_in) {
        while (1) {
            if (!fgets(send_buff, sizeof(send_buff), stdin)) {
                strcpy(send_buff, "bye"); /* Khi gặp Ctrl+D (EOF), tự gửi 'bye' để thoát */
            } else {
                trim_newline(send_buff);
            }

            /* Nhập xâu rỗng (ấn Enter ngay) hoặc nhập 'bye' -> Đăng xuất và thoát */
            if (strlen(send_buff) == 0 || strcasecmp(send_buff, "bye") == 0) {
                sendto(client_sock, "bye", 3, 0,
                       (struct sockaddr *)&server_addr, server_len);

                ssize_t n = recvfrom(client_sock, recv_buff, sizeof(recv_buff) - 1, 0, NULL, NULL);
                if (n > 0) {
                    recv_buff[n] = '\0';
                    trim_newline(recv_buff);
                    printf("%s\n", recv_buff);
                    fflush(stdout);
                }
                break;
            }

            /* Gửi chuỗi ký tự lên Server để mã hóa */
            sendto(client_sock, send_buff, strlen(send_buff), 0,
                   (struct sockaddr *)&server_addr, server_len);

            /* Nhận kết quả băm SHA-256 hoặc thông báo Error */
            ssize_t n = recvfrom(client_sock, recv_buff, sizeof(recv_buff) - 1, 0, NULL, NULL);
            if (n < 0) {
                fprintf(stderr, "Error: Khong nhan duoc phan hoi tu Server\n");
                break;
            }
            recv_buff[n] = '\0';
            trim_newline(recv_buff);

            printf("%s\n", recv_buff);
            fflush(stdout);
        }
    }

    close(client_sock);
    return 0;
}
