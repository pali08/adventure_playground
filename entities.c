#include "entities.h"
#include "cJSON.h"
#include "constants.h"
#include "json_loader.h"
#include "json_modifier.h"
#include "raylib.h"
#include <stdbool.h>
#include <stdlib.h>

typedef struct {
  char **tokens;
  int count;
} TokenList;

static void TokenizeType(const char *type, const char *delim, TokenList *out) {
  char *copy = strdup(type);
  out->tokens = NULL;
  out->count = 0;

  char *saveptr = NULL;
  char *token = strtok_r(copy, delim, &saveptr);

  // Estimate max tokens (you can adjust)
  out->tokens = malloc(MAX_TYPE_TOKENS * sizeof(char *));
  if (!out->tokens) {
    TraceLog(LOG_ERROR, "Failed to allocate token list");
    free(copy);
    return;
  }

  while (token && out->count < MAX_TYPE_TOKENS) {
    out->tokens[out->count++] = token;
    token = strtok_r(NULL, delim, &saveptr);
  }

  free(copy);
}

static void FreeTokenList(TokenList *list) {
  if (list->tokens)
    free(list->tokens);
  list->tokens = NULL;
  list->count = 0;
}

static int FindItemIndexByName(Item *items, int itemCount, const char *name) {
  for (int i = 0; i < itemCount; i++) {
    if (items[i].name[0] && strcmp(items[i].name, name) == 0)
      return i;
  }
  return -1;
}

static bool TryCombineItems(Item *itemA, Item *itemB, Item *resultingItemOut,
                            char *resultingNameOut, int resultingNameSize) {
  bool A_matches_B = itemA->combinable_with[0] &&
                     strcmp(itemA->combinable_with, itemB->name) == 0;
  bool B_matches_A = itemB->combinable_with[0] &&
                     strcmp(itemB->combinable_with, itemA->name) == 0;

  if (!A_matches_B && !B_matches_A)
    return false;

  char *resultA = itemA->resulting_item_name;
  char *resultB = itemB->resulting_item_name;

  if ((resultA[0] && resultB[0]) && strcmp(resultA, resultB) != 0) {
    TraceLog(LOG_WARNING,
             "Inconsistent resulting_item_name between '%s' and '%s'",
             itemA->name, itemB->name);
    return false;
  } else if (resultA[0]) {
    strncpy(resultingNameOut, resultA, resultingNameSize - 1);
  } else if (resultB[0]) {
    strncpy(resultingNameOut, resultB, resultingNameSize - 1);
  } else {
    TraceLog(LOG_WARNING, "No resulting_item_name for '%s' + '%s'", itemA->name,
             itemB->name);
    return false;
  }

  resultingNameOut[resultingNameSize - 1] = '\0';
  return true;
}

static void ReloadItemAnimation(Item *item, const char *newName) {
  UnloadAnimation(&item->anim);

  char animPath[MAX_PATH_LEN];
  snprintf(animPath, sizeof(animPath), "%s/%s", ASSETS_ANIMATIONS_DIR, newName);
  item->anim = LoadAnimation(animPath, 3.0f, item->anim.position);
  item->anim.active = true;
}

static void ReplaceItemWithNew(Item *targetItem, Item *newItem, Room *room,
                               const char *targetRoomName) {
  // For in-room item (non-invisible → visible, or vice versa)
  UnloadAnimation(&targetItem->anim);
  *targetItem = *newItem;
  targetItem->anim.active = true;
  char animPath[MAX_PATH_LEN];
  snprintf(animPath, sizeof(animPath), "%s/%s", ASSETS_ANIMATIONS_DIR,
           newItem->name);
  targetItem->anim = LoadAnimation(animPath, 3.0f, targetItem->anim.position);
}

// Replace SetFrame() with:
static void UpdateAnimation(Animation *anim) {
  if (!anim->active || anim->frames.animFrameCount <= 1 || anim->fps <= 0.0f)
    return;

  anim->animTimer += GetFrameTime();
  if (anim->animTimer >= 1.0f / anim->fps) {
    anim->animTimer -= 1.0f / anim->fps;
    anim->animIndex = (anim->animIndex + 1) % anim->frames.animFrameCount;
  }
}

void UpdateItems(int itemCount, Item *items) {
  for (int i = 0; i < itemCount; i++) {
    UpdateAnimation(&items[i].anim);
  }
}

void UpdatePersons(int personCount, Person *persons) {
  for (int i = 0; i < personCount; i++) {
    UpdateAnimation(&persons[i].anim);
  }
}

// --- Top-level room loader (refactored) ---
void LoadRoom(const char *jsonFile, Room *room, Item *items,
              Item *invisibleItems, int maxItems, int maxInvisibleItems,
              Person *persons, Person *invisiblePersons, int maxPersons,
              int maxInvisiblePersons) {
  if (!room || !jsonFile)
    return;

  *room = (Room){0};

  char *jsonText = LoadFileText(jsonFile);
  if (!jsonText) {
    TraceLog(LOG_ERROR, "Failed to load JSON file: %s", jsonFile);
    return;
  }

  cJSON *root = cJSON_Parse(jsonText);
  UnloadFileText(jsonText);
  if (!root) {
    TraceLog(LOG_ERROR, "Failed to parse JSON: %s", cJSON_GetErrorPtr());
    return;
  }

  LoadRoomMetadata(root, room);
  LoadItemsFromJSONRoom(cJSON_GetObjectItem(root, "items"), room, items,
                        invisibleItems, maxItems, maxInvisibleItems);
  LoadPersonsFromJSON(cJSON_GetObjectItem(root, "persons"), room, persons,
                      invisiblePersons, maxPersons, maxInvisiblePersons);

  cJSON_Delete(root);
}

void LoadInventory(const char *jsonFile, Inventory *inventory, Item *items,
                   Item *invisibleItems, int maxItems, int maxInvisibleItems) {
  if (!inventory || !jsonFile || !items || !invisibleItems)
    return;

  *inventory = (Inventory){0};
  inventory->rows = INVENTORY_ROWS;
  inventory->columns = INVENTORY_COLUMNS;

  char *jsonText = LoadFileText(jsonFile);
  if (!jsonText) {
    TraceLog(LOG_ERROR, "Failed to load JSON inventory file: %s", jsonFile);
    return;
  }

  cJSON *root = cJSON_Parse(jsonText);
  UnloadFileText(jsonText);
  if (!root) {
    TraceLog(LOG_ERROR, "Failed to parse inventory JSON: %s",
             cJSON_GetErrorPtr());
    return;
  }
  LoadItemsFromJSONInventory(cJSON_GetObjectItem(root, "items"), inventory,
                             items, invisibleItems, maxItems,
                             maxInvisibleItems);
  cJSON_Delete(root);
}

bool AddItem(Item *items, int *itemCount, int maxItems, Item *newItem) {
  if (!items || !itemCount || !newItem)
    return false;
  if (*itemCount >= maxItems) {
    TraceLog(LOG_WARNING, "Inventory full: cannot add '%s'", newItem->name);
    return false;
  }

  newItem->anim.active = true;
  items[*itemCount] = *newItem;
  (*itemCount)++;
  return true;
}

bool AddPerson(Person *persons, int *personCount, int maxPersons,
               const Person *newPerson) {
  if (!persons || !personCount || !newPerson)
    return false;
  if (*personCount >= maxPersons)
    return false;

  persons[*personCount] = *newPerson;
  (*personCount)++;
  return true;
}

void RemoveItem(Item *items, int *itemCount, int index) {
  for (int i = index; i < *itemCount - 1; i++) {
    items[i] = items[i + 1];
  }
  items[*itemCount - 1] = (Item){0};
  (*itemCount)--;
}

void RemovePerson(Person *persons, int *personCount, int index) {
  for (int i = index; i < *personCount - 1; i++) {
    persons[i] = persons[i + 1];
  }
  persons[*personCount - 1] = (Person){0};
  (*personCount)--;
}

void TakeItemFromInventory(Item *items, int *itemCount, int index,
                           Item *currentItem) {
  *currentItem = items[index];
  RemoveItem(items, itemCount, index);
}

void ReturnItemToInventory(Item *items, int *itemCount, int maxItems,
                           Item *currentItem) {
  AddItem(items, itemCount, maxItems, currentItem);
  *currentItem = (Item){0};
}

void CombineItemsInInventory(Item *items, int *itemCount, Inventory *inventory,
                             Vector2 virtualMouse, Item *currentItem, int i) {
  if (currentItem->name[0] == '\0')
    return;

  char resultingName[MAX_NAME_LEN];
  Item tempA = *currentItem;
  Item tempB = items[i];

  if (!TryCombineItems(&tempA, &tempB, NULL, resultingName,
                       sizeof(resultingName))) {
    return;
  }

  // Look for resulting item in invisibleItems
  int resultIndex = FindItemIndexByName(
      inventory->invisibleItems, inventory->invisibleItemCount, resultingName);
  if (resultIndex < 0) {
    TraceLog(LOG_WARNING, "Resulting item '%s' not in invisibleItems",
             resultingName);
    return;
  }

  Item *resultingItem = &inventory->invisibleItems[resultIndex];

  RemoveItem(items, itemCount, i);
  *currentItem = (Item){0};

  AddItem(items, itemCount, MAX_INVENTORY_ITEMS, resultingItem);

  for (int k = 0; k < inventory->invisibleItemCount; k++) {
    bool matchesA = tempA.name[0] &&
                    strcmp(tempA.name, inventory->invisibleItems[k].name) == 0;
    bool matchesB = tempB.name[0] &&
                    strcmp(tempB.name, inventory->invisibleItems[k].name) == 0;
    if (matchesA || matchesB) {
      RemoveItem(inventory->invisibleItems, &inventory->invisibleItemCount, k);
      k--;
    }
  }
}

static void MakeItemTakeable(Item *items, int itemCount, const char *itemName) {
  for (int k = 0; k < itemCount; k++) {
    if (strcmp(items[k].name, itemName) == 0) {
      strncpy(items[k].type, "takeable", MAX_TYPE_LEN - 1);
      items[k].type[MAX_TYPE_LEN - 1] = '\0';
      break;
    }
  }
}
void CombineItemsInRoomAndInventory(Item *items, int *itemCount, Room *room,
                                    Item *currentItem, int clickedItemIndex,
                                    Item *inventoryItems,
                                    int *inventoryItemCount) {
  if (clickedItemIndex < 0 || clickedItemIndex >= *itemCount)
    return;

  Item *itemA = currentItem;
  Item *itemB = &items[clickedItemIndex];

  char resultingName[MAX_NAME_LEN];
  if (!TryCombineItems(itemA, itemB, NULL, resultingName,
                       sizeof(resultingName))) {
    return;
  }

  int resultingIndex = FindItemIndexByName(
      room->invisibleItems, room->invisibleItemCount, resultingName);
  if (resultingIndex < 0) {
    TraceLog(LOG_WARNING,
             "Resulting item '%s' not found in room.invisibleItems",
             resultingName);
    return;
  }

  // Handle make_some_other_item_in_room_takeable
  char *makeTakeable = itemA->make_some_other_item_in_room_takeable[0]
                           ? itemA->make_some_other_item_in_room_takeable
                           : itemB->make_some_other_item_in_room_takeable;

  if (makeTakeable[0]) {
    int idx = FindItemIndexByName(items, *itemCount, makeTakeable);
    if (idx >= 0) {
      strncpy(items[idx].type, "takeable", MAX_TYPE_LEN - 1);
      items[idx].type[MAX_TYPE_LEN - 1] = '\0';
    }
  }

  Item *resultingItem = &room->invisibleItems[resultingIndex];

  AddItem(items, itemCount, MAX_ITEMS, resultingItem);
  RemoveItem(items, itemCount, clickedItemIndex);
  RemoveItem(room->invisibleItems, &room->invisibleItemCount, resultingIndex);

  if (currentItem->return_to_inventory_after_combine) {
    ReturnItemToInventory(inventoryItems, inventoryItemCount,
                          MAX_INVENTORY_ITEMS, currentItem);
  } else {
    *currentItem = (Item){0};
  }
}

void AddItemsFromSearchableItemToInventory(Item *items, int *itemCount,
                                           Item *inventoryItems,
                                           int *inventoryItemCount,
                                           Inventory *inventory,
                                           int clickedItemIndex) {
  if (!items || !itemCount || !inventoryItems || !inventoryItemCount ||
      !inventory || clickedItemIndex < 0 || clickedItemIndex >= *itemCount)
    return;

  Item *searchableItem = &items[clickedItemIndex];
  if (strncmp(searchableItem->type, "searchable", 10) != 0)
    return;

  // Parse "searchable:key:empty_bottle"
  char *typeCopy = strdup(searchableItem->type);
  char *saveptr = NULL;
  char *token = strtok_r(typeCopy, ":", &saveptr); // "searchable"
  token = strtok_r(NULL, ":", &saveptr);           // first item

  while (token) {
    // Find in invisibleItems and move to inventoryItems
    int idx = FindItemIndexByName(inventory->invisibleItems,
                                  inventory->invisibleItemCount, token);
    if (idx >= 0) {
      Item itemToMove = inventory->invisibleItems[idx];
      RemoveItem(inventory->invisibleItems, &inventory->invisibleItemCount,
                 idx);
      AddItem(inventoryItems, inventoryItemCount, MAX_INVENTORY_ITEMS,
              &itemToMove);
    }
    token = strtok_r(NULL, ":", &saveptr);
  }

  free(typeCopy);
}

void HandleSwitchable(Item *items, int clickedItemIndex, int *itemCount,
                      Room *room) {
  if (!items || clickedItemIndex < 0)
    return;

  Item *item = &items[clickedItemIndex];
  if (!item->type[0] || strncmp(item->type, "switchable", 10) != 0)
    return;

  // Parse: "switchable:targetName:make_item-a1-a2:make_item-b1[-b2]"
  // Only 2nd token is used for targetName; 3rd/4th are for make_item logic.
  char typeCopy[MAX_TYPE_LEN];
  strncpy(typeCopy, item->type, MAX_TYPE_LEN - 1);
  typeCopy[MAX_TYPE_LEN - 1] = '\0';

  char *saveptr = NULL;
  char *token = strtok_r(typeCopy, ":", &saveptr);

  char targetName[MAX_NAME_LEN] = {0};

  int tokenCount = 0;
  char *token3 = NULL;
  char *token4 = NULL;

  while (token) {
    tokenCount++;
    if (tokenCount == 2) {
      strncpy(targetName, token, MAX_NAME_LEN - 1);
      targetName[MAX_NAME_LEN - 1] = '\0';
    } else if (tokenCount == 3) {
      token3 = token;
    } else if (tokenCount == 4) {
      token4 = token;
    }
    token = strtok_r(NULL, ":", &saveptr);
  }

  if (tokenCount < 2) {
    TraceLog(
        LOG_WARNING,
        "Invalid switchable item type format (at least 2 tokens needed): '%s'",
        item->type);
    return;
  }

  if (token3 && token4 && strncmp(token3, "switch_item", 11) == 0) {
    // Split token4 by "-" and handle up to 2 strings
    char token4Copy[MAX_TYPE_LEN];
    strncpy(token4Copy, token4, sizeof(token4Copy) - 1);
    token4Copy[sizeof(token4Copy) - 1] = '\0';

    char *parts[2] = {NULL};
    int partCount = 0;
    char *saveptr_b = NULL;
    char *token_b = strtok_r(token4Copy, "-", &saveptr_b);

    while (token_b && partCount < 2) {
      parts[partCount++] = token_b;
      token_b = strtok_r(NULL, "-", &saveptr_b);
    }

    if (partCount > 2) {
      TraceLog(LOG_WARNING,
               "switch_item token4 should have at most 2 parts, got %d: '%s'",
               partCount, token4);
      return;
    }

    // Split first part by "*" to get original_item and new_item
    char *original_item = NULL;
    char *new_item = NULL;

    if (parts[0]) {
      char part0Copy[MAX_TYPE_LEN];
      strncpy(part0Copy, parts[0], sizeof(part0Copy) - 1);
      part0Copy[sizeof(part0Copy) - 1] = '\0';

      char *saveptr_star = NULL;
      char *token_star = strtok_r(part0Copy, "*", &saveptr_star);
      int starPartCount = 0;

      while (token_star && starPartCount < 2) {
        if (starPartCount == 0) {
          original_item = token_star;
        } else if (starPartCount == 1) {
          new_item = token_star;
        }
        starPartCount++;
        token_star = strtok_r(NULL, "*", &saveptr_star);
      }

      if (starPartCount < 2 || !original_item || !new_item) {
        TraceLog(LOG_WARNING,
                 "switch_item first part must have exactly 2 parts separated "
                 "by '*': '%s'",
                 parts[0]);
        return;
      }
    }

    // Handle case when b string doesn't exist
    if (!parts[1]) {
      // Find and modify original_item in items[]
      int originalIndex = -1;
      for (int i = 0; i < *itemCount; i++) {
        if (items[i].name[0] && strcmp(items[i].name, original_item) == 0) {
          originalIndex = i;
          break;
        }
      }

      if (originalIndex >= 0) {
        // Find new_item in room.invisibleItems
        int newItemIndex = -1;
        for (int i = 0; i < room->invisibleItemCount; i++) {
          if (room->invisibleItems[i].name[0] &&
              strcmp(room->invisibleItems[i].name, new_item) == 0) {
            newItemIndex = i;
            break;
          }
        }

        if (originalIndex >= 0) {
          // Find new_item in room.invisibleItems
          int newItemIndex = FindItemIndexByName(
              room->invisibleItems, room->invisibleItemCount, new_item);
          if (newItemIndex >= 0) {
            Item *newSpaceItem = &room->invisibleItems[newItemIndex];
            items[originalIndex] = *newSpaceItem;

            // Reload animation with the new item's data
            items[originalIndex].anim.active = true;
            ReloadItemAnimation(&items[originalIndex], newSpaceItem->name);

            // Remove from room.invisibleItems
            RemoveItem(room->invisibleItems, &room->invisibleItemCount,
                       newItemIndex);
          }
        }
      }
    }
    // Handle case when b string exists (JSON update)
    else {
      // ModifyItemInJson(<b string>, original_item, visible, false)
      int res1 =
          ModifyItemInJson(parts[1], original_item, "visible", &(const int){0});
      if (res1 != 0) {
        TraceLog(LOG_ERROR,
                 "Failed to modify item '%s' in room '%s' (JSON error)",
                 original_item, parts[1]);
      } else {
        TraceLog(LOG_INFO, "Set item '%s' in room '%s' visible to false",
                 original_item, parts[1]);
      }

      // ModifyItemInJson(<b string>, new_item, visible, true)
      int res2 =
          ModifyItemInJson(parts[1], new_item, "visible", &(const int){1});
      if (res2 != 0) {
        TraceLog(LOG_ERROR,
                 "Failed to modify item '%s' in room '%s' (JSON error)",
                 new_item, parts[1]);
      } else {
        TraceLog(LOG_INFO, "Set item '%s' in room '%s' visible to true",
                 new_item, parts[1]);
      }
    }
  }

  if (token3 && token4 && strncmp(token3, "make_item", 9) == 0) {

    // Split token3 by "-"
    char token3Copy[MAX_TYPE_LEN];
    strncpy(token3Copy, token3, sizeof(token3Copy) - 1);
    token3Copy[sizeof(token3Copy) - 1] = '\0';

    char *a_parts[16];
    int a_count = 0;
    char *saveptr_a = NULL;
    char *token_a = strtok_r(token3Copy, "-", &saveptr_a);
    while (token_a && a_count < 16) {
      a_parts[a_count++] = token_a;
      token_a = strtok_r(NULL, "-", &saveptr_a);
    }

    if (a_count < 2) {
      TraceLog(LOG_WARNING,
               "make_item in 3rd token must have at least 2 parts: '%s'",
               token3);
      return;
    }
    const char *newType = a_parts[1]; // "switch_on", etc.

    // Split token4 by "-"
    char token4Copy[MAX_TYPE_LEN];
    strncpy(token4Copy, token4, sizeof(token4Copy) - 1);
    token4Copy[sizeof(token4Copy) - 1] = '\0';

    char *b_parts[16];
    int b_count = 0;
    char *saveptr_b = NULL;
    char *token_b = strtok_r(token4Copy, "-", &saveptr_b);
    while (token_b && b_count < 16) {
      b_parts[b_count++] = token_b;
      token_b = strtok_r(NULL, "-", &saveptr_b);
    }

    if (b_count == 1) {
      // Direct modification: find in *items
      const char *itemName = b_parts[0];
      for (int i = 0; i < *itemCount; i++) {
        if (items[i].name[0] && strcmp(items[i].name, itemName) == 0) {
          strncpy(items[i].type, newType, MAX_TYPE_LEN - 1);
          items[i].type[MAX_TYPE_LEN - 1] = '\0';
          TraceLog(LOG_INFO,
                   "Modified item '%s' type to '%s' in items[] (direct)",
                   itemName, newType);
          break;
        }
      }

    } else if (b_count == 2) {
      // JSON update: room_name = b_parts[1], item_name = b_parts[0]
      const char *room_name = b_parts[1];
      const char *json_item_name = b_parts[0];
      const void *value = &newType;
      int res = ModifyItemInJson(room_name, json_item_name, "type", value);
      if (res == 0) {
        TraceLog(LOG_INFO,
                 "Modified item '%s' in room '%s' type to '%s' via JSON",
                 json_item_name, room_name, newType);
      } else {
        TraceLog(LOG_ERROR,
                 "Failed to modify item '%s' in room '%s' (JSON error)",
                 json_item_name, room_name);
      }

    } else {
      TraceLog(LOG_WARNING,
               "make_item 4th token b-parts must be 1 or 2, got %d: '%s'",
               b_count, token4);
    }
  }

  // --- Unload old animation and load new one ---
  UnloadAnimation(&item->anim);

  char animPath[MAX_PATH_LEN];
  snprintf(animPath, sizeof(animPath), "%s/%s", ASSETS_ANIMATIONS_DIR,
           targetName);
  item->anim = LoadAnimation(animPath, 3.0f, item->anim.position);
  item->anim.active = true;

  strncpy(item->name, targetName, MAX_NAME_LEN - 1);
  item->name[MAX_NAME_LEN - 1] = '\0';

  TraceLog(LOG_INFO, "Switchable item '%s' now shows animation: %s", item->name,
           animPath);
}

void HandleReadable(Item *items, int clickedItemIndex, int *itemCount,
                    Room *room) {
  if (!items || clickedItemIndex < 0 || clickedItemIndex >= *itemCount)
    return;

  Item *item = &items[clickedItemIndex];
  if (!item->type[0] || strncmp(item->type, "readable", 8) != 0)
    return;

  // Split item->type by ":"
  char typeCopy[MAX_TYPE_LEN];
  strncpy(typeCopy, item->type, MAX_TYPE_LEN - 1);
  typeCopy[MAX_TYPE_LEN - 1] = '\0';

  char *saveptr = NULL;
  char *tokens[4] = {NULL};
  int tokenCount = 0;

  char *token = strtok_r(typeCopy, ":", &saveptr);
  while (token && tokenCount < 4) {
    tokens[tokenCount++] = token;
    token = strtok_r(NULL, ":", &saveptr);
  }

  if (tokenCount < 4) {
    TraceLog(LOG_WARNING,
             "Invalid readable item type format (expected 4 colon-separated "
             "tokens): '%s'",
             item->type);
    return;
  }

  // tokens[0] = "readable"
  // tokens[1] = "none" (skip; currently unused)
  // tokens[2] = "switch_item"
  // tokens[3] = "none*car.png-garage"

  if (strcmp(tokens[2], "switch_item") != 0) {
    TraceLog(LOG_WARNING,
             "readable type 3rd token must be 'switch_item', got '%s'",
             tokens[2]);
    return;
  }

  // Parse tokens[3]: "none*car.png-garage" → split by "-"
  char token4Copy[MAX_TYPE_LEN];
  strncpy(token4Copy, tokens[3], MAX_TYPE_LEN - 1);
  token4Copy[MAX_TYPE_LEN - 1] = '\0';

  char *parts[2] = {NULL};
  int partCount = 0;
  char *saveptr_b = NULL;
  char *token_b = strtok_r(token4Copy, "-", &saveptr_b);

  while (token_b && partCount < 2) {
    parts[partCount++] = token_b;
    token_b = strtok_r(NULL, "-", &saveptr_b);
  }

  if (partCount != 2) {
    TraceLog(LOG_WARNING,
             "readable switch_item part must be of form "
             "<item>*<new_item>-<room>, got '%s'",
             tokens[3]);
    return;
  }

  // Split first part: "none*car.png"
  char *part0 = parts[0];
  char part0Copy[MAX_TYPE_LEN];
  strncpy(part0Copy, part0, MAX_TYPE_LEN - 1);
  part0Copy[MAX_TYPE_LEN - 1] = '\0';

  char *starTokens[2] = {NULL};
  int starCount = 0;
  char *saveptr_star = NULL;
  char *starToken = strtok_r(part0Copy, "*", &saveptr_star);

  while (starToken && starCount < 2) {
    starTokens[starCount++] = starToken;
    starToken = strtok_r(NULL, "*", &saveptr_star);
  }

  if (starCount != 2) {
    TraceLog(
        LOG_WARNING,
        "readable switch_item first part must be 'old_item*new_item', got '%s'",
        part0);
    return;
  }

  const char *old_item = starTokens[0];
  const char *new_item = starTokens[1];
  const char *room_to_modify = parts[1];

  if (strcmp(old_item, "none") == 0) {
    int res =
        ModifyItemInJson(room_to_modify, new_item, "visible", &(const int){1});
    if (res == 0) {
      TraceLog(LOG_INFO, "Made item '%s' visible in room '%s' via readable",
               new_item, room_to_modify);
    } else {
      TraceLog(LOG_ERROR, "Failed to modify item '%s' in room '%s'", new_item,
               room_to_modify);
    }
  } else {
    TraceLog(LOG_WARNING,
             "readable switch_item only supports 'none' as old_item currently, "
             "got '%s'",
             old_item);
  }
}

void ModifyItemFromInventoryByItemInRoom(Item *items, int *itemCount,
                                         Room *room, Item *currentItem,
                                         int clickedItemIndex,
                                         Item *inventoryItems,
                                         int *inventoryItemCount) {
  if (!items || clickedItemIndex < 0 || clickedItemIndex >= *itemCount ||
      !currentItem || currentItem->name[0] == '\0')
    return;

  Item *clickedItem = &items[clickedItemIndex];

  if (clickedItem->modifies_item[0] == '\0')
    return;

  if (strcmp(currentItem->name, clickedItem->modifies_item) != 0)
    return;

  if (clickedItem->modification_resulting_item_name[0] == '\0') {
    TraceLog(LOG_WARNING,
             "Clicked item '%s' modifies '%s' but has no "
             "modification_resulting_item_name",
             clickedItem->name, currentItem->name);
    return;
  }

  int resultIndex =
      FindItemIndexByName(room->invisibleItems, room->invisibleItemCount,
                          clickedItem->modification_resulting_item_name);
  if (resultIndex < 0) {
    TraceLog(LOG_WARNING,
             "Resulting item '%s' not found in room.invisibleItems",
             clickedItem->modification_resulting_item_name);
    return;
  }

  // COPY the item (safe after removal)
  Item resultingItem = room->invisibleItems[resultIndex];

  // Unload old animation (if any) and load fresh one
  UnloadAnimation(&resultingItem.anim);

  char animPath[MAX_PATH_LEN];
  snprintf(animPath, sizeof(animPath), "%s/%s", ASSETS_ANIMATIONS_DIR,
           resultingItem.name);
  resultingItem.anim = LoadAnimation(animPath, resultingItem.anim.fps,
                                     resultingItem.anim.position);
  resultingItem.anim.active = true;

  // Null out consumed currentItem
  *currentItem = (Item){0};

  // Remove from invisible, add to visible items
  RemoveItem(room->invisibleItems, &room->invisibleItemCount, resultIndex);
  AddItem(items, itemCount, MAX_ITEMS, &resultingItem);
}