#include "protocol.h"

/* Kiểm tra chuỗi port hợp lệ (1..65535), trả về 1 nếu đúng */
int parse_and_validate_port(const char *str, int *port) {
    if (!str || !*str) return 0;
    char *endptr = NULL;
    errno = 0;
    long val = strtol(str, &endptr, 10);
    if (errno != 0 || *endptr != '\0' || val < 1 || val > 65535) return 0;
    if (port) *port = (int)val;
    return 1;
}

/* Kiểm tra và chuyển chuỗi IPv4 sang in_addr, trả về 1 nếu đúng */
int parse_and_validate_ip(const char *str, struct in_addr *addr) {
    if (!str || !*str) return 0;
    return inet_pton(AF_INET, str, addr) > 0;
}

/* Xóa \r, \n, dấu cách và tab thừa ở cuối chuỗi */
void trim_crlf(char *str) {
    if (!str) return;
    int len = (int)strlen(str);
    while (len > 0 && (str[len - 1] == '\r' || str[len - 1] == '\n' ||
                       str[len - 1] == ' '  || str[len - 1] == '\t')) {
        str[--len] = '\0';
    }
}

/* So sánh hai địa chỉ socket (trả về 1 nếu cùng IP và Port) */
int are_sockaddrs_equal(const struct sockaddr_in *a, const struct sockaddr_in *b) {
    if (!a || !b) return 0;
    return (a->sin_addr.s_addr == b->sin_addr.s_addr) && (a->sin_port == b->sin_port);
}
