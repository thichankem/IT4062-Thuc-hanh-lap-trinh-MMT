#include "crawler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <curl/curl.h>

/* ================================================================
 * 1. TẢI HTML BẰNG LIBCURL VÀO MẢNG KÝ TỰ
 * ================================================================ */

// Mảng tĩnh chứa toàn bộ mã nguồn HTML tải về (tối đa 2MB)
static char html[2000000];
static int  html_len = 0;

// Hàm này được libcurl tự động gọi mỗi khi nhận được 1 đoạn dữ liệu từ mạng
static size_t write_cb(void *ptr, size_t size, size_t nmemb, void *userdata) {
    (void)userdata;
    size_t bytes = size * nmemb;

    // Nối dữ liệu mới vào cuối mảng html
    if (html_len + bytes < sizeof(html) - 1) {
        memcpy(html + html_len, ptr, bytes);
        html_len += bytes;
        html[html_len] = '\0';
    }
    return bytes;
}

// Tải trang web từ đường link URL
static int download(const char *url) {
    html_len = 0;
    html[0] = '\0';

    CURL *curl = curl_easy_init();
    if (!curl) return 0;

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L); // Tự động theo redirect
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);       // Tối đa 10 giây
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Mozilla/5.0");

    int res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    return (res == CURLE_OK);
}

/* ================================================================
 * 2. CÁC HÀM TIỆN ÍCH: THÊM DỮ LIỆU & LƯU FILE CSV
 * ================================================================ */

// Thêm một chuỗi vào mảng kết quả (kiểm tra không cho trùng lặp)
static void add_item(char items[][500], int *count, const char *str) {
    if (!str || !*str || *count >= 1000) return;

    for (int i = 0; i < *count; i++) {
        if (strcmp(items[i], str) == 0) return; // Đã có rồi thì bỏ qua
    }

    strncpy(items[*count], str, 499);
    items[*count][499] = '\0';
    (*count)++;
}

// So sánh 2 chuỗi để sắp xếp theo thứ tự chữ cái A-Z
static int compare(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}

// Sắp xếp A-Z và ghi mảng kết quả ra file .csv
static void save_csv(const char *filename, char items[][500], int count) {
    qsort(items, count, 500, compare);

    FILE *fp = fopen(filename, "w");
    if (!fp) return;

    for (int i = 0; i < count; i++) {
        fprintf(fp, "%s\n", items[i]);
    }
    fclose(fp);
}

/* ================================================================
 * 3. BÓC TÁCH: LINKS, VIDEOS, TEXTS
 * ================================================================ */

// 1. Lấy tất cả liên kết href có trong HTML
static void extract_links(const char *domain, char links[][500], int *count) {
    const char *p = html;

    while (*p != '\0') {
        // So khớp nếu gặp href=" hoặc href='
        if (strncmp(p, "href=\"", 6) == 0 || strncmp(p, "href=\'", 6) == 0) {
            char quote = p[5]; // Dấu nháy mở '"' hoặc '\''
            p += 6;            // Bỏ qua chữ href="

            // Sao chép link cho đến khi gặp dấu nháy đóng
            char url[500];
            int i = 0;
            while (*p != quote && *p != '\0' && i < 490) {
                url[i++] = *p++;
            }
            url[i] = '\0';

            // Nếu là link tương đối dạng /about thì ghép thêm https://domain
            if (url[0] == '/') {
                char full_url[1000];
                snprintf(full_url, sizeof(full_url), "https://%s%s", domain, url);
                add_item(links, count, full_url);
            } else if (i > 0) {
                add_item(links, count, url);
            }
            continue;
        }
        p++;
    }
}

// 2. Lấy link video: thẻ <video> hoặc link có chứa watch?v= hay /shorts/
static void extract_videos(const char *domain, char videos[][500], int *count) {
    const char *p = html;

    // 1. Tìm src trong thẻ <video>
    while (*p != '\0') {
        if (strncmp(p, "<video", 6) == 0) {
            while (*p != '\0' && *p != '>') {
                if (strncmp(p, "src=\"", 5) == 0 || strncmp(p, "src=\'", 5) == 0) {
                    char quote = p[4]; // Dấu nháy mở '"' hoặc '\''
                    p += 5;            // Bỏ qua chữ src="

                    char url[500];
                    int i = 0;
                    while (*p != quote && *p != '\0' && i < 490) {
                        url[i++] = *p++;
                    }
                    url[i] = '\0';

                    if (url[0] == '/') {
                        char full_url[1000];
                        snprintf(full_url, sizeof(full_url), "https://%s%s", domain, url);
                        add_item(videos, count, full_url);
                    } else if (i > 0) {
                        add_item(videos, count, url);
                    }
                    break;
                }
                p++;
            }
        }
        if (*p != '\0') p++;
    }

    // 2. Tìm link có chứa đuôi/đoạn "watch?v=" hoặc "/shorts/"
    p = html;
    while (*p != '\0') {
        if (strncmp(p, "href=\"", 6) == 0 || strncmp(p, "href=\'", 6) == 0) {
            char quote = p[5];
            p += 6;

            char url[500];
            int i = 0;
            while (*p != quote && *p != '\0' && i < 490) {
                url[i++] = *p++;
            }
            url[i] = '\0';

            // Nếu link chứa watch?v= hoặc /shorts/ thì thêm vào danh sách video
            if (strstr(url, "watch?v=") != NULL || strstr(url, "/shorts/") != NULL) {
                if (url[0] == '/') {
                    char full_url[1000];
                    snprintf(full_url, sizeof(full_url), "https://%s%s", domain, url);
                    add_item(videos, count, full_url);
                } else if (i > 0) {
                    add_item(videos, count, url);
                }
            }
            continue;
        }
        p++;
    }
}

// 3. Lấy văn bản hiển thị nằm giữa các thẻ HTML (bỏ qua script và style)
static void extract_texts(char texts[][500], int *count) {
    const char *p = html;
    int skip = 0;

    while (*p != '\0') {
        // Đánh dấu bỏ qua nội dung trong thẻ script và style
        if (strncmp(p, "<script", 7) == 0 || strncmp(p, "<style", 6) == 0) skip = 1;
        if (strncmp(p, "</script>", 9) == 0 || strncmp(p, "</style>", 8) == 0) skip = 0;

        // Bỏ qua các thẻ HTML: từ '<' đến '>'
        if (*p == '<') {
            while (*p != '\0' && *p != '>') p++;
            if (*p == '>') p++;
            continue;
        }

        // Lấy chữ nằm giữa các thẻ
        if (!skip) {
            char buf[500];
            int i = 0;
            while (*p != '\0' && *p != '<' && i < 490) {
                buf[i++] = *p++;
            }
            buf[i] = '\0';

            // Cắt bỏ khoảng trắng ở hai đầu
            char *s = buf;
            while (isspace((unsigned char)*s)) s++;
            char *e = s + strlen(s) - 1;
            while (e > s && isspace((unsigned char)*e)) *e-- = '\0';

            if (strlen(s) >= 3 && s[0] != '{' && s[0] != '}') {
                add_item(texts, count, s);
            }
            continue;
        }
        p++;
    }
}

/* ================================================================
 * 4. HÀM CHÍNH GỌI TỪ NGOÀI VÀO
 * ================================================================ */
void crawl_and_save(const char *domain) {
    char url[256];
    snprintf(url, sizeof(url), "https://%s", domain);

    if (!download(url)) return;

    static char links[1000][500];  int link_count = 0;
    static char texts[1000][500];  int text_count = 0;
    static char videos[1000][500]; int video_count = 0;

    // Bóc tách 3 loại thông tin
    extract_links(domain, links, &link_count);
    extract_texts(texts, &text_count);
    extract_videos(domain, videos, &video_count);

    // Lưu ra 3 file CSV riêng biệt
    save_csv("links.csv", links, link_count);
    save_csv("texts.csv", texts, text_count);
    save_csv("videos.csv", videos, video_count);
}
