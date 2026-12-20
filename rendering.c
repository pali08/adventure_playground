#include "rendering.h"
#include "raylib.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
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

void DrawDescription(char *hoveredDescription, Font font,
                     RenderTexture2D target, Vector2 cursor) {
  if (!hoveredDescription || !hoveredDescription[0])
    return;

  const int margin = 12;
  const int lineHeight = 24; // ~20 font size + padding
  const int boxPadding = 3;

  // Split into lines manually
  char lines[8][256];
  int lineCount = 0;
  char *token = strtok(hoveredDescription, "\n");
  while (token && lineCount < 8) {
    strncpy(lines[lineCount], token, 255);
    lines[lineCount][255] = '\0';
    lineCount++;
    token = strtok(NULL, "\n");
  }

  // Measure max width
  int maxWidth = 0;
  for (int i = 0; i < lineCount; i++) {
    int w = MeasureTextEx(font, lines[i], 20, 0.0f).x;
    if (w > maxWidth)
      maxWidth = w;
  }

  int boxW = maxWidth + 2 * boxPadding;
  int boxH = lineCount * lineHeight + 2 * boxPadding;

  // X: right of cursor if cursor < half screen, else left of cursor
  int baseX =
      (int)cursor.x + (cursor.x < GAME_WIDTH / 2 ? margin : -boxW - margin);
  int baseY = (int)cursor.y - boxH - margin; // above cursor

  // Clamp to screen bounds
  if (baseX < margin)
    baseX = margin;
  if (baseX + boxW > GAME_WIDTH - margin)
    baseX = GAME_WIDTH - margin - boxW;
  if (baseY < margin)
    baseY = margin;
  if (baseY + boxH > GAME_HEIGHT - margin)
    baseY = GAME_HEIGHT - margin - boxH;

  // Background box
  Rectangle box = {(float)baseX - boxPadding, (float)baseY - boxPadding,
                   (float)boxW, (float)boxH};

  BeginTextureMode(target);
  DrawRectangleRec(box, WHITE); // background
  DrawRectangleRec((Rectangle){(float)baseX - boxPadding + (float)boxW,
                               (float)baseY - boxPadding, 5.0, (float)boxH},
                   WHITE);
  // DrawRectangleLinesEx(box, 1.0f, BLACK); // optional border

  // Draw text lines
  for (int i = 0; i < lineCount; i++) {
    int drawY = baseY + boxPadding + i * lineHeight;
    DrawTextEx(font, lines[i], (Vector2){baseX + boxPadding, drawY}, 20, 0,
               BLACK);
  }
  EndTextureMode();
}

void DrawCurrentMessage(char *text, Font font, RenderTexture2D target,
                        bool *showCurrentMessage) {
  if (!text || !text[0] || !target.texture.id)
    return;
  if (!*showCurrentMessage) {
    return;
  }

  const int fontSize = 20;
  const float spacing = 0.0f;
  const int lineHeight = (int)MeasureTextEx(font, "M", fontSize, spacing).y;
  const int maxLines = 8;
  const int padding = 1;
  const int maxLineWidth = GAME_WIDTH - 2 * padding;

  // Step 1: Split into wrapped lines
  char lines[maxLines][256];
  int lineCount = 0;
  int textLen = strlen(text);

  int startPos = 0;
  while (startPos < textLen && lineCount < maxLines) {
    int endPos = startPos;
    int lastSpace = -1;

    while (endPos < textLen && text[endPos] != '\n') {
      if (text[endPos] == ' ' || text[endPos] == '\t') {
        lastSpace = endPos;
      }

      char temp[256];
      int len = endPos - startPos;
      if (len >= 256)
        len = 255;
      strncpy(temp, &text[startPos], len);
      temp[len] = '\0';

      int width = MeasureTextEx(font, temp, fontSize, spacing).x;
      if (width > maxLineWidth) {
        if (lastSpace >= startPos) {
          endPos = lastSpace;
        }
        break;
      }
      endPos++;
    }

    // Copy line
    int lineLen = endPos - startPos;
    if (lineLen >= 256)
      lineLen = 255;
    strncpy(lines[lineCount], &text[startPos], lineLen);
    lines[lineCount][lineLen] = '\0';

    // Skip newline
    if (endPos < textLen && text[endPos] == '\n') {
      endPos++;
    }
    startPos = endPos;
    lineCount++;
  }

  // Step 2: Measure max line width
  int maxWidth = 0;
  for (int i = 0; i < lineCount; i++) {
    int w = MeasureTextEx(font, lines[i], fontSize, spacing).x;
    if (w > maxWidth)
      maxWidth = w;
  }

  // Ensure width ≤ GAME_WIDTH (in case even one line is too long)
  if (maxWidth > GAME_WIDTH)
    maxWidth = GAME_WIDTH;

  int boxWidth = maxWidth + 2 * padding;
  int boxHeight = lineCount * lineHeight + 2 * padding;

  // Step 3: Center vertically; horizontal: start at x = padding
  int startY = (GAME_HEIGHT - boxHeight) / 2;
  int startX = padding; // left-aligned, starting at x = padding

  // Clamp vertical position
  if (startY < padding)
    startY = padding;
  if (startY + boxHeight > GAME_HEIGHT - padding)
    startY = GAME_HEIGHT - padding - boxHeight;

  // Step 4: Draw background + text
  BeginTextureMode(target);

  // Background rectangle
  Rectangle bgRect = {(float)startX - padding, (float)startY - padding,
                      (float)boxWidth, (float)boxHeight};
  DrawRectangleRec(bgRect, WHITE);
  // Optional: subtle border (uncomment if needed)
  // DrawRectangleLinesEx(bgRect, 1.0f, BLACK);

  // Draw text lines
  for (int i = 0; i < lineCount; i++) {
    Vector2 pos = {(float)startX, (float)(startY + padding + i * lineHeight)};
    DrawTextEx(font, lines[i], pos, fontSize, spacing, BLACK);
  }

  EndTextureMode();
}