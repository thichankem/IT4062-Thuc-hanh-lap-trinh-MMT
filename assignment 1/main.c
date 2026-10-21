#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "user_manager.h"

static void print_menu(void)
{
    puts("USER MANAGEMENT PROGRAM");
    puts("-----------------------------------");
    puts("1. Register");
    puts("2. Sign in");
    puts("3. Search");
    puts("4. Sort");
    printf("Your choice (1-4, other to quit): ");
}

static void handle_register(Account **head, const char *dataFile)
{
    char username[USERNAME_MAX];
    char password[PASSWORD_MAX];
    int score = 0; 

    printf("Username: ");
    if (scanf("%s", username) != 1) {
        return;
    }

    if (search_account(*head, username) != NULL) {
        puts("Account existed");
        return;
    }

    printf("Password: ");
    if (scanf("%s", password) != 1) {
        return;
    }

    printf("Score: ");
    if (scanf("%d", &score) != 1) {
        score = 0;
        while (getchar() != '\n');
    }

    if (register_account(head, username, password, score, dataFile)) {
        puts("Successful registration");
    } else {
        puts("Account existed");
    }
}

static void handle_sign_in(Account *head, const char *dataFile, int *sessionActive)
{
    char username[USERNAME_MAX];
    char password[PASSWORD_MAX];

    printf("Username: ");
    if (scanf("%s", username) != 1) {
        return;
    }

    Account *acc = search_account(head, username);
    if (acc == NULL) {
        puts("Cannot find account");
        return;
    }
    if (acc->status == 1) {
        puts("Account is blocked");
        return;
    }

    while (1) {
        printf("Password: ");
        if (scanf("%s", password) != 1) {
            return;
        }

        int result = sign_in(head, username, password, dataFile);
        if (result == 0) {
            printf("Hello %s\n", username);
            *sessionActive = 1;
            return;
        } else if (result == 4) {
            puts("Password is incorrect. Account is blocked");
            return;
        } else if (result == 3) {
            puts("Password is incorrect");
        } else {
            return;
        }
    }
}

static void handle_search(Account *head, int sessionActive)
{
    char username[USERNAME_MAX];

    if (!sessionActive) {
        puts("You are not signed in");
        return;
    }

    printf("Username: ");
    if (scanf("%s", username) != 1) {
        return;
    }

    Account *acc = search_account(head, username);
    if (acc == NULL) {
        puts("Cannot find account");
        return;
    }

    if (acc->status == 0) {
        puts("Account is active");
    } else {
        puts("Account is blocked");
    }
}

static void handle_sort(Account *head)
{
    sort_accounts_by_score_desc(head);

    puts("Sắp xếp:");
    for (Account *p = head; p != NULL; p = p->next) {
        printf("%s:%d\n", p->username, p->score);
    }

    puts("\nTìm kiếm:");
    binary_search_above_5(head);
}

int main(void)
{
    const char *dataFile = DEFAULT_DATA_FILE;
    Account *accounts = load_accounts(dataFile);
    int sessionActive = 0;

    if (accounts == NULL) {
        fprintf(stderr, "Lỗi: không thể mở file %s\n", dataFile);
        return EXIT_FAILURE;
    }

    while (1) {
        int choice = 0;

        print_menu();
        if (scanf("%d", &choice) != 1) {
            break;
        }

        switch (choice) {
        case 1:
            handle_register(&accounts, dataFile);
            break;
        case 2:
            handle_sign_in(accounts, dataFile, &sessionActive);
            break;
        case 3:
            handle_search(accounts, sessionActive);
            break;
        case 4:
            handle_sort(accounts);
            break;
        default:
            free_accounts(&accounts);
            return EXIT_SUCCESS;
        }
    }

    free_accounts(&accounts);
    return EXIT_SUCCESS;
}
