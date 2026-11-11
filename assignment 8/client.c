/*
 * client.c - Client chat TCP đa luồng (BÀI LÀM CỦA SINH VIÊN)
 *
 * Cú pháp: ./client IPAddress PortNumber
 *
 * Đã cung cấp sẵn: biến toàn cục, hàm say() (in + flush), tách token,
 * main() (kết nối, tạo luồng nhận, vòng lặp đọc stdin).
 *
 * SINH VIÊN PHẢI HOÀN THIỆN các hàm đánh dấu TODO. Xem đề bài, mục 3 và 5.
 * Ghi lên socket và in ra màn hình đều phải được khóa mutex.
 */
#include <arpa/inet.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include "common.h"

static int g_fd = -1;
pthread_mutex_t g_wlock = PTHREAD_MUTEX_INITIALIZER;  /* khóa ghi socket */
static pthread_mutex_t g_plock = PTHREAD_MUTEX_INITIALIZER;  /* khóa in ra màn hình */

/* In một dòng và flush ngay (ĐÃ CUNG CẤP).
 * Lưu ý: khi bị chấm tự động, stdout là pipe nên phải flush sau mỗi dòng. */
static void say(const char *fmt, ...)
{
    va_list ap;

    pthread_mutex_lock(&g_plock);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    fflush(stdout);
    pthread_mutex_unlock(&g_plock);
}

/* Tách token (ĐÃ CUNG CẤP). Trả 1 nếu có, 0 nếu hết, -1 nếu quá dài. */
int take_token(char **s, char *out, size_t cap)
{
    size_t n;

    while (**s == ' ')
        (*s)++;
    if (**s == '\0')
        return 0;
    n = strcspn(*s, " ");
    if (n >= cap)
        return -1;
    memcpy(out, *s, n);
    out[n] = '\0';
    *s += n;
    return 1;
}

/* Trả 1 nếu chỉ còn khoảng trắng (ĐÃ CUNG CẤP). */
int at_end(char *s)
{
    while (*s == ' ')
        s++;
    return *s == '\0';
}

/* ------------------------------------------------------------------ */
/* Gửi lệnh lên server                                                  */
/* ------------------------------------------------------------------ */

/* TODO 1: Gửi một frame lên server qua g_fd. Phải khóa g_wlock quanh send_msg().
 *   Trả 0 nếu thành công, -1 nếu lỗi. */
int send_cmd(const char *hdr, const void *body, size_t blen)
{
    pthread_mutex_lock(&g_wlock);   /* Khóa mutex ghi socket của client */
    int rc = send_msg(g_fd, hdr, body, blen);
    pthread_mutex_unlock(&g_wlock);
    return rc;
}

/* ------------------------------------------------------------------ */
/* Nhận và hiển thị frame từ server                                     */
/* ------------------------------------------------------------------ */

/* TODO 2: Xử lý một frame nhận được từ server (plain đã giải mã, hủy bằng caller).
 *   Dùng split_msg() để tách header và body, rồi nhận dạng header:
 *
 *   "OK <msg>"                       -> say("[OK] %s", msg)
 *   "ERR <code> <msg>"               -> say("[ERR %d] %s", code, msg)
 *   "MSG <from> <nội dung>"          -> say("[MSG] %s: %s", from, nội_dung)
 *   "FILE <from> <tên> <size>" + body-> ghi body vào downloads/<from>_<tên>
 *                                       (tạo thư mục downloads nếu chưa có, dùng
 *                                       mkdir(DOWNLOAD_DIR, 0755)), rồi
 *                                       say("[FILE] %s: %s (%zu bytes) -> %s",
 *                                           from, tên, size, đường_dẫn)
 *   Lỗi khác (không khớp, size không bằng độ dài body, ...): say("[ERR] ...").
 *
 *   Gợi ý: sscanf(header, "MSG %63s %n", from, &n) — %n cho biết vị trí bắt đầu
 *   nội dung tin nhắn. Đừng quên kiểm tra tên từ server không chứa '/' hoặc '\\'. */
void handle_incoming(unsigned char *plain, size_t plen)
{
    char header[MAX_HEADER_LEN + 1], from[64], fname[MAX_FNAME_LEN + 1];
    const unsigned char *body = NULL;
    size_t blen = 0;
    int code, n;
    unsigned long sz;

    if (split_msg(plain, plen, header, sizeof header, &body, &blen) != 0) {
        say("[ERR] Header khong hop le");
        return;
    }

    /* TH 1: Server trả về thành công "OK <msg>" -> in "[OK] <msg>" */
    if (strncmp(header, "OK ", 3) == 0) {
        say("[OK] %s", header + 3);
    } else if (strcmp(header, "OK") == 0) {
        say("[OK]");
    /* TH 2: Server trả về lỗi "ERR <code> <msg>" -> in "[ERR <code>] <msg>" */
    } else if (sscanf(header, "ERR %d %n", &code, &n) >= 1) {
        say("[ERR %d] %s", code, header + n);
    /* TH 3: Nhận tin nhắn "MSG <from> <nội dung>" -> in "[MSG] <from>: <nội dung>" */
    } else if (sscanf(header, "MSG %63s %n", from, &n) == 1) {
        say("[MSG] %s: %s", from, header + n);
    /* TH 4: Nhận file ảnh "FILE <from> <tên> <size>" kèm body */
    } else if (sscanf(header, "FILE %63s %128s %lu", from, fname, &sz) == 3) {
        /* Chống ghi đè ngoài thư mục */
        if (strchr(from, '/') || strchr(from, '\\') || strchr(fname, '/') || strchr(fname, '\\')) {
            say("[ERR] Ten nguoi gui hoac file khong hop le");
            return;
        }
        if (blen != sz) {
            say("[ERR] Kich thuoc du lieu khong khop");
            return;
        }
        mkdir(DOWNLOAD_DIR, 0755); /* Tạo thư mục downloads/ nếu chưa có */
        char path[512];
        snprintf(path, sizeof path, "%s/%s_%s", DOWNLOAD_DIR, from, fname);
        FILE *fp = fopen(path, "wb");
        if (fp) {
            fwrite(body, 1, blen, fp);
            fclose(fp);
            say("[FILE] %s: %s (%lu bytes) -> %s", from, fname, sz, path);
        } else {
            say("[ERR] Khong the tao file: %s", path);
        }
    } else {
        say("[ERR] Thong diep khong hop le: %s", header);
    }
}

/* TODO 3: Luồng nhận (chạy nền suốt đời của chương trình).
 *   Lặp: recv_msg(g_fd, &plain, &plen)
 *     RECV_OK      -> handle_incoming(plain, plen); free(plain)
 *     RECV_BAD     -> say("[ERR] ...") rồi tiếp tục
 *     còn lại      -> say("[ERR] Mat ket noi toi server"); exit(1);
 *   Trả về NULL khi kết thúc (thực tế không tới được). */
void *recv_thread(void *arg)
{
    (void)arg;
    unsigned char *plain;
    size_t plen;
    int rc;

    /* Luồng nền liên tục nhận dữ liệu từ server */
    while ((rc = recv_msg(g_fd, &plain, &plen)) != RECV_IO) {
        if (rc == RECV_OK) {
            handle_incoming(plain, plen);
            free(plain);
        } else if (rc == RECV_BAD) {
            say("[ERR] Giai ma that bai");
        }
    }
    /* Mất kết nối tới server -> thông báo và thoát mã 1 */
    say("[ERR] Mat ket noi toi server");
    exit(1);
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Xử lý lệnh nhập từ bàn phím                                          */
/* ------------------------------------------------------------------ */

/* TODO 4: Xử lý một dòng lệnh đã bỏ '\n'. Trả 1 nếu cần thoát chương trình.
 *   Các lệnh (đề bài mục 5.2):
 *     /register <user> <pass>  -> gửi "REGISTER <user> <pass>"
 *     /login <user> <pass>     -> gửi "LOGIN <user> <pass>"
 *     /list                    -> gửi "LIST"
 *     /msg <user> <nội dung>   -> gửi "MSG <user> <nội dung>" (nội dung 1..1024 byte)
 *     /file <user> <đường_dẫn> -> đọc file ảnh và gửi "FILE <user> <tên> <size>" + dữ liệu
 *     /quit                    -> trả 1
 *   Kiểm tra cục bộ và báo "[ERR] ..." (không gửi gì) khi:
 *     - sai cú pháp (thiếu/thừa tham số, lệnh không bắt đầu bằng '/' hoặc không có trong danh sách)
 *     - /file: đuôi không thuộc png/jpg/jpeg/gif/bmp (không phân biệt hoa thường),
 *              không mở được file, file rỗng, file > 10 MiB, tên file > 128 byte
 *     - /msg: nội dung rỗng hoặc > 1024 byte
 *   Nếu send_cmd() lỗi: say("[ERR] Mat ket noi toi server") và trả 1. */
int handle_command(char *line)
{
    char *p = line, cmd[32];

    /* Lệnh phải bắt đầu bằng '/' */
    if (*p != '/' || take_token(&p, cmd, sizeof cmd) != 1) {
        say("[ERR] Lenh khong hop le");
        return 0;
    }

    /* TH 1: /register và /login (cú pháp: <lệnh> <user> <pass>) */
    if (strcmp(cmd, "/register") == 0 || strcmp(cmd, "/login") == 0) {
        char u[64], pw[64];
        if (take_token(&p, u, sizeof u) != 1 || take_token(&p, pw, sizeof pw) != 1 || !at_end(p)) {
            say("[ERR] Cu phap: %s <user> <pass>", cmd);
            return 0;
        }
        char hdr[MAX_HEADER_LEN + 1];
        snprintf(hdr, sizeof hdr, "%s %s %s", cmd[1] == 'r' ? "REGISTER" : "LOGIN", u, pw);
        if (send_cmd(hdr, NULL, 0) != 0) { say("[ERR] Mat ket noi toi server"); return 1; }
        return 0;
    }

    /* TH 2: /list (lấy danh sách online) */
    if (strcmp(cmd, "/list") == 0) {
        if (!at_end(p)) { say("[ERR] Cu phap: /list"); return 0; }
        if (send_cmd("LIST", NULL, 0) != 0) { say("[ERR] Mat ket noi toi server"); return 1; }
        return 0;
    }

    /* TH 3: /msg <user> <nội dung> */
    if (strcmp(cmd, "/msg") == 0) {
        char u[64];
        if (take_token(&p, u, sizeof u) != 1 || *p++ != ' ') {
            say("[ERR] Cu phap: /msg <user> <noi dung>");
            return 0;
        }
        /* Nội dung rỗng hoặc quá 1024 byte */
        if (strlen(p) < 1 || strlen(p) > MAX_TEXT_LEN) {
            say("[ERR] Noi dung phai tu 1 den %d byte", MAX_TEXT_LEN);
            return 0;
        }
        char hdr[MAX_HEADER_LEN + 1];
        snprintf(hdr, sizeof hdr, "MSG %s %s", u, p);
        if (send_cmd(hdr, NULL, 0) != 0) { say("[ERR] Mat ket noi toi server"); return 1; }
        return 0;
    }

    /* TH 4: /file <user> <đường_dẫn> */
    if (strcmp(cmd, "/file") == 0) {
        char u[64], path[512];
        if (take_token(&p, u, sizeof u) != 1 || take_token(&p, path, sizeof path) != 1 || !at_end(p)) {
            say("[ERR] Cu phap: /file <user> <duong_dan>");
            return 0;
        }

        /* Kiểm tra định dạng đuôi file ảnh */
        const char *dot = strrchr(path, '.');
        if (!dot || (strcasecmp(dot, ".png") && strcasecmp(dot, ".jpg") &&
                     strcasecmp(dot, ".jpeg") && strcasecmp(dot, ".gif") && strcasecmp(dot, ".bmp"))) {
            say("[ERR] Dinh dang anh khong hop le");
            return 0;
        }

        /* Lấy tên file gốc (sau dấu '/' cuối cùng) */
        const char *fname = strrchr(path, '/');
        fname = fname ? fname + 1 : path;
        if (strlen(fname) == 0 || strlen(fname) > MAX_FNAME_LEN) {
            say("[ERR] Ten file khong hop le");
            return 0;
        }

        /* Mở file và kiểm tra kích thước */
        FILE *fp = fopen(path, "rb");
        if (!fp) { say("[ERR] Khong mo duoc file"); return 0; }
        fseek(fp, 0, SEEK_END);
        long sz = ftell(fp);
        fseek(fp, 0, SEEK_SET);

        if (sz <= 0 || (unsigned long)sz > MAX_FILE_SIZE) {
            fclose(fp);
            say("[ERR] Kich thuoc file khong hop le");
            return 0;
        }

        /* Đọc dữ liệu file vào bộ nhớ */
        unsigned char *buf = malloc(sz);
        if (fread(buf, 1, sz, fp) != (size_t)sz) {
            free(buf); fclose(fp);
            say("[ERR] Doc file that bai");
            return 0;
        }
        fclose(fp);

        /* Gửi frame FILE kèm nội dung file */
        char hdr[MAX_HEADER_LEN + 1];
        snprintf(hdr, sizeof hdr, "FILE %s %s %ld", u, fname, sz);
        int rc = send_cmd(hdr, buf, sz);
        free(buf);
        if (rc != 0) { say("[ERR] Mat ket noi toi server"); return 1; }
        return 0;
    }

    /* TH 5: /quit (thoát chương trình) */
    if (strcmp(cmd, "/quit") == 0) {
        if (!at_end(p)) { say("[ERR] Cu phap: /quit"); return 0; }
        return 1;
    }

    /* Lệnh không hợp lệ */
    say("[ERR] Lenh khong hop le: %s", cmd);
    return 0;
}

/* ------------------------------------------------------------------ */
/* main (ĐÃ CUNG CẤP)                                                   */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    struct sockaddr_in addr;
    pthread_t tid;
    char line[4096];
    long port;
    char *end;

    if (argc != 3) {
        fprintf(stderr, "Usage: %s IPAddress PortNumber\n", argv[0]);
        return 1;
    }
    port = strtol(argv[2], &end, 10);
    if (*end != '\0' || port < 1 || port > 65535) {
        say("[ERR] Cong khong hop le: %s", argv[2]);
        return 1;
    }

    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, argv[1], &addr.sin_addr) != 1) {
        say("[ERR] Dia chi IPv4 khong hop le: %s", argv[1]);
        return 1;
    }

    signal(SIGPIPE, SIG_IGN);
    g_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (g_fd < 0 || connect(g_fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        say("[ERR] Khong ket noi duoc toi %s:%s", argv[1], argv[2]);
        return 1;
    }
    say("[INFO] Da ket noi toi %s:%s", argv[1], argv[2]);

    pthread_create(&tid, NULL, recv_thread, NULL);
    pthread_detach(tid);

    while (fgets(line, sizeof line, stdin)) {
        size_t n = strlen(line);

        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = '\0';
        if (n == 0)
            continue;
        if (handle_command(line))
            break;
    }
    return 0;
}
