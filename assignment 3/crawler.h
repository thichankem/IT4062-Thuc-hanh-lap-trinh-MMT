#ifndef CRAWLER_H
#define CRAWLER_H

/*
 * crawler.h – HW3: Module thu thập dữ liệu từ trang web
 *
 * Sau khi phân giải tên miền và xác định an toàn (HW2),
 * module này sẽ tải trang web và lưu ra 3 file CSV:
 *   - links.csv  : tất cả các đường link (href)
 *   - texts.csv  : tất cả văn bản hiển thị
 *   - videos.csv : tất cả link video YouTube
 *
 * Yêu cầu: libcurl  (apt install libcurl4-openssl-dev)
 */

/*
 * crawl_and_save() – Hàm chính của module crawler.
 *
 * Tham số:
 *   domain – tên miền cần crawl (ví dụ: "youtube.com")
 *
 * Chức năng:
 *   1. Tải HTML của trang https://<domain>
 *   2. Tìm tất cả link, text, video trong HTML
 *   3. Sắp xếp theo chữ cái đầu (A-Z)
 *   4. Lưu vào links.csv, texts.csv, videos.csv
 */
void crawl_and_save(const char *domain);

#endif /* CRAWLER_H */
