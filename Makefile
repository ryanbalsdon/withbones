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
tests := $(patsubst %.c,build/%,$(wildcard src/*/test/*.c))

unity := build/vendor/unity/src/unity.o
selected := $(if $(TEST),$(foreach t,$(tests),$(if $(findstring $(TEST),$(notdir $(t))),$(t))),$(tests))

# Serve the web page to the tailnet, or only to this machine without Tailscale.
BIND ?= $(or $(shell tailscale ip -4 2>/dev/null | head -n 1),127.0.0.1)
PORT ?= 8765
EMCC ?= $(or $(wildcard viewer/web/.emsdk/upstream/emscripten/emcc),emcc)

.PHONY: all test demo serve format clean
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

test: $(selected)
	@test -n "$(strip $(selected))" || { echo "No matching test suites" >&2; exit 1; }
	@status=0; for t in $^; do ./$$t || status=1; done; exit $$status

# The demo in a window.
demo: build/viewer/demo
	./$<

build/viewer/demo.o: CPPFLAGS += $(shell pkg-config --cflags glfw3)
build/viewer/demo: build/viewer/demo.o build/libwithbones.a
	$(CC) $(LDFLAGS) $^ $(shell pkg-config --libs glfw3) $(LDLIBS) -o $@

# The demo on a web page. It is a single file, so it also opens without a server.
serve: build/web/index.html
	@echo "Demo: http://$(BIND):$(PORT)/ (Ctrl-C to stop)"
	python3 -m http.server $(PORT) --bind $(BIND) --directory build/web

build/web/index.html: viewer/demo.c viewer/web/page.html $(sources) $(wildcard include/withbones/*.h src/include/*.h viewer/assets/*)
	@mkdir -p $(@D)
	$(EMCC) -O2 -Iinclude -Isrc/include viewer/demo.c $(sources) -sUSE_GLFW=3 -sLEGACY_GL_EMULATION \
	  -sALLOW_MEMORY_GROWTH -sSINGLE_FILE --embed-file viewer/assets --shell-file viewer/web/page.html -o $@

# Other people's code is skipped by .clang-format-ignore.
format:
	git ls-files -co --exclude-standard '*.c' '*.h' | xargs clang-format -i

clean:
	rm -rf build

-include $(unity:.o=.d) $(objects:.o=.d) $(tests:%=%.d) build/viewer/demo.d
