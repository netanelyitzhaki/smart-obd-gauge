CC            := gcc
CFLAGS        := -std=c11 -Wall -Wextra -Werror -pedantic -g -fsanitize=address,undefined
INC           := -Ifirmware/components/obd_protocol/include -Ifirmware/components/obd_transport/include
PROTO_SRC     := firmware/components/obd_protocol/src/obd_protocol.c
TRANSPORT_SRC := firmware/components/obd_transport/src/obd_transport.c firmware/components/obd_transport/src/obd_transport_mock.c
BUILD         := build
T_PROTO       := $(BUILD)/test_obd_protocol
T_TRANS       := $(BUILD)/test_obd_transport

.PHONY: all test clean

all: test

$(T_PROTO): $(PROTO_SRC) tests/test_obd_protocol.c firmware/components/obd_protocol/include/obd_protocol.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(PROTO_SRC) tests/test_obd_protocol.c -o $(T_PROTO)

$(T_TRANS): $(PROTO_SRC) $(TRANSPORT_SRC) tests/test_obd_transport.c firmware/components/obd_protocol/include/obd_protocol.h firmware/components/obd_transport/include/obd_transport.h firmware/components/obd_transport/include/obd_transport_mock.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(PROTO_SRC) $(TRANSPORT_SRC) tests/test_obd_transport.c -o $(T_TRANS)

test: $(T_PROTO) $(T_TRANS)
	./$(T_PROTO)
	./$(T_TRANS)

clean:
	rm -rf $(BUILD)