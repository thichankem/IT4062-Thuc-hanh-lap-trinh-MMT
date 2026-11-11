CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -pthread
LDFLAGS = -lcrypto -pthread

TARGETS = server client

COMMON_SRCS = crypto.c net.c
COMMON_OBJS = $(COMMON_SRCS:.c=.o)
HEADERS     = common.h

SERVER_SRCS = server.c $(COMMON_SRCS)
SERVER_OBJS = server.o $(COMMON_OBJS)

CLIENT_SRCS = client.c $(COMMON_SRCS)
CLIENT_OBJS = client.o $(COMMON_OBJS)

NAME     = DoPhuHung
MSSV     = 20235738
ZIP_NAME = $(NAME)_$(MSSV)_HW8.zip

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

# Dọn dẹp file đối tượng và file thực thi
clean:
	rm -rf $(TARGETS) *.o *.log account.txt downloads $(ZIP_NAME)

# Đóng gói zip nộp bài
zip: clean
	zip -r $(ZIP_NAME) Makefile common.h crypto.c net.c server.c client.c

# Chấm điểm tự động
test: all
	python3 grade.py --dir .

.PHONY: all clean zip test
