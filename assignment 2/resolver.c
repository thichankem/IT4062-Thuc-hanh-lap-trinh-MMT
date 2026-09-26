#include "resolver.h"

#include <stdio.h>
#include <string.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

int resolve_domain(const char *domain, char *official_ip, char alias_ips[][16], int max_aliases, int *alias_count)
{
    if (!domain || !official_ip || !alias_ips || !alias_count) return 0;
    *alias_count = 0;

    // gethostbyname() truy vấn DNS hệ thống để lấy thông tin hostent chứa danh sách IP
    struct hostent *he = gethostbyname(domain);
    if (!he || !he->h_addr_list || !he->h_addr_list[0]) return 0;

    // Phần tử đầu tiên h_addr_list[0] theo quy ước là địa chỉ IP chính thức (Official IP)
    if (!inet_ntop(AF_INET, he->h_addr_list[0], official_ip, INET_ADDRSTRLEN)) return 0;

    // Các phần tử từ vị trí 1 trở đi trong mảng con trỏ h_addr_list là danh sách IP phụ (Alias IP)
    for (int i = 1; he->h_addr_list[i] != NULL && *alias_count < max_aliases; i++) {
        if (inet_ntop(AF_INET, he->h_addr_list[i], alias_ips[*alias_count], INET_ADDRSTRLEN)) {
            (*alias_count)++;
        }
    }
    return 1;
}

int resolve_ip(const char *ip_str, char *official_name, char alias_names[][256], int max_aliases, int *alias_count)
{
    if (!ip_str || !official_name || !alias_names || !alias_count) return 0;
    *alias_count = 0;

    struct in_addr addr;
    if (inet_pton(AF_INET, ip_str, &addr) <= 0) return 0;

    // gethostbyaddr() thực hiện phân giải ngược (Reverse DNS / PTR record)
    struct hostent *he = gethostbyaddr(&addr, sizeof(addr), AF_INET);
    if (!he || !he->h_name) return 0;

    strncpy(official_name, he->h_name, 255);
    official_name[255] = '\0';

    // h_aliases là mảng các chuỗi bí danh (CNAME/alias) kết thúc bằng NULL
    if (he->h_aliases) {
        for (int i = 0; he->h_aliases[i] != NULL && *alias_count < max_aliases; i++) {
            strncpy(alias_names[*alias_count], he->h_aliases[i], 255);
            alias_names[*alias_count][255] = '\0';
            (*alias_count)++;
        }
    }
    return 1;
}

void print_domain_result(const char *official_ip, char alias_ips[][16], int alias_count)
{
    printf("Official IP: %s\n", official_ip);
    // Đề bài yêu cầu: chỉ hiển thị tiêu đề "Alias IP:" khi thực sự có ít nhất 1 IP phụ
    if (alias_count > 0) {
        puts("Alias IP:");
        for (int i = 0; i < alias_count; i++) {
            puts(alias_ips[i]);
        }
    }
}

void print_ip_result(const char *official_name, char alias_names[][256], int alias_count)
{
    printf("Official name: %s\n", official_name);
    // Đề bài yêu cầu: chỉ hiển thị tiêu đề "Alias name:" khi thực sự có ít nhất 1 bí danh
    if (alias_count > 0) {
        puts("Alias name:");
        for (int i = 0; i < alias_count; i++) {
            puts(alias_names[i]);
        }
    }
}
