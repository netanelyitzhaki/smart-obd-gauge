CC             := gcc
CFLAGS         := -std=c11 -Wall -Wextra -Werror -pedantic -g -fsanitize=address,undefined
LDFLAGS        := -lm
INC            := -Ifirmware/components/obd_protocol/include \
                  -Ifirmware/components/obd_transport/include \
                  -Ifirmware/components/obd_telemetry/include \
                  -Ifirmware/components/ui_lvgl/include \
                  -Ifirmware/components/board_drivers/include
PROTO_SRC      := firmware/components/obd_protocol/src/obd_protocol.c
TRANSPORT_SRC  := firmware/components/obd_transport/src/obd_transport.c firmware/components/obd_transport/src/obd_transport_mock.c
TELEM_SRC      := firmware/components/obd_telemetry/src/obd_telemetry.c
UI_STATE_SRC   := firmware/components/ui_lvgl/src/ui_state.c
UI_WIZARD_SRC  := firmware/components/ui_lvgl/src/ui_misfire_wizard.c
BOARD_MATH_SRC := firmware/components/board_drivers/src/board_math.c
BUILD          := build
T_PROTO        := $(BUILD)/test_obd_protocol
T_TRANS        := $(BUILD)/test_obd_transport
T_TELEM        := $(BUILD)/test_obd_telemetry
T_UI           := $(BUILD)/test_ui_state
T_WIZARD       := $(BUILD)/test_misfire_wizard
T_BOARD        := $(BUILD)/test_board_math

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

$(T_UI): $(UI_STATE_SRC) $(UI_WIZARD_SRC) tests/test_ui_state.c firmware/components/ui_lvgl/include/ui_state.h firmware/components/ui_lvgl/include/ui_misfire_wizard.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(UI_STATE_SRC) $(UI_WIZARD_SRC) tests/test_ui_state.c -o $(T_UI)

$(T_WIZARD): $(UI_WIZARD_SRC) tests/test_misfire_wizard.c firmware/components/ui_lvgl/include/ui_misfire_wizard.h firmware/components/obd_telemetry/include/obd_telemetry.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(UI_WIZARD_SRC) tests/test_misfire_wizard.c -o $(T_WIZARD)

$(T_BOARD): $(BOARD_MATH_SRC) tests/test_board_math.c firmware/components/board_drivers/include/board_math.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(BOARD_MATH_SRC) tests/test_board_math.c -o $(T_BOARD) $(LDFLAGS)

test: $(T_PROTO) $(T_TRANS) $(T_TELEM) $(T_UI) $(T_WIZARD) $(T_BOARD)
	./$(T_PROTO)
	./$(T_TRANS)
	./$(T_TELEM)
	./$(T_UI)
	./$(T_WIZARD)
	./$(T_BOARD)

clean:
	rm -rf $(BUILD)
