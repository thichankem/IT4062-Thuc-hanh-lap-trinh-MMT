#include "cloudflare_filter.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>

/**
 * @brief Kiểm tra tên miền có bị Cloudflare 1.1.1.3 chặn (người lớn/độc hại) hay không.
 *
 * Gửi truy vấn DNS UDP tới 1.1.1.3. Nếu bị chặn, Cloudflare sẽ trả về IP 0.0.0.0.
 *
 * @param[in] domain Tên miền cần kiểm tra (ví dụ: "pornhub.com").
 *
 * @return Trạng thái chặn (int):
 *         - `1`: Bị chặn (trả về IP 0.0.0.0).
 *         - `0`: Không bị chặn hoặc an toàn.
 */
int is_blocked_by_cloudflare(const char *domain)
{
    if (!domain || !*domain) return 0;

    // DNS sử dụng socket UDP (SOCK_DGRAM) cổng 53
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return 0;

    // Giới hạn thời gian chờ nhận phản hồi 2 giây
    struct timeval tv = { .tv_sec = 2 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in dest = {
        .sin_family = AF_INET,
        .sin_port = htons(53) // Cổng dịch vụ DNS
    };
    inet_pton(AF_INET, "1.1.1.3", &dest.sin_addr);

    // Gói tin DNS Header: ID=0x5a6b, RD=1, QDCOUNT=1
    unsigned char buf[512] = { 0x5a, 0x6b, 1, 0, 0, 1 };
    int pos = 12;

    // Mã hóa tên miền sang chuẩn DNS (ví dụ: "abc.com" -> [3]abc[3]com[0])
    char temp[256];
    snprintf(temp, sizeof(temp), "%s.", domain);
    char *prev = temp, *dot;
    while ((dot = strchr(prev, '.')) != NULL) {
        int len = dot - prev;
        buf[pos++] = len;
        memcpy(&buf[pos], prev, len);
        pos += len;
        prev = dot + 1;
    }
    buf[pos++] = 0;                 // Byte kết thúc tên miền
    buf[pos++] = 0; buf[pos++] = 1; // QTYPE = 1 (A Record)
    buf[pos++] = 0; buf[pos++] = 1; // QCLASS = 1 (IN)

    sendto(fd, buf, pos, 0, (struct sockaddr *)&dest, sizeof(dest));
    int n = recv(fd, buf, sizeof(buf), 0);
    close(fd);

    // Cloudflare 1.1.1.3 chặn bằng cách trả về IP 0.0.0.0 (\0\4\0\0\0\0)
    for (int i = 12; i <= n - 6; i++) {
        if (memcmp(&buf[i], "\0\4\0\0\0\0", 6) == 0) {
            return 1;
        }
    }

    return 0;
}
