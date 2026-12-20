TARGET = dotr_title.elf
OBJS = src/main.o src/app_state.o src/opening_player.o src/title_audio.o src/title_sfx.o src/title_video.o

CPPFLAGS += -I$(CURDIR)/include
CFLAGS += -std=gnu11 -Wall -Wextra -Wpedantic -Werror -O2

all: $(TARGET)

include $(KOS_BASE)/Makefile.rules

$(TARGET): $(OBJS)
	kos-cc -o $(TARGET) $(OBJS) -lm

clean:
	-rm -f $(TARGET) $(OBJS)

run: $(TARGET)
	$(KOS_LOADER) $(TARGET)
