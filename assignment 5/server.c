/**
 * @file server.c
 * @brief Chương trình UDP Server xác thực người dùng và mã hóa mật khẩu SHA-256.
 */

#include "protocol.h"
#include "account.h"

#define MAX_SESSIONS 64

// Quản lý phiên làm việc của từng Client theo (IP, Port)
typedef struct {
    struct sockaddr_in addr;
    int state;               // 0: chờ user, 1: chờ pass, 2: đã đăng nhập
    char username[64];
} Session;

static Session sessions[MAX_SESSIONS];
static int session_count = 0;

static Session *get_session(const struct sockaddr_in *cli) {
    for (int i = 0; i < session_count; i++) {
        if (sessions[i].addr.sin_addr.s_addr == cli->sin_addr.s_addr &&
            sessions[i].addr.sin_port == cli->sin_port) {
            return &sessions[i];
        }
    }
    if (session_count < MAX_SESSIONS) {
        sessions[session_count].addr = *cli;
        sessions[session_count].state = 0;
        sessions[session_count].username[0] = '\0';
        return &sessions[session_count++];
    }
    return NULL;
}

// Băm SHA-256 trực tiếp bằng lệnh sha256sum của Linux
static void compute_sha256(const char *input, char output[65]) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "printf '%%s' '%s' | sha256sum", input);
    FILE *fp = popen(cmd, "r");
    if (fp) {
        if (fscanf(fp, "%64s", output) != 1) output[0] = '\0';
        pclose(fp);
    } else {
        output[0] = '\0';
    }
}

int main(int argc, char *argv[]) {
    int port;
    if (argc != 2 || !validate_port(argv[1], &port)) {
        fprintf(stderr, "Usage: %s <PortNumber>\n", argv[0]);
        return 1;
    }

    int server_sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_sock < 0) {
        perror("socket error");
        return 1;
    }

    struct sockaddr_in srv_addr = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_port = htons((uint16_t)port)
    };

    if (bind(server_sock, (struct sockaddr *)&srv_addr, sizeof(srv_addr)) < 0) {
        perror("bind error");
        close(server_sock);
        return 1;
    }

    load_accounts(ACCOUNT_FILE);
    printf("[Server] Dang lang nghe UDP tai cong %d...\n", port);

    char buff[BUFFER_SIZE], res[BUFFER_SIZE];
    struct sockaddr_in cli_addr;
    socklen_t cli_len = sizeof(cli_addr);

    while (1) {
        ssize_t n = recvfrom(server_sock, buff, BUFFER_SIZE - 1, 0,
                             (struct sockaddr *)&cli_addr, &cli_len);
        if (n < 0) continue;
        buff[n] = '\0';
        trim_newline(buff);

        Session *s = get_session(&cli_addr);
        if (!s) continue;
        res[0] = '\0';

        // 1. Trạng thái đã đăng nhập (state = 2): Băm xâu hoặc Thoát
        if (s->state == 2) {
            if (buff[0] == '\0' || strcasecmp(buff, "bye") == 0) {
                snprintf(res, sizeof(res), "Goodbye %s", s->username);
                s->state = 0;
            } else if (is_alphanumeric(buff)) {
                compute_sha256(buff, res);
            } else {
                strcpy(res, "Error");
            }
        }
        // 2. Trạng thái chờ username (state = 0)
        else if (s->state == 0) {
            if (strcasecmp(buff, "bye") == 0) {
                strcpy(res, "Goodbye");
            } else {
                strncpy(s->username, buff, sizeof(s->username) - 1);
                s->state = 1;
                strcpy(res, "Insert password");
            }
        }
        // 3. Trạng thái chờ password (state = 1)
        else if (s->state == 1) {
            int idx = find_account(s->username);
            if (idx >= 0 && strcasecmp(accounts[idx].password, buff) == 0) {
                if (accounts[idx].status == 1) {
                    accounts[idx].failed_attempts = 0;
                    s->state = 2;
                    strcpy(res, "OK");
                } else {
                    strcpy(res, "Account not ready");
                    s->state = 0;
                }
            } else {
                strcpy(res, "Not OK");
                if (idx >= 0 && ++accounts[idx].failed_attempts >= 3) {
                    block_account(accounts[idx].username, ACCOUNT_FILE);
                    strcpy(res, "Account is blocked");
                }
                s->state = 0;
            }
        }

        sendto(server_sock, res, strlen(res), 0, (struct sockaddr *)&cli_addr, cli_len);
    }

    close(server_sock);
    return 0;
}
