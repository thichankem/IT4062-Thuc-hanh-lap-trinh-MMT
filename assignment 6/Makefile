CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -D_DEFAULT_SOURCE -D_GNU_SOURCE

TARGETS = server client

COMMON_SRCS = protocol.c
COMMON_OBJS = $(COMMON_SRCS:.c=.o)
HEADERS     = protocol.h

SERVER_SRCS = server.c $(COMMON_SRCS)
SERVER_OBJS = server.o $(COMMON_OBJS)

CLIENT_SRCS = client.c $(COMMON_SRCS)
CLIENT_OBJS = client.o $(COMMON_OBJS)

NAME     = DoPhuHung
MSSV     = 20235738
ZIP_NAME = $(NAME)_$(MSSV)_HW6.zip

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
	rm -rf $(TARGETS) *.o *.log received_files $(ZIP_NAME)

# Đóng gói zip nộp bài
zip: clean
	zip -r $(ZIP_NAME) Makefile *.c *.h

# Chấm điểm tự động
grade: all
	chmod +x "HW6_TuChamDiem/grade_hw6"
	"./HW6_TuChamDiem/grade_hw6" ./server ./client

.PHONY: all clean zip grade
