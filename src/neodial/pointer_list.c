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

static void wrap_to(PointerList *list, int index, int arriving)
{
    list->selected = index;
    list->position = (index - arriving) * MOTION_ONE;
}

void pointer_list_turn(PointerList *list, int steps)
{
    int target = clamp_index(list->selected + steps, list->count);
    if (target != list->selected || steps == 0 || list->count < 2) {
        list->selected = target;
        return;
    }
    if (steps > 0) {
        wrap_to(list, 0, 1);
    } else {
        wrap_to(list, list->count - 1, -1);
    }
}

void pointer_list_update(PointerList *list, uint32_t fraction)
{
    list->position = motion_approach(list->position, list->selected * MOTION_ONE, fraction);
}

int32_t pointer_list_offset(const PointerList *list, int index)
{
    return index * MOTION_ONE - list->position;
}
