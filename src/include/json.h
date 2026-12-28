#ifndef WB_JSON_H
#define WB_JSON_H

// Include yyjson only through this header so that every file, including the
// one that compiles the library, sees the same options.
#define YYJSON_DISABLE_FILE 1
#define YYJSON_DISABLE_INCR_READER 1
#define YYJSON_DISABLE_NON_STANDARD 1
#define YYJSON_DISABLE_UTILS 1
#include "../../vendor/yyjson/src/yyjson.h"

#include <withbones/sprite.h>
#include "layer.h"

// Writers fill an empty object and return false once the document runs out of
// memory. The document borrows names, so write it out before changing them.
// Readers fill a new object, treat missing numbers as zero and return NULL for
// invalid data. sprite.c reads and writes the tree that layers form.
bool wb_animation_to_json(wb_animation_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object);
wb_animation_t* wb_animation_from_json(wb_animation_t* self, yyjson_val* object);

bool wb_animation_controller_to_json(wb_animation_controller_t* self, yyjson_mut_doc* doc,
                                     yyjson_mut_val* object);
wb_animation_controller_t* wb_animation_controller_from_json(wb_animation_controller_t* self,
                                                             yyjson_val* object);

bool wb_layer_to_json(wb_layer_t* self, const wb_layers_t* layers, yyjson_mut_doc* doc,
                      yyjson_mut_val* object);
wb_layer_t* wb_layer_from_json(wb_layer_t* self, yyjson_val* object);
// Files name the layers that corners follow. Reading them is a separate step, for when
// every layer is loaded. Returns false if a name is missing.
bool wb_layer_follows_from_json(wb_layer_t* self, const wb_layers_t* layers, yyjson_val* object);

// yyjson_get_real returns zero for a number written without a decimal point.
static inline float wb_yyjson_get_float(yyjson_val* object, const char* key)
{
  return (float)yyjson_get_num(yyjson_obj_get(object, key));
}

static inline int wb_yyjson_get_int(yyjson_val* object, const char* key)
{
  return yyjson_get_int(yyjson_obj_get(object, key));
}

#endif
