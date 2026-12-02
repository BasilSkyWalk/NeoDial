#pragma once

#include <stdio.h>

static int check_failures;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            printf("%s:%d: %s: expected %s\n", __FILE__, __LINE__, __func__, #condition);          \
            check_failures++;                                                                      \
        }                                                                                          \
    } while (0)

#define CHECK_EQUAL(expected, actual)                                                              \
    do {                                                                                           \
        long long check_expected = (long long)(expected);                                          \
        long long check_actual = (long long)(actual);                                              \
        if (check_expected != check_actual) {                                                      \
            printf("%s:%d: %s: %s: expected %lld, got %lld\n", __FILE__, __LINE__, __func__,       \
                   #actual, check_expected, check_actual);                                         \
            check_failures++;                                                                      \
        }                                                                                          \
    } while (0)

typedef void (*CheckCase)(void);

static inline int check_run(const CheckCase *cases, int count)
{
    for (int index = 0; index < count; index++) {
        cases[index]();
    }
    if (check_failures != 0) {
        printf("%d failure(s)\n", check_failures);
        return 1;
    }
    printf("%d case(s) passed\n", count);
    return 0;
}

#define CHECK_RUN(...)                                                                             \
    do {                                                                                           \
        static const CheckCase check_cases[] = {__VA_ARGS__};                                      \
        return check_run(check_cases, (int)(sizeof check_cases / sizeof check_cases[0]));          \
    } while (0)
