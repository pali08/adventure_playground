#ifndef HANDLE_INPUT_H
#define HANDLE_INPUT_H

#include "entities.h"

// Click handling

void HandleItemClicks(Item *items, Person *persons, Room *room,
                      Texture2D *background, int *itemCount,
                      Item *inventoryItems, int *inventoryItemCount,
                      Vector2 virtualMouse, bool *roomSwitchRequested,
                      char *nextRoomName, Item *currentItem,
                      Inventory *inventory);
void HandlePersonClicks(const Person *persons, int personCount,
                        Vector2 virtualMouse);
void HandleInventoryItemClicks(const Item *items, int *itemCount,
                               Inventory *inventory, Vector2 virtualMouse,
                               Item *currentItem);
void HandleOtherClicks(Item *inventoryItems, int *inventoryItemCount,
                       Item *currentItem, bool *showCurrentMessage);
void SetCursor(const char *cursorName, Texture2D *cursorTexture,
               bool *useCursor);
bool HandleItemHover(Item *items, int itemCount, Vector2 virtualMouse,
                     Texture2D *cursorTexture, bool *useCursor,
                     Item *currentItem, char *descriptionBuffer,
                     int bufferSize);
bool HandlePersonHover(const Person *persons, int personCount,
                       Vector2 virtualMouse, Texture2D *cursorTexture,
                       bool *useCursor, char *descriptionBuffer,
                       int bufferSize);
bool HandleInventoryItemHover(Item *items, int itemCount, Vector2 virtualMouse,
                              Texture2D *cursorTexture, bool *useCursor,
                              Item *currentItem, Inventory *inventory,
                              char *descriptionBuffer, int bufferSize);

#endif // RENDERING_H