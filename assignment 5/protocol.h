/**
 * @file protocol.h
 * @brief Định nghĩa giao thức UDP Socket và các hàm tiện ích kiểm tra chuỗi, IP, Port.
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define BUFFER_SIZE  2048
#define ACCOUNT_FILE "account.txt"

int  validate_port(const char *str, int *port);
int  validate_ip(const char *str, struct in_addr *addr);
int  is_alphanumeric(const char *str);
void trim_newline(char *str);

#endif
