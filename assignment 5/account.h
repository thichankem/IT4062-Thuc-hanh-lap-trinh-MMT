/**
 * @file account.h
 * @brief Quản lý danh sách tài khoản người dùng từ file account.txt.
 * Sinh viên: DoPhuHung - MSSV: 20235738
 */

#ifndef ACCOUNT_H
#define ACCOUNT_H

#define MAX_ACCOUNTS 100

typedef struct {
    char username[64];
    char password[64];
    int status;          // 1: đang hoạt động (active), 0: bị khóa (blocked)
    int failed_attempts; // Số lần nhập sai mật khẩu liên tiếp
} Account;

extern Account accounts[MAX_ACCOUNTS];
extern int account_count;

int load_accounts(const char *filename);
int save_accounts(const char *filename);
int find_account(const char *username);
int block_account(const char *username, const char *filename);

#endif
