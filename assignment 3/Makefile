CC     = gcc
CFLAGS = -Wall -Wextra -std=c99 -D_DEFAULT_SOURCE -D_GNU_SOURCE
LIBS   = -lcurl
TARGET = resolver

# Danh sách file nguồn (thêm crawler.c so với HW2)
SRCS = main.c network_utils.c resolver.c cloudflare_filter.c crawler.c
OBJS = $(SRCS:.c=.o)
HEADERS = network_utils.h resolver.h cloudflare_filter.h crawler.h

# Thông tin sinh viên (dùng cho lệnh make zip)
NAME = DoPhuHung
MSSV = 20235738
ZIP_NAME = $(NAME)_$(MSSV)_HW3.zip

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET) youtube.com

docs:
	doxygen Doxyfile

clean:
	rm -f $(OBJS) $(TARGET)

zip: clean
	zip -r $(ZIP_NAME) *.c *.h Makefile

.PHONY: all run clean zip docs
