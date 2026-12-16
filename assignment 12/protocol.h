#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define BUFFER_SIZE 2048
#define MAX_CLIENTS 50
#define QUIT_CMD    "/quit"
#define MSG_FULL    "phong day"

/* Lưu địa chỉ IP:Port và trạng thái hoạt động của một thành viên */
typedef struct {
    struct sockaddr_in addr;
    int active;
} ClientSlot;

int  parse_and_validate_port(const char *str, int *port); /* Kiểm tra chuỗi port hợp lệ (1..65535) */
int  parse_and_validate_ip(const char *str, struct in_addr *addr); /* Kiểm tra và chuyển chuỗi IPv4 sang dạng nhị phân */
void trim_crlf(char *str); /* Xóa xuống dòng và khoảng trắng thừa ở cuối chuỗi */
int  are_sockaddrs_equal(const struct sockaddr_in *a, const struct sockaddr_in *b); /* So sánh hai địa chỉ socket xem có cùng IP:Port không */

#endif /* PROTOCOL_H */
