#include "network_utils.h"

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <arpa/inet.h>

int test_tcp_connect(const char *ip, int port, int timeout_sec)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return 0;


    // Chuyển socket sang non-blocking để connect() trả về ngay mà không chặn luồng chạy
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        // htons() chuyển số hiệu cổng từ Host Byte Order sang Network Byte Order (Big-Endian)
        .sin_port = htons((uint16_t)port)
    };
    inet_pton(AF_INET, ip, &addr.sin_addr);

    connect(fd, (struct sockaddr *)&addr, sizeof(addr));

    // Dùng select() chờ sự kiện ghi (write ready) để khống chế thời gian timeout kết nối
    fd_set set;
    FD_ZERO(&set);
    FD_SET(fd, &set);
    struct timeval tv = { .tv_sec = timeout_sec };

    int ok = 0;
    if (select(fd + 1, NULL, &set, NULL, &tv) > 0) {
        // Kiểm tra SO_ERROR để biết TCP 3-way handshake có thực sự thành công hay bị từ chối
        int err = 0;
        socklen_t len = sizeof(err);
        getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len);
        if (err == 0) ok = 1;
    }

    // Luôn giải phóng socket descriptor để tránh rò rỉ tài nguyên hệ thống (file descriptor leak)
    close(fd);
    return ok;
}

int check_internet_connection(void)
{
    // Thử kết nối TCP cổng 53 tới 8.8.8.8 hoặc 1.1.1.1 (DNS server mở port 53 luôn phản hồi)
    return test_tcp_connect("8.8.8.8", 53, 2) || test_tcp_connect("1.1.1.1", 53, 2);
}

int is_ipv4_address(const char *str)
{
    if (!str || !*str) return 0;
    struct in_addr addr;
    // inet_pton trả về 1 nếu chuỗi là địa chỉ IP hợp lệ thuộc họ AF_INET (IPv4)
    return inet_pton(AF_INET, str, &addr) == 1;
}
