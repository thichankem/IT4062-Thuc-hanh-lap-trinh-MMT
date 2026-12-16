/**
 * @file protocol.c
 * @brief Cài đặt các hàm tiện ích mạng, kiểm tra chuỗi và địa chỉ IP/Port.
 *
 * Sinh viên: DoPhuHung - MSSV: 20235738
 */

#include "protocol.h"

int parse_and_validate_port(const char *str, int *port) {
    if (!str || !*str) return 0;
    char *endptr = NULL;
    errno = 0;
    long val = strtol(str, &endptr, 10);
    if (*endptr != '\0' || val < 1 || val > 65535) return 0;
    if (port) *port = (int)val;
    return 1;
}

int parse_and_validate_ip(const char *str, struct in_addr *addr) {
    if (!str || !*str) return 0;
    return inet_pton(AF_INET, str, addr) > 0;
}

int is_alphanumeric_str(const char *str) {
    if (!str || !*str) return 0;
    for (int i = 0; str[i]; i++) {
        if (!isalnum((unsigned char)str[i])) return 0;
    }
    return 1;
}

void trim_crlf(char *str) {
    if (!str) return;
    int len = (int)strlen(str);
    while (len > 0 && (str[len - 1] == '\r' || str[len - 1] == '\n' ||
                       str[len - 1] == ' '  || str[len - 1] == '\t')) {
        str[--len] = '\0';
    }
}

int are_sockaddrs_equal(const struct sockaddr_in *a, const struct sockaddr_in *b) {
    if (!a || !b) return 0;
    return (a->sin_addr.s_addr == b->sin_addr.s_addr) && (a->sin_port == b->sin_port);
}

void format_sockaddr(const struct sockaddr_in *addr, char *buf, size_t size) {
    if (!addr || !buf || !size) return;
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &addr->sin_addr, ip, sizeof(ip)); network to presentation
    snprintf(buf, size, "%s:%d", ip, ntohs(addr->sin_port));
}
