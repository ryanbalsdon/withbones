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

unity := build/vendor/unity/src/unity.o
selected := $(if $(TEST),$(foreach t,$(tests),$(if $(findstring $(TEST),$(notdir $(t))),$(t))),$(tests))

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

$(tests:%=%.o): CPPFLAGS += -Ivendor/unity/src -Ivendor/fff

# Fake dictionary symbols live only in the FFF test executable. The archive
# supplies the real dictionary for the other suites.
$(tests): build/%: build/%.o $(unity) build/libwithbones.a
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

test: $(selected)
	@test -n "$(strip $(selected))" || { echo "No matching test suites" >&2; exit 1; }
	@status=0; for t in $^; do ./$$t || status=1; done; exit $$status

clean:
	rm -rf build

-include $(unity:.o=.d) $(objects:.o=.d) $(tests:%=%.d)
