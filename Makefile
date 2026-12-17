CC            := gcc
CFLAGS        := -std=c11 -Wall -Wextra -Werror -pedantic -g -fsanitize=address,undefined
INC           := -Ifirmware/components/obd_protocol/include \
                 -Ifirmware/components/obd_transport/include \
                 -Ifirmware/components/obd_telemetry/include
PROTO_SRC     := firmware/components/obd_protocol/src/obd_protocol.c
TRANSPORT_SRC := firmware/components/obd_transport/src/obd_transport.c firmware/components/obd_transport/src/obd_transport_mock.c
TELEM_SRC     := firmware/components/obd_telemetry/src/obd_telemetry.c
BUILD         := build
T_PROTO       := $(BUILD)/test_obd_protocol
T_TRANS       := $(BUILD)/test_obd_transport
T_TELEM       := $(BUILD)/test_obd_telemetry

.PHONY: all test clean

all: test

$(T_PROTO): $(PROTO_SRC) tests/test_obd_protocol.c firmware/components/obd_protocol/include/obd_protocol.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(PROTO_SRC) tests/test_obd_protocol.c -o $(T_PROTO)

$(T_TRANS): $(PROTO_SRC) $(TRANSPORT_SRC) tests/test_obd_transport.c firmware/components/obd_protocol/include/obd_protocol.h firmware/components/obd_transport/include/obd_transport.h firmware/components/obd_transport/include/obd_transport_mock.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(PROTO_SRC) $(TRANSPORT_SRC) tests/test_obd_transport.c -o $(T_TRANS)

$(T_TELEM): $(PROTO_SRC) $(TRANSPORT_SRC) $(TELEM_SRC) tests/test_obd_telemetry.c firmware/components/obd_protocol/include/obd_protocol.h firmware/components/obd_transport/include/obd_transport.h firmware/components/obd_transport/include/obd_transport_mock.h firmware/components/obd_telemetry/include/obd_telemetry.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(PROTO_SRC) $(TRANSPORT_SRC) $(TELEM_SRC) tests/test_obd_telemetry.c -o $(T_TELEM)

test: $(T_PROTO) $(T_TRANS) $(T_TELEM)
	./$(T_PROTO)
	./$(T_TRANS)
	./$(T_TELEM)

clean:
	rm -rf $(BUILD)