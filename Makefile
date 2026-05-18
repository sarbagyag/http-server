CC = clang
CFLAGS = -Wall -Wextra -pedantic -g -fsanitize=address

TARGET = httpserver
SRCS = main.c server.c handler.c mime.c 
OBJS = $(SRCS:.c=.o)

.PHONY: clean

$(TARGET) : $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(TARGET)

%.o:%.c server.h 
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJS) $(TARGET)

