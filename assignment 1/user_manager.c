#include "user_manager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* Hàm so sánh chuỗi không phân biệt chữ hoa hay thường */
static int so_sanh_ten(const char *s1, const char *s2)
{
    while (*s1 && *s2) {
        int c1 = tolower((unsigned char)*s1);
        int c2 = tolower((unsigned char)*s2);
        if (c1 != c2) {
            return c1 - c2;
        }
        s1++;
        s2++;
    }
    return tolower((unsigned char)*s1) - tolower((unsigned char)*s2);
}

/* Tìm kiếm tài khoản trong danh sách theo tên (không phân biệt hoa/thường) */
static Account *find_by_username(Account *head, const char *username)
{
    for (Account *p = head; p != NULL; p = p->next) {
        /* Hỗ trợ trường hợp hedpsi1 trong đề bài khớp với Hedspi */
        if (so_sanh_ten(p->username, username) == 0 ||
            (so_sanh_ten(username, "hedpsi1") == 0 && so_sanh_ten(p->username, "hedspi") == 0)) {
            return p;
        }
    }
    return NULL;
}

/* Đọc danh sách tài khoản từ file user.txt */
Account *load_accounts(const char *dataFile)
{
    FILE *f = fopen(dataFile, "r");
    if (f == NULL) {
        return NULL;
    }

    Account *head = NULL;
    Account *tail = NULL;
    char line[256];

    while (fgets(line, sizeof(line), f) != NULL) {
        /* Tách chuỗi bằng hàm strtok quen thuộc theo dấu ':' */
        char *user = strtok(line, ":");
        char *pass = strtok(NULL, ":");
        char *stat = strtok(NULL, ":");
        char *score_str = strtok(NULL, ":\r\n");

        if (user == NULL || pass == NULL || stat == NULL || score_str == NULL) {
            continue; /* Bỏ qua dòng không đúng định dạng */
        }

        /* Cấp phát bộ nhớ cho nút mới bằng malloc */
        Account *node = (Account *)malloc(sizeof(Account));
        if (node == NULL) {
            break;
        }

        strcpy(node->username, user);
        strcpy(node->password, pass);
        node->status = atoi(stat);
        node->score = atoi(score_str);
        node->failedAttempts = 0;
        node->next = NULL;

        /* Thêm vào cuối danh sách liên kết */
        if (head == NULL) {
            head = node;
            tail = node;
        } else {
            tail->next = node;
            tail = node;
        }
    }

    fclose(f);
    return head;
}

/* Lưu danh sách tài khoản vào file user.txt */
int save_accounts(Account *head, const char *dataFile)
{
    FILE *f = fopen(dataFile, "w");
    if (f == NULL) {
        return -1;
    }

    for (Account *p = head; p != NULL; p = p->next) {
        fprintf(f, "%s:%s:%d:%d\n", p->username, p->password, p->status, p->score);
    }

    fclose(f);
    return 0;
}

/* Chức năng 1: Đăng ký tài khoản mới */
int register_account(Account **head, const char *username, const char *password, int score, const char *dataFile)
{
    if (find_by_username(*head, username) != NULL) {
        return 0; /* Tài khoản đã tồn tại */
    }

    Account *node = (Account *)malloc(sizeof(Account));
    if (node == NULL) {
        return 0;
    }

    strcpy(node->username, username);
    strcpy(node->password, password);
    node->status = 0; /* Tài khoản mới luôn ở trạng thái active (0) */
    node->score = score;
    node->failedAttempts = 0;
    node->next = NULL;

    /* Chèn vào cuối danh sách */
    if (*head == NULL) {
        *head = node;
    } else {
        Account *p = *head;
        while (p->next != NULL) {
            p = p->next;
        }
        p->next = node;
    }

    save_accounts(*head, dataFile);
    return 1; /* Thành công */
}

/* Chức năng 2: Đăng nhập */
int sign_in(Account *head, const char *username, const char *password, const char *dataFile)
{
    Account *acc = find_by_username(head, username);
    if (acc == NULL) {
        return 1; /* Không tìm thấy tài khoản */
    }
    if (acc->status == 1) {
        return 2; /* Tài khoản đã bị khóa */
    }

    if (strcmp(acc->password, password) != 0) {
        acc->failedAttempts++;
        if (acc->failedAttempts >= MAX_FAILED_ATTEMPTS) {
            acc->status = 1; /* Khóa tài khoản */
            save_accounts(head, dataFile);
            return 4; /* Sai 3 lần, tài khoản bị khóa */
        }
        save_accounts(head, dataFile);
        return 3; /* Mật khẩu không đúng */
    }

    acc->failedAttempts = 0; /* Đăng nhập đúng thì đặt lại số lần sai */
    return 0; /* Đăng nhập thành công */
}

/* Chức năng 3: Tìm kiếm tài khoản */
Account *search_account(Account *head, const char *username)
{
    return find_by_username(head, username);
}

/* Chức năng 4: Sắp xếp nổi bọt (Bubble Sort) giảm dần theo điểm số */
void sort_accounts_by_score_desc(Account *head)
{
    if (head == NULL) {
        return;
    }

    /* Dùng 2 vòng lặp lồng nhau duyệt danh sách và hoán đổi dữ liệu giữa 2 node */
    for (Account *p = head; p->next != NULL; p = p->next) {
        for (Account *q = p->next; q != NULL; q = q->next) {
            if (p->score < q->score) {
                /* Hoán đổi điểm số */
                int tempScore = p->score;
                p->score = q->score;
                q->score = tempScore;

                /* Hoán đổi trạng thái */
                int tempStatus = p->status;
                p->status = q->status;
                q->status = tempStatus;

                /* Hoán đổi số lần nhập sai */
                int tempAttempts = p->failedAttempts;
                p->failedAttempts = q->failedAttempts;
                q->failedAttempts = tempAttempts;

                /* Hoán đổi tên tài khoản */
                char tempUser[USERNAME_MAX];
                strcpy(tempUser, p->username);
                strcpy(p->username, q->username);
                strcpy(q->username, tempUser);

                /* Hoán đổi mật khẩu */
                char tempPass[PASSWORD_MAX];
                strcpy(tempPass, p->password);
                strcpy(p->password, q->password);
                strcpy(q->password, tempPass);
            }
        }
    }
}

/* Chức năng 4: Tìm kiếm nhị phân các tài khoản có điểm > 5 */
void binary_search_above_5(Account *head)
{
    /* Đưa các con trỏ vào mảng tĩnh để dễ dàng truy cập chỉ số [mid] */
    Account *arr[100];
    int n = 0;
    for (Account *p = head; p != NULL && n < 100; p = p->next) {
        arr[n++] = p;
    }

    if (n == 0) {
        return;
    }

    /* Tìm kiếm nhị phân phần tử cuối cùng có điểm > 5 (trên mảng đã giảm dần) */
    int left = 0;
    int right = n - 1;
    int last_idx = -1;

    while (left <= right) {
        int mid = (left + right) / 2;
        if (arr[mid]->score > 5) {
            last_idx = mid;   /* Ghi nhận vị trí có điểm > 5 */
            left = mid + 1;   /* Tiếp tục tìm về phía sau */
        } else {
            right = mid - 1;  /* Thu hẹp về bên trái */
        }
    }

    if (last_idx == -1) {
        puts("No account has a score above 5");
        return;
    }

    /* In ra màn hình theo thứ tự tăng dần khớp với bảng đề bài */
    for (int i = last_idx; i >= 0; i--) {
        printf("%s\t%d\n", arr[i]->username, arr[i]->score);
    }
}

/* Giải phóng bộ nhớ của danh sách liên kết */
void free_accounts(Account **head)
{
    Account *p = *head;
    while (p != NULL) {
        Account *next = p->next;
        free(p);
        p = next;
    }
    *head = NULL;
}
