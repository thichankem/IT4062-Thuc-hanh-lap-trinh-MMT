#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>

#define MAX_LINE_LEN   4096
#define CHUNK_SIZE     8192
#define MAX_FILE_SIZE  (10 * 1024 * 1024) /* 10 MB */

/* Gửi toàn bộ len byte dữ liệu qua socket */
ssize_t send_all(int sock, const void *buf, size_t len);

/* Nhận chính xác len byte dữ liệu từ socket */
ssize_t recv_all(int sock, void *buf, size_t len);

/* Gửi một dòng văn bản kết thúc bằng \n */
int send_line(int sock, const char *line);

/* Nhận một dòng văn bản kết thúc bằng \n (bỏ \r và \n, thêm \0) */
int recv_line(int sock, char *buf, size_t max_len);

/* Kiểm tra và chuyển đổi số hiệu cổng hợp lệ (1 - 65535) */
int parse_and_validate_port(const char *str, int *port);

/* Kiểm tra và chuyển đổi địa chỉ IPv4 hợp lệ */
int parse_and_validate_ip(const char *str, struct in_addr *addr);

/* Kiểm tra chuỗi chỉ chứa chữ cái và chữ số */
int is_alphanumeric_buf(const char *buf, size_t len);

/* Cắt bỏ ký tự xuống dòng ở cuối chuỗi */
void trim_newline(char *str);

/* Tách chuỗi MD5 thành chuỗi chữ cái và chuỗi chữ số */
void split_md5(const char *md5, char *letters, char *digits);

/* Kiểm tra dữ liệu có phải là file text hay không */
int is_text_buffer(const unsigned char *buf, size_t len);

/* Lấy tên file gốc từ đường dẫn */
const char *get_filename_from_path(const char *path);

/* Tính MD5 (in hoa) của chuỗi ký tự bằng lệnh md5sum */
int md5_string(const char *str, char *out_hex);

/* Tính MD5 (in hoa) của tệp tin bằng lệnh md5sum */
int md5_file(const char *filepath, char *out_hex);

#endif /* PROTOCOL_H */
