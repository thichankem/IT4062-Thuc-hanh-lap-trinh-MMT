/*
 * client.c - TCP Client: Gửi xâu MD5 tách chữ/số & Truyền tệp kiểm tra toàn vẹn
 */

#include "protocol.h"

/* Xử lý Chế độ 1: Gửi xâu ký tự */
void handle_mode1(int sock) {
    char input[MAX_LINE_LEN];

    while (1) {
        printf("Enter string: ");
        fflush(stdout);

        if (!fgets(input, sizeof(input), stdin)) {
            break;
        }
        trim_newline(input);

        /* Nhấn Enter rỗng -> quay lại MENU */
        if (input[0] == '\0') {
            break;
        }

        /* Gửi header: STR <len> */
        char header[64];
        snprintf(header, sizeof(header), "STR %zu", strlen(input));
        if (send_line(sock, header) < 0 || send_all(sock, input, strlen(input)) <= 0) {
            printf("Error: Lost connection to server.\n");
            exit(1);
        }

        /* Nhận phản hồi dòng 1 từ server */
        char resp1[MAX_LINE_LEN] = {0};
        if (recv_line(sock, resp1, sizeof(resp1)) <= 0) {
            printf("Error: Lost connection to server.\n");
            exit(1);
        }

        /* Nếu server báo lỗi */
        if (strncmp(resp1, "Error:", 6) == 0) {
            printf("%s\n", resp1);
        } else {
            /* Nhận phản hồi dòng 2 (chuỗi chữ số) */
            char resp2[MAX_LINE_LEN] = {0};
            if (recv_line(sock, resp2, sizeof(resp2)) <= 0) {
                printf("Error: Lost connection to server.\n");
                exit(1);
            }

            printf("Letters: %s\n", resp1);
            printf("Digits : %s\n", resp2);

            /* Client tự tính MD5 cục bộ bằng lệnh md5sum */
            char local_md5[33] = {0};
            md5_string(input, local_md5);

            char local_letters[33] = {0};
            char local_digits[33] = {0};
            split_md5(local_md5, local_letters, local_digits);

            /* Đối chiếu kết quả */
            if (strcmp(resp1, local_letters) == 0 && strcmp(resp2, local_digits) == 0) {
                printf("Check  : Match\n");
            } else {
                printf("Check  : Mismatch\n");
            }
        }
    }
}

/* Xử lý Chế độ 2: Gửi nội dung tệp */
void handle_mode2(int sock) {
    char path[MAX_LINE_LEN];
    printf("Enter file path: ");
    fflush(stdout);

    if (!fgets(path, sizeof(path), stdin)) {
        return;
    }
    trim_newline(path);

    /* 1. Kiểm tra tệp tồn tại */
    if (access(path, F_OK) != 0) {
        printf("Error: File '%s' not found.\n", path);
        return;
    }

    /* 2. Kiểm tra có phải tệp thông thường không */
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
        printf("Error: '%s' is not a regular file.\n", path);
        return;
    }

    /* 3. Kiểm tra kích thước < 10MB */
    if (st.st_size >= MAX_FILE_SIZE) {
        printf("Error: File size must be less than 10MB.\n");
        return;
    }

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        printf("Error: Cannot open file '%s'.\n", path);
        return;
    }

    const char *orig_name = get_filename_from_path(path);

    /* Tính MD5 tệp cục bộ bằng lệnh md5sum */
    char local_md5[33] = {0};
    md5_file(path, local_md5);

    /* Gửi header: FILE <size> <name> */
    char header[512];
    snprintf(header, sizeof(header), "FILE %lld %s", (long long)st.st_size, orig_name);
    if (send_line(sock, header) < 0) {
        printf("Error: Lost connection to server.\n");
        fclose(fp);
        exit(1);
    }

    /* Đọc nội dung tệp và gửi dần theo từng khối 8KB */
    char chunk[CHUNK_SIZE];
    size_t bytes_read;
    while ((bytes_read = fread(chunk, 1, sizeof(chunk), fp)) > 0) {
        if (send_all(sock, chunk, bytes_read) <= 0) {
            printf("Error: Lost connection to server.\n");
            fclose(fp);
            exit(1);
        }
    }
    fclose(fp);

    printf("Sent %lld bytes of file '%s' to server.\n", (long long)st.st_size, orig_name);
    fflush(stdout);

    /* Nhận mã MD5 từ server */
    char server_md5[MAX_LINE_LEN] = {0};
    if (recv_line(sock, server_md5, sizeof(server_md5)) <= 0) {
        printf("Error: Lost connection to server.\n");
        exit(1);
    }

    if (strncmp(server_md5, "Error:", 6) == 0) {
        printf("%s\n", server_md5);
        return;
    }

    printf("MD5: %s\n", server_md5);
    if (strcmp(server_md5, local_md5) == 0) {
        printf("Check: Match\n");
    } else {
        printf("Check: Mismatch\n");
    }
    fflush(stdout);
}

int main(int argc, char *argv[]) {
    /* Đảm bảo stdout không bị buffer khi chấm điểm tự động */
    setvbuf(stdout, NULL, _IONBF, 0);

    /* Kiểm tra số lượng tham số */
    if (argc != 3) {
        printf("Usage: %s IPAddress PortNumber\n", argv[0]);
        return 1;
    }

    /* Kiểm tra địa chỉ IPv4 */
    struct in_addr addr;
    if (!parse_and_validate_ip(argv[1], &addr)) {
        printf("Error: Invalid IPv4 address '%s'\n", argv[1]);
        return 1;
    }

    /* Kiểm tra số hiệu cổng */
    int port = 0;
    if (!parse_and_validate_port(argv[2], &port)) {
        printf("Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[2]);
        return 1;
    }

    /* Tạo socket và kết nối tới server */
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port   = htons(port);
    serv_addr.sin_addr   = addr;

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("Error: Cannot connect to server %s:%d\n", argv[1], port);
        close(sock);
        return 1;
    }

    int first_menu = 1;

    /* Vòng lặp Menu chính */
    while (1) {
        if (!first_menu) {
            printf("\n");
        }
        first_menu = 0;

        printf("MENU\n");
        printf("-----------------------------------\n");
        printf("1. Send any string\n");
        printf("2. Send file content\n");
        printf("3. Exit\n");
        printf("Your choice: ");
        fflush(stdout);

        char choice_buf[64];
        if (!fgets(choice_buf, sizeof(choice_buf), stdin)) {
            /* Gặp EOF (Ctrl+D) -> Thoát */
            printf("Connection closed. Goodbye!\n");
            break;
        }
        trim_newline(choice_buf);

        if (strcmp(choice_buf, "1") == 0) {
            handle_mode1(sock);
        } else if (strcmp(choice_buf, "2") == 0) {
            handle_mode2(sock);
        } else if (strcmp(choice_buf, "3") == 0) {
            printf("Connection closed. Goodbye!\n");
            break;
        } else {
            printf("Invalid choice. Please choose 1, 2, or 3.\n");
        }
    }

    close(sock);
    return 0;
}
