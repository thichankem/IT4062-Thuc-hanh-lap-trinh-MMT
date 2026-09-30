#ifndef PROTOCOL_H
#define PROTOCOL_H

/**
 * @file protocol.h
 * @brief Định nghĩa giao thức UDP Socket và các hàm tiện ích dùng chung.
 *
 * Sinh viên: DoPhuHung - MSSV: 20235738
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define BUFFER_SIZE   2048
#define MAX_CLIENTS   2
#define CONNECT_TOKEN "__CONNECT__"
#define ERR_INVALID   "Error: String contains invalid characters! Only alphanumeric characters are allowed."
#define ERR_FULL      "Error: Server is full (maximum 2 clients reached)."

/** @brief Cấu trúc quản lý thông tin một Client kết nối */
typedef struct {
    struct sockaddr_in addr;
    int active;
    int id;
} ClientSlot;

/* Khai báo các hàm tiện ích */
int  parse_and_validate_port(const char *str, int *port);
int  parse_and_validate_ip(const char *str, struct in_addr *addr);
int  is_alphanumeric_str(const char *str);
void trim_crlf(char *str);
int  are_sockaddrs_equal(const struct sockaddr_in *a, const struct sockaddr_in *b);
void format_sockaddr(const struct sockaddr_in *addr, char *buf, size_t size);

#endif /* PROTOCOL_H */
