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
ZIP_NAME = $(NAME)_$(MSSV)_HW12.zip

all: $(TARGETS)

server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGETS) *.o *.log

zip: clean
	zip -r $(ZIP_NAME) *.c *.h Makefile

.PHONY: all clean zip
