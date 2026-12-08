CC = arm-linux-gnueabihf-gcc
SDL2_CONFIG ?= sdl2-config
TARGET ?= nextos-titan-loader
CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Werror $(shell $(SDL2_CONFIG) --cflags)
LDLIBS += $(shell $(SDL2_CONFIG) --libs) -Wl,-Bstatic -lz -Wl,-Bdynamic
.PHONY: all clean
all: $(TARGET)
$(TARGET): main.c apk_metadata.c apk_metadata.h runtime_adapter.c runtime_adapter.h
	$(CC) $(CFLAGS) main.c apk_metadata.c runtime_adapter.c -o $@ $(LDFLAGS) $(LDLIBS)
clean:
	rm -f $(TARGET)
