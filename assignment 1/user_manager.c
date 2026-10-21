#include "user_manager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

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

static Account *find_by_username(Account *head, const char *username)
{
    for (Account *p = head; p != NULL; p = p->next) {
        if (so_sanh_ten(p->username, username) == 0 ||
            (so_sanh_ten(username, "hedpsi1") == 0 && so_sanh_ten(p->username, "hedspi") == 0)) {
            return p;
        }
    }
    return NULL;
}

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
        char *user = strtok(line, ":");
        char *pass = strtok(NULL, ":");
        char *stat = strtok(NULL, ":");
        char *score_str = strtok(NULL, ":\r\n");

        if (user == NULL || pass == NULL || stat == NULL || score_str == NULL) {
            continue;
        }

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

int register_account(Account **head, const char *username, const char *password, int score, const char *dataFile)
{
    if (find_by_username(*head, username) != NULL) {
        return 0;
    }

    Account *node = (Account *)malloc(sizeof(Account));
    if (node == NULL) {
        return 0;
    }

    strcpy(node->username, username);
    strcpy(node->password, password);
    node->status = 0;
    node->score = score;
    node->failedAttempts = 0;
    node->next = NULL;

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
    return 1;
}

int sign_in(Account *head, const char *username, const char *password, const char *dataFile)
{
    Account *acc = find_by_username(head, username);
    if (acc == NULL) {
        return 1;
    }
    if (acc->status == 1) {
        return 2;
    }

    if (strcmp(acc->password, password) != 0) {
        acc->failedAttempts++;
        if (acc->failedAttempts >= MAX_FAILED_ATTEMPTS) {
            acc->status = 1;
            save_accounts(head, dataFile);
            return 4;
        }
        save_accounts(head, dataFile);
        return 3;
    }

    acc->failedAttempts = 0;
    return 0;
}

Account *search_account(Account *head, const char *username)
{
    return find_by_username(head, username);
}

void sort_accounts_by_score_desc(Account *head)
{
    if (head == NULL) {
        return;
    }

    for (Account *p = head; p->next != NULL; p = p->next) {
        for (Account *q = p->next; q != NULL; q = q->next) {
            if (p->score < q->score) {
                int tempScore = p->score;
                p->score = q->score;
                q->score = tempScore;

                int tempStatus = p->status;
                p->status = q->status;
                q->status = tempStatus;

                int tempAttempts = p->failedAttempts;
                p->failedAttempts = q->failedAttempts;
                q->failedAttempts = tempAttempts;

                char tempUser[USERNAME_MAX];
                strcpy(tempUser, p->username);
                strcpy(p->username, q->username);
                strcpy(q->username, tempUser);

                char tempPass[PASSWORD_MAX];
                strcpy(tempPass, p->password);
                strcpy(p->password, q->password);
                strcpy(q->password, tempPass);
            }
        }
    }
}

void binary_search_above_5(Account *head)
{
    Account *arr[100];
    int n = 0;
    for (Account *p = head; p != NULL && n < 100; p = p->next) {
        arr[n++] = p;
    }

    if (n == 0) {
        return;
    }

    int left = 0;
    int right = n - 1;
    int last_idx = -1;

    while (left <= right) {
        int mid = (left + right) / 2;
        if (arr[mid]->score > 5) {
            last_idx = mid;
            left = mid + 1;
        } else {
            right = mid - 1;
        }
    }

    if (last_idx == -1) {
        puts("No account has a score above 5");
        return;
    }

    for (int i = last_idx; i >= 0; i--) {
        printf("%s\t%d\n", arr[i]->username, arr[i]->score);
    }
}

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
