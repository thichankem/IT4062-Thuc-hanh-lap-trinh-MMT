#ifndef NETWORK_UTILS_H
#define NETWORK_UTILS_H

/**
 * @file network_utils.h
 * @brief Các hàm tiện ích mạng: kiểm tra kết nối Internet, TCP timeout và kiểm tra định dạng IPv4.
 */

/**
 * @brief Thử nghiệm kết nối TCP tới một địa chỉ IP và cổng dịch vụ có giới hạn thời gian.
 *
 * Hàm chuyển socket sang chế độ non-blocking để kiểm soát thời gian chờ (timeout),
 * tránh việc hàm connect() mặc định bị treo quá lâu (75 - 120 giây) khi mất mạng.
 *
 * @param[in] ip           Địa chỉ IP đích dạng chuỗi (ví dụ: "8.8.8.8").
 * @param[in] port         Cổng dịch vụ cần kết nối (ví dụ: 53 cho dịch vụ DNS).
 * @param[in] timeout_sec  Thời gian chờ tối đa tính bằng giây.
 *
 * @return Kết quả kết nối (int):
 *         - `1`: Kết nối thành công tới máy chủ.
 *         - `0`: Kết nối thất bại hoặc hết thời gian chờ (timeout).
 */
int test_tcp_connect(const char *ip, int port, int timeout_sec);

/**
 * @brief Kiểm tra máy tính hiện tại có kết nối mạng Internet hay không.
 *
 * Thử kết nối TCP cổng 53 tới tối thiểu 2 máy chủ DNS công cộng độ tin cậy cao
 * là Google DNS (8.8.8.8) và Cloudflare DNS (1.1.1.1) trong 2 giây.
 *
 * @return Trạng thái Internet (int):
 *         - `1`: Có kết nối Internet (kết nối được ít nhất 1 trong 2 máy chủ).
 *         - `0`: Không có kết nối Internet (cả 2 máy chủ đều không phản hồi).
 */
int check_internet_connection(void);

/**
 * @brief Kiểm tra tính hợp lệ của chuỗi địa chỉ IPv4 (Dotted-decimal format).
 *
 * Sử dụng hàm inet_pton() của hệ thống để xác thực chuỗi có đúng cấu trúc X.X.X.X
 * với các số từ 0 đến 255 hay không.
 *
 * @param[in] str  Chuỗi văn bản người dùng nhập vào từ dòng lệnh.
 *
 * @return Kết quả kiểm tra (int):
 *         - `1`: Chuỗi là địa chỉ IPv4 hợp lệ.
 *         - `0`: Chuỗi không phải là địa chỉ IPv4 (có thể là tên miền hoặc lỗi cú pháp).
 */
int is_ipv4_address(const char *str);

#endif /* NETWORK_UTILS_H */
