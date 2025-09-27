STUDENT_ID=150210711
TARGET=150210711_market_sim

CC=gcc
CFLAGS=-Wall -Wextra -pthread -O2

all: $(TARGET)

$(TARGET): $(TARGET).c
	$(CC) $(CFLAGS) -o $(TARGET) $(TARGET).c

clean:
	rm -f $(TARGET) *.o log.txt

re: clean all
