#include "check.h"
#include "neodial/motion.h"
#include "neodial/pointer_list.h"
#include "neodial/shelf.h"

static void a_list_starts_on_its_selection_inside_the_list(void)
{
    PointerList list;
    pointer_list_init(&list, 5, 9);
    CHECK_EQUAL(4, list.selected);
}

static void a_big_step_stops_at_the_end_before_wrapping(void)
{
    PointerList list;
    pointer_list_init(&list, 10, 7);
    pointer_list_turn(&list, 4);
    CHECK_EQUAL(9, list.selected);
    pointer_list_turn(&list, -20);
    CHECK_EQUAL(0, list.selected);
}

static void turning_on_from_the_last_row_wraps_to_the_first(void)
{
    PointerList list;
    pointer_list_init(&list, 5, 4);
    pointer_list_turn(&list, 1);
    CHECK_EQUAL(0, list.selected);
    CHECK_EQUAL(MOTION_ONE, pointer_list_offset(&list, 0));
}

static void turning_back_from_the_first_row_wraps_to_the_last(void)
{
    PointerList list;
    pointer_list_init(&list, 5, 0);
    pointer_list_turn(&list, -1);
    CHECK_EQUAL(4, list.selected);
    CHECK_EQUAL(-MOTION_ONE, pointer_list_offset(&list, 4));
}

static void a_single_row_does_not_wrap(void)
{
    PointerList list;
    pointer_list_init(&list, 1, 0);
    pointer_list_turn(&list, 1);
    CHECK_EQUAL(0, list.selected);
    CHECK_EQUAL(0, list.position);
}

static void a_list_eases_to_its_selection(void)
{
    PointerList list;
    pointer_list_init(&list, 10, 0);
    pointer_list_turn(&list, 2);
    pointer_list_update(&list, MOTION_FRACTION_ONE / 2);
    CHECK(list.position > 0 && list.position < 2 * MOTION_ONE);
    for (int frame = 0; frame < 60; frame++) {
        pointer_list_update(&list, motion_ease_fraction(16, false));
    }
    CHECK_EQUAL(2 * MOTION_ONE, list.position);
    CHECK_EQUAL(0, pointer_list_offset(&list, 2));
}

static void an_empty_list_has_nothing_to_select(void)
{
    PointerList list;
    pointer_list_init(&list, 0, 0);
    pointer_list_turn(&list, 1);
    CHECK_EQUAL(0, list.selected);
}

static void shelf_letters_come_from_the_first_letter(void)
{
    CHECK_EQUAL('A', shelf_letter_of("Afterglow"));
    CHECK_EQUAL('Z', shelf_letter_of("zero gravity"));
    CHECK_EQUAL('#', shelf_letter_of("1999"));
}

int main(void)
{
    CHECK_RUN(a_list_starts_on_its_selection_inside_the_list,
              a_big_step_stops_at_the_end_before_wrapping,
              turning_on_from_the_last_row_wraps_to_the_first,
              turning_back_from_the_first_row_wraps_to_the_last, a_single_row_does_not_wrap,
              a_list_eases_to_its_selection, an_empty_list_has_nothing_to_select,
              shelf_letters_come_from_the_first_letter);
}
