#ifndef wb_layer_internal_h
#define wb_layer_internal_h

#include <withbones/layer.h>

void wb_layer_internal_set_time(wb_layer_t* self, float time, wb_matrix_t parent);

// Append a draw pass and find the next occupied order across all roots.
void wb_layer_render_pass(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t parent, int order, int* next);

wb_layer_t* wb_layer_child_at(wb_layer_t* self, int index);

#endif
