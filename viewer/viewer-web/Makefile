WB := ../..
LIB := $(WB)/src
SHARED := ../viewer-shared
ART := $(SHARED)/assets
EMCC ?= $(or $(wildcard .emsdk/upstream/emscripten/emcc),emcc)
SRC := viewer.c $(wildcard $(SHARED)/*.c) $(wildcard $(LIB)/sprite/*.c $(LIB)/font/*.c $(LIB)/particles/*.c $(LIB)/collision/*.c) $(LIB)/tools/WithBones_2DGL.c
.PHONY: all serve
all: red-dino.html

red-dino.html: bundle.py dist/engine.js dist/dino.json dist/dino_red.png dist/particle.png dist/TitanOne-Regular.ttf dist/index.html dist/view.js
	python3 bundle.py

dist/engine.js: Makefile $(SRC) $(wildcard $(WB)/include/*.h $(LIB)/include/*.h $(SHARED)/*.h $(WB)/vendor/yyjson/src/* $(WB)/vendor/stb/stb_truetype.h)
	mkdir -p dist
	$(EMCC) -O2 -DWITHBONES_MESH_ONLY -D__linux__ -I$(WB)/include -I$(LIB)/include $(SRC) \
	  -sSINGLE_FILE -sMODULARIZE -sEXPORT_NAME=WithBones -sEXPORTED_RUNTIME_METHODS=HEAPF32,HEAPU8,ccall -sSTACK_SIZE=262144 -sINITIAL_MEMORY=33554432 -sENVIRONMENT=web \
	  --no-entry -o dist/engine.js

dist/%: $(ART)/%
	mkdir -p dist
	cp "$<" "$@"
dist/%: %
	mkdir -p dist
	cp "$<" "$@"

BIND ?= 127.0.0.1
PORT ?= 8765
serve: all
	@echo "Viewer: http://$(BIND):$(PORT)/ (Ctrl-C to stop)"
	python3 -m http.server $(PORT) --bind $(BIND) --directory dist
