#ifndef JSON_MODIFIER_H
#define JSON_MODIFIER_H

#include "constants.h"

// Forward declare Vector2 — assuming you have it in raylib.h or similar
#ifndef VECTOR2_H  // standard guard in Raylib
typedef struct {
    float x, y;
} Vector2;
#endif

// Modifies a specific parameter of an item in a room's JSON description file.
// If value == NULL, the parameter is removed from the item.
// For "coords", pass a Vector2 pointer.
// Returns: 0 on success, -1 on error
int ModifyItemInJson(const char *room_name, const char *item_name,
                     const char *paramToChange, const void *value);

#endif