#include "entities.h"
#include "cJSON.h"
#include "constants.h"
#include "json_loader.h"
#include "json_modifier.h"
#include "raylib.h"
#include <stdbool.h>
#include <stdlib.h>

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
        TraceLog(LOG_WARNING,
                 "Inconsistent resulting_item_name between '%s' and '%s'",
                 tempA.name, tempB.name);
        return;
      } else if (resultA[0]) {
        strncpy(resultingName, resultA, MAX_NAME_LEN - 1);
        resultingName[MAX_NAME_LEN - 1] = '\0';
      } else if (resultB[0]) {
        strncpy(resultingName, resultB, MAX_NAME_LEN - 1);
        resultingName[MAX_NAME_LEN - 1] = '\0';
      } else {
        TraceLog(LOG_WARNING, "No resulting_item_name for '%s' + '%s'",
                 tempA.name, tempB.name);
        return;
      }

      // Look for resulting item in invisibleItems
      Item *resultingItem = NULL;
      for (int k = 0; k < inventory->invisibleItemCount; k++) {
        if (strcmp(inventory->invisibleItems[k].name, resultingName) == 0) {
          resultingItem = &inventory->invisibleItems[k];
          break;
        }
      }
      if (!resultingItem) {
        TraceLog(LOG_WARNING, "Resulting item '%s' not in invisibleItems",
                 resultingName);
        return;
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
          RemoveItem(inventory->invisibleItems, &inventory->invisibleItemCount,
                     k);
          k--;
        }
      }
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
  if (currentItem->name[0] == '\0' || clickedItemIndex < 0 ||
      clickedItemIndex >= *itemCount)
    return;

  Item *itemA = currentItem;
  Item *itemB = &items[clickedItemIndex];

  bool A_matches_B = itemA->combinable_with[0] &&
                     strcmp(itemA->combinable_with, itemB->name) == 0;
  bool B_matches_A = itemB->combinable_with[0] &&
                     strcmp(itemB->combinable_with, itemA->name) == 0;

  if (!A_matches_B && !B_matches_A) {
    return;
  }

  // Get resulting name
  char resultingName[MAX_NAME_LEN] = {0};
  char *resultA = itemA->resulting_item_name;
  char *resultB = itemB->resulting_item_name;

  if ((resultA[0] && resultB[0]) && strcmp(resultA, resultB) != 0) {
    TraceLog(LOG_WARNING,
             "Inconsistent resulting_item_name between '%s' and '%s'",
             itemA->name, itemB->name);
    return;
  } else if (resultA[0]) {
    strncpy(resultingName, resultA, MAX_NAME_LEN - 1);
    resultingName[MAX_NAME_LEN - 1] = '\0';
  } else if (resultB[0]) {
    strncpy(resultingName, resultB, MAX_NAME_LEN - 1);
    resultingName[MAX_NAME_LEN - 1] = '\0';
  } else {
    TraceLog(LOG_WARNING, "No resulting_item_name for '%s' + '%s'", itemA->name,
             itemB->name);
    return;
  }

  // Search for resulting item in room.invisibleItems
  int resultingIndex = -1;
  for (int k = 0; k < room->invisibleItemCount; k++) {
    if (strcmp(room->invisibleItems[k].name, resultingName) == 0) {
      resultingIndex = k;
      break;
    }
  }
  if (resultingIndex < 0) {
    TraceLog(LOG_WARNING,
             "Resulting item '%s' not found in room.invisibleItems",
             resultingName);
    return;
  }

  // Handle make_some_other_item_in_room_takeable
  if (itemA->make_some_other_item_in_room_takeable[0]) {
    MakeItemTakeable(items, *itemCount,
                     itemA->make_some_other_item_in_room_takeable);
  } else if (itemB->make_some_other_item_in_room_takeable[0]) {
    MakeItemTakeable(items, *itemCount,
                     itemB->make_some_other_item_in_room_takeable);
  }

  Item *resultingItem = &room->invisibleItems[resultingIndex];

  // Add resulting item to items[]
  AddItem(items, itemCount, MAX_ITEMS, resultingItem);

  // Remove clicked item from items[] and room.items (same index)
  RemoveItem(items, itemCount, clickedItemIndex);

  // Remove resulting item from room.invisibleItems
  RemoveItem(room->invisibleItems, &room->invisibleItemCount, resultingIndex);

  // Clear currentItem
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

  // Parse the type string: e.g. "searchable:key:empty_bottle"
  // Split by ":" and collect tokens[1..]
  char typeCopy[MAX_TYPE_LEN];
  strncpy(typeCopy, searchableItem->type, MAX_TYPE_LEN - 1);
  typeCopy[MAX_TYPE_LEN - 1] = '\0';

  char *token;
  char *saveptr;
  char *itemsToAdd[MAX_NAME_LEN]; // stack array for up to N items
  int itemsToAddCount = 0;

  // Replace lines ~X–X+6 (your loop block)
  token = strtok_r(typeCopy, ":", &saveptr); // "searchable"
  if (token) {
    token = strtok_r(NULL, ":", &saveptr); // first item, e.g. "zemla"
    TraceLog(LOG_INFO, "this item name was added: %s", token);
    while (token && itemsToAddCount < MAX_NAME_LEN) {
      itemsToAdd[itemsToAddCount++] = token;
      token = strtok_r(NULL, ":", &saveptr);
    }
  }

  // For each item name in itemsToAdd, check if it exists in
  // inventory.invisibleItems
  for (int i = 0; i < itemsToAddCount; i++) {
    const char *itemName = itemsToAdd[i];
    if (!itemName || !itemName[0])
      continue;

    // Find in invisibleItems
    for (int j = 0; j < inventory->invisibleItemCount; j++) {
      if (strcmp(inventory->invisibleItems[j].name, itemName) == 0) {
        // Found match → move it
        Item itemToMove = inventory->invisibleItems[j];
        RemoveItem(inventory->invisibleItems, &inventory->invisibleItemCount,
                   j);
        j--; // recheck same index after removal

        // Add to inventoryItems
        AddItem(inventoryItems, inventoryItemCount, MAX_INVENTORY_ITEMS,
                &itemToMove);
        break;
      }
    }
  }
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

        if (newItemIndex >= 0) {
          // Get the new item's data
          Item *newSpaceItem = &room->invisibleItems[newItemIndex];

          // Unload old animation from the original item
          UnloadAnimation(&items[originalIndex].anim);

          // Copy all fields from new item to original item
          items[originalIndex] = *newSpaceItem;

          // Reload animation with the new item's data
          items[originalIndex].anim.active = true;
          char animPath[MAX_PATH_LEN];
          snprintf(animPath, sizeof(animPath), "%s/%s", ASSETS_ANIMATIONS_DIR,
                   newSpaceItem->name);
          items[originalIndex].anim =
              LoadAnimation(animPath, 3.0f, items[originalIndex].anim.position);

          // Remove from room.invisibleItems
          RemoveItem(room->invisibleItems, &room->invisibleItemCount,
                     newItemIndex);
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