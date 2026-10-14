/*
 * server.c - TCP Server: Xử lý xâu MD5 tách chữ/số & Truyền nhận tệp kiểm tra toàn vẹn
 */

#include "protocol.h"

#define BACKLOG 10

/* Hàm xử lý giao tiếp với 1 client */
void handle_client(int sock, const char *client_ip, int client_port) {
    char client_id[64];
    snprintf(client_id, sizeof(client_id), "%s:%d", client_ip, client_port);
    printf("[%s] Client connected.\n", client_id);
    fflush(stdout);

    char header[MAX_LINE_LEN];

    while (1) {
        /* Nhận dòng tiêu đề từ client */
        int line_len = recv_line(sock, header, sizeof(header));
        if (line_len <= 0) {
            /* Client ngắt kết nối hoặc có lỗi */
            break;
        }

        /* Chế độ 1: Nhận chuỗi ký tự */
        if (strncmp(header, "STR ", 4) == 0) {
            long str_len = atol(header + 4);
            if (str_len < 0 || str_len > 1000000) {
                send_line(sock, "Error: Invalid string length");
                continue;
            }

            char *str_buf = (char *)malloc(str_len + 1);
            if (!str_buf) {
                send_line(sock, "Error: Server out of memory");
                continue;
            }

            if (recv_all(sock, str_buf, str_len) <= 0) {
                free(str_buf);
                break;
            }
            str_buf[str_len] = '\0';

            /* Kiểm tra xâu chỉ gồm chữ cái và chữ số */
            if (!is_alphanumeric_buf(str_buf, str_len)) {
                printf("[%s] Received string: \"%s\"\n", client_id, str_buf);
                printf("    -> Error: String contains non-alphanumeric characters. Error message sent.\n");
                fflush(stdout);
                send_line(sock, "Error: String contains non-alphanumeric characters");
            } else {
                /* Tính MD5 in hoa bằng lệnh md5sum */
                char md5[33] = {0};
                md5_string(str_buf, md5);

                /* Tách chữ cái và chữ số */
                char letters[33] = {0};
                char digits[33] = {0};
                split_md5(md5, letters, digits);

                printf("[%s] Received string: \"%s\"\n", client_id, str_buf);
                printf("    MD5          : %s\n", md5);
                printf("    Letters      : %s\n", letters);
                printf("    Digits       : %s\n", digits);
                fflush(stdout);

                /* Gửi 2 xâu về client bằng 2 lần gọi send riêng biệt */
                send_line(sock, letters);
                send_line(sock, digits);
            }
            free(str_buf);
        }
        /* Chế độ 2: Nhận tệp tin */
        else if (strncmp(header, "FILE ", 5) == 0) {
            long long file_size = 0;
            char filename[256] = {0};
            if (sscanf(header + 5, "%lld %255s", &file_size, filename) < 2) {
                send_line(sock, "Error: Bad FILE header");
                continue;
            }

            const char *orig_name = get_filename_from_path(filename);

            /* Kiểm tra giới hạn dung lượng < 10MB */
            if (file_size >= MAX_FILE_SIZE) {
                printf("[%s] Rejected file \"%s\": size %lld bytes >= 10MB\n", client_id, orig_name, file_size);
                fflush(stdout);
                send_line(sock, "Error: File size must be less than 10MB");
                continue;
            }

            /* Tạo thư mục received_files nếu chưa có */
            mkdir("received_files", 0777);

            char save_path[512];
            snprintf(save_path, sizeof(save_path), "received_files/%s_%d_%s", client_ip, client_port, orig_name);

            /* Cấp phát bộ đệm nhận toàn bộ tệp */
            unsigned char *file_buf = (unsigned char *)malloc(file_size > 0 ? (size_t)file_size : 1);
            if (!file_buf) {
                send_line(sock, "Error: Server out of memory");
                continue;
            }

            if (file_size > 0) {
                if (recv_all(sock, file_buf, (size_t)file_size) <= 0) {
                    free(file_buf);
                    break;
                }
            }

            /* Lưu tệp ra ổ đĩa */
            FILE *fp = fopen(save_path, "wb");
            if (fp) {
                if (file_size > 0) {
                    fwrite(file_buf, 1, (size_t)file_size, fp);
                }
                fclose(fp);
            }

            /* Tính MD5 bằng lệnh md5sum của tệp đã lưu */
            char md5[33] = {0};
            md5_file(save_path, md5);

            /* In thông tin tệp tiếp nhận */
            printf("[%s] Received file: \"%s\"\n", client_id, orig_name);
            printf("    Saved at    : %s\n", save_path);
            printf("    File size   : %lld bytes\n", file_size);

            /* Nếu là file text thì in nội dung ra màn hình */
            if (is_text_buffer(file_buf, (size_t)file_size)) {
                printf("    ----------------------- FILE CONTENT -----------------------\n");
                if (file_size > 0) {
                    fwrite(file_buf, 1, (size_t)file_size, stdout);
                    if (file_buf[file_size - 1] != '\n') {
                        putchar('\n');
                    }
                }
                printf("    ----------------------- END CONTENT ------------------------\n");
            }

            printf("    MD5         : %s\n", md5);
            fflush(stdout);

            /* Gửi lại mã MD5 cho client */
            send_line(sock, md5);
            free(file_buf);
        } else {
            send_line(sock, "Error: Unknown command");
        }
    }

    printf("[%s] Client disconnected.\n", client_id);
    fflush(stdout);
}

int main(int argc, char *argv[]) {
    /* Đảm bảo stdout không bị buffer khi chấm điểm tự động */
    setvbuf(stdout, NULL, _IONBF, 0);

    /* Kiểm tra tham số dòng lệnh */
    if (argc != 2) {
        printf("Usage: %s PortNumber\n", argv[0]);
        printf("Example: %s 5500\n", argv[0]);
        return 1;
    }

    int port = 0;
    if (!parse_and_validate_port(argv[1], &port)) {
        printf("Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[1]);
        return 1;
    }

    /* Tạo socket lắng nghe */
    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family      = AF_INET;
    serv_addr.sin_port        = htons(port);
    serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(listen_sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("bind");
        close(listen_sock);
        return 1;
    }

    if (listen(listen_sock, BACKLOG) < 0) {
        perror("listen");
        close(listen_sock);
        return 1;
    }

    printf("TCP server started at port %d. Waiting for clients...\n", port);
    fflush(stdout);

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int conn_sock = accept(listen_sock, (struct sockaddr *)&client_addr, &addr_len);
        if (conn_sock < 0) {
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }

        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
        int client_port = ntohs(client_addr.sin_port);

        /* Phục vụ từng client tuần tự (đơn tiến trình, không fork) */
        handle_client(conn_sock, client_ip, client_port);
        close(conn_sock);
    }

    close(listen_sock);
    return 0;
}
