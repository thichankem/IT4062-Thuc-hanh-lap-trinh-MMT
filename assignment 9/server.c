/*
 * server.c - TCP Server dùng select() phục vụ nhiều client đồng thời
 */

#include <sys/select.h>
#include "protocol.h"

#define BACKLOG 512

/* Trạng thái và bộ đệm riêng cho từng client (tránh trộn dữ liệu khi select() đọc xen kẽ) */
typedef struct {
    char client_ip[INET_ADDRSTRLEN];
    int client_port;
    int state;                  /* 0: chờ header, 1: nhận xâu, 2: nhận file */
    char header[MAX_LINE_LEN];  /* bộ đệm gom header cho tới '\n' */
    int header_len;
    char orig_name[256];
    unsigned char *body;        /* bộ đệm chứa nội dung xâu hoặc file */
    size_t need, got;           /* số byte cần nhận và số byte đã nhận */
} ClientData;

static ClientData cdata[FD_SETSIZE];

/* Đóng kết nối, gỡ socket khỏi checkfds và giải phóng bộ đệm client i */
static void close_client(int client[], fd_set *checkfds, int i) {
    printf("[%s:%d] Client disconnected.\n", cdata[i].client_ip, cdata[i].client_port);
    FD_CLR(client[i], checkfds);
    close(client[i]);
    client[i] = -1;
    free(cdata[i].body);
    memset(&cdata[i], 0, sizeof(cdata[i]));
}

/*
 * Xử lý sau khi nhận đủ 'need' byte dữ liệu của yêu cầu:
 * - state == 1 (STR): kiểm tra alphanumeric, tính MD5 tách chữ/số và gửi 2 lần.
 * - state == 2 (FILE): lưu file vào received_files/, in nội dung nếu là text, gửi MD5.
 */
static void handle_request(int sock, ClientData *c) {
    if (c->state == 1) {
        c->body[c->need] = '\0';
        printf("[%s:%d] Received string: \"%s\"\n", c->client_ip, c->client_port, (char *)c->body);

        if (!is_alphanumeric_buf((char *)c->body, c->need)) {
            printf("    -> Error: String contains non-alphanumeric characters. Error message sent.\n");
            send_line(sock, "Error: String contains non-alphanumeric characters");
        } else {
            char md5[33] = {0}, letters[33] = {0}, digits[33] = {0};
            md5_string((char *)c->body, md5);
            split_md5(md5, letters, digits);
            printf("    MD5          : %s\n", md5);
            printf("    Letters      : %s\n", letters);
            printf("    Digits       : %s\n", digits);
            send_line(sock, letters);
            send_line(sock, digits);
        }
    } else {
        mkdir("received_files", 0777);
        char save_path[512];
        snprintf(save_path, sizeof(save_path), "received_files/%s_%d_%s",
                 c->client_ip, c->client_port, c->orig_name);

        FILE *fp = fopen(save_path, "wb");
        if (fp == NULL) {
            send_line(sock, "Error: Cannot save file");
        } else {
            fwrite(c->body, 1, c->need, fp);
            fclose(fp);

            char md5[33] = {0};
            md5_file(save_path, md5);
            printf("[%s:%d] Received file: \"%s\"\n", c->client_ip, c->client_port, c->orig_name);
            printf("    Saved at    : %s\n", save_path);
            printf("    File size   : %zu bytes\n", c->need);

            if (is_text_buffer(c->body, c->need)) {
                printf("    ----------------------- FILE CONTENT -----------------------\n");
                if (c->need > 0) {
                    fwrite(c->body, 1, c->need, stdout);
                    if (c->body[c->need - 1] != '\n') putchar('\n');
                }
                printf("    ----------------------- END CONTENT ------------------------\n");
            }
            printf("    MD5         : %s\n", md5);
            send_line(sock, md5);
        }
    }

    /* Giải phóng body và đưa client về trạng thái chờ header tiếp theo */
    free(c->body);
    c->body = NULL;
    c->need = 0;
    c->got = 0;
    c->state = 0;
}

/*
 * Phân tích dòng header "STR <len>" hoặc "FILE <size> <name>" và cấp phát bộ đệm nhận thân.
 * Trả 0 nếu hợp lệ; trả -1 nếu header sai (đã gửi thông báo Error) để đóng kết nối.
 */
static int start_request(int sock, ClientData *c, const char *hdr) {
    if (strncmp(hdr, "STR ", 4) == 0) {
        long long str_len = -1;
        int pos = 0;
        if (sscanf(hdr, "STR %lld%n", &str_len, &pos) != 1 || hdr[pos] != '\0' ||
            str_len < 0 || str_len >= MAX_FILE_SIZE) {
            send_line(sock, "Error: Invalid string length");
            return -1;
        }
        c->state = 1;
        c->need = (size_t)str_len;
    } else if (strncmp(hdr, "FILE ", 5) == 0) {
        long long file_size = -1;
        char filename[256] = {0};
        if (sscanf(hdr, "FILE %lld %255s", &file_size, filename) != 2 || file_size < 0) {
            send_line(sock, "Error: Bad FILE header");
            return -1;
        }
        if (file_size >= MAX_FILE_SIZE) {
            send_line(sock, "Error: File size must be less than 10MB");
            return -1;
        }
        const char *orig_name = get_filename_from_path(filename);
        if (orig_name[0] == '\0') {
            send_line(sock, "Error: Bad FILE header");
            return -1;
        }
        c->state = 2;
        c->need = (size_t)file_size;
        snprintf(c->orig_name, sizeof(c->orig_name), "%s", orig_name);
    } else {
        send_line(sock, "Error: Unknown command");
        return -1;
    }

    c->got = 0;
    c->body = malloc(c->need + 1);
    if (c->body == NULL) {
        send_line(sock, "Error: Server out of memory");
        c->state = 0;
        return -1;
    }
    /* Nếu dữ liệu rỗng (need == 0) thì xử lý ngay vì không còn byte thân nào để đọc */
    if (c->need == 0) handle_request(sock, c);
    return 0;
}

/*
 * Nạp đoạn byte vừa recv() được vào trạng thái hiện tại của client.
 * Dùng vòng lặp để xử lý cả header gửi từng phần lẫn nhiều yêu cầu dính nhau trong 1 lần recv().
 */
static int process_chunk(int sock, ClientData *c, const unsigned char *buf, size_t len) {
    size_t pos = 0;
    while (pos < len) {
        if (c->state == 0) {
            unsigned char ch = buf[pos++];
            if (ch == '\n') {
                if (c->header_len > 0 && c->header[c->header_len - 1] == '\r') c->header_len--;
                c->header[c->header_len] = '\0';
                c->header_len = 0;
                if (c->header[0] != '\0' && start_request(sock, c, c->header) < 0) return -1;
            } else if (c->header_len < MAX_LINE_LEN - 1) {
                c->header[c->header_len++] = (char)ch;
            } else {
                send_line(sock, "Error: Header too long");
                return -1;
            }
        } else {
            size_t take = c->need - c->got;
            if (len - pos < take) take = len - pos;
            memcpy(c->body + c->got, buf + pos, take);
            c->got += take;
            pos += take;
            if (c->got == c->need) handle_request(sock, c);
        }
    }
    return 0;
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);   /* in log ngay khi test tự động */
    signal(SIGPIPE, SIG_IGN);           /* tránh chết server khi client ngắt kết nối đột ngột */

    if (argc != 2) {
        printf("Usage: %s PortNumber\nExample: %s 5500\n", argv[0], argv[0]);
        return 1;
    }
    int port = 0;
    if (!parse_and_validate_port(argv[1], &port)) {
        printf("Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[1]);
        return 1;
    }

    /* Tạo socket TCP, gán địa chỉ và chuyển sang trạng thái listen */
    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0) { perror("socket"); return 1; }
    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in serv_addr = {
        .sin_family = AF_INET,
        .sin_port = htons((uint16_t)port),
        .sin_addr.s_addr = htonl(INADDR_ANY)
    };
    if (bind(listen_sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0 ||
        listen(listen_sock, BACKLOG) < 0) {
        perror("bind/listen");
        close(listen_sock);
        return 1;
    }
    printf("TCP server started at port %d. Waiting for clients...\n", port);

    /* Khởi tạo mảng client[] và tập checkfds theo dõi bằng select() */
    int client[FD_SETSIZE];
    for (int i = 0; i < FD_SETSIZE; i++) client[i] = -1;

    fd_set checkfds, readfds;
    FD_ZERO(&checkfds);
    FD_SET(listen_sock, &checkfds);
    int maxfd = listen_sock;

    unsigned char recv_buf[CHUNK_SIZE];
    while (1) {
        /* Sao chép checkfds sang readfds vì select() sẽ ghi đè readfds */
        readfds = checkfds;
        if (select(maxfd + 1, &readfds, NULL, NULL, NULL) < 0) {
            perror("select");
            break;
        }

        /* Chấp nhận kết nối mới nếu listen_sock sẵn sàng */
        if (FD_ISSET(listen_sock, &readfds)) {
            struct sockaddr_in client_addr;
            socklen_t addr_len = sizeof(client_addr);
            int conn_sock = accept(listen_sock, (struct sockaddr *)&client_addr, &addr_len);
            if (conn_sock >= 0) {
                int i;
                for (i = 0; i < FD_SETSIZE; i++) {
                    if (client[i] < 0) break;
                }
                if (i == FD_SETSIZE || conn_sock >= FD_SETSIZE) {
                    printf("Too many clients.\n");
                    close(conn_sock);
                } else {
                    client[i] = conn_sock;
                    FD_SET(conn_sock, &checkfds);
                    if (conn_sock > maxfd) maxfd = conn_sock;
                    memset(&cdata[i], 0, sizeof(cdata[i]));
                    inet_ntop(AF_INET, &client_addr.sin_addr, cdata[i].client_ip, sizeof(cdata[i].client_ip));
                    cdata[i].client_port = ntohs(client_addr.sin_port);
                    printf("[%s:%d] Client connected.\n", cdata[i].client_ip, cdata[i].client_port);
                }
            }
        }

        /* Nhận và xử lý dữ liệu từ các client đang hoạt động */
        for (int i = 0; i < FD_SETSIZE; i++) {
            if (client[i] >= 0 && FD_ISSET(client[i], &readfds)) {
                ssize_t ret = recv(client[i], recv_buf, sizeof(recv_buf), 0);
                if (ret <= 0 || process_chunk(client[i], &cdata[i], recv_buf, (size_t)ret) < 0) {
                    close_client(client, &checkfds, i);
                }
            }
        }
    }

    close(listen_sock);
    return 0;
}
