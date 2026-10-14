/**
 * @file protocol.c
 * @brief Cài đặt các hàm tiện ích kiểm tra cổng, địa chỉ IP và chuỗi ký tự.
 */

#include "protocol.h"

int validate_port(const char *str, int *port) {
    if (!str || !port || *str == '\0') return 0;
    char *end = NULL;
    long val = strtol(str, &end, 10);
    if (*end != '\0' || val < 1 || val > 65535) return 0;
    *port = (int)val;
    return 1;
}

int validate_ip(const char *str, struct in_addr *addr) {
    return (str && addr && inet_pton(AF_INET, str, addr) == 1);
}

int is_alphanumeric(const char *str) {
    if (!str || *str == '\0') return 0;
    for (int i = 0; str[i]; i++) {
        if (!isalnum((unsigned char)str[i])) return 0;
    }
    return 1;
}

void trim_newline(char *str) {
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[--len] = '\0';
    }
}
