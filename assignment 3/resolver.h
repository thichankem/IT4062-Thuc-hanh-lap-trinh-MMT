#ifndef RESOLVER_H
#define RESOLVER_H

/**
 * @file resolver.h
 * @brief Phân giải tên miền và địa chỉ IP (DNS forward & reverse lookup).
 */

/**
 * @brief Phân giải tên miền thành địa chỉ IP chính thức và danh sách IP phụ.
 *
 * Sử dụng gethostbyname() để truy vấn danh bạ máy chủ DNS của hệ điều hành,
 * sau đó chuyển đổi địa chỉ dạng nhị phân sang chuỗi ký tự qua inet_ntop().
 *
 * @param[in]  domain        Tên miền cần phân giải (ví dụ: "google.com").
 * @param[out] official_ip   Bộ đệm lưu chuỗi IP chính thức (tối thiểu 16 bytes).
 * @param[out] alias_ips     Mảng 2 chiều lưu danh sách các chuỗi IP phụ.
 * @param[in]  max_aliases   Số lượng IP phụ tối đa mảng có thể chứa.
 * @param[out] alias_count   Con trỏ nhận số lượng IP phụ thực tế tìm được.
 *
 * @return Kết quả phân giải (int):
 *         - `1`: Phân giải thành công, tìm thấy ít nhất 1 IP.
 *         - `0`: Tên miền không tồn tại hoặc không tìm thấy thông tin.
 */
int resolve_domain(const char *domain, char *official_ip, char alias_ips[][16], int max_aliases, int *alias_count);

/**
 * @brief Phân giải ngược địa chỉ IP thành tên miền chính thức và các bí danh (alias).
 *
 * Chuyển chuỗi IP sang dạng nhị phân với inet_pton() rồi gọi gethostbyaddr()
 * để tra cứu tên máy chủ tương ứng.
 *
 * @param[in]  ip_str        Chuỗi địa chỉ IP cần phân giải ngược (ví dụ: "8.8.8.8").
 * @param[out] official_name Bộ đệm lưu tên miền chính thức (tối thiểu 256 bytes).
 * @param[out] alias_names   Mảng 2 chiều lưu danh sách các bí danh (alias).
 * @param[in]  max_aliases   Số lượng bí danh tối đa mảng có thể chứa.
 * @param[out] alias_count   Con trỏ nhận số lượng bí danh thực tế tìm được.
 *
 * @return Kết quả phân giải (int):
 *         - `1`: Phân giải ngược thành công, tìm thấy tên máy chủ.
 *         - `0`: Không tìm thấy bản ghi PTR tương ứng với IP này.
 */
int resolve_ip(const char *ip_str, char *official_name, char alias_names[][256], int max_aliases, int *alias_count);

/**
 * @brief Hiển thị kết quả phân giải tên miền theo định dạng chuẩn đề bài.
 *
 * In ra nhãn "Official IP: ..." và chỉ in nhãn "Alias IP:" khi có ít nhất 1 IP phụ.
 *
 * @param[in] official_ip  Địa chỉ IP chính thức dạng chuỗi.
 * @param[in] alias_ips    Mảng danh sách các địa chỉ IP phụ.
 * @param[in] alias_count  Số lượng IP phụ cần in.
 */
void print_domain_result(const char *official_ip, char alias_ips[][16], int alias_count);

/**
 * @brief Hiển thị kết quả phân giải địa chỉ IP theo định dạng chuẩn đề bài.
 *
 * In ra nhãn "Official name: ..." và chỉ in nhãn "Alias name:" khi có ít nhất 1 bí danh.
 *
 * @param[in] official_name  Tên máy chủ chính thức dạng chuỗi.
 * @param[in] alias_names    Mảng danh sách các bí danh.
 * @param[in] alias_count    Số lượng bí danh cần in.
 */
void print_ip_result(const char *official_name, char alias_names[][256], int alias_count);

#endif /* RESOLVER_H */
