WB := ..
ART := assets
EMCC ?= $(or $(wildcard .emsdk/upstream/emscripten/emcc),emcc)
LIBR := $(filter-out $(WB)/libr/src/R_String.c,$(wildcard $(WB)/libr/src/*.c))
SRC := viewer.c $(wildcard $(WB)/Sprite/*.c) $(WB)/Tools/WithBones_2DGL.c $(LIBR) $(WB)/build/libr/src/R_String.c
.PHONY: all serve
all: red-dino.html

red-dino.html: bundle.py dist/engine.js dist/dino.sand dist/dino_red.png dist/index.html dist/view.js
	python3 bundle.py

$(WB)/build/libr/src/R_String.c: $(WB)/libr/src/R_String.c $(WB)/patches/libr-string.patch
	$(MAKE) -C $(WB) build/libr/src/R_String.c

dist/engine.js: Makefile $(SRC) $(wildcard $(WB)/Sprite/*.h $(WB)/include/*.h $(WB)/libr/include/*.h)
	mkdir -p dist
	$(EMCC) -O2 -DWITHBONES_MESH_ONLY -D__linux__ -I$(WB)/include -I$(WB)/libr/include $(SRC) \
	  -sSINGLE_FILE -sMODULARIZE -sEXPORT_NAME=WithBones -sEXPORTED_RUNTIME_METHODS=HEAPF32,ccall -sSTACK_SIZE=262144 -sENVIRONMENT=web \
	  -sEMULATE_FUNCTION_POINTER_CASTS --no-entry -o dist/engine.js

dist/%: $(ART)/%
	mkdir -p dist
	cp "$<" "$@"
dist/%: %
	mkdir -p dist
	cp "$<" "$@"

PORT ?= 8765
serve: all
	python3 -m http.server $(PORT) --bind 127.0.0.1 --directory dist
