#include "animation.h"
#include "constants.h"
#include "entities.h"
#include "handle_input.h"
#include "input.h"
#include "raylib.h"
#include "rendering.h"
#include "screen_setup.h"
#include <stdio.h>

int main(void) {
  unsigned short *size = get_screen_size();
  const int screenWidth = size[0];
  const int screenHeight = size[1];

  InitializeWindow(screenWidth, screenHeight, GAME_WIDTH, GAME_HEIGHT);
  HideCursor();
  Texture2D cursorTexture = {0};
  bool useCustomCursor = false;

  SetCursor("cursor_indexfinger.png", &cursorTexture, &useCustomCursor);
  RenderTexture2D target = InitializeRenderTexture(GAME_WIDTH, GAME_HEIGHT);

  // Animation animations[MAX_ANIMATIONS];
  Item items[MAX_ITEMS];
  Person persons[MAX_PERSONS];
  Item inventoryItems[MAX_INVENTORY_ITEMS];
  Room room = {0};
  Inventory inventory = {0};
  Item currentItem = {0};
  bool roomSwitchRequested = false;
  char nextRoomName[MAX_NAME_LEN] = {0};

  LoadRoom(ASSETS_ROOMS_DIR "/descriptions_nadr.json", &room, items,
           room.invisibleItems, MAX_ITEMS, MAX_ITEMS, persons,
           room.invisiblePersons, MAX_PERSONS, MAX_PERSONS);
  LoadInventory(ASSETS_ROOMS_DIR "/descriptions_inventory.json", &inventory,
                inventoryItems, inventory.invisibleItems, MAX_INVENTORY_ITEMS,
                MAX_INVENTORY_ITEMS);

  printf("persons: %f", persons[0].anim.fps);
  printf("persons: %f", persons[1].anim.fps);

  char bgPath[MAX_PATH_LEN];
  snprintf(bgPath, sizeof(bgPath), "%s/%s", ASSETS_BACKGROUNDS_DIR,
           room.background);
  Texture2D background = LoadTexture(bgPath);

  char soundPath[MAX_PATH_LEN];
  snprintf(soundPath, sizeof(soundPath), "%s/%s", ASSETS_SOUNDS_DIR,
           room.sound);

  SetTargetFPS(60);

  printf("Inventory invisible items count: %d\n", inventory.invisibleItemCount);
  printf("Room invisible items count: %d\n", room.invisibleItemCount);
  printf("Room invisible persons count: %d\n", room.invisiblePersonCount);

  while (!WindowShouldClose()) {
    bool cursorChanged = false;

    float scale = CalculateScaleFactor();
    Vector2 virtualMouse = CalculateVirtualMouse(scale);

    // Update animations in-place
    UpdateItems(room.itemCount, items);
    UpdatePersons(room.personCount, persons);
    UpdateItems(inventory.itemCount, inventoryItems); // reuses UpdateItems

    // Draw with current frame (animIndex stored inside anim)
    BeginTextureMode(target);
    ClearBackground(DARKGRAY);
    DrawTexture(background, 0, 0, WHITE);
    EndTextureMode();

    DrawItemsToRenderTexture(target, items, room.itemCount);       // no indices
    DrawPersonsToRenderTexture(target, persons, room.personCount); // no indices
    DrawInventoryToRenderTexture(target, &inventory, inventoryItems,
                                 inventory.itemCount); // no indices
    DrawCurrentItemToRenderTexture(target, &currentItem, virtualMouse);

    // Lowest priority: room items
    cursorChanged |= HandleInventoryItemHover(
        inventoryItems, inventory.itemCount, virtualMouse, &cursorTexture,
        &useCustomCursor, &currentItem, &inventory);
    cursorChanged |=
        HandleItemHover(items, room.itemCount, virtualMouse, &cursorTexture,
                        &useCustomCursor, &currentItem);

    cursorChanged |= HandlePersonHover(persons, room.personCount, virtualMouse,
                                       &cursorTexture, &useCustomCursor);

    // Only if *none* matched → reset to default
    if (!cursorChanged) {
      SetCursor("cursor_indexfinger.png", &cursorTexture, &useCustomCursor);
    }
    BeginTextureMode(target);

    // ✅ Draw custom cursor LAST — on top of everything
    if (useCustomCursor && cursorTexture.id != 0) {
      DrawTexture(cursorTexture,
                  (int)(virtualMouse.x - cursorTexture.width / 2.0f),
                  (int)(virtualMouse.y - cursorTexture.height / 2.0f), WHITE);
    }
    EndTextureMode();

    // Click handling — no indices passed
    HandleItemClicks(items, persons, &room, &background, &room.itemCount,
                     inventoryItems, &inventory.itemCount, virtualMouse,
                     &roomSwitchRequested, nextRoomName, &currentItem,
                     &inventory);
    HandlePersonClicks(persons, room.personCount, virtualMouse);
    HandleInventoryItemClicks(inventoryItems, &inventory.itemCount, &inventory,
                              virtualMouse, &currentItem);
    HandleOtherClicks(inventoryItems, &inventory.itemCount, &currentItem);
    PresentToScreen(target, scale, GAME_WIDTH, GAME_HEIGHT);
  }
  for (int i = 0; i < room.personCount; i++)
    UnloadAnimation(&persons[i].anim);
  for (int i = 0; i < room.itemCount; i++)
    UnloadAnimation(&items[i].anim);
  for (int i = 0; i < inventory.itemCount; i++)
    UnloadAnimation(&inventory.items[i].anim); // FIXED: was &items[i]
  UnloadRenderTexture(target);
  CloseWindow();
  return 0;
}