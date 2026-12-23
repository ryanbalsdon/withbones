CC = clang
CPPFLAGS += -Iinclude
CFLAGS ?= -g
ifeq ($(shell uname -s),Darwin)
LDLIBS += -framework OpenGL -framework Foundation -framework CoreFoundation
else
LDLIBS += -lGL -lm
endif

sources := $(wildcard Sprite/*.c Tools/*.c Texture/*.c Texture/SOIL/*.c)
objects := $(sources:%.c=build/%.o)
tests := $(patsubst %.c,build/%,$(wildcard Sprite/test/*.c Tools/test/*.c))

unity := build/vendor/unity/src/unity.o
selected := $(if $(TEST),$(foreach t,$(tests),$(if $(findstring $(TEST),$(notdir $(t))),$(t))),$(tests))

# Serve the web viewer to the tailnet, or only to this machine without Tailscale.
BIND ?= $(or $(shell tailscale ip -4 2>/dev/null | head -n 1),127.0.0.1)
PORT ?= 8765

.PHONY: all test serve gl-viewer clean
all: build/libwithbones.a

build/libwithbones.a: $(objects)
	$(AR) rcs $@ $^

build/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(tests:%=%.o): CPPFLAGS += -Ivendor/unity/src -Ivendor/fff

$(tests): build/%: build/%.o $(unity) build/libwithbones.a
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

test: $(selected)
	@test -n "$(strip $(selected))" || { echo "No matching test suites" >&2; exit 1; }
	@status=0; for t in $^; do ./$$t || status=1; done; exit $$status

serve:
	$(MAKE) -C web-viewer serve BIND=$(BIND) PORT=$(PORT)

gl-viewer: build/gl-viewer/viewer
	./$< web-viewer/assets

build/gl-viewer/viewer.o: CPPFLAGS += $(shell pkg-config --cflags glfw3)
build/gl-viewer/viewer: build/gl-viewer/viewer.o build/libwithbones.a
	$(CC) $(LDFLAGS) $^ $(shell pkg-config --libs glfw3) $(LDLIBS) -o $@

clean:
	rm -rf build

-include $(unity:.o=.d) $(objects:.o=.d) $(tests:%=%.d) build/gl-viewer/viewer.d
