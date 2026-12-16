#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <signal.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>

#define MAX_LINE_LEN   4096
#define CHUNK_SIZE     8192
#define MAX_FILE_SIZE  (10 * 1024 * 1024) /* 10 MB */

/* Gửi và nhận dữ liệu qua socket */
ssize_t send_all(int sock, const void *buf, size_t len);
int send_line(int sock, const char *line);
int recv_line(int sock, char *buf, size_t max_len);

/* Kiểm tra tham số đầu vào và xử lý chuỗi/tệp */
int parse_and_validate_port(const char *str, int *port);
int parse_and_validate_ip(const char *str, struct in_addr *addr);
int is_alphanumeric_buf(const char *buf, size_t len);
void trim_newline(char *str);
void split_md5(const char *md5, char *letters, char *digits);
int is_text_buffer(const unsigned char *buf, size_t len);
const char *get_filename_from_path(const char *path);

/* Tính MD5 (in hoa) bằng lệnh md5sum của Linux */
int md5_string(const char *str, char *out_hex);
int md5_file(const char *filepath, char *out_hex);

#endif /* PROTOCOL_H */
