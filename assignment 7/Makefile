CC      = gcc
CFLAGS  = -Wall -Wextra -Werror -std=c99 -D_DEFAULT_SOURCE -D_FILE_OFFSET_BITS=64
LDFLAGS = -lcrypto

TARGETS = server client

COMMON_SRCS = net.c util.c
COMMON_OBJS = $(COMMON_SRCS:.c=.o)
HEADERS     = proto.h

SERVER_SRCS = server.c $(COMMON_SRCS)
SERVER_OBJS = server.o $(COMMON_OBJS)

CLIENT_SRCS = client.c $(COMMON_SRCS)
CLIENT_OBJS = client.o $(COMMON_OBJS)

NAME     = DoPhuHung
MSSV     = 20235738
ZIP_NAME = $(NAME)_$(MSSV)_HW7.zip

# Mục tiêu mặc định: Biên dịch server và client
all: $(TARGETS)

# Biên dịch server
server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

# Biên dịch client
client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

# Quy tắc biên dịch file .o
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# Biên dịch kiểm tra lỗi bộ nhớ bằng AddressSanitizer
asan: CFLAGS += -fsanitize=address,undefined -g
asan: LDFLAGS += -fsanitize=address,undefined
asan: clean all

# Dọn dẹp file đối tượng và file thực thi
clean:
	rm -rf $(TARGETS) *.o *.log received_files $(ZIP_NAME)

# Đóng gói zip nộp bài
zip: clean
	zip -r $(ZIP_NAME) Makefile proto.h util.c net.c server.c client.c gen_files.sh

# Chạy kiểm thử tự động toàn bộ test cases
test: all
	chmod +x run_all_pdf_tests.sh
	./run_all_pdf_tests.sh

.PHONY: all clean zip asan test
