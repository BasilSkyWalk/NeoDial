#pragma once

#include <stdint.h>

typedef struct PointerList {
    int count;
    int selected;
    int32_t position;
} PointerList;

void pointer_list_init(PointerList *list, int count, int selected);
void pointer_list_turn(PointerList *list, int steps);
void pointer_list_update(PointerList *list, uint32_t fraction);
int32_t pointer_list_offset(const PointerList *list, int index);
