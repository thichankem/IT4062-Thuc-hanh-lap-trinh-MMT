CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -D_DEFAULT_SOURCE -D_GNU_SOURCE

TARGETS = server client

COMMON_SRCS = protocol.c
COMMON_OBJS = $(COMMON_SRCS:.c=.o)
HEADERS     = protocol.h account.h

SERVER_SRCS = server.c account.c $(COMMON_SRCS)
SERVER_OBJS = server.o account.o $(COMMON_OBJS)

CLIENT_SRCS = client.c $(COMMON_SRCS)
CLIENT_OBJS = client.o $(COMMON_OBJS)

NAME     = DoPhuHung
MSSV     = 20235738
ZIP_NAME = $(NAME)_$(MSSV)_HW5.zip

# Mục tiêu mặc định: Biên dịch server và client
all: $(TARGETS)

# Biên dịch server
server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Biên dịch client
client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Quy tắc biên dịch file .o
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# Dọn dẹp file đối tượng và file thực thi
clean:
	rm -f $(TARGETS) *.o *.log

# Đóng gói zip nộp bài
zip: clean
	zip -r $(ZIP_NAME) Makefile *.c *.h account.txt

# Kiểm thử với bộ test trong HW5_TuChamDiem 1
test: all
	python3 "HW5_TuChamDiem 1/test_hw5.py"

# Chấm điểm tự động
grade: all
	chmod +x "HW5_TuChamDiem 1/grade_hw5.sh"
	"./HW5_TuChamDiem 1/grade_hw5.sh" ./server ./client

.PHONY: all clean zip test grade
