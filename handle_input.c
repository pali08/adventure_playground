#include "animation.h"
#include "constants.h"
#include "entities.h"
// #define RAYLIB_VERSION 601
#define RAYLIB_SUPPORT_CUSTOM_CURSORS 1
// Optional: if you want modern behavior
#include "raylib.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void ResetDataOnRoomSwitch(bool *roomSwitchRequested, char *nextRoomName,
                           Room *room, Item *items, Person *persons,
                           Texture2D *background) {
  if (*roomSwitchRequested && nextRoomName[0]) {
    TraceLog(LOG_INFO, "resetting asdf");
    // Reset entities (clear arrays and counts)
    memset(items, 0, sizeof(Item) * MAX_ITEMS);
    memset(persons, 0, sizeof(Person) * MAX_PERSONS);
    // memset(inventoryItems, 0, sizeof(Item) * MAX_INVENTORY_ITEMS);

    room->itemCount = 0;
    room->personCount = 0;
    room->invisibleItemCount = 0;
    room->invisiblePersonCount = 0;

    char roomPath[MAX_PATH_LEN];
    snprintf(roomPath, sizeof(roomPath),
             ASSETS_ROOMS_DIR "/descriptions_%s.json", nextRoomName);

    LoadRoom(roomPath, room, items, room->invisibleItems, MAX_ITEMS, MAX_ITEMS,
             persons, room->invisiblePersons, MAX_PERSONS, MAX_PERSONS);

    // Re-load background
    char bgPath[MAX_PATH_LEN];
    snprintf(bgPath, sizeof(bgPath), "%s/%s", ASSETS_BACKGROUNDS_DIR,
             room->background);
    if (IsTextureValid(*background))
      UnloadTexture(*background);
    *background = LoadTexture(bgPath);

    *roomSwitchRequested = false;
    nextRoomName[0] = '\0';
  }
}

void HandleItemClicks(Item *items, Person *persons, Room *room,
                      Texture2D *background, int *itemCount,
                      Item *inventoryItems, int *inventoryItemCount,
                      Vector2 virtualMouse, bool *roomSwitchRequested,
                      char *nextRoomName, Item *currentItem,
                      Inventory *inventory) {
  if (!IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
    return;

  for (int i = 0; i < *itemCount; i++) {
    const Animation *anim = &items[i].anim;
    if (!anim->active || anim->frames.animFrameCount == 0)
      continue;

    int idx = anim->animIndex;

    Vector2 size = anim->frames.animSizes[idx];
    if (virtualMouse.x >= anim->position.x &&
        virtualMouse.x < anim->position.x + size.x &&
        virtualMouse.y >= anim->position.y &&
        virtualMouse.y < anim->position.y + size.y) {
      int px = (int)(virtualMouse.x - anim->position.x);
      int py = (int)(virtualMouse.y - anim->position.y);
      Image img = anim->frames.animImages[idx];
      if (px >= 0 && px < img.width && py >= 0 && py < img.height) {
        uint8_t *pixels = (uint8_t *)img.data;
        uint8_t alpha = pixels[(py * img.width + px) * 4 + 3];
        if (alpha > 128) {
          if (strncmp(items[i].type, "searchable", 10) == 0) {
            AddItemsFromSearchableItemToInventory(
                items, itemCount, inventoryItems, inventoryItemCount, inventory,
                i);
            continue; // skip further handling (don’t take, don’t combine)
          }
          if (currentItem->name[0] != '\0') {
            ModifyItemFromInventoryByItemInRoom(items, itemCount, room,
                                                currentItem, i, inventoryItems,
                                                inventoryItemCount);
            CombineItemsInRoomAndInventory(items, itemCount, room, currentItem,
                                           i, inventoryItems,
                                           inventoryItemCount);
            continue; // skip further handling for this click
          }
          if (strcmp(items[i].type, "takeable") == 0) {
            Item takenItem = items[i];
            TraceLog(LOG_INFO, "click on item %d: %s", i, takenItem.name);
            RemoveItem(items, itemCount, i);
            AddItem(inventoryItems, inventoryItemCount, MAX_INVENTORY_ITEMS,
                    &takenItem);
            TraceLog(LOG_INFO, "Taken item '%b' → inventory",
                     takenItem.anim.active);
          } else if (strncmp(items[i].type, "door", 4) == 0) {
            char typeCopy[MAX_TYPE_LEN];
            strncpy(typeCopy, items[i].type, MAX_TYPE_LEN - 1);
            typeCopy[MAX_TYPE_LEN - 1] = '\0';

            char *itemTypeSplitted = strtok(typeCopy, " ");
            if (itemTypeSplitted) {
              itemTypeSplitted = strtok(NULL, " ");
            } // skip "door"
            if (itemTypeSplitted) {
              itemTypeSplitted = strtok(NULL, " ");
            } // skip "to"
            if (itemTypeSplitted) {
              strncpy(nextRoomName, itemTypeSplitted, MAX_NAME_LEN - 1);
              nextRoomName[MAX_NAME_LEN - 1] = '\0';
              *roomSwitchRequested = true;
              TraceLog(LOG_INFO, "Room switch requested: %s", nextRoomName);
              ResetDataOnRoomSwitch(roomSwitchRequested, nextRoomName, room,
                                    items, persons, background);
            }
          } else if (strncmp(items[i].type, "switchable", 10) == 0) {
            HandleSwitchable(items, i, itemCount, room);
            TraceLog(LOG_INFO, "This item was modified %s", items[i].type);
            continue;
          } else if (strncmp(items[i].type, "readable", 8) == 0) {
            HandleReadable(items, i, itemCount, room);
            continue;
          }
        }
      }
    }
  }
}

void HandlePersonClicks(const Person *persons, int personCount,
                        Vector2 virtualMouse) {
  if (!IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
    return;

  for (int i = 0; i < personCount; i++) {
    const Animation *anim = &persons[i].anim;
    if (!anim->active || anim->frames.animFrameCount == 0)
      continue;

    int idx = anim->animIndex; // ← use stored index

    Vector2 size = anim->frames.animSizes[idx];
    if (virtualMouse.x >= anim->position.x &&
        virtualMouse.x < anim->position.x + size.x &&
        virtualMouse.y >= anim->position.y &&
        virtualMouse.y < anim->position.y + size.y) {
      int px = (int)(virtualMouse.x - anim->position.x);
      int py = (int)(virtualMouse.y - anim->position.y);
      Image img = anim->frames.animImages[idx];
      if (px >= 0 && px < img.width && py >= 0 && py < img.height) {
        uint8_t *pixels = (uint8_t *)img.data;
        uint8_t alpha = pixels[(py * img.width + px) * 4 + 3];
        if (alpha > 128) {
          TraceLog(LOG_INFO, "click on person %d: %s", i, persons[i].name);
        }
      }
    }
  }
}

void HandleInventoryItemClicks(Item *items, int *itemCount,
                               Inventory *inventory, Vector2 virtualMouse,
                               Item *currentItem) {
  if (!(IsMouseButtonPressed(MOUSE_LEFT_BUTTON) ||
        IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) ||
      !inventory)
    return;

  // Use GAME_WIDTH/GAME_HEIGHT (virtual space), NOT GetScreenWidth()
  int screenHeight = GAME_HEIGHT;
  int screenWidth = GAME_WIDTH;
  int cellSize = screenHeight / 10;
  int gridHeight = inventory->rows * cellSize;
  int inventoryWidth = inventory->columns * cellSize;
  int offsetX = (screenWidth - inventoryWidth) / 2;
  int offsetY = INVENTORY_GRID_TOP_OFFSET;
  const int maxDrawSize =
      cellSize - INVENTORY_GRID_THICKNESS - INVENTORY_GRID_ITEM_PADDING;

  int clickedIndex = -1;

  for (int i = 0; i < *itemCount; i++) {
    const Animation *anim = &items[i].anim;
    if (!anim->active || anim->frames.animFrameCount == 0)
      continue;

    int idx = anim->animIndex;
    if (idx < 0 || idx >= anim->frames.animFrameCount)
      continue;

    // Compute dest rect same as DrawInventoryToRenderTexture()
    Vector2 size = anim->frames.animSizes[idx];
    float w = (float)size.x;
    float h = (float)size.y;
    float scale = 1.0f;
    if (w > maxDrawSize || h > maxDrawSize) {
      float scaleX = (float)maxDrawSize / w;
      float scaleY = (float)maxDrawSize / h;
      scale = fminf(scaleX, scaleY);
    }

    int drawW = (int)(w * scale);
    int drawH = (int)(h * scale);

    int row = i / inventory->columns;
    int col = i % inventory->columns;
    int cellX = offsetX + col * cellSize;
    int cellY = offsetY + row * cellSize;

    // Center item inside cell (matching DrawInventoryToRenderTexture)
    int cellCenterX = cellX + (cellSize - drawW) / 2;
    int cellCenterY = cellY + (cellSize - drawH) / 2;

    if (virtualMouse.x >= cellCenterX && virtualMouse.x < cellCenterX + drawW &&
        virtualMouse.y >= cellCenterY && virtualMouse.y < cellCenterY + drawH) {

      // Hit inside bounding box — now check alpha in texture space
      float dx = virtualMouse.x - cellCenterX;
      float dy = virtualMouse.y - cellCenterY;

      Image img = anim->frames.animImages[idx];
      float srcX = dx * (float)img.width / drawW;
      float srcY = dy * (float)img.height / drawH;

      int px = (int)srcX;
      int py = (int)srcY;

      if (px >= 0 && px < img.width && py >= 0 && py < img.height) {
        uint8_t *pixels = (uint8_t *)img.data;
        uint8_t alpha = pixels[(py * img.width + px) * 4 + 3];
        if (alpha > 128) {
          clickedIndex = i;
          TraceLog(LOG_INFO, "click on invitem");

          // STEP 1: If currentItem is empty, take the item (only this!)
          if (currentItem->name[0] == '\0' &&
              IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            TakeItemFromInventory(items, itemCount, i, currentItem);
            return; // ← use `return` to exit early (not `continue`)
          }

          // STEP 2: Only if currentItem is held, try combine
          if (currentItem->name[0] != '\0') {
            CombineItemsInInventory(items, itemCount, inventory, virtualMouse,
                                    currentItem, i);
          }
        }
      }
    }
  }
}

void HandleOtherClicks(Item *inventoryItems, int *inventoryItemCount,
                       Item *currentItem) {
  if (*currentItem->name != 0 && IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) {
    ReturnItemToInventory(inventoryItems, inventoryItemCount,
                          MAX_INVENTORY_ITEMS, currentItem);
  }
}

void SetCursor(const char *cursorName, Texture2D *cursorTexture,
               bool *useCursor) {
  if (!cursorName || !cursorTexture || !useCursor)
    return;

  // Unload previous cursor if active
  if (cursorTexture->id != 0) {
    UnloadTexture(*cursorTexture);
    *cursorTexture = (Texture2D){0};
  }

  if (cursorName[0] == '\0') {
    *useCursor = false;
    return;
  }

  char path[MAX_PATH_LEN];
  snprintf(path, sizeof(path), "%s/%s", ASSETS_CURSORS_DIR, cursorName);

  Texture2D tex = LoadTexture(path);
  if (tex.id == 0) {
    TraceLog(LOG_WARNING, "Failed to load cursor: %s", path);
    *useCursor = false;
    return;
  }

  *cursorTexture = tex;
  *useCursor = true;
}

// Optional: cleanup helper (can be called in main.c during exit)
void UnloadCursor(Texture2D *cursorTexture, bool *useCursor) {
  if (cursorTexture && cursorTexture->id != 0) {
    UnloadTexture(*cursorTexture);
    *cursorTexture = (Texture2D){0};
  }
  if (useCursor)
    *useCursor = false;
}

// Add helper for hit test
static int GetHoveredItemIndex(Item *items, int itemCount,
                               Vector2 virtualMouse) {
  for (int i = 0; i < itemCount; i++) {
    const Animation *anim = &items[i].anim;
    if (!anim->active || anim->frames.animFrameCount == 0)
      continue;

    int idx = anim->animIndex;
    Vector2 size = anim->frames.animSizes[idx];
    if (virtualMouse.x < anim->position.x ||
        virtualMouse.x >= anim->position.x + size.x ||
        virtualMouse.y < anim->position.y ||
        virtualMouse.y >= anim->position.y + size.y) {
      continue;
    }

    int px = (int)(virtualMouse.x - anim->position.x);
    int py = (int)(virtualMouse.y - anim->position.y);
    Image img = anim->frames.animImages[idx];
    if (px >= 0 && px < img.width && py >= 0 && py < img.height) {
      uint8_t *pixels = (uint8_t *)img.data;
      uint8_t alpha = pixels[(py * img.width + px) * 4 + 3];
      if (alpha > 128)
        return i;
    }
  }
  return -1;
}

// === HOVER cursor handler ===
bool HandleItemHover(Item *items, int itemCount, Vector2 virtualMouse,
                     Texture2D *cursorTexture, bool *useCursor,
                     Item *currentItem, char *descriptionBuffer,
                     int bufferSize) {
  int i = GetHoveredItemIndex(items, itemCount, virtualMouse);
  if (i < 0) {
    // ✅ FIXED: Do NOT clear description buffer on no-hit
    return false;
  }
  const Item *item = &items[i];
  if (descriptionBuffer && bufferSize > 0) {
    strncpy(descriptionBuffer, item->description, bufferSize - 1);
    descriptionBuffer[bufferSize - 1] = '\0';
  }
  // Priority 1: combinable or modifies currentItem?
  if (currentItem->name[0] != '\0') {
    bool A_matches_B = currentItem->combinable_with[0] &&
                       strcmp(currentItem->combinable_with, item->name) == 0;
    bool B_matches_A = item->combinable_with[0] &&
                       strcmp(item->combinable_with, currentItem->name) == 0;
    bool canCombine = A_matches_B || B_matches_A;

    bool modifiesCurrent = item->modifies_item[0] &&
                           strcmp(item->modifies_item, currentItem->name) == 0;

    if (canCombine || modifiesCurrent) {
      SetCursor("combine.png", cursorTexture, useCursor);
      return true;
    }
  }

  // Priority 2: type-based cursors
  if (strncmp(item->type, "watchable", 9) == 0) {
    SetCursor("cursor_eye.png", cursorTexture, useCursor);
  } else if (strncmp(item->type, "searchable", 10) == 0) {
    SetCursor("cursor_search.png", cursorTexture, useCursor);
  } else if (strcmp(item->type, "takeable") == 0) {
    SetCursor("cursor_hand.png", cursorTexture, useCursor);
  } else if (strncmp(item->type, "door", 4) == 0) {
    SetCursor("go.png", cursorTexture, useCursor);
  } else if (strncmp(item->type, "switchable", 10) == 0) {
    SetCursor("switch_cursor.png", cursorTexture, useCursor);
  } else if (strncmp(item->type, "readable", 8) == 0) {
    SetCursor("mag_cglass.png", cursorTexture, useCursor);
  } else {
    SetCursor("cursor_indexfinger.png", cursorTexture, useCursor);
  }

  return true;
}

bool HandlePersonHover(const Person *persons, int personCount,
                       Vector2 virtualMouse, Texture2D *cursorTexture,
                       bool *useCursor, char *descriptionBuffer,
                       int bufferSize) {
  for (int i = 0; i < personCount; i++) {
    const Animation *anim = &persons[i].anim;
    if (!anim->active || anim->frames.animFrameCount == 0)
      continue;

    int idx = anim->animIndex;
    Vector2 size = anim->frames.animSizes[idx];

    if (virtualMouse.x >= anim->position.x &&
        virtualMouse.x < anim->position.x + size.x &&
        virtualMouse.y >= anim->position.y &&
        virtualMouse.y < anim->position.y + size.y) {

      int px = (int)(virtualMouse.x - anim->position.x);
      int py = (int)(virtualMouse.y - anim->position.y);
      Image img = anim->frames.animImages[idx];

      if (px >= 0 && px < img.width && py >= 0 && py < img.height) {
        uint8_t *pixels = (uint8_t *)img.data;
        uint8_t alpha = pixels[(py * img.width + px) * 4 + 3];
        if (alpha > 128) {
          // Person hit! Set description if buffer provided
          if (descriptionBuffer && bufferSize > 0) {
            strncpy(descriptionBuffer, persons[i].description, bufferSize - 1);
            descriptionBuffer[bufferSize - 1] = '\0';
          }

          // Person hit! Now set cursor based on type
          const char *cursorName = "mouth_cursor.png"; // default
          SetCursor(cursorName, cursorTexture, useCursor);
          return true;
        }
      }
    }
  }

  // ⚠️ DO NOT CLEAR BUFFER HERE — leave it alone if no hit!
  return false;
}

// === HOVER cursor handler for inventory items ===
// === HOVER cursor handler for inventory items ===
bool HandleInventoryItemHover(Item *items, int itemCount, Vector2 virtualMouse,
                              Texture2D *cursorTexture, bool *useCursor,
                              Item *currentItem, Inventory *inventory,
                              char *descriptionBuffer, int bufferSize) {
  if (!inventory || !items || itemCount <= 0)
    return false;

  int screenHeight = GAME_HEIGHT;
  int screenWidth = GAME_WIDTH;
  int cellSize = screenHeight / 10;
  int inventoryWidth = inventory->columns * cellSize;
  int offsetX = (screenWidth - inventoryWidth) / 2;
  int offsetY = INVENTORY_GRID_TOP_OFFSET;
  const int maxDrawSize =
      cellSize - INVENTORY_GRID_THICKNESS - INVENTORY_GRID_ITEM_PADDING;

  for (int i = 0; i < itemCount; i++) {
    const Animation *anim = &items[i].anim;
    if (!anim->active || anim->frames.animFrameCount == 0)
      continue;

    int idx = anim->animIndex;
    if (idx < 0 || idx >= anim->frames.animFrameCount)
      continue;

    Vector2 size = anim->frames.animSizes[idx];
    float w = (float)size.x;
    float h = (float)size.y;
    float scale = 1.0f;
    if (w > maxDrawSize || h > maxDrawSize) {
      float scaleX = (float)maxDrawSize / w;
      float scaleY = (float)maxDrawSize / h;
      scale = fminf(scaleX, scaleY);
    }

    int drawW = (int)(w * scale);
    int drawH = (int)(h * scale);

    int row = i / inventory->columns;
    int col = i % inventory->columns;
    int cellX = offsetX + col * cellSize;
    int cellY = offsetY + row * cellSize;

    int cellCenterX = cellX + (cellSize - drawW) / 2;
    int cellCenterY = cellY + (cellSize - drawH) / 2;

    if (virtualMouse.x >= cellCenterX && virtualMouse.x < cellCenterX + drawW &&
        virtualMouse.y >= cellCenterY && virtualMouse.y < cellCenterY + drawH) {

      // ✅ Fill description ONLY ON HIT
      if (descriptionBuffer && bufferSize > 0) {
        strncpy(descriptionBuffer, items[i].description, bufferSize - 1);
        descriptionBuffer[bufferSize - 1] = '\0';
      }

      // Also check combinable cursor (existing logic)
      if (currentItem->name[0] != '\0') {
        const Item *hovered = &items[i];

        bool A_matches_B =
            currentItem->combinable_with[0] &&
            strcmp(currentItem->combinable_with, hovered->name) == 0;
        bool B_matches_A =
            hovered->combinable_with[0] &&
            strcmp(hovered->combinable_with, currentItem->name) == 0;

        if (A_matches_B || B_matches_A) {
          SetCursor("combine.png", cursorTexture, useCursor);
          return true;
        }
      }

      return true; // hit detected
    }
  }

  // ✅ DO NOT clear description buffer here — let the caller (main.c) decide
  return false;
}