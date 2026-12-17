CC      := gcc
CFLAGS  := -std=c11 -Wall -Wextra -Werror -pedantic -g -fsanitize=address,undefined
INC     := -Ifirmware/components/obd_protocol/include
SRC     := firmware/components/obd_protocol/src/obd_protocol.c tests/test_obd_protocol.c
BUILD   := build
TARGET  := $(BUILD)/test_obd_protocol

.PHONY: all test clean

all: test

$(TARGET): $(SRC) firmware/components/obd_protocol/include/obd_protocol.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(SRC) -o $(TARGET)

test: $(TARGET)
	./$(TARGET)

clean:
	rm -rf $(BUILD)