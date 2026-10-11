/**
 * @file account.h
 * @brief Quản lý danh sách tài khoản người dùng từ file account.txt.
 */

#ifndef ACCOUNT_H
#define ACCOUNT_H

#define MAX_ACCOUNTS 100

/**
 * @brief Cấu trúc dữ liệu lưu thông tin 1 tài khoản
 */
typedef struct {
    char username[64];       /* Tên đăng nhập */
    char password[64];       /* Mật khẩu */
    int status;              /* 1: Đang hoạt động (active), 0: Bị khóa (blocked) */
    int failed_attempts;     /* Số lần nhập sai mật khẩu liên tiếp */
} Account;

/* Mảng lưu danh sách tài khoản trong bộ nhớ */
extern Account accounts[MAX_ACCOUNTS];
extern int account_count;

/* Các hàm thao tác cơ bản */
int load_accounts(const char *filename);
int save_accounts(const char *filename);
int find_account(const char *username);
int block_account(const char *username, const char *filename);

#endif /* ACCOUNT_H */
