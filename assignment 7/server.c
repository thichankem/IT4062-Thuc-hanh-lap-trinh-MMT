/*
 * server.c - TCP Server: Xử lý xâu MD5 & Truyền file lớn qua Sliding Window
 */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64

#include "proto.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* Cấu trúc lưu 1 ô trong bộ đệm vòng tròn */
typedef struct {
    int valid;                 /* Ô có chứa dữ liệu hợp lệ hay không */
    uint32_t seq;              /* Số thứ tự của chunk */
    uint32_t len;              /* Độ dài dữ liệu chunk */
    uint8_t data[CHUNK_SIZE];  /* Dữ liệu chunk */
} slot_t;

/* Thu dọn tiến trình con tránh zombie */
static void sigchld_handler(int sig) {
    (void)sig;
    while (waitpid(-1, NULL, WNOHANG) > 0);
}

/* Đọc số nguyên trong khoảng [min_val, max_val] */
static int parse_int(const char *s, int min_val, int max_val, int *out) {
    if (!s || !*s) {
        return 0;
    }
    char *end = NULL;
    long val = strtol(s, &end, 10);
    if (*end || val < min_val || val > max_val) {
        return 0;
    }
    *out = (int)val;
    return 1;
}

/* Kiểm tra chuỗi chỉ gồm chữ cái và chữ số */
static int is_alphanumeric(const char *s, size_t len) {
    if (len == 0) {
        return 0;
    }
    for (size_t i = 0; i < len; i++) {
        if (!isalnum((unsigned char)s[i])) {
            return 0;
        }
    }
    return 1;
}

/* Kiểm tra tên file hợp lệ: không rỗng, không chứa /, \, khác ., .. */
static int is_valid_filename(const char *name, size_t len) {
    if (len == 0 || len > MAX_NAME || strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return 0;
    }
    if (strpbrk(name, "/\\") != NULL) {
        return 0;
    }
    return 1;
}

/* Tính số ô đệm còn trống: Ô trống = Tổng số ô (B) - Số ô đang dùng (expected - next_write) */
static inline uint16_t calc_wnd(uint32_t next_write, uint32_t expected, int B) {
    uint32_t used = expected - next_write;
    if (used < (uint32_t)B) {
        return (uint16_t)(B - used);
    }
    return 0;
}

/* Gửi ACK có hỗ trợ giả lập mất gói (AckLoss%) */
static void send_ack_sim(int fd, uint32_t seq, uint16_t wnd, int ack_loss,
                         uint32_t *sent, uint32_t *dropped, uint32_t *zero_adv) {
    if (wnd == 0) {
        (*zero_adv)++;
    }

    /* Giả lập mất ACK: bỏ rơi không gửi */
    if (chance(ack_loss)) {
        (*dropped)++;
    } else {
        send_frame(fd, T_ACK, wnd, seq, NULL, 0);
        (*sent)++;
    }
}

/* In nội dung ra màn hình nếu là file text <= 64KB */
static void print_file_content_if_text(const char *path, uint64_t size) {
    if (size == 0 || size > 65536) {
        return;
    }
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return;
    }
    char buf[65537];
    ssize_t n = read(fd, buf, (size_t)size);
    close(fd);
    if (n > 0 && !memchr(buf, '\0', (size_t)n)) {
        buf[n] = '\0';
        printf(" ----------------------- FILE CONTENT -----------------------\n%s", buf);
        if (buf[n - 1] != '\n') {
            putchar('\n');
        }
        printf(" ------------------------ END CONTENT -----------------------\n");
    }
}

/* Chế độ 1: Nhận và xử lý xâu ký tự */
static void handle_mode1(int fd, const char *client_id, const uint8_t *payload, uint32_t len) {
    printf("[%s] Received string: \"%s\"\n", client_id, (const char *)payload);

    /* Kiểm tra xâu chỉ gồm chữ cái và chữ số */
    if (!is_alphanumeric((const char *)payload, len)) {
        printf("[%s] -> Error: String contains non-alphanumeric characters. Error message sent.\n", client_id);
        fflush(stdout);
        const char *err = "Error: String contains non-alphanumeric characters";
        send_frame(fd, T_ERR, 0, 0, err, (uint32_t)strlen(err));
        return;
    }

    char md5[33], letters[33], digits[33];
    md5_buf_hex(payload, len, md5);
    split_md5(md5, letters, digits);

    printf("MD5 : %s\n", md5);
    printf("Letters : %s\n", letters);
    printf("Digits : %s\n", digits);
    fflush(stdout);

    send_frame(fd, T_LETTERS, 0, 0, letters, (uint32_t)strlen(letters));
    send_frame(fd, T_DIGITS, 0, 0, digits, (uint32_t)strlen(digits));
}

/* Ghi 1 ô đệm ra file và cập nhật băm MD5 */
static int write_slot_to_file(int file_fd, md5_t *ctx, slot_t *slot) {
    if (slot->len > 0) {
        if (write(file_fd, slot->data, slot->len) < 0) {
            return -1;
        }
        md5_update(ctx, slot->data, slot->len);
    }
    slot->valid = 0; /* Đã ghi ra đĩa -> giải phóng ô đệm */
    return 0;
}

/* Chế độ 2: Nhận file lớn bằng Sliding Window */
static void handle_mode2(int fd, const char *client_id, const char *client_ip, int client_port,
                         const uint8_t *payload, uint32_t len, int B, int drain_ms, int ack_loss) {
    if (len < 8) {
        return;
    }

    uint64_t file_size = get64(payload);
    char filename[MAX_NAME + 1];
    size_t name_len = len - 8;

    /* Kiểm tra tên file hợp lệ */
    if (!is_valid_filename((const char *)payload + 8, name_len)) {
        printf("[%s] -> Error: Invalid file name. Error message sent.\n", client_id);
        fflush(stdout);
        const char *err = "Error: Invalid file name";
        send_frame(fd, T_ERR, 0, 0, err, (uint32_t)strlen(err));
        return;
    }
    memcpy(filename, payload + 8, name_len);
    filename[name_len] = '\0';

    uint32_t total = 0;
    if (file_size > 0) {
        total = (uint32_t)((file_size + CHUNK_SIZE - 1) / CHUNK_SIZE);
    }
    printf("[%s] Receiving file: \"%s\" (%llu bytes, %u chunks, buffer %d chunks)\n",
           client_id, filename, (unsigned long long)file_size, total, B);
    fflush(stdout);

    mkdir("received_files", 0777);
    char save_path[512];
    snprintf(save_path, sizeof(save_path), "received_files/%s_%d_%s", client_ip, client_port, filename);

    int file_fd = open(save_path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (file_fd < 0) {
        perror("open");
        return;
    }

    slot_t *ring = calloc(B, sizeof(slot_t));
    md5_t *md5_ctx = md5_new();

    uint32_t expected = 0;       /* Chunk tiếp theo server đang chờ để ghi liên tục */
    uint32_t next_write = 0;      /* Chunk tiếp theo sẽ ghi ra ổ đĩa */
    uint32_t dup_cnt = 0;        /* Số chunk nhận bị trùng */
    uint32_t ooo_cnt = 0;        /* Số chunk nhận lệch thứ tự */
    uint32_t bad_crc = 0;        /* Số khung nhận bị sai CRC32 */
    uint32_t out_wnd = 0;        /* Số chunk rơi ra ngoài cửa sổ */
    uint32_t ack_sent = 1;       /* Số ACK đã gửi (bắt đầu bằng 1 vì gửi ACK ban đầu) */
    uint32_t ack_dropped = 0;    /* Số ACK bị bỏ rơi (giả lập) */
    uint32_t peak = 0;           /* Số ô đệm dùng nhiều nhất cùng một lúc */
    uint32_t zero_wnd = 0;       /* Số lần cửa sổ chạm mốc 0 */
    long long last_active = now_ms();
    long long next_drain = 0;
    uint8_t pbuf[MAX_PAYLOAD + 1];

    /* Gửi ACK khởi đầu seq=0, wnd=B để mở cửa sổ cho client */
    send_frame(fd, T_ACK, (uint16_t)B, 0, NULL, 0);

    while (1) {
        long long now = now_ms();

        /* Kiểm tra quá 30 giây không nhận được gì -> timeout */
        if (now - last_active >= IDLE_MS) {
            printf("[%s] Transfer timed out (no data for 30 s).\n", client_id);
            goto abort_transfer;
        }

        /* Tính thời gian chờ poll: ưu tiên hạn ghi đĩa tiếp theo */
        int timeout = 0;
        if (next_write < expected) {
            if (now >= next_drain) {
                timeout = 0;
            } else {
                timeout = (int)(next_drain - now);
            }
        } else {
            timeout = (int)(IDLE_MS - (now - last_active));
        }
        if (timeout < 0) {
            timeout = 0;
        }

        struct pollfd pfd = { .fd = fd, .events = POLLIN, .revents = 0 };
        int pret = poll(&pfd, 1, timeout);
        if (pret < 0 && errno == EINTR) {
            continue;
        }

        /* 1. Có dữ liệu từ client gửi đến */
        if (pret > 0 && (pfd.revents & POLLIN)) {
            frame_hdr_t h;
            int rf = recv_frame(fd, &h, pbuf);

            if (rf == RF_EOF || rf == RF_ERR) {
                printf("[%s] Transfer aborted at chunk %u/%u: connection lost.\n", client_id, next_write, total);
                printf("[%s] Client disconnected.\n", client_id);
                goto abort_transfer;
            }

            if (rf == RF_CRC) {
                /* Gói tin bị hỏng CRC32: tăng biến đếm, im lặng bỏ qua không gửi ACK */
                bad_crc++;
                last_active = now_ms();
            } else if (rf == RF_OK) {
                last_active = now_ms();

                if (h.type == T_DATA) {
                    uint32_t seq = h.seq;

                    /* Kiểm tra chunk có nằm trong phạm vi bộ đệm hiện tại hay không */
                    if (seq >= next_write && seq < next_write + (uint32_t)B) {
                        int slot = (int)(seq % B);

                        if (ring[slot].valid && ring[slot].seq == seq) {
                            dup_cnt++; /* Đã có trong đệm -> chunk trùng */
                        } else {
                            /* Lưu chunk vào ô đệm */
                            ring[slot].valid = 1;
                            ring[slot].seq = seq;
                            ring[slot].len = h.len;
                            memcpy(ring[slot].data, pbuf, h.len);

                            if (seq == expected) {
                                /* Nhận đúng chunk mong đợi -> tịnh tiến expected */
                                while (expected < next_write + (uint32_t)B && ring[expected % B].valid && ring[expected % B].seq == expected) {
                                    expected++;
                                }
                                if (expected - next_write > peak) {
                                    peak = expected - next_write;
                                }
                            } else {
                                ooo_cnt++; /* Nhận lệch thứ tự (out-of-order) */
                            }
                        }
                    } else {
                        if (seq < expected) {
                            dup_cnt++;
                        } else {
                            out_wnd++;
                        }
                    }
                }

                /* Phản hồi ACK đối với các khung DATA, PROBE hoặc FBEGIN */
                if (h.type == T_DATA || h.type == T_PROBE || h.type == T_FBEGIN) {
                    send_ack_sim(fd, expected, calc_wnd(next_write, expected, B), ack_loss, &ack_sent, &ack_dropped, &zero_wnd);
                } else if (h.type == T_FEND) {
                    /* Nhận T_FEND: ghi nốt toàn bộ dữ liệu còn trong đệm ra file */
                    while (next_write < total && ring[next_write % B].valid && ring[next_write % B].seq == next_write) {
                        write_slot_to_file(file_fd, md5_ctx, &ring[next_write % B]);
                        next_write++;
                    }
                    close(file_fd);

                    /* Tính mã MD5 toàn file và gửi T_FMD5 về cho client */
                    char md5[33];
                    md5_final_hex(md5_ctx, md5);
                    send_frame(fd, T_FMD5, 0, 0, md5, 32);

                    printf("[%s] Received file: \"%s\"\n", client_id, filename);
                    printf(" Saved at   : %s\n", save_path);
                    printf(" File size  : %llu bytes\n", (unsigned long long)file_size);
                    print_file_content_if_text(save_path, file_size);
                    printf(" MD5        : %s\n", md5);
                    printf(" Chunks     : %u total, %u duplicate, %u out-of-order, %u bad CRC, %u outside window\n",
                           total, dup_cnt, ooo_cnt, bad_crc, out_wnd);
                    printf(" ACKs       : %u sent, %u dropped (simulated)\n", ack_sent, ack_dropped);
                    printf(" Buffer     : %d chunks, peak %u, zero window advertised %u times\n",
                           B, peak, zero_wnd);
                    fflush(stdout);
                    free(ring);
                    return;
                }
            }
        }

        /* 2. Ghi đĩa chậm theo DrainMs */
        now = now_ms();
        if (next_write < expected && now >= next_drain) {
            uint16_t old_wnd = calc_wnd(next_write, expected, B);

            if (write_slot_to_file(file_fd, md5_ctx, &ring[next_write % B]) < 0) {
                printf("[%s] Transfer aborted: disk write failed.\n", client_id);
                goto abort_transfer;
            }
            next_write++;

            /* Nếu trước đó cửa sổ bị đầy (wnd = 0) mà giờ có chỗ trống -> báo ngay cho client */
            uint16_t new_wnd = calc_wnd(next_write, expected, B);
            if (old_wnd == 0 && new_wnd > 0) {
                send_ack_sim(fd, expected, new_wnd, ack_loss, &ack_sent, &ack_dropped, &zero_wnd);
            }
            next_drain = now_ms() + drain_ms;
        }
    }

abort_transfer:
    printf("[%s] Partial file removed.\n", client_id);
    close(file_fd);
    unlink(save_path);
    free(ring);
    char dummy[33];
    md5_final_hex(md5_ctx, dummy);
    exit(0);
}

/* Xử lý 1 client kết nối */
static void handle_client(int sock, const char *client_ip, int client_port,
                          int buffer_chunks, int drain_ms, int ack_loss) {
    char client_id[64];
    snprintf(client_id, sizeof(client_id), "%s:%d", client_ip, client_port);
    uint8_t payload[MAX_PAYLOAD + 1];

    while (1) {
        frame_hdr_t h;
        if (recv_frame(sock, &h, payload) != RF_OK) {
            printf("[%s] Client disconnected.\n", client_id);
            fflush(stdout);
            break;
        }
        if (h.type == T_STR) {
            handle_mode1(sock, client_id, payload, h.len);
        } else if (h.type == T_FBEGIN) {
            handle_mode2(sock, client_id, client_ip, client_port, payload, h.len,
                         buffer_chunks, drain_ms, ack_loss);
        }
    }
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);

    if (argc < 2) {
        printf("Usage: ./server PortNumber [BufferChunks] [DrainMs] [AckLoss%%]\n");
        printf("Example: ./server 5500\n");
        return 1;
    }

    int port = 0;
    if (!parse_int(argv[1], 1, 65535, &port)) {
        printf("Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[1]);
        return 1;
    }

    int buffer_chunks = DEFAULT_BUF;
    if (argc >= 3 && !parse_int(argv[2], 1, 4096, &buffer_chunks)) {
        printf("Error: BufferChunks must be 1 - 4096\n");
        return 1;
    }

    int drain_ms = 0;
    if (argc >= 4 && !parse_int(argv[3], 0, 10000, &drain_ms)) {
        printf("Error: DrainMs must be 0 - 10000\n");
        return 1;
    }

    int ack_loss = 0;
    if (argc >= 5 && !parse_int(argv[4], 0, 90, &ack_loss)) {
        printf("Error: AckLoss%% must be 0 - 90\n");
        return 1;
    }

    signal(SIGCHLD, sigchld_handler);

    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in serv_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr.s_addr = htonl(INADDR_ANY)
    };

    if (bind(listen_sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("bind");
        close(listen_sock);
        return 1;
    }

    if (listen(listen_sock, 32) < 0) {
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
            if (errno == EINTR) {
                continue;
            }
            perror("accept");
            break;
        }

        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
        int client_port = ntohs(client_addr.sin_port);

        printf("[%s:%d] Client connected.\n", client_ip, client_port);
        fflush(stdout);

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            close(conn_sock);
            continue;
        }

        if (pid == 0) {
            close(listen_sock);
            srand((unsigned int)time(NULL) ^ (unsigned int)getpid());

            int nodelay = 1;
            setsockopt(conn_sock, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

            handle_client(conn_sock, client_ip, client_port, buffer_chunks, drain_ms, ack_loss);

            close(conn_sock);
            _exit(0);
        }

        close(conn_sock);
    }

    close(listen_sock);
    return 0;
}
