/*
 * server.c - TCP Server dùng select() có timeout + Non-blocking I/O (kế thừa từ HW9)
 */

#include <errno.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include "protocol.h"

#define BACKLOG 512

/* Trạng thái và bộ đệm riêng cho từng client (tránh trộn dữ liệu khi select() đọc xen kẽ) */
typedef struct {
    char client_ip[INET_ADDRSTRLEN];
    int client_port;
    int state;                  /* 0: chờ header, 1: nhận xâu, 2: nhận file */
    int close_after_send;       /* 1: gửi hết out_buf rồi mới đóng kết nối */
    char header[MAX_LINE_LEN];  /* bộ đệm gom header cho tới '\n' */
    int header_len;
    char orig_name[256];
    unsigned char *body;        /* bộ đệm chứa nội dung xâu hoặc file */
    size_t need, got;           /* số byte cần nhận và số byte đã nhận */
    char *out_buf;              /* bộ đệm chứa dữ liệu phản hồi chờ gửi */
    size_t out_len, out_sent, out_cap;
} ClientData;

static ClientData cdata[FD_SETSIZE];

/* Đặt socket sang chế độ non-blocking bằng ioctl(FIONBIO) */
static int set_nonblocking(int fd) {
    int on = 1;
    return ioctl(fd, FIONBIO, &on);
}

/* Đóng kết nối, gỡ socket khỏi read/write sets, giải phóng bộ đệm và cập nhật maxfd */
static void close_client(int client[], fd_set *read_checkfds, fd_set *write_checkfds,
                         int i, int listen_sock, int *maxfd) {
    printf("[%s:%d] Client disconnected.\n", cdata[i].client_ip, cdata[i].client_port);
    FD_CLR(client[i], read_checkfds);
    FD_CLR(client[i], write_checkfds);
    close(client[i]);
    client[i] = -1;
    free(cdata[i].body);
    free(cdata[i].out_buf);
    memset(&cdata[i], 0, sizeof(cdata[i]));

    int m = listen_sock;
    for (int k = 0; k < FD_SETSIZE; k++) {
        if (client[k] > m) m = client[k];
    }
    *maxfd = m;
}

/* Đẩy 1 dòng phản hồi (kèm '\n') vào out_buf để chờ gửi khi socket sẵn sàng ghi */
static void queue_line(ClientData *c, const char *str) {
    size_t len = strlen(str);
    if (c->out_sent > 0) {
        size_t rem = c->out_len - c->out_sent;
        memmove(c->out_buf, c->out_buf + c->out_sent, rem);
        c->out_len = rem;
        c->out_sent = 0;
    }
    if (c->out_len + len + 1 > c->out_cap) {
        size_t cap = c->out_cap;
        if (cap == 0) cap = 1024;
        while (cap < c->out_len + len + 1) cap *= 2;
        char *tmp = realloc(c->out_buf, cap);
        if (tmp == NULL) return;
        c->out_buf = tmp;
        c->out_cap = cap;
    }
    memcpy(c->out_buf + c->out_len, str, len);
    c->out_buf[c->out_len + len] = '\n';
    c->out_len += len + 1;
}

/* Ghi nhận thông báo lỗi vào out_buf rồi đánh dấu đóng kết nối sau khi gửi xong */
static void reject_client(ClientData *c, const char *err) {
    queue_line(c, err);
    c->close_after_send = 1;
}

/*
 * Xử lý sau khi nhận đủ 'need' byte dữ liệu của yêu cầu:
 * - state == 1 (STR): kiểm tra alphanumeric, tính MD5 tách chữ/số và đưa vào out_buf.
 * - state == 2 (FILE): lưu file vào received_files/, in nội dung nếu là text, đưa MD5 vào out_buf.
 */
static void handle_request(ClientData *c) {
    if (c->state == 1) {
        c->body[c->need] = '\0';
        printf("[%s:%d] Received string: \"%s\"\n", c->client_ip, c->client_port, (char *)c->body);

        if (!is_alphanumeric_buf((char *)c->body, c->need)) {
            printf("    -> Error: String contains non-alphanumeric characters. Error message sent.\n");
            queue_line(c, "Error: String contains non-alphanumeric characters");
        } else {
            char md5[33] = {0}, letters[33] = {0}, digits[33] = {0};
            md5_string((char *)c->body, md5);
            split_md5(md5, letters, digits);
            printf("    MD5          : %s\n", md5);
            printf("    Letters      : %s\n", letters);
            printf("    Digits       : %s\n", digits);
            queue_line(c, letters);
            queue_line(c, digits);
        }
    } else {
        mkdir("received_files", 0777);
        char save_path[512];
        snprintf(save_path, sizeof(save_path), "received_files/%s_%d_%s",
                 c->client_ip, c->client_port, c->orig_name);

        FILE *fp = fopen(save_path, "wb");
        if (fp == NULL) {
            queue_line(c, "Error: Cannot save file");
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
            queue_line(c, md5);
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
 * Trả 0 nếu hợp lệ; trả -1 nếu header sai (đã đưa lỗi vào out_buf) để đóng kết nối sau khi gửi.
 */
static int start_request(ClientData *c, const char *hdr) {
    if (strncmp(hdr, "STR ", 4) == 0) {
        long long str_len = -1;
        int pos = 0;
        if (sscanf(hdr, "STR %lld%n", &str_len, &pos) != 1 || hdr[pos] != '\0' ||
            str_len < 0 || str_len >= MAX_FILE_SIZE) {
            reject_client(c, "Error: Invalid string length");
            return -1;
        }
        c->state = 1;
        c->need = (size_t)str_len;
    } else if (strncmp(hdr, "FILE ", 5) == 0) {
        long long file_size = -1;
        char filename[256] = {0};
        if (sscanf(hdr, "FILE %lld %255s", &file_size, filename) != 2 || file_size < 0) {
            reject_client(c, "Error: Bad FILE header");
            return -1;
        }
        if (file_size >= MAX_FILE_SIZE) {
            reject_client(c, "Error: File size must be less than 10MB");
            return -1;
        }
        const char *orig_name = get_filename_from_path(filename);
        if (orig_name[0] == '\0') {
            reject_client(c, "Error: Bad FILE header");
            return -1;
        }
        c->state = 2;
        c->need = (size_t)file_size;
        snprintf(c->orig_name, sizeof(c->orig_name), "%s", orig_name);
    } else {
        reject_client(c, "Error: Unknown command");
        return -1;
    }

    c->got = 0;
    c->body = malloc(c->need + 1);
    if (c->body == NULL) {
        c->state = 0;
        reject_client(c, "Error: Server out of memory");
        return -1;
    }
    /* Nếu dữ liệu rỗng (need == 0) thì xử lý ngay vì không còn byte thân nào để đọc */
    if (c->need == 0) handle_request(c);
    return 0;
}

/*
 * Nạp đoạn byte vừa recv() được vào trạng thái hiện tại của client.
 * Dùng vòng lặp để xử lý cả header gửi từng phần lẫn nhiều yêu cầu dính nhau trong 1 lần recv().
 */
static int process_chunk(ClientData *c, const unsigned char *buf, size_t len) {
    size_t pos = 0;
    while (pos < len && !c->close_after_send) {
        if (c->state == 0) {
            unsigned char ch = buf[pos++];
            if (ch == '\n') {
                if (c->header_len > 0 && c->header[c->header_len - 1] == '\r') c->header_len--;
                c->header[c->header_len] = '\0';
                c->header_len = 0;
                if (c->header[0] != '\0' && start_request(c, c->header) < 0) return -1;
            } else if (c->header_len < MAX_LINE_LEN - 1) {
                c->header[c->header_len++] = (char)ch;
            } else {
                reject_client(c, "Error: Header too long");
                return -1;
            }
        } else {
            size_t take = c->need - c->got;
            if (len - pos < take) take = len - pos;
            memcpy(c->body + c->got, buf + pos, take);
            c->got += take;
            pos += take;
            if (c->got == c->need) handle_request(c);
        }
    }
    return 0;
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);   /* in log ngay khi test tự động */
    signal(SIGPIPE, SIG_IGN);           /* tránh chết server khi client ngắt kết nối đột ngột */

    if (argc < 2 || argc > 3) {
        printf("Usage: %s PortNumber [IdleSec]\nExample: %s 5500 30\n", argv[0], argv[0]);
        return 1;
    }
    int port = 0, idle_sec = 180;
    if (!parse_and_validate_port(argv[1], &port)) {
        printf("Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[1]);
        return 1;
    }
    if (argc == 3) {
        char *end = NULL;
        errno = 0;
        long v = strtol(argv[2], &end, 10);
        if (argv[2][0] < '0' || argv[2][0] > '9' || errno != 0 || *end != '\0' || v < 1 || v > 3600) {
            printf("Error: Invalid IdleSec '%s' (must be 1 - 3600)\n", argv[2]);
            return 1;
        }
        idle_sec = (int)v;
    }

    /* Tạo socket TCP, đặt non-blocking trước bind(), rồi chuyển sang trạng thái listen */
    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0) { perror("socket"); return 1; }
    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (set_nonblocking(listen_sock) < 0) {
        perror("ioctl FIONBIO");
        close(listen_sock);
        return 1;
    }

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
    printf("TCP server started at port %d (idle timeout: %ds). Waiting for clients...\n", port, idle_sec);

    /* Khởi tạo mảng client[] và các tập theo dõi đọc/ghi cho select() */
    int client[FD_SETSIZE];
    for (int i = 0; i < FD_SETSIZE; i++) client[i] = -1;

    fd_set read_checkfds, write_checkfds, readfds, writefds;
    FD_ZERO(&read_checkfds);
    FD_ZERO(&write_checkfds);
    FD_SET(listen_sock, &read_checkfds);
    int maxfd = listen_sock;

    struct timeval tv = { idle_sec, 0 };
    unsigned char recv_buf[CHUNK_SIZE];

    while (1) {
        /* Sao chép read_checkfds/write_checkfds vì select() sẽ ghi đè readfds/writefds */
        readfds = read_checkfds;
        writefds = write_checkfds;

        int ready = select(maxfd + 1, &readfds, &writefds, NULL, &tv);
        if (ready < 0) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }

        /* Hết thời gian chờ IdleSec: đóng từng client, đóng socket lắng nghe rồi thoát mã 0 */
        if (ready == 0) {
            for (int i = 0; i < FD_SETSIZE; i++) {
                if (client[i] >= 0) {
                    close_client(client, &read_checkfds, &write_checkfds, i, listen_sock, &maxfd);
                }
            }
            FD_CLR(listen_sock, &read_checkfds);
            close(listen_sock);
            printf("Server idle timeout.\n");
            return 0;
        }

        /* Có sự kiện xảy ra: đặt lại bộ đếm thời gian chờ cho lượt select tiếp theo */
        tv.tv_sec = idle_sec;
        tv.tv_usec = 0;

        /* Chấp nhận toàn bộ kết nối đang chờ tới khi gặp EWOULDBLOCK */
        if (FD_ISSET(listen_sock, &readfds)) {
            while (1) {
                struct sockaddr_in client_addr;
                socklen_t addr_len = sizeof(client_addr);
                int conn_sock = accept(listen_sock, (struct sockaddr *)&client_addr, &addr_len);
                if (conn_sock < 0) {
                    if (errno == EWOULDBLOCK || errno == EAGAIN) break;
                    if (errno == EINTR) continue;
                    break;
                }

                int i;
                for (i = 0; i < FD_SETSIZE; i++) {
                    if (client[i] < 0) break;
                }
                if (i == FD_SETSIZE || conn_sock >= FD_SETSIZE || set_nonblocking(conn_sock) < 0) {
                    close(conn_sock);
                } else {
                    client[i] = conn_sock;
                    FD_SET(conn_sock, &read_checkfds);
                    if (conn_sock > maxfd) maxfd = conn_sock;
                    memset(&cdata[i], 0, sizeof(cdata[i]));
                    inet_ntop(AF_INET, &client_addr.sin_addr, cdata[i].client_ip, sizeof(cdata[i].client_ip));
                    cdata[i].client_port = ntohs(client_addr.sin_port);
                    printf("[%s:%d] Client connected.\n", cdata[i].client_ip, cdata[i].client_port);
                }
            }
        }

        /* Đọc hết dữ liệu và gửi tiếp phần còn lại cho từng client sẵn sàng */
        for (int i = 0; i < FD_SETSIZE; i++) {
            int sock = client[i];
            if (sock < 0) continue;

            if (FD_ISSET(sock, &readfds)) {
                while (1) {
                    ssize_t ret = recv(sock, recv_buf, sizeof(recv_buf), 0);
                    if (ret > 0) {
                        process_chunk(&cdata[i], recv_buf, (size_t)ret);
                        if (cdata[i].out_len > cdata[i].out_sent) {
                            FD_SET(sock, &write_checkfds);
                        }
                        if (cdata[i].close_after_send) {
                            FD_CLR(sock, &read_checkfds);
                            if (cdata[i].out_len == cdata[i].out_sent) {
                                close_client(client, &read_checkfds, &write_checkfds, i, listen_sock, &maxfd);
                            }
                            break;
                        }
                    } else if (ret == 0) {
                        close_client(client, &read_checkfds, &write_checkfds, i, listen_sock, &maxfd);
                        break;
                    } else {
                        if (errno == EWOULDBLOCK || errno == EAGAIN) break;
                        if (errno == EINTR) continue;
                        close_client(client, &read_checkfds, &write_checkfds, i, listen_sock, &maxfd);
                        break;
                    }
                }
            }

            sock = client[i];
            if (sock >= 0 && FD_ISSET(sock, &writefds)) {
                size_t rem = cdata[i].out_len - cdata[i].out_sent;
                if (rem > 0) {
                    ssize_t sent = send(sock, cdata[i].out_buf + cdata[i].out_sent, rem, 0);
                    if (sent > 0) {
                        cdata[i].out_sent += (size_t)sent;
                    } else if (sent < 0 && errno != EWOULDBLOCK && errno != EAGAIN && errno != EINTR) {
                        close_client(client, &read_checkfds, &write_checkfds, i, listen_sock, &maxfd);
                        continue;
                    }
                }
                if (cdata[i].out_sent == cdata[i].out_len) {
                    cdata[i].out_sent = 0;
                    cdata[i].out_len = 0;
                    FD_CLR(sock, &write_checkfds);
                    if (cdata[i].close_after_send) {
                        close_client(client, &read_checkfds, &write_checkfds, i, listen_sock, &maxfd);
                    }
                }
            }
        }
    }

    close(listen_sock);
    return 0;
}
