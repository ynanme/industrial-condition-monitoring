CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror -pedantic

NODE = ../firmware/condition-monitor-node
DSP = $(NODE)/Drivers/CMSIS_DSP

CPPFLAGS = -I$(NODE)/Core/Inc

CONDITION_TARGET = bin/test_condition_monitoring
SIGNAL_TARGET = bin/test_signal_processing

CONDITION_SOURCES = test_condition_monitoring.c \
                    $(NODE)/Core/Src/condition_monitoring.c

CONDITION_HEADERS = $(NODE)/Core/Inc/condition_monitoring.h

SIGNAL_SOURCES = test_signal_processing.c \
                 $(NODE)/Core/Src/signal_processing.c

SIGNAL_HEADERS = $(NODE)/Core/Inc/signal_processing.h \
                 $(NODE)/Core/Inc/sample_buffer.h

DSP_CPPFLAGS = -D__GNUC_PYTHON__ \
               -I$(DSP)/Include \
               -I$(DSP)/PrivateInclude

DSP_SOURCES = $(DSP)/Source/TransformFunctions/arm_rfft_fast_f32.c \
              $(DSP)/Source/TransformFunctions/arm_rfft_fast_init_f32.c \
              $(DSP)/Source/TransformFunctions/arm_cfft_f32.c \
              $(DSP)/Source/TransformFunctions/arm_cfft_init_f32.c \
              $(DSP)/Source/TransformFunctions/arm_cfft_radix8_f32.c \
              $(DSP)/Source/TransformFunctions/arm_bitreversal2.c \
              $(DSP)/Source/CommonTables/arm_common_tables.c \
              $(DSP)/Source/CommonTables/arm_const_structs.c

.PHONY: test test-condition test-signal clean

test: test-condition test-signal

test-condition: $(CONDITION_TARGET)
	./$(CONDITION_TARGET)

test-signal: $(SIGNAL_TARGET)
	./$(SIGNAL_TARGET)

$(CONDITION_TARGET): $(CONDITION_SOURCES) $(CONDITION_HEADERS)
	mkdir -p bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CONDITION_SOURCES) -o $@

$(SIGNAL_TARGET): $(SIGNAL_SOURCES) $(SIGNAL_HEADERS) $(DSP_SOURCES)
	mkdir -p bin
	$(CC) $(CPPFLAGS) $(DSP_CPPFLAGS) -std=c11 -O2 \
	    $(SIGNAL_SOURCES) $(DSP_SOURCES) -lm -o $@

clean:
	rm -f $(CONDITION_TARGET) $(SIGNAL_TARGET)
