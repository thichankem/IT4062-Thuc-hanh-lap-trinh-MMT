/*
 * client.c - TCP Client: Gửi xâu MD5 & Truyền file lớn qua Sliding Window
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

/* Xóa ký tự xuống dòng ở cuối chuỗi */
static void trim_newline(char *s) {
    if (s) {
        s[strcspn(s, "\r\n")] = '\0';
    }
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

/* Đọc 1 chunk từ file và gửi đi, có hỗ trợ giả lập mất và hỏng gói */
static void send_chunk_sim(int sock, int fd, uint32_t seq, uint64_t file_size,
                           int loss_pct, int corrupt_pct,
                           uint32_t *tx, uint32_t *dropped, uint32_t *corrupted) {
    off_t offset = (off_t)seq * CHUNK_SIZE;
    uint32_t len = CHUNK_SIZE;
    if (offset + len > (off_t)file_size) {
        len = (uint32_t)((off_t)file_size - offset);
    }

    uint8_t data[CHUNK_SIZE];
    if (pread(fd, data, len, offset) < 0) {
        return;
    }

    (*tx)++;

    /* Giả lập mất gói: bỏ không gửi */
    if (chance(loss_pct)) {
        (*dropped)++;
        return;
    }

    uint8_t frame[HDR_LEN + CHUNK_SIZE];
    size_t total = build_frame(frame, T_DATA, 0, seq, data, len);

    /* Giả lập hỏng byte: cố tình đảo bit sau khi đã tính CRC */
    if (chance(corrupt_pct) && len > 0) {
        (*corrupted)++;
        frame[HDR_LEN + (size_t)(rand() % len)] ^= 0xFF;
    }

    send_all(sock, frame, total);
}

/* Chế độ 1: Gửi xâu ký tự */
static void handle_mode1(int sock) {
    char input[MAX_STR + 256];

    while (1) {
        printf("Enter string: ");
        fflush(stdout);

        if (!fgets(input, sizeof(input), stdin)) {
            break;
        }
        trim_newline(input);

        /* Nhấn Enter xâu rỗng -> quay về Menu chính */
        if (input[0] == '\0') {
            break;
        }

        /* Kiểm tra độ dài tối đa 1024 ký tự */
        if (strlen(input) > MAX_STR) {
            printf("Error: String too long (max 1024 characters)\n");
            continue;
        }

        /* Gửi khung T_STR */
        if (send_frame(sock, T_STR, 0, 0, input, (uint32_t)strlen(input)) < 0) {
            return;
        }

        /* Nhận phản hồi từ server */
        frame_hdr_t h1;
        uint8_t p1[MAX_PAYLOAD + 1];
        if (recv_frame(sock, &h1, p1) != RF_OK) {
            return;
        }

        /* Nếu server báo lỗi chuỗi */
        if (h1.type == T_ERR) {
            printf("%s\n", (char *)p1);
            continue;
        }

        /* Nhận xâu chữ cái và xâu chữ số */
        if (h1.type == T_LETTERS) {
            frame_hdr_t h2;
            uint8_t p2[MAX_PAYLOAD + 1];
            if (recv_frame(sock, &h2, p2) != RF_OK || h2.type != T_DIGITS) {
                return;
            }

            printf("Letters: %s\n", (char *)p1);
            printf("Digits : %s\n", (char *)p2);

            /* Tự tính MD5 cục bộ để đối chiếu */
            char md5[33], loc_let[33], loc_dig[33];
            md5_buf_hex(input, strlen(input), md5);
            split_md5(md5, loc_let, loc_dig);

            if (strcmp((char *)p1, loc_let) == 0 && strcmp((char *)p2, loc_dig) == 0) {
                printf("Check : Match\n");
            } else {
                printf("Check : Mismatch\n");
            }
            fflush(stdout);
        }
    }
}

/* Chế độ 2: Gửi file lớn bằng Sliding Window */
static void handle_mode2(int sock, int loss_pct, int corrupt_pct) {
    char path[1024];
    printf("Enter file path: ");
    fflush(stdout);

    if (!fgets(path, sizeof(path), stdin)) {
        return;
    }
    trim_newline(path);

    if (path[0] == '\0') {
        printf("Empty path, returning to menu.\n");
        return;
    }

    struct stat st;
    if (stat(path, &st) != 0) {
        printf("Error: File '%s' not found.\n", path);
        return;
    }
    if (!S_ISREG(st.st_mode)) {
        printf("Error: '%s' is not a regular file.\n", path);
        return;
    }

    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        printf("Error: Cannot open file '%s'.\n", path);
        return;
    }

    /* Tính MD5 của file gốc để so khớp */
    char local_md5[33];
    if (md5_fd_hex(fd, local_md5) != 0) {
        close(fd);
        return;
    }

    /* Lấy tên file từ đường dẫn */
    const char *fname = strrchr(path, '/');
    if (fname) {
        fname = fname + 1;
    } else {
        fname = path;
    }

    uint64_t file_size = (uint64_t)st.st_size;
    uint32_t total = 0;
    if (file_size > 0) {
        total = (uint32_t)((file_size + CHUNK_SIZE - 1) / CHUNK_SIZE);
    }

    printf("Sending '%s' (%llu bytes, %u chunks of 4096 bytes)...\n",
           fname, (unsigned long long)file_size, total);
    fflush(stdout);

    /* Gửi FBEGIN và chờ ACK chứa kích thước cửa sổ ban đầu */
    uint8_t fbegin_buf[8 + MAX_NAME + 1];
    put64(fbegin_buf, file_size);
    size_t fn_len = strlen(fname);
    if (fn_len > MAX_NAME) {
        fn_len = MAX_NAME;
    }
    memcpy(fbegin_buf + 8, fname, fn_len);

    uint16_t server_wnd = 0;
    long long fbegin_start = now_ms();
    while (1) {
        send_frame(sock, T_FBEGIN, 0, 0, fbegin_buf, (uint32_t)(8 + fn_len));

        struct pollfd pfd = { .fd = sock, .events = POLLIN, .revents = 0 };
        if (poll(&pfd, 1, 500) > 0 && (pfd.revents & POLLIN)) {
            frame_hdr_t h;
            uint8_t p[MAX_PAYLOAD + 1];
            if (recv_frame(sock, &h, p) == RF_OK) {
                if (h.type == T_ERR) {
                    printf("%s\n", (char *)p);
                    close(fd);
                    return;
                }
                if (h.type == T_ACK) {
                    server_wnd = h.wnd;
                    break;
                }
            }
        }

        if (now_ms() - fbegin_start >= 5000) {
            printf("Error: Timeout waiting for ACK after FBEGIN.\n");
            close(fd);
            return;
        }
    }

    /* Khởi tạo trạng thái cửa sổ trượt */
    uint32_t base = 0;               /* Chunk đầu tiên chưa được ACK */
    uint32_t next = 0;               /* Chunk tiếp theo sẽ gửi */
    uint32_t dup_ack = 0;            /* Đếm số lần nhận ACK trùng */
    uint32_t tx = 0;                 /* Tổng số lần gửi khung DATA */
    uint32_t to_retx = 0;            /* Số lần truyền lại do Timeout */
    uint32_t fast_retx = 0;          /* Số lần truyền lại nhanh (3 ACK trùng) */
    uint32_t dropped = 0;            /* Số chunk bị bỏ rơi (giả lập) */
    uint32_t corrupted = 0;          /* Số chunk bị làm hỏng CRC (giả lập) */
    uint32_t zero_probes = 0;        /* Số khung PROBE đã gửi */
    int rto = RTO_INIT_MS;           /* RTO bắt đầu từ 200 ms */
    int persist_active = 0;          /* Cờ báo đang bật persist timer */
    long long timer_deadline = 0;    /* Hạn chót RTO */
    long long persist_deadline = 0;  /* Hạn chót gửi PROBE */
    long long start_time = now_ms();

    while (base < total) {
        /* 1. Gửi các chunk mới trong phạm vi cửa sổ của server (tối đa 256 chunk) */
        uint32_t max_allowed = base + (uint32_t)server_wnd;
        if (max_allowed > base + MAX_INFLIGHT) {                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         
            max_allowed = base + MAX_INFLIGHT;
        }

        while (next < total && next < max_allowed) {
            send_chunk_sim(sock, fd, next, file_size, loss_pct, corrupt_pct,
                           &tx, &dropped, &corrupted);
            if (base == next) {
                rto = RTO_INIT_MS;
                timer_deadline = now_ms() + rto;
            }
            next++;
        }

        /* 2. Nếu cửa sổ đầy hoặc bằng 0 -> bật persist timer thăm dò PROBE */
        if (base == next && next < total && next >= max_allowed) {
            if (!persist_active) {
                persist_active = 1;
                persist_deadline = now_ms() + PERSIST_MS;
            }
        } else {
            persist_active = 0;
        }

        /* 3. Tính thời gian chờ poll() đến hạn chót sớm nhất */
        long long now = now_ms();
        long long deadline = -1;

        if (base < next) {
            deadline = timer_deadline;
        }

        if (persist_active) {
            if (deadline < 0 || persist_deadline < deadline) {
                deadline = persist_deadline;
            }
        }

        int poll_timeout = -1;
        if (deadline >= 0) {
            if (deadline > now) {
                poll_timeout = (int)(deadline - now);
            } else {
                poll_timeout = 0;
            }
        }

        struct pollfd pfd = { .fd = sock, .events = POLLIN, .revents = 0 };
        int pret = poll(&pfd, 1, poll_timeout);
        if (pret < 0 && errno == EINTR) {
            continue;
        }

        /* 4. Nhận ACK từ server */
        if (pret > 0 && (pfd.revents & POLLIN)) {
            frame_hdr_t h;
            uint8_t pbuf[MAX_PAYLOAD + 1];
            if (recv_frame(sock, &h, pbuf) != RF_OK) {
                printf("Error: Connection lost to server.\n");
                close(fd);
                return;
            }
            if (h.type == T_ACK) {
                server_wnd = h.wnd;

                if (h.seq > base) {
                    /* ACK mới: tịnh tiến base, đặt lại RTO về 200 ms */
                    base = h.seq;
                    dup_ack = 0;
                    persist_active = 0;
                    rto = RTO_INIT_MS;
                    if (base < next) {
                        timer_deadline = now_ms() + rto;
                    }
                } else if (h.seq == base) {
                    /* ACK trùng: nếu đủ 3 lần -> Truyền lại nhanh (Fast Retransmit) */
                    dup_ack++;
                    if (dup_ack == 3) {
                        fast_retx++;
                        send_chunk_sim(sock, fd, base, file_size, loss_pct, corrupt_pct,
                                       &tx, &dropped, &corrupted);
                        timer_deadline = now_ms() + rto;
                    }
                }
            }
        }

        /* 5. Hết hạn RTO -> gửi lại chunk base và nhân đôi RTO */
        now = now_ms();
        if (base < next && now >= timer_deadline) {
            to_retx++;
            send_chunk_sim(sock, fd, base, file_size, loss_pct, corrupt_pct,
                           &tx, &dropped, &corrupted);
            rto = rto * 2;
            if (rto > RTO_MAX_MS) {
                rto = RTO_MAX_MS;
            }
            timer_deadline = now + rto;
            dup_ack = 0;
        }

        /* 6. Hết hạn persist timer -> gửi khung PROBE để hỏi cửa sổ */
        if (persist_active && now >= persist_deadline) {
            send_frame(sock, T_PROBE, 0, 0, NULL, 0);
            zero_probes++;
            persist_deadline = now + PERSIST_MS;
        }
    }

    close(fd);
    double elapsed_sec = (now_ms() - start_time) / 1000.0;

    /* Gửi FEND và nhận MD5 từ server */
    send_frame(sock, T_FEND, 0, total, NULL, 0);

    frame_hdr_t fh;
    uint8_t server_md5[MAX_PAYLOAD + 1];
    if (recv_frame(sock, &fh, server_md5) != RF_OK || fh.type != T_FMD5) {
        printf("Error: Failed to receive MD5 from server.\n");
        return;
    }

    printf("Sent %llu bytes of file '%s' to server.\n", (unsigned long long)file_size, fname);
    printf("MD5: %s\n", (char *)server_md5);
    if (strcmp((char *)server_md5, local_md5) == 0) {
        printf("Check: Match\n");
    } else {
        printf("Check: Mismatch\n");
    }

    /* In bảng thống kê chi tiết */
    printf("--- Transfer statistics ---\n");
    printf("Chunks           : %u\n", total);
    printf("Transmissions    : %u (retransmitted %u: %u timeout, %u fast retransmit)\n",
           tx, to_retx + fast_retx, to_retx, fast_retx);
    printf("Simulated faults : %u dropped, %u corrupted\n", dropped, corrupted);
    printf("Zero-window probes: %u\n", zero_probes);
    printf("Elapsed          : %.2f s\n", elapsed_sec);
    double mb = (double)file_size / (1024.0 * 1024.0);
    double throughput = 0.0;
    if (elapsed_sec > 0.0001) {
        throughput = mb / elapsed_sec;
    }
    printf("Throughput       : %.2f MB/s\n", throughput);
    fflush(stdout);
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);

    int port = 0;
    int loss_pct = 0;
    int corrupt_pct = 0;
    struct in_addr addr;

    if (argc < 3 || inet_pton(AF_INET, argv[1], &addr) != 1 || !parse_int(argv[2], 1, 65535, &port)) {
        printf("Usage: ./client IPAddress PortNumber [Loss%%] [Corrupt%%]\n");
        return 1;
    }
    if (argc >= 4 && !parse_int(argv[3], 0, 90, &loss_pct)) {
        printf("Usage: ./client IPAddress PortNumber [Loss%%] [Corrupt%%]\n");
        return 1;
    }
    if (argc >= 5 && !parse_int(argv[4], 0, 90, &corrupt_pct)) {
        printf("Usage: ./client IPAddress PortNumber [Loss%%] [Corrupt%%]\n");
        return 1;
    }

    srand((unsigned int)time(NULL) ^ (unsigned int)getpid());

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }

    int nodelay = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

    struct sockaddr_in serv_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr = addr
    };

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("connect");
        close(sock);
        return 1;
    }

    while (1) {
        printf("MENU\n-----------------------------------\n");
        printf("1. Send any string\n2. Send file content\n3. Exit\nYour choice: ");
        fflush(stdout);

        char choice[64];
        if (!fgets(choice, sizeof(choice), stdin)) {
            printf("Connection closed. Goodbye!\n");
            break;
        }
        trim_newline(choice);

        if (strcmp(choice, "1") == 0) {
            handle_mode1(sock);
        } else if (strcmp(choice, "2") == 0) {
            handle_mode2(sock, loss_pct, corrupt_pct);
        } else if (strcmp(choice, "3") == 0) {
            printf("Connection closed. Goodbye!\n");
            break;
        } else {
            printf("Invalid choice. Please choose 1, 2, or 3.\n");
        }
    }

    close(sock);
    return 0;
}
