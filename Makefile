CC = clang
CPPFLAGS += -Iinclude -Ilibr/include
CFLAGS ?= -g
ifeq ($(shell uname -s),Darwin)
LDLIBS += -framework OpenGL -framework Foundation -framework CoreFoundation
else
LDLIBS += -lGL -lm
endif

sources := $(wildcard Sprite/*.c Tools/*.c Texture/*.c Texture/SOIL/*.c libr/src/*.c)
objects := $(sources:%.c=build/%.o)
tests := $(patsubst %.c,build/%,$(wildcard Sprite/test/*.c Tools/test/*.c))

.PHONY: all test clean
all: build/libwithbones.a

build/libwithbones.a: $(objects)
	$(AR) rcs $@ $^

# Build a patched copy so the pinned submodule remains a clean checkout.
build/libr/src/R_String.c: libr/src/R_String.c patches/libr-string.patch
	@mkdir -p $(@D)
	patch -s -o $@ $< < patches/libr-string.patch

build/libr/src/R_String.o: build/libr/src/R_String.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

build/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(tests): build/%: build/%.o build/libwithbones.a
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

test: $(tests)
	@set -e; for t in $(tests); do echo "$$t"; ./$$t; done

clean:
	rm -rf build

-include $(objects:.o=.d) $(tests:%=%.d)
