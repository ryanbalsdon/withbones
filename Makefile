CC = clang
CPPFLAGS += -Iinclude
CFLAGS ?= -g -O2
ifeq ($(shell uname -s),Darwin)
# Apple marks all of OpenGL as deprecated.
CPPFLAGS += -DGL_SILENCE_DEPRECATION
opengl := -framework OpenGL
LDLIBS += -framework Foundation -framework CoreFoundation
else
opengl := -lGL
LDLIBS += -lm
endif

sources := $(wildcard src/*.c src/*/*.c)
objects := $(sources:%.c=build/%.o)
tests := $(patsubst %.c,build/%,$(wildcard src/*/test/*.c))

unity := build/vendor/unity/src/unity.o
selected := $(if $(TEST),$(foreach t,$(tests),$(if $(findstring $(TEST),$(notdir $(t))),$(t))),$(tests))

# Serve the web page to the tailnet, or only to this machine without Tailscale.
BIND ?= $(or $(shell tailscale ip -4 2>/dev/null | head -n 1),127.0.0.1)
PORT ?= 8765
EMCC ?= emcc

.PHONY: all test viewer editor serve format clean

# MESH_ONLY=1 builds the library without OpenGL, for programs that draw the triangles themselves. It has a
# folder of its own, so that the two are never mixed.
ifdef MESH_ONLY
all: build/mesh_only/libwithbones.a
else
all: build/libwithbones.a
endif

build/libwithbones.a: $(objects)
	$(AR) rcs $@ $^

build/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

mesh_only_objects := $(sources:%.c=build/mesh_only/%.o)
build/mesh_only/libwithbones.a: $(mesh_only_objects)
	$(AR) rcs $@ $^

build/mesh_only/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(mesh_only_objects): CPPFLAGS += -Isrc/include -DWB_MESH_ONLY

# Only the library and its own tests can see the private headers.
$(objects) $(filter build/src/%,$(tests:%=%.o)): CPPFLAGS += -Isrc/include
$(tests:%=%.o): CPPFLAGS += -Ivendor/unity/src

mesh_only_test := build/src/texture/test/mesh_only_test
$(filter-out $(mesh_only_test),$(tests)): build/%: build/%.o $(unity) build/libwithbones.a
	$(CC) $(LDFLAGS) $(filter %.o,$^) $(filter %.a,$^) $(opengl) $(LDLIBS) -o $@

# This one has no OpenGL to link with.
$(mesh_only_test).o: CPPFLAGS += -DWB_MESH_ONLY
$(mesh_only_test): $(mesh_only_test).o $(unity) build/mesh_only/libwithbones.a
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

test: $(selected)
	@test -n "$(strip $(selected))" || { echo "No matching test suites" >&2; exit 1; }
	@status=0; for t in $^; do ./$$t || status=1; done; exit $$status

# The viewer and the editor have their files built in with #embed, which is new in C23. It needs
# Clang 19 or later. The library does not need it.
embeds := -std=gnu23

# Build the viewer. Run ./build/viewer/withbones --help to see what it can do.
viewer: build/viewer/withbones

viewer_objects := $(patsubst %.c,build/%.o,$(wildcard viewer/*.c))
$(viewer_objects): CPPFLAGS += $(embeds) $(shell pkg-config --cflags glfw3)
build/viewer/withbones: $(viewer_objects) build/libwithbones.a
	$(CC) $(LDFLAGS) $^ $(shell pkg-config --libs glfw3) -lz -pthread $(opengl) $(LDLIBS) -o $@

# Build the editor. Start it with ./build/editor/wbedit, and any files to open.
editor: build/editor/wbedit

editor_objects := $(patsubst %.c,build/%.o,$(wildcard editor/*.c))
$(editor_objects): CPPFLAGS += $(embeds) $(shell pkg-config --cflags glfw3)
build/editor/wbedit: $(editor_objects) build/libwithbones.a
	$(CC) $(LDFLAGS) $^ $(shell pkg-config --libs glfw3) $(opengl) $(LDLIBS) -o $@

# The editor on a web page. It is a single file, so it also opens without a server.
serve: build/web/index.html
	@echo "Editor: http://$(BIND):$(PORT)/ (Ctrl-C to stop)"
	python3 -m http.server $(PORT) --bind $(BIND) --directory build/web

web_link := $(EMCC) -O2 -sUSE_GLFW=3 -sLEGACY_GL_EMULATION -sALLOW_MEMORY_GROWTH -sSINGLE_FILE
web_library := $(sources:%.c=build/wasm/%.o)
web_editor := $(patsubst %.c,build/wasm/%.o,$(wildcard editor/*.c))

build/wasm/%.o: %.c
	@mkdir -p $(@D)
	$(EMCC) $(CPPFLAGS) -O2 -MMD -MP -c $< -o $@

$(web_library): CPPFLAGS += -Isrc/include
$(web_editor): CPPFLAGS += $(embeds)

build/web/index.html: $(web_editor) $(web_library) editor/web/page.html build/web/licenses.txt
	@mkdir -p $(@D)
	$(web_link) $(filter %.o,$^) -sSTACK_SIZE=1MB -sFORCE_FILESYSTEM \
	  -sEXPORTED_RUNTIME_METHODS=ccall,FS,UTF8ToString \
	  --shell-file editor/web/page.html -o $@

# The page embeds both fonts and links musl along with Emscripten's own code.
licenses := LICENSE vendor/yyjson/LICENSE vendor/stb/LICENSE \
            editor/assets/FiraSans-OFL.txt viewer/assets/TitanOne-OFL.txt
build/web/licenses.txt: $(licenses) Makefile
	@mkdir -p $(@D)
	set -e; sdk=$$(em-config EMSCRIPTEN_ROOT); exec > $@.new; \
	for f in $(licenses); do printf '==== %s ====\n\n' "$$f"; cat "$$f"; echo; done; \
	printf '==== Emscripten ====\n\n'; cat "$$sdk/LICENSE"; \
	printf '\n==== musl libc ====\n\n'; cat "$$sdk/system/lib/libc/musl/COPYRIGHT"
	mv $@.new $@

# Other people's code is skipped by .clang-format-ignore.
format:
	git ls-files -co --exclude-standard '*.c' '*.h' | xargs clang-format -i

clean:
	rm -rf build

-include $(unity:.o=.d) $(objects:.o=.d) $(mesh_only_objects:.o=.d) $(tests:%=%.d) $(viewer_objects:.o=.d) $(editor_objects:.o=.d) $(web_library:.o=.d) $(web_editor:.o=.d)
