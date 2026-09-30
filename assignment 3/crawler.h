#ifndef CRAWLER_H
#define CRAWLER_H

/**
 * @file crawler.h
 * @brief Module thu thập dữ liệu từ trang web (HW3).
 *
 * Sau khi phân giải tên miền và xác định an toàn (HW2),
 * module này sẽ tải trang web và lưu ra 3 file CSV:
 *   - links.csv  : tất cả các đường link (href)
 *   - texts.csv  : tất cả văn bản hiển thị
 *   - videos.csv : tất cả link video YouTube
 *
 * Yêu cầu: libcurl (apt install libcurl4-openssl-dev)
 */

/**
 * @brief Hàm chính của module crawler: tải HTML và trích xuất dữ liệu.
 *
 * Chức năng:
 *   1. Tải HTML của trang https://domain
 *   2. Tìm tất cả link, text, video trong HTML
 *   3. Sắp xếp theo thứ tự bảng chữ cái (A-Z)
 *   4. Lưu kết quả vào links.csv, texts.csv, videos.csv
 *
 * @param[in] domain Tên miền cần crawl (ví dụ: "youtube.com").
 */
void crawl_and_save(const char *domain);

#endif /* CRAWLER_H */
