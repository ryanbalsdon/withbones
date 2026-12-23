#ifndef WithBones_JSON_h
#define WithBones_JSON_h

// Include yyjson only through this header so that every file, including the
// one that compiles the library, sees the same options.
#define YYJSON_DISABLE_FILE 1
#define YYJSON_DISABLE_INCR_READER 1
#define YYJSON_DISABLE_NON_STANDARD 1
#define YYJSON_DISABLE_UTILS 1
#include "../../vendor/yyjson/src/yyjson.h"

#include "WithBones_Sprite.h"
#include "WithBones_Sprite_AnimationController.h"

// Writers fill an empty object and return false once the document runs out of
// memory. The document borrows names, so write it out before changing them.
// Readers treat missing numbers as zero and return NULL for invalid data.
bool WithBones_Sprite_Animation_Keyframe_toJSON(const WithBones_Sprite_Animation_Keyframe* self, yyjson_mut_doc* doc, yyjson_mut_val* object);
WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_fromJSON(WithBones_Sprite_Animation_Keyframe* self, yyjson_val* object);

bool WithBones_Sprite_Animation_toJSON(WithBones_Sprite_Animation* self, yyjson_mut_doc* doc, yyjson_mut_val* object);
WithBones_Sprite_Animation* WithBones_Sprite_Animation_fromJSON(WithBones_Sprite_Animation* self, yyjson_val* object);

bool WithBones_Sprite_AnimationController_toJSON(WithBones_Sprite_AnimationController* self, yyjson_mut_doc* doc, yyjson_mut_val* object);
WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_fromJSON(WithBones_Sprite_AnimationController* self, yyjson_val* object);

bool WithBones_Sprite_Layer_toJSON(WithBones_Sprite_Layer* self, yyjson_mut_doc* doc, yyjson_mut_val* object);
WithBones_Sprite_Layer* WithBones_Sprite_Layer_fromJSON(WithBones_Sprite_Layer* self, yyjson_val* object);

// yyjson_get_real returns zero for a number written without a decimal point.
static inline float wb_getFloat(yyjson_val* object, const char* key) {
    return (float)yyjson_get_num(yyjson_obj_get(object, key));
}

static inline int wb_getInt(yyjson_val* object, const char* key) {
    return yyjson_get_int(yyjson_obj_get(object, key));
}

#endif
