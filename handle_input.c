#include "animation.h"
#include "constants.h"
#include "entities.h"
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
                      char *nextRoomName) {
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

  // ... [same grid setup code] ...
  int screenHeight = GetScreenHeight();
  int cellSize = screenHeight / 10;
  int inventoryWidth = inventory->columns * cellSize;
  int offsetX = (GetScreenWidth() - inventoryWidth) / 2;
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

          // STEP 1: If currentItem is empty, take the item (only this!)
          if (currentItem->name[0] == '\0' &&
              IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            TakeItemFromInventory(items, itemCount, i, currentItem);
            continue; // ← skip all combination logic for this click
          }

          // STEP 2: Only if currentItem is held, try combine
          if (currentItem->name[0] != '\0') {
            Item tempA = *currentItem; // safe copy
            Item tempB = items[i];     // safe copy
            bool A_matches_B = tempA.combinable_with[0] &&
                               strcmp(tempA.combinable_with, tempB.name) == 0;
            bool B_matches_A = tempB.combinable_with[0] &&
                               strcmp(tempB.combinable_with, tempA.name) == 0;
            if (A_matches_B || B_matches_A) {
              char resultingName[MAX_NAME_LEN] = {0};
              char *resultA = tempA.resulting_item_name;
              char *resultB = tempB.resulting_item_name;
              // Only one should define, or both same
              if (resultA[0] && resultB[0] && strcmp(resultA, resultB) != 0) {
                TraceLog(
                    LOG_WARNING,
                    "Inconsistent resulting_item_name between '%s' and '%s'",
                    tempA.name, tempB.name);
                continue;
              } else if (resultA[0]) {
                strncpy(resultingName, resultA, MAX_NAME_LEN - 1);
                resultingName[MAX_NAME_LEN - 1] = '\0';
              } else if (resultB[0]) {
                strncpy(resultingName, resultB, MAX_NAME_LEN - 1);
                resultingName[MAX_NAME_LEN - 1] = '\0';
              } else {
                TraceLog(LOG_WARNING, "No resulting_item_name for '%s' + '%s'",
                         tempA.name, tempB.name);
                continue;
              }

              // Look for resulting item in invisibleItems
              Item *resultingItem = NULL;
              for (int k = 0; k < inventory->invisibleItemCount; k++) {
                if (strcmp(inventory->invisibleItems[k].name, resultingName) ==
                    0) {
                  resultingItem = &inventory->invisibleItems[k];
                  break;
                }
              }
              if (!resultingItem) {
                TraceLog(LOG_WARNING,
                         "Resulting item '%s' not in invisibleItems",
                         resultingName);
                continue;
              }
              RemoveItem(items, itemCount, i);
              *currentItem = (Item){0};
              // 3. Add result to items[]
              AddItem(items, itemCount, MAX_INVENTORY_ITEMS, resultingItem);
              // 4. Remove both input items from invisibleItems (if present)
              for (int k = 0; k < inventory->invisibleItemCount; k++) {
                bool matchesA =
                    tempA.name[0] &&
                    strcmp(tempA.name, inventory->invisibleItems[k].name) == 0;
                bool matchesB =
                    tempB.name[0] &&
                    strcmp(tempB.name, inventory->invisibleItems[k].name) == 0;
                if (matchesA || matchesB) {
                  RemoveItem(inventory->invisibleItems,
                             &inventory->invisibleItemCount, k);
                  k--;
                }
              }
            }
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
