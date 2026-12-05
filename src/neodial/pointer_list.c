#include "neodial/pointer_list.h"

#include "neodial/motion.h"

static int clamp_index(int index, int count)
{
    if (index >= count) {
        index = count - 1;
    }
    return index < 0 ? 0 : index;
}

void pointer_list_init(PointerList *list, int count, int selected)
{
    *list = (PointerList){.count = count, .selected = clamp_index(selected, count)};
    list->position = list->selected * MOTION_ONE;
}

void pointer_list_turn(PointerList *list, int steps)
{
    list->selected = clamp_index(list->selected + steps, list->count);
}

void pointer_list_update(PointerList *list, uint32_t fraction)
{
    list->position = motion_approach(list->position, list->selected * MOTION_ONE, fraction);
}

int32_t pointer_list_offset(const PointerList *list, int index)
{
    return index * MOTION_ONE - list->position;
}
