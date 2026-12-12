#include "rendering.h"
#include "raylib.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

void DrawItemsToRenderTexture(RenderTexture2D target, const Item *items,
                              int itemCount) {
  BeginTextureMode(target);

  for (int i = 0; i < itemCount; i++) {
    const Animation *anim = &items[i].anim;
    if (!anim->active || anim->frames.animFrameCount == 0)
      continue;

    DrawTexture(
        anim->frames.animTextures[anim->animIndex], // ← use anim->animIndex
        (int)anim->position.x, (int)anim->position.y, WHITE);
  }

  EndTextureMode();
}

void DrawPersonsToRenderTexture(RenderTexture2D target, const Person *persons,
                                int personCount) {

  BeginTextureMode(target);

  for (int i = 0; i < personCount; i++) {
    const Animation *anim = &persons[i].anim;
    if (!anim->active || anim->frames.animFrameCount == 0)
      continue;

    DrawTexture(
        anim->frames.animTextures[anim->animIndex], // ← use anim->animIndex
        (int)anim->position.x, (int)anim->position.y, WHITE);
  }

  EndTextureMode();
}

static void GetItemDrawRect(const Animation *anim, int maxDrawSize,
                            Vector2 center, Rectangle *destRect) {
  if (!anim || !destRect || anim->frames.animFrameCount == 0) {
    if (destRect) {
      *destRect = (Rectangle){0, 0, 0, 0};
    }
    return;
  }

  int idx = anim->animIndex;
  if (idx < 0 || idx >= anim->frames.animFrameCount) {
    *destRect = (Rectangle){0, 0, 0, 0};
    return;
  }

  float w = (float)anim->frames.animSizes[idx].x;
  float h = (float)anim->frames.animSizes[idx].y;

  float scale = 1.0f;
  if (w > maxDrawSize || h > maxDrawSize) {
    float scaleX = (float)maxDrawSize / w;
    float scaleY = (float)maxDrawSize / h;
    scale = fminf(scaleX, scaleY);
  }

  int drawW = (int)(w * scale);
  int drawH = (int)(h * scale);

  destRect->x = center.x - drawW / 2.0f;
  destRect->y = center.y - drawH / 2.0f;
  destRect->width = drawW;
  destRect->height = drawH;
}

void DrawInventoryToRenderTexture(RenderTexture2D target,
                                  const Inventory *inventory, const Item *items,
                                  int itemCount) {
  if (!inventory || !items || itemCount <= 0)
    return;

  int screenHeight = GAME_HEIGHT; // use virtual height
  int cellSize = screenHeight / 10;
  int gridHeight = inventory->rows * cellSize;
  int inventoryWidth = inventory->columns * cellSize;

  // Center horizontally in virtual space (GAME_WIDTH)
  int offsetX = (GAME_WIDTH - inventoryWidth) / 2;
  int offsetY = INVENTORY_GRID_TOP_OFFSET;

  const int maxDrawSize =
      cellSize - INVENTORY_GRID_THICKNESS - INVENTORY_GRID_ITEM_PADDING;

  BeginTextureMode(target);

  // Draw grid lines
  for (int row = 0; row <= inventory->rows; row++) {
    int y = offsetY + row * cellSize;
    DrawLineEx((Vector2){offsetX, y}, (Vector2){offsetX + inventoryWidth, y},
               INVENTORY_GRID_THICKNESS, BLACK);
  }
  for (int col = 0; col <= inventory->columns; col++) {
    int x = offsetX + col * cellSize;
    DrawLineEx((Vector2){x, offsetY}, (Vector2){x, offsetY + gridHeight},
               INVENTORY_GRID_THICKNESS, BLACK);
  }

  // Draw items
  for (int i = 0; i < itemCount; i++) {
    const Animation *anim = &items[i].anim;
    if (!anim->active || anim->frames.animFrameCount == 0)
      continue;

    int idx = anim->animIndex;
    if (idx < 0 || idx >= anim->frames.animFrameCount)
      continue;

    Texture2D frame = anim->frames.animTextures[idx];

    int row = i / inventory->columns;
    int col = i % inventory->columns;
    int cellX = offsetX + col * cellSize;
    int cellY = offsetY + row * cellSize;
    Vector2 cellCenter = {(float)(cellX + cellSize / 2.0),
                          (float)(cellY + cellSize / 2.0)};

    Rectangle destRect;
    GetItemDrawRect(anim, maxDrawSize, cellCenter, &destRect);

    Rectangle sourceRect = {.x = 0,
                            .y = 0,
                            .width = (float)frame.width,
                            .height = (float)frame.height};

    DrawTexturePro(frame, sourceRect, destRect, (Vector2){0, 0}, 0, WHITE);
  }
  EndTextureMode();
}

void DrawCurrentItemToRenderTexture(RenderTexture2D target,
                                    const Item *currentItem,
                                    Vector2 mousePosition) {
  if (!currentItem || !currentItem->anim.active ||
      currentItem->anim.frames.animFrameCount == 0)
    return;

  const Animation *anim = &currentItem->anim;

  int cellSize = GAME_HEIGHT / 10; // ← fixed: use virtual height
  int maxDrawSize =
      cellSize - INVENTORY_GRID_THICKNESS - INVENTORY_GRID_ITEM_PADDING;

  Vector2 center = mousePosition;
  Rectangle destRect;
  GetItemDrawRect(anim, maxDrawSize, center, &destRect);

  int idx = anim->animIndex;
  if (idx < 0 || idx >= anim->frames.animFrameCount)
    return;

  Texture2D frame = anim->frames.animTextures[idx];

  Rectangle sourceRect = {.x = 0,
                          .y = 0,
                          .width = (float)frame.width,
                          .height = (float)frame.height};

  BeginTextureMode(target);
  DrawTexturePro(frame, sourceRect, destRect, (Vector2){0, 0}, 0, WHITE);
  EndTextureMode();
}

void PresentToScreen(RenderTexture2D target, float scale, int gameWidth,
                     int gameHeight) {
  BeginDrawing();
  ClearBackground(BLACK);
  DrawTexturePro(target.texture,
                 (Rectangle){0.0f, 0.0f, (float)target.texture.width,
                             (float)-target.texture.height},
                 (Rectangle){(GetScreenWidth() - gameWidth * scale) * 0.5f,
                             (GetScreenHeight() - gameHeight * scale) * 0.5f,
                             gameWidth * scale, gameHeight * scale},
                 (Vector2){0, 0}, 0.0f, WHITE);
  EndDrawing();
}

void DrawDescription(char *hoveredDescription, Font font, RenderTexture2D target) {
if (hoveredDescription[0]) {
      int margin = 20;
      int lineHeight = 24; // font size (20) + padding for descenders/ascenders
      int y = GAME_HEIGHT - margin - lineHeight;

      // Split into lines manually (simple, no dynamic allocation)
      char lines[8][256]; // support up to 8 lines of ≤255 chars each
      int lineCount = 0;
      char *token = strtok(hoveredDescription, "\n");
      while (token && lineCount < 8) {
        strncpy(lines[lineCount], token, 255);
        lines[lineCount][255] = '\0'; // ensure null-termination
        lineCount++;
        token = strtok(NULL, "\n");
      }

      // Compute max width of all lines
      int maxWidth = 0;
      for (int i = 0; i < lineCount; i++) {
        int w = MeasureText(lines[i], 20);
        if (w > maxWidth)
          maxWidth = w;
      }

      // Total height = lineCount * lineHeight
      int totalHeight = lineCount * lineHeight;

      // Background rectangle with 2px padding
      float x = (float)margin - 2;
      float rectY = (float)y - 2;
      float rectW = (float)maxWidth + 4;
      float rectH = (float)totalHeight + 4;

      BeginTextureMode(target);
      DrawRectangleRec((Rectangle){x, rectY, rectW, rectH}, WHITE);

      for (int i = 0; i < lineCount; i++) {
        int drawY = y + i * lineHeight;
        // Draw text on top
        DrawTextEx(font, hoveredDescription,
                   (Vector2){margin, y}, y, 20, BLACK);
        DrawTextEx(font, hoveredDescription,
                   (Vector2){margin + 1, y + 1}, 20, 1.0f, BLACK); // shadow
      }
      EndTextureMode();
    }

}