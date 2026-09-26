#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Module từ HW2 – giữ nguyên, không sửa */
#include "network_utils.h"
#include "resolver.h"
#include "cloudflare_filter.h"

/* Module mới thêm cho HW3 */
#include "crawler.h"

int main(int argc, char *argv[])
{
    /* Giống HW2: chương trình nhận đúng 1 tham số là tên miền */
    if (argc != 2) {
        fprintf(stderr, "Cu phap: %s <ten mien>\n", argv[0]);
        fprintf(stderr, "Vi du:   %s youtube.com\n", argv[0]);
        return 1;
    }

    const char *domain = argv[1];

    /* ---- BƯỚC 1: Kiểm tra kết nối mạng (giữ nguyên từ HW2) ---- */
    if (!check_internet_connection()) {
        puts("No internet connection");
        return 1;
    }

    /* ---- BƯỚC 2: Phân giải tên miền (giữ nguyên từ HW2) ---- */
    char official_ip[16];
    char alias_ips[64][16];
    int  alias_count = 0;

    if (!resolve_domain(domain, official_ip, alias_ips, 64, &alias_count)) {
        puts("Not found information");
        return 0;
    }

    print_domain_result(official_ip, alias_ips, alias_count);

    /* ---- BƯỚC 3: Kiểm tra độc hại qua Cloudflare (giữ nguyên từ HW2) ---- */
    if (is_blocked_by_cloudflare(domain)) {
        puts("This site is not for you!");
        /* Tên miền bị chặn → KHÔNG an toàn → không crawl */
        return 0;
    }

    /* ---- BƯỚC 4: MỚI TRONG HW3 – Thu thập dữ liệu ---- */
    crawl_and_save(domain);

    return 0;
}
