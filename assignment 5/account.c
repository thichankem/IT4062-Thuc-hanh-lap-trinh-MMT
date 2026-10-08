/**
 * @file account.c
 * @brief Cài đặt đọc, ghi và cập nhật trạng thái tài khoản vào file account.txt.
 */

#include "account.h"
#include <stdio.h>
#include <string.h>

Account accounts[MAX_ACCOUNTS];
int account_count = 0;

int load_accounts(const char *filename) {
    FILE *f = fopen(filename, "r");
    if (!f) return 0;

    account_count = 0;
    while (account_count < MAX_ACCOUNTS &&
           fscanf(f, "%63s %63s %d", accounts[account_count].username,
                                     accounts[account_count].password,
                                     &accounts[account_count].status) == 3) {
        accounts[account_count].failed_attempts = 0;
        account_count++;
    }

    fclose(f);
    return 1;
}

int save_accounts(const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) return 0;

    for (int i = 0; i < account_count; i++) {
        fprintf(f, "%s %s %d\n", accounts[i].username, accounts[i].password, accounts[i].status);
    }

    fclose(f);
    return 1;
}

int find_account(const char *username) {
    if (!username) return -1;
    for (int i = 0; i < account_count; i++) {
        if (strcmp(accounts[i].username, username) == 0) return i;
    }
    return -1;
}

int block_account(const char *username, const char *filename) {
    int idx = find_account(username);
    if (idx < 0) return 0;
    accounts[idx].status = 0;
    return save_accounts(filename);
}
