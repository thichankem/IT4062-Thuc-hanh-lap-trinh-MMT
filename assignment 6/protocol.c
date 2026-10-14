/*
 * protocol.c - Cài đặt các hàm giao thức đóng gói, kiểm tra dữ liệu và tiện ích mạng
 */

#include "protocol.h"

/*
 * send_all: Gửi chính xác 'len' byte dữ liệu qua socket.
 * Do TCP là giao thức hướng luồng (stream-oriented), một lần gọi send() có thể
 * chỉ gửi được một phần dữ liệu (partial send). Vòng lặp while đảm bảo toàn bộ
 * dữ liệu được truyền đi hết cho đến khi hoàn tất hoặc gặp lỗi.
 */
ssize_t send_all(int sock, const void *buf, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = send(sock, (const char *)buf + total, len - total, 0);
        if (n <= 0) return -1; /* Gặp lỗi đường truyền hoặc socket bị đóng */
        total += (size_t)n;
    }
    return (ssize_t)total;
}

/*
 * recv_all: Nhận chính xác 'len' byte dữ liệu từ socket.
 * Tương tự như send, dữ liệu TCP có thể bị phân mảnh thành nhiều gói tin nhỏ.
 * Vòng lặp này nhận lặp lại và gom đủ 'len' byte vào bộ đệm 'buf'.
 */
ssize_t recv_all(int sock, void *buf, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = recv(sock, (char *)buf + total, len - total, 0);
        if (n <= 0) return total == 0 ? n : -1; /* n == 0: đối phương đóng kết nối */
        total += (size_t)n;
    }
    return (ssize_t)total;
}

/*
 * send_line: Đóng gói và gửi một dòng văn bản kết thúc bằng ký tự '\n'.
 * Gộp chuỗi và '\n' vào một buffer để gửi trong 1 gói tin TCP duy nhất,
 * giúp tối ưu hiệu năng mạng và tránh phân mảnh gói nhỏ.
 */
int send_line(int sock, const char *line) {
    char buf[MAX_LINE_LEN];
    int len = snprintf(buf, sizeof(buf), "%s\n", line);
    return send_all(sock, buf, (size_t)len) > 0 ? 0 : -1;
}

/*
 * recv_line: Đọc một dòng văn bản từ socket cho đến khi gặp ký tự xuống dòng '\n'.
 * Đọc từng byte để không đọc lấn sang dữ liệu nhị phân hoặc dòng tiếp theo trong luồng.
 * Tự động cắt bỏ '\r' (nếu có từ Windows client) và gắn '\0' kết thúc chuỗi.
 */
int recv_line(int sock, char *buf, size_t max_len) {
    size_t total = 0;
    while (total + 1 < max_len) {
        char c;
        ssize_t n = recv(sock, &c, 1, 0);
        if (n <= 0) {
            if (total == 0) return (int)n; /* Mất kết nối ngay từ đầu dòng */
            break;
        }
        if (c == '\n') break; /* Đã kết thúc dòng */
        buf[total++] = c;
    }
    if (total > 0 && buf[total - 1] == '\r') total--; /* Loại bỏ '\r' nếu có */
    buf[total] = '\0';
    return (int)total;
}

/*
 * parse_and_validate_port: Kiểm tra và chuyển đổi số hiệu cổng từ chuỗi ký tự.
 * Yêu cầu: Tất cả ký tự phải là chữ số và giá trị nằm trong khoảng hợp lệ 1 - 65535.
 */
int parse_and_validate_port(const char *str, int *port) {
    if (!str || !*str) return 0;
    for (int i = 0; str[i]; i++) {
        if (!isdigit((unsigned char)str[i])) return 0;
    }
    char *end = NULL;
    long val = strtol(str, &end, 10);
    if (*end || val < 1 || val > 65535) return 0;
    if (port) *port = (int)val;
    return 1;
}

/*
 * parse_and_validate_ip: Kiểm tra địa chỉ IPv4 hợp lệ bằng hàm chuẩn inet_pton.
 */
int parse_and_validate_ip(const char *str, struct in_addr *addr) {
    return (str && *str && inet_pton(AF_INET, str, addr) == 1);
}

/*
 * is_alphanumeric_buf: Kiểm tra xem bộ đệm có chỉ chứa chữ cái và chữ số hay không.
 * Phục vụ Chế độ 1: Bắt lỗi và từ chối xử lý nếu chuỗi chứa ký tự lạ hoặc khoảng trắng.
 */
int is_alphanumeric_buf(const char *buf, size_t len) {
    if (len == 0) return 0;
    for (size_t i = 0; i < len; i++) {
        if (!isalnum((unsigned char)buf[i])) return 0;
    }
    return 1;
}

/*
 * trim_newline: Cắt bỏ ký tự xuống dòng ('\n' hoặc '\r') ở cuối chuỗi sau khi fgets.
 */
void trim_newline(char *str) {
    if (str) str[strcspn(str, "\r\n")] = '\0';
}

/*
 * split_md5: Tách chuỗi kết quả băm MD5 thành 2 chuỗi riêng biệt:
 * - 'letters': Chỉ chứa các ký tự chữ cái (A-F).
 * - 'digits' : Chỉ chứa các ký tự chữ số (0-9).
 * Giữ nguyên thứ tự xuất hiện ban đầu theo yêu cầu đề bài.
 */
void split_md5(const char *md5, char *letters, char *digits) {
    int l = 0, d = 0;
    for (int i = 0; md5[i]; i++) {
        if (isalpha((unsigned char)md5[i])) letters[l++] = md5[i];
        else if (isdigit((unsigned char)md5[i])) digits[d++] = md5[i];
    }
    letters[l] = digits[d] = '\0';
}

/*
 * is_text_buffer: Kiểm tra dữ liệu tệp tin là văn bản (text) hay nhị phân (binary).
 * File nhị phân (ảnh, file thực thi, zip...) luôn chứa byte null '\0'.
 * File text thuần túy không bao giờ chứa byte null '\0'.
 */
int is_text_buffer(const unsigned char *buf, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (buf[i] == '\0') return 0; /* Có byte 0 -> Chắc chắn là file nhị phân */
    }
    return 1; /* Không chứa byte 0 -> File text */
}

/*
 * get_filename_from_path: Lấy tên tệp tin gốc từ đường dẫn (loại bỏ thư mục phía trước).
 * Ví dụ: "/home/user/document.txt" -> "document.txt"
 */
const char *get_filename_from_path(const char *path) {
    const char *p = strrchr(path, '/');
    return p ? p + 1 : path;
}

/*
 * run_md5: Hàm phụ trợ chạy lệnh 'md5sum' của Linux qua popen() để lấy mã băm,
 * sau đó chuyển đổi thành 32 ký tự hex in hoa (uppercase MD5).
 */
static void run_md5(const char *cmd, char *out_hex) {
    FILE *fp = popen(cmd, "r");
    if (!fp) return;
    char hash[33] = {0};
    if (fscanf(fp, "%32s", hash) == 1) {
        for (int i = 0; i < 32; i++) {
            out_hex[i] = (char)toupper((unsigned char)hash[i]);
        }
        out_hex[32] = '\0';
    }
    pclose(fp);
}

/*
 * md5_string: Tính mã MD5 in hoa của một chuỗi ký tự bằng lệnh Linux md5sum.
 */
int md5_string(const char *str, char *out_hex) {
    char cmd[4096];
    snprintf(cmd, sizeof(cmd), "printf '%%s' '%s' | md5sum", str);
    run_md5(cmd, out_hex);
    return 0;
}

/*
 * md5_file: Tính mã MD5 in hoa của một tệp tin trên ổ đĩa bằng lệnh Linux md5sum.
 */
int md5_file(const char *filepath, char *out_hex) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "md5sum '%s'", filepath);
    run_md5(cmd, out_hex);
    return 0;
}
