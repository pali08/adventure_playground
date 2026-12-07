#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "json_modifier.h"
#include "constants.h"

static int modify_or_remove_param(cJSON *item, const char *paramToChange, const void *value) {
    // If value == NULL → remove the param
    if (value == NULL) {
        cJSON_Delete(cJSON_DetachItemFromObject(item, paramToChange));
        return 0;
    }

    // Determine param type
    if (strcmp(paramToChange, "coords") == 0) {
        const Vector2 *vec = (const Vector2 *)value;
        cJSON *arr = cJSON_CreateArray();
        cJSON_AddItemToArray(arr, cJSON_CreateNumber(vec->x));
        cJSON_AddItemToArray(arr, cJSON_CreateNumber(vec->y));
        cJSON_AddItemToObject(item, paramToChange, arr);
    } else if (strcmp(paramToChange, "resize_factor") == 0 ||
               strcmp(paramToChange, "visible") == 0) {
        // visible can be int (0/1), but JSON stores as bool → use cJSON_CreateBool
        if (strcmp(paramToChange, "visible") == 0) {
            // cast to int (since bool is 0/1)
            int val = *(const int *)value;
            cJSON_AddBoolToObject(item, paramToChange, val != 0);
        } else {
            double val = *(const double *)value;
            cJSON_AddNumberToObject(item, paramToChange, val);
        }
    } else {
        // Default to string (e.g., "description", "type", etc.)
        const char *val = *(const char * const *)value;
        if (val) {
            cJSON_AddStringToObject(item, paramToChange, val);
        } else {
            cJSON_AddStringToObject(item, paramToChange, "");
        }
    }
    return 0;
}

int ModifyItemInJson(const char *room_name, const char *item_name,
                     const char *paramToChange, const void *value) {
    if (!room_name || !item_name || !paramToChange) {
        fprintf(stderr, "ModifyItemInJson: null arguments\n");
        return -1;
    }

    char filepath[MAX_PATH_LEN];
    snprintf(filepath, sizeof(filepath), "%s/descriptions_%s.json", ASSETS_ROOMS_DIR, room_name);

    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        fprintf(stderr, "Failed to open JSON file: %s\n", filepath);
        return -1;
    }

    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    char *content = malloc(fsize + 1);
    if (!content) { fclose(fp); return -1; }
    fread(content, 1, fsize, fp);
    content[fsize] = '\0';
    fclose(fp);

    cJSON *root = cJSON_Parse(content);
    if (!root) {
        fprintf(stderr, "Failed to parse JSON: %s\n", cJSON_GetErrorPtr());
        free(content);
        return -1;
    }

    cJSON *items = cJSON_GetObjectItem(root, "items");
    if (!items || !cJSON_IsObject(items)) {
        fprintf(stderr, "Invalid JSON: missing 'items' object\n");
        cJSON_Delete(root); free(content);
        return -1;
    }

    cJSON *item = cJSON_GetObjectItem(items, item_name);
    if (!item || !cJSON_IsObject(item)) {
        fprintf(stderr, "Item '%s' not found in 'items'\n", item_name);
        cJSON_Delete(root); free(content);
        return -1;
    }

    modify_or_remove_param(item, paramToChange, value);

    // Write back
    fp = fopen(filepath, "w");
    if (!fp) {
        fprintf(stderr, "Failed to write JSON file: %s\n", filepath);
        cJSON_Delete(root); free(content);
        return -1;
    }

    char *output = cJSON_Print(root);
    fprintf(fp, "%s", output);
    free(output);
    fclose(fp);

    cJSON_Delete(root);
    free(content);
    return 0;
}