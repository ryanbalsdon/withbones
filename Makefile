CC = clang
CPPFLAGS += -Iinclude
CFLAGS ?= -g -O2
ifeq ($(shell uname -s),Darwin)
LDLIBS += -framework OpenGL -framework Foundation -framework CoreFoundation
else
LDLIBS += -lGL -lm
endif

sources := $(wildcard src/*.c src/*/*.c src/texture/soil/*.c)
objects := $(sources:%.c=build/%.o)
shared := $(patsubst %.c,build/%.o,$(wildcard viewer/shared/*.c))
tests := $(patsubst %.c,build/%,$(wildcard src/*/test/*.c viewer/shared/test/*.c))

unity := build/vendor/unity/src/unity.o
selected := $(if $(TEST),$(foreach t,$(tests),$(if $(findstring $(TEST),$(notdir $(t))),$(t))),$(tests))

# Serve the web viewer to the tailnet, or only to this machine without Tailscale.
BIND ?= $(or $(shell tailscale ip -4 2>/dev/null | head -n 1),127.0.0.1)
PORT ?= 8765

.PHONY: all test serve viewer-gl format clean
all: build/libwithbones.a

build/libwithbones.a: $(objects)
	$(AR) rcs $@ $^

build/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

# Only the library and its own tests can see the private headers.
$(objects) $(filter build/src/%,$(tests:%=%.o)): CPPFLAGS += -Isrc/include
$(tests:%=%.o): CPPFLAGS += -Ivendor/unity/src

$(tests): build/%: build/%.o $(unity) build/libwithbones.a
	$(CC) $(LDFLAGS) $(filter %.o,$^) $(filter %.a,$^) $(LDLIBS) -o $@

build/viewer/shared/test/interface_test: $(shared)

test: $(selected)
	@test -n "$(strip $(selected))" || { echo "No matching test suites" >&2; exit 1; }
	@status=0; for t in $^; do ./$$t || status=1; done; exit $$status

serve:
	$(MAKE) -C viewer/web serve BIND=$(BIND) PORT=$(PORT)

viewer-gl: build/viewer/gl/viewer
	./$< viewer/shared/assets

build/viewer/gl/viewer.o: CPPFLAGS += $(shell pkg-config --cflags glfw3)
build/viewer/gl/viewer: build/viewer/gl/viewer.o $(shared) build/libwithbones.a
	$(CC) $(LDFLAGS) $^ $(shell pkg-config --libs glfw3) $(LDLIBS) -o $@

# Other people's code is skipped by .clang-format-ignore.
format:
	git ls-files -co --exclude-standard '*.c' '*.h' | xargs clang-format -i

clean:
	rm -rf build

-include $(unity:.o=.d) $(objects:.o=.d) $(tests:%=%.d) build/viewer/gl/viewer.d $(shared:.o=.d)
