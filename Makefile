CC = gcc
CFLAGS = -Wall -g -std=c99
TARGET = schedule
OBJS = schedule.o
TEST_PROGS = two

all: $(TARGET) $(TEST_PROGS)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

schedule.o: schedule.c schedule.h
	$(CC) $(CFLAGS) -c schedule.c

# Build the test program two.c
two: two.c
	$(CC) $(CFLAGS) -o two two.c

clean:
	rm -f $(TARGET) $(OBJS) $(TEST_PROGS)

# Create the tarball for submission
tar: clean
	tar -cf schedule.tar schedule.c schedule.h Makefile README.txt
	gzip schedule.tar

.PHONY: all clean tar