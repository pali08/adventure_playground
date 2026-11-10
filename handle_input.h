#ifndef HANDLE_INPUT_H
#define HANDLE_INPUT_H

#include "entities.h"

// Click handling

void HandleItemClicks(Item *items, int *itemCount, Item *inventoryItems,
                      int *inventoryItemCount, Vector2 virtualMouse);
void HandlePersonClicks(const Person *persons, int personCount,
                        Vector2 virtualMouse);
void HandleInventoryItemClicks(const Item *items, int *itemCount,
                               const Inventory *inventory, Vector2 virtualMouse,
                               Item *currentItem);
void HandleOtherClicks(Item *inventoryItems, int *inventoryItemCount,
                       Item *currentItem);

#endif // RENDERING_H