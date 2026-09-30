#ifndef CLOUDFLARE_FILTER_H
#define CLOUDFLARE_FILTER_H

/**
 * @file cloudflare_filter.h
 * @brief Kiểm tra tên miền có bị bộ lọc nội dung độc hại / người lớn chặn hay không.
 *
 * Hàm gửi gói tin truy vấn DNS trực tiếp qua giao thức UDP tới dịch vụ Cloudflare
 * 1.1.1.1 for Families (IP 1.1.1.3 / 1.0.0.3). Nếu tên miền vi phạm, máy chủ DNS
 * này sẽ trả về địa chỉ IP giả lập 0.0.0.0 để chặn truy cập.
 *
 * @param[in] domain  Tên miền cần kiểm tra (ví dụ: "pornhub.com", "google.com").
 *
 * @return Trạng thái chặn của tên miền (int):
 *         - `1`: Tên miền bị Cloudflare phân loại độc hại/người lớn và bị chặn (IP 0.0.0.0).
 *         - `0`: Tên miền an toàn hoặc không bị chặn bởi bộ lọc.
 */
int is_blocked_by_cloudflare(const char *domain);

#endif /* CLOUDFLARE_FILTER_H */
