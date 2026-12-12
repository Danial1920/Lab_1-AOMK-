#ifndef WORST_FIT_TEST_H
#define WORST_FIT_TEST_H
#include "IEcoMemoryManager1.h"

typedef enum {
    TEST_TITLE, TEST_SECTION, TEST_DETAIL, TEST_PASS, TEST_FAIL
} TestStyle;

typedef void (*TestScreen)(TestStyle style, const char* text);

uint32_t runWorstFitTests(IEcoMemoryManager1* mgr, IEcoMemoryAllocator1* mem,
                          void (*writeText)(const char*), TestScreen screen);
#endif
