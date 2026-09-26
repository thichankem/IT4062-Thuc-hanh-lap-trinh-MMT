#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "network_utils.h"
#include "resolver.h"
#include "cloudflare_filter.h"

int main(int argc, char *argv[])
{
    // Yêu cầu bài toán: Chương trình nhận đúng 1 tham số dòng lệnh (tên miền hoặc IP)
    if (argc != 2) {
        fprintf(stderr, "Cú pháp: %s <tên miền hoặc địa chỉ IP>\n", argv[0]);
        fprintf(stderr, "Ví dụ:   %s google.com\n", argv[0]);
        fprintf(stderr, "         %s pornhub.com\n", argv[0]);
        // Thoát với mã lỗi 1 theo tiêu chí đánh giá Test 6
        return 1;
    }

    const char *param = argv[1];

    // Đề bài yêu cầu: Nếu không kết nối được mạng, báo "No internet connection"
    if (!check_internet_connection()) {
        puts("No internet connection");
        return 1;
    }

    // Trường hợp 1: Tham số truyền vào là địa chỉ IP -> thực hiện phân giải ngược tìm tên miền
    if (is_ipv4_address(param)) {
        char official_name[256];
        char alias_names[64][256];
        int alias_count = 0;

        if (!resolve_ip(param, official_name, alias_names, 64, &alias_count)) {
            puts("Not found information");
            return 0;
        }

        print_ip_result(official_name, alias_names, alias_count);
        return 0;
    }
    // Trường hợp 2: Tham số là tên miền -> thực hiện phân giải thuận tìm địa chỉ IP
    else {
        char official_ip[16];
        char alias_ips[64][16];
        int alias_count = 0;

        if (!resolve_domain(param, official_ip, alias_ips, 64, &alias_count)) {
            puts("Not found information");
            return 0;
        }

        print_domain_result(official_ip, alias_ips, alias_count);

        // Đề bài yêu cầu: Kiểm tra tên miền độc hại qua Cloudflare và in cảnh báo nếu có
        if (is_blocked_by_cloudflare(param)) {
            puts("This site is not for you!");
        }

        return 0;
    }

    return 0;
}
