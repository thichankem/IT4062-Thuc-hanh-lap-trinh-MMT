#ifndef USER_MANAGER_H
#define USER_MANAGER_H

#define USERNAME_MAX 32
#define PASSWORD_MAX 32

typedef struct Account {
    char username[USERNAME_MAX];
    char password[PASSWORD_MAX];
    int status;
    int score;
    int failedAttempts;
    struct Account *next;
} Account;

Account *load_accounts(const char *dataFile);
int save_accounts(Account *head, const char *dataFile);
void free_accounts(Account **head);

int register_account(Account **head, const char *username, const char *password, int score, const char *dataFile);
int sign_in(Account *head, const char *username, const char *password, const char *dataFile);
Account *search_account(Account *head, const char *username);

void sort_accounts_by_score_desc(Account *head);
void binary_search_above_5(Account *head);

#define MAX_FAILED_ATTEMPTS 3
#define SCORE_PASS_MARK 5
#define DEFAULT_DATA_FILE "user.txt"

#endif
