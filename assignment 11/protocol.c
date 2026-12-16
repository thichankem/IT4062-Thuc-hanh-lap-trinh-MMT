/*
 * protocol.c - Cài đặt các hàm giao thức, kiểm tra dữ liệu và tiện ích mạng
 */

#include "protocol.h"

/*
 * Gửi toàn bộ len byte dữ liệu qua socket.
 * Vì TCP gửi theo luồng nên 1 lần send() có thể chỉ gửi được một phần,
 * vòng lặp while đảm bảo gửi đủ len byte trước khi trả về.
 */
ssize_t send_all(int sock, const void *buf, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = send(sock, (const char *)buf + total, len - total, 0);
        if (n <= 0) {
            return -1;
        }
        total += (size_t)n;
    }
    return (ssize_t)total;
}

/* Gửi một dòng văn bản kết thúc bằng '\n' */
int send_line(int sock, const char *line) {
    char buf[MAX_LINE_LEN];
    int len = snprintf(buf, sizeof(buf), "%s\n", line);
    if (send_all(sock, buf, (size_t)len) < 0) {
        return -1;
    }
    return 0;
}

/*
 * Đọc một dòng văn bản kết thúc bằng '\n' từ socket (bỏ '\r' nếu có).
 * Đọc từng byte một để không đọc lấn sang dữ liệu của dòng tiếp theo.
 * Trả về độ dài dòng (>= 0), hoặc -1 nếu đối phương đã ngắt kết nối.
 */
int recv_line(int sock, char *buf, size_t max_len) {
    size_t total = 0;
    while (total + 1 < max_len) {
        char c;
        ssize_t n = recv(sock, &c, 1, 0);
        if (n <= 0) {
            if (total > 0) {
                break;
            }
            return -1;
        }
        if (c == '\n') {
            break;
        }
        buf[total++] = c;
    }
    if (total > 0 && buf[total - 1] == '\r') {
        total--;
    }
    buf[total] = '\0';
    return (int)total;
}

/* Kiểm tra số hiệu cổng hợp lệ (1 - 65535) */
int parse_and_validate_port(const char *str, int *port) {
    if (str == NULL || !isdigit((unsigned char)str[0])) {
        return 0;
    }
    char *end = NULL;
    long val = strtol(str, &end, 10);
    if (*end != '\0' || val < 1 || val > 65535) {
        return 0;
    }
    *port = (int)val;
    return 1;
}

/* Kiểm tra địa chỉ IPv4 hợp lệ */
int parse_and_validate_ip(const char *str, struct in_addr *addr) {
    if (str == NULL || str[0] == '\0') {
        return 0;
    }
    if (inet_pton(AF_INET, str, addr) == 1) {
        return 1;
    }
    return 0;
}

/* Kiểm tra chuỗi chỉ chứa chữ cái và chữ số */
int is_alphanumeric_buf(const char *buf, size_t len) {
    if (len == 0) {
        return 0;
    }
    for (size_t i = 0; i < len; i++) {
        if (!isalnum((unsigned char)buf[i])) {
            return 0;
        }
    }
    return 1;
}

void trim_newline(char *str) {
    if (str != NULL) {
        str[strcspn(str, "\r\n")] = '\0';
    }
}

/* Tách chuỗi MD5 thành 2 xâu chữ cái và chữ số */
void split_md5(const char *md5, char *letters, char *digits) {
    int l = 0;
    int d = 0;
    for (int i = 0; md5[i] != '\0'; i++) {
        if (isalpha((unsigned char)md5[i])) {
            letters[l++] = md5[i];
        } else if (isdigit((unsigned char)md5[i])) {
            digits[d++] = md5[i];
        }
    }
    letters[l] = '\0';
    digits[d] = '\0';
}

/* Kiểm tra dữ liệu là file text hay nhị phân (file nhị phân chứa byte '\0') */
int is_text_buffer(const unsigned char *buf, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (buf[i] == '\0') {
            return 0;
        }
    }
    return 1;
}

const char *get_filename_from_path(const char *path) {
    const char *p = strrchr(path, '/');
    if (p != NULL) {
        return p + 1;
    }
    return path;
}

/*
 * Chạy lệnh md5sum của Linux qua popen(), đọc 32 ký tự hash đầu tiên
 * rồi chuyển sang chữ in hoa để trả về vào out_hex.
 */
static void run_md5(const char *cmd, char *out_hex) {
    out_hex[0] = '\0';
    FILE *fp = popen(cmd, "r");
    if (fp == NULL) {
        return;
    }
    char hash[33] = {0};
    if (fscanf(fp, "%32s", hash) == 1) {
        for (int i = 0; i < 32; i++) {
            out_hex[i] = (char)toupper((unsigned char)hash[i]);
        }
        out_hex[32] = '\0';
    }
    pclose(fp);
}

/* Tính MD5 (in hoa) của chuỗi ký tự bằng lệnh md5sum (nhớ chuỗi vừa tính gần nhất) */
int md5_string(const char *str, char *out_hex) {
    static char last_str[MAX_LINE_LEN];
    static char last_md5[33];

    size_t len = strlen(str);
    if (last_md5[0] != '\0' && len < sizeof(last_str) && strcmp(str, last_str) == 0) {
        strcpy(out_hex, last_md5);
        return 0;
    }

    char *cmd = malloc(len + 32);
    if (cmd == NULL) {
        return -1;
    }
    snprintf(cmd, len + 32, "printf '%%s' '%s' | md5sum", str);
    run_md5(cmd, out_hex);
    free(cmd);

    if (out_hex[0] != '\0' && len < sizeof(last_str)) {
        strcpy(last_str, str);
        strcpy(last_md5, out_hex);
    }
    return 0;
}

/* Tính MD5 (in hoa) của tệp tin bằng lệnh md5sum */
int md5_file(const char *filepath, char *out_hex) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "md5sum '%s'", filepath);
    run_md5(cmd, out_hex);
    return 0;
}
