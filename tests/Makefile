CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror -pedantic
CPPFLAGS = -I../firmware/condition-monitor-node/Core/Inc

TARGET = bin/test_condition_monitoring

SOURCES = test_condition_monitoring.c \
          ../firmware/condition-monitor-node/Core/Src/condition_monitoring.c

HEADERS = ../firmware/condition-monitor-node/Core/Inc/condition_monitoring.h

.PHONY: test clean

test: $(TARGET)
	./$(TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	mkdir -p bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) -o $@

clean:
	rm -f $(TARGET)
