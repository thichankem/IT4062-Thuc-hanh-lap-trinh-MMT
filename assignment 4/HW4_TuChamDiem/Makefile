CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -D_DEFAULT_SOURCE -D_GNU_SOURCE

# Danh sách các chương trình thực thi cần tạo
TARGETS = server client

COMMON_SRCS = protocol.c
COMMON_OBJS = $(COMMON_SRCS:.c=.o)
HEADERS     = protocol.h

SERVER_SRCS = server.c $(COMMON_SRCS)
SERVER_OBJS = server.o $(COMMON_OBJS)

CLIENT_SRCS = client.c $(COMMON_SRCS)
CLIENT_OBJS = client.o $(COMMON_OBJS)

# Cấu hình thông tin sinh viên phục vụ đóng gói bài nộp
NAME     = DoPhuHung
MSSV     = 20235738
ZIP_NAME = $(NAME)_$(MSSV)_HW4.zip

# Mục tiêu mặc định: Biên dịch cả server và client
all: $(TARGETS)

# Biên dịch chương trình server
server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Biên dịch chương trình client
client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Quy tắc biên dịch file nguồn thành file đối tượng .o
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGETS) *.o *.log

zip: clean
	zip -r $(ZIP_NAME) *.c *.h Makefile
test: all
	python3 test_hw4.py
grade: all
	chmod +x grade_hw4.sh
	./grade_hw4.sh

.PHONY: all clean zip test grade
