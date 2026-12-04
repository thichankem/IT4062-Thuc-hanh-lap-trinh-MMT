/*
 * server.c - TCP Server dùng poll() (I/O Multiplexing) phục vụ nhiều client
 */

#include <poll.h>
#include <fcntl.h>
#include <errno.h>
#include "protocol.h"

#define MAX_CLIENTS 1024
#define BACKLOG     512

/* Trạng thái và bộ đệm riêng cho từng client */
typedef struct {
    char ip[INET_ADDRSTRLEN];
    int port;
    int state;                  /* 0: chờ header, 1: nhận xâu, 2: nhận file */
    char header[MAX_LINE_LEN];  /* bộ đệm gom header */
    int header_len;
    char orig_name[256];
    unsigned char *body;        /* bộ đệm nhận xâu hoặc file */
    size_t need, got;
    char out[4096];             /* bộ đệm gửi non-blocking tránh nghẽn server */
    int out_len, out_sent;
    int closing;                /* cờ đóng socket sau khi xả hết out buffer */
} ClientData;

static ClientData cdata[MAX_CLIENTS + 1];
static struct pollfd fds[MAX_CLIENTS + 1];
static int maxi = 0;

static void set_nonblock(int fd) {
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
}

/* Đóng socket, in log ngắt kết nối và dọn bộ đệm client i */
static void close_client(int i) {
    if (fds[i].fd >= 0) {
        printf("[%s:%d] Client disconnected.\n", cdata[i].ip, cdata[i].port);
        close(fds[i].fd);
        fds[i].fd = -1;
        fds[i].events = fds[i].revents = 0;
    }
    free(cdata[i].body);
    memset(&cdata[i], 0, sizeof(ClientData));
    while (maxi > 0 && fds[maxi].fd < 0) maxi--;
}

/* Gửi dữ liệu về client không chặn (non-blocking) */
static void send_to_client(int i, const char *str) {
    char line[MAX_LINE_LEN];
    int len = snprintf(line, sizeof(line), "%s\n", str), sent = 0;
    if (len <= 0 || len >= (int)sizeof(line)) return;

    /* Thử gửi trực tiếp nếu out rỗng; phần dư (hoặc khi EAGAIN) lưu vào out và bật POLLOUT */
    if (cdata[i].out_len == 0) {
        ssize_t n = send(fds[i].fd, line, len, MSG_NOSIGNAL);
        if (n == len) return;
        if (n > 0) sent = (int)n;
    }
    if (cdata[i].out_len + len - sent < (int)sizeof(cdata[i].out)) {
        memcpy(cdata[i].out + cdata[i].out_len, line + sent, len - sent);
        cdata[i].out_len += len - sent;
        fds[i].events = POLLOUT;
    }
}

static int fail_req(int i, const char *msg) {
    send_to_client(i, msg);
    return -1;
}

/* Xử lý sau khi nhận đủ 'need' byte dữ liệu (xâu hoặc file) */
static void handle_request(int i) {
    ClientData *c = &cdata[i];
    if (c->state == 1) {
        c->body[c->need] = '\0';
        printf("[%s:%d] Received string: \"%s\"\n", c->ip, c->port, (char *)c->body);

        if (!is_alphanumeric_buf((char *)c->body, c->need)) {
            printf("    -> Error: String contains non-alphanumeric characters. Error message sent.\n");
            send_to_client(i, "Error: String contains non-alphanumeric characters");
        } else {
            char md5[33] = {0}, letters[33] = {0}, digits[33] = {0};
            md5_string((char *)c->body, md5);
            split_md5(md5, letters, digits);
            printf("    MD5          : %s\n    Letters      : %s\n    Digits       : %s\n",
                   md5, letters, digits);
            send_to_client(i, letters);
            send_to_client(i, digits);
        }
    } else {
        mkdir("received_files", 0777);
        char save_path[512];
        snprintf(save_path, sizeof(save_path), "received_files/%s_%d_%s",
                 c->ip, c->port, c->orig_name);

        FILE *fp = fopen(save_path, "wb");
        if (!fp) {
            send_to_client(i, "Error: Cannot save file");
        } else {
            fwrite(c->body, 1, c->need, fp);
            fclose(fp);

            char md5[33] = {0};
            md5_file(save_path, md5);
            printf("[%s:%d] Received file: \"%s\"\n    Saved at    : %s\n    File size   : %zu bytes\n",
                   c->ip, c->port, c->orig_name, save_path, c->need);

            if (is_text_buffer(c->body, c->need)) {
                printf("    ----------------------- FILE CONTENT -----------------------\n");
                if (c->need > 0) {
                    fwrite(c->body, 1, c->need, stdout);
                    if (c->body[c->need - 1] != '\n') putchar('\n');
                }
                printf("    ----------------------- END CONTENT ------------------------\n");
            }
            printf("    MD5         : %s\n", md5);
            send_to_client(i, md5);
        }
    }

    free(c->body);
    c->body = NULL;
    c->need = c->got = 0;
    c->state = 0;
}

/* Phân tích header STR/FILE và cấp phát bộ đệm nhận thân */
static int start_request(int i, const char *hdr) {
    ClientData *c = &cdata[i];
    if (strncmp(hdr, "STR ", 4) == 0) {
        long long str_len = -1;
        int pos = 0;
        if (sscanf(hdr, "STR %lld%n", &str_len, &pos) != 1 || hdr[pos] != '\0' ||
            str_len < 0 || str_len > MAX_FILE_SIZE)
            return fail_req(i, "Error: Invalid string length");
        c->state = 1;
        c->need = (size_t)str_len;
    } else if (strncmp(hdr, "FILE ", 5) == 0) {
        long long file_size = -1;
        char filename[256] = {0};
        const char *orig_name = NULL;
        if (sscanf(hdr, "FILE %lld %255s", &file_size, filename) != 2 || file_size < 0 ||
            *(orig_name = get_filename_from_path(filename)) == '\0')
            return fail_req(i, "Error: Bad FILE header");
        if (file_size > MAX_FILE_SIZE)
            return fail_req(i, "Error: File size must be less than or equal to 10MB");
        c->state = 2;
        c->need = (size_t)file_size;
        snprintf(c->orig_name, sizeof(c->orig_name), "%s", orig_name);
    } else {
        return fail_req(i, "Error: Unknown command");
    }

    c->got = 0;
    if (!(c->body = malloc(c->need + 1))) {
        c->state = 0;
        return fail_req(i, "Error: Server out of memory");
    }
    if (c->need == 0) handle_request(i);
    return 0;
}

/* Nạp đoạn byte vừa recv() vào máy trạng thái của client */
static int process_chunk(int i, const unsigned char *buf, size_t len) {
    ClientData *c = &cdata[i];
    size_t pos = 0;
    while (pos < len && fds[i].fd >= 0 && !c->closing) {
        if (c->out_len > c->out_sent) break;

        if (c->state == 0) {
            unsigned char ch = buf[pos++];
            if (ch == '\n') {
                if (c->header_len > 0 && c->header[c->header_len - 1] == '\r') c->header_len--;
                c->header[c->header_len] = '\0';
                c->header_len = 0;
                if (c->header[0] != '\0' && start_request(i, c->header) < 0) return -1;
            } else if (c->header_len < 1023) {
                c->header[c->header_len++] = (char)ch;
            } else {
                return fail_req(i, "Error: Header too long");
            }
        } else {
            size_t take = c->need - c->got;
            if (len - pos < take) take = len - pos;
            memcpy(c->body + c->got, buf + pos, take);
            c->got += take;
            pos += take;
            if (c->got == c->need) handle_request(i);
        }
    }
    return 0;
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);   /* In log ngay lập tức ra terminal */
    signal(SIGPIPE, SIG_IGN);           /* Bỏ qua SIGPIPE tránh chết server khi client ngắt */

    if (argc != 2) {
        printf("Usage: %s PortNumber\nExample: %s 5500\n", argv[0], argv[0]);
        return 1;
    }
    int port = 0;
    if (!parse_and_validate_port(argv[1], &port)) {
        printf("Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[1]);
        return 1;
    }

    /* Tạo socket lắng nghe non-blocking, gán địa chỉ và listen */
    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0) { perror("socket"); return 1; }
    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    set_nonblock(listen_sock);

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
    printf("TCP poll server started at port %d. Waiting for clients...\n", port);

    /* Khởi tạo mảng pollfd: fds[0] theo dõi kết nối mới trên listen_sock */
    for (int i = 0; i <= MAX_CLIENTS; i++) fds[i].fd = -1;
    fds[0].fd = listen_sock;
    fds[0].events = POLLIN;
    maxi = 0;

    unsigned char recv_buf[CHUNK_SIZE];
    while (1) {
        /* Chờ sự kiện I/O trên các socket (timeout = -1: chờ vô hạn) */
        int nready = poll(fds, maxi + 1, -1);
        if (nready < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }

        /* Chấp nhận toàn bộ kết nối mới và cấp phát slot trống */
        if (fds[0].revents & POLLIN) {
            while (1) {
                struct sockaddr_in cli_addr;
                socklen_t cli_len = sizeof(cli_addr);
                int conn_sock = accept(listen_sock, (struct sockaddr *)&cli_addr, &cli_len);
                if (conn_sock < 0) break;

                set_nonblock(conn_sock);
                int sndbuf = 2048;
                setsockopt(conn_sock, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));

                int slot = -1;
                for (int i = 1; i <= MAX_CLIENTS; i++) {
                    if (fds[i].fd < 0) { slot = i; break; }
                }
                if (slot < 0) { close(conn_sock); continue; }

                fds[slot].fd = conn_sock;
                fds[slot].events = POLLIN;
                fds[slot].revents = 0;
                if (slot > maxi) maxi = slot;
                memset(&cdata[slot], 0, sizeof(ClientData));
                inet_ntop(AF_INET, &cli_addr.sin_addr, cdata[slot].ip, sizeof(cdata[slot].ip));
                cdata[slot].port = ntohs(cli_addr.sin_port);
                printf("[%s:%d] Client connected.\n", cdata[slot].ip, cdata[slot].port);
            }
        }

        /* Duyệt các client để xử lý lỗi, gửi tiếp (POLLOUT) và nhận mới (POLLIN) */
        for (int i = 1; i <= maxi; i++) {
            if (fds[i].fd < 0) continue;

            if ((fds[i].revents & POLLNVAL) ||
                ((fds[i].revents & (POLLERR | POLLHUP)) && !(fds[i].revents & POLLIN))) {
                close_client(i);
                continue;
            }

            if (fds[i].revents & POLLOUT) {
                ssize_t n = send(fds[i].fd, cdata[i].out + cdata[i].out_sent,
                                 cdata[i].out_len - cdata[i].out_sent, MSG_NOSIGNAL);
                if (n > 0) {
                    cdata[i].out_sent += (int)n;
                    if (cdata[i].out_sent == cdata[i].out_len) {
                        cdata[i].out_len = cdata[i].out_sent = 0;
                        if (cdata[i].closing) { close_client(i); continue; }
                        fds[i].events = POLLIN;
                    }
                } else if (n < 0 && errno != EAGAIN) {
                    close_client(i);
                    continue;
                }
            }

            if (fds[i].revents & POLLIN) {
                ssize_t ret = recv(fds[i].fd, recv_buf, sizeof(recv_buf), 0);
                if (ret > 0) {
                    if (process_chunk(i, recv_buf, (size_t)ret) < 0) {
                        if (cdata[i].out_len > cdata[i].out_sent) {
                            cdata[i].closing = 1;
                            fds[i].events = POLLOUT;
                        } else {
                            close_client(i);
                        }
                    }
                } else if (ret == 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
                    close_client(i);
                }
            }
        }
    }

    close(listen_sock);
    return 0;
}
