#ifndef USER_MANAGER_H
#define USER_MANAGER_H

#define USERNAME_MAX 32
#define PASSWORD_MAX 32

/* Cấu trúc một tài khoản trong danh sách liên kết */
typedef struct Account {
    char username[USERNAME_MAX];
    char password[PASSWORD_MAX];
    int status;          /* 0: hoạt động (active), 1: bị khóa (blocked) */
    int score;           /* Điểm số */
    int failedAttempts;  /* Số lần nhập sai mật khẩu */
    struct Account *next;
} Account;

/* Đọc danh sách tài khoản từ file */
Account *load_accounts(const char *dataFile);

/* Lưu danh sách tài khoản vào file */
int save_accounts(Account *head, const char *dataFile);

/* Giải phóng bộ nhớ danh sách liên kết */
void free_accounts(Account **head);

/* Chức năng 1: Đăng ký tài khoản mới (trả về 1: thành công, 0: trùng tên) */
int register_account(Account **head, const char *username, const char *password, int score, const char *dataFile);

/* Chức năng 2: Đăng nhập (0: thành công, 1: không tìm thấy, 2: bị khóa, 3: sai mk, 4: sai 3 lần bị khóa) */
int sign_in(Account *head, const char *username, const char *password, const char *dataFile);

/* Chức năng 3: Tìm kiếm tài khoản (trả về con trỏ Account nếu thấy, NULL nếu không) */
Account *search_account(Account *head, const char *username);

/* Chức năng 4.1: Sắp xếp nổi bọt giảm dần theo điểm */
void sort_accounts_by_score_desc(Account *head);

/* Chức năng 4.2: Tìm kiếm nhị phân các tài khoản có điểm > 5 */
void binary_search_above_5(Account *head);

#define MAX_FAILED_ATTEMPTS 3

#define SCORE_PASS_MARK 5

#define DEFAULT_DATA_FILE "user.txt"

#endif
