#include "WorstFitTest.h"

static uint8_t arena[1024] __attribute__((aligned(16)));
typedef struct {
    void (*write)(const char*);
    uint32_t passed;
    uint32_t failed;
    TestScreen screen;
} TestLog;

static char* decimal(uint32_t n, char digits[11]) {
    char* end = digits + 10;
    *end = 0;
    do {
        *--end = '0' + n % 10;
        n /= 10;
    } while (n);
    return end;
}

static void number(TestLog* log, TestStyle style, uint32_t n) {
    char digits[11];
    const char* value = decimal(n, digits);
    log->write(value);
    log->screen(style, value);
}

static void check(TestLog* log, const char* name, const char* caption, int ok) {
    if (ok) ++log->passed;
    else ++log->failed;
    log->write(ok ? "PASS " : "FAIL ");
    log->write(name);
    log->write("\n");
    TestStyle style = ok ? TEST_PASS : TEST_FAIL;
    log->screen(style, ok ? "[OK] " : "[СБОЙ] ");
    log->screen(style, caption);
    log->screen(style, "\n");
}

/* Live guards keep adjacent holes separate. Consume the last free interval
   before freeing the candidates so it cannot win the search. */
static int layout(IEcoMemoryManager1* mgr, IEcoMemoryAllocator1* mem,
                  const uint32_t* sizes, unsigned count, void** candidates) {
    ECOMEMORYMANAGER1STATUS status;
    unsigned i;
    if (mgr->pVTbl->Init(mgr, arena, sizeof(arena)) != 0) return 0;
    for (i = 0; i < count; ++i) {
        candidates[i] = mem->pVTbl->Alloc(mem, sizes[i]);
        if (!candidates[i] || !mem->pVTbl->Alloc(mem, 1)) return 0;
    }
    if (!mgr->pVTbl->get_Status(mgr, &status) || !status.freeSize) return 0;
    if (!mem->pVTbl->Alloc(mem, status.freeSize)) return 0;
    for (i = 0; i < count; ++i) mem->pVTbl->Free(mem, candidates[i]);
    return 1;
}

uint32_t runWorstFitTests(IEcoMemoryManager1* mgr, IEcoMemoryAllocator1* mem,
                          void (*writeText)(const char*), TestScreen screen) {
    static const uint32_t lecture[] = {8,22,20,14,10,24,32};
    static const uint32_t equal[] = {16,32,32};
    static const uint32_t exact[] = {24};
    TestLog log = {writeText, 0, 0, screen};
    TestStyle totalStyle;
    ECOMEMORYMANAGER1STATUS status;
    void* slots[7];
    void* result;
    void* a;
    void* b;
    uint32_t i;
    uint32_t sum = 0;
    uint32_t before;
    uint8_t* moved;
    screen(TEST_SECTION, "\n1. Выбор самого большого участка\n");
    screen(TEST_DETAIL, "   Свободные участки (байт): 8, 22, 20, 14, 10, 24, 32\n");
    if (!layout(mgr, mem, lecture, 7, slots)) goto setupFailed;
    for (i = 0; i < 7; ++i) sum += lecture[i];
    check(&log, "seven holes: 130 usable bytes", "В семи участках суммарно свободно 130 байт",
          mgr->pVTbl->get_Status(mgr,&status) && status.freeSize == sum);
    result = mem->pVTbl->Alloc(mem, 16);
    for (i = 0; i < 7 && result != slots[i]; ++i) { }
    log.write("request=16; returned slot=");
    screen(TEST_DETAIL, "   Запрос 16 байт. Выбран участок ");
    number(&log, TEST_DETAIL, i < 7 ? i + 1 : 0);
    log.write("; observed capacity=");
    screen(TEST_DETAIL, ", его размер ");
    number(&log, TEST_DETAIL, i < 7 ? lecture[i] : 0);
    screen(TEST_DETAIL, " байт\n");
    log.write(" bytes\n");
    check(&log, "lecture: slot 7 (32 bytes)", "Адрес совпал с началом седьмого участка", result == slots[6]);
    if (!layout(mgr, mem, equal, 3, slots)) goto setupFailed;
    check(&log, "equal maxima: first 32", "Из двух участков по 32 байта выбран первый",
          mem->pVTbl->Alloc(mem, 16) == slots[1]);
    screen(TEST_SECTION, "\n2. Отказ, точное попадание и повторная выдача\n");
    if (!layout(mgr, mem, exact, 1, slots)) goto setupFailed;
    check(&log, "25 bytes do not fit in 24", "При 24 свободных байтах запрос 25 байт дал отказ",
          mem->pVTbl->Alloc(mem, 25) == 0);
    a = mem->pVTbl->Alloc(mem, 24);
    check(&log, "exact fit after refusal", "После отказа запрос 24 байт занял весь участок", a == slots[0]);
    mem->pVTbl->Free(mem, a);
    check(&log, "free and reuse", "После Free тот же участок выдан снова", mem->pVTbl->Alloc(mem, 24) == slots[0]);

    screen(TEST_SECTION, "\n3. Выравнивание и слияние свободных участков\n");
    if (mgr->pVTbl->Init(mgr,arena,sizeof(arena)) || !mgr->pVTbl->get_Status(mgr,&status)) goto setupFailed;
    before = status.freeSize;
    a = mem->pVTbl->Alloc(mem, 9);
    b = mem->pVTbl->Alloc(mem, 27);
    check(&log, "odd requests: 16-byte alignment", "Для запросов 9 и 27 байт оба адреса кратны 16",
          a && b && !(((uint64_t)a | (uint64_t)b) & 15));
    mem->pVTbl->Free(mem,a);
    mem->pVTbl->Free(mem,b);
    check(&log, "coalesce both neighbours", "После слияния вся память доступна одним блоком", mgr->pVTbl->get_Status(mgr,&status) &&
          status.freeSize == before && status.usedBlocks == 0 && mem->pVTbl->Alloc(mem,before) == a);

    screen(TEST_SECTION, "\n4. Изменение размера блока (Realloc)\n");
    if (mgr->pVTbl->Init(mgr,arena,sizeof(arena))) goto setupFailed;
    a = mem->pVTbl->Alloc(mem, 7);
    if (!a) goto setupFailed;
    mem->pVTbl->Fill(mem,a,0x55,7);
    moved = mem->pVTbl->Realloc(mem,a,35);
    check(&log, "realloc preserves data and size", "Блок вырос с 7 до 35 байт, контрольные байты целы", moved && moved[0]==0x55 && moved[6]==0x55 &&
          mem->pVTbl->RetrieveSize(mem,moved)==35);
    check(&log, "failed growth preserves allocation", "После отказа на 2048 байт прежний блок сохранился",
          moved && !mem->pVTbl->Realloc(mem,moved,2048) &&
          mem->pVTbl->RetrieveSize(mem,moved)==35 && moved[6]==0x55);
    mem->pVTbl->Free(mem,moved);
    goto finish;
setupFailed:
    check(&log, "test arena setup", "Не удалось подготовить тестовую арену", 0);
finish:
    totalStyle = log.failed ? TEST_FAIL : TEST_TITLE;
    screen(totalStyle, "\nИтого: пройдено ");
    log.write("RESULT passed="); number(&log, totalStyle, log.passed);
    screen(totalStyle, ", ошибок ");
    log.write(" failed="); number(&log, totalStyle, log.failed);
    screen(totalStyle, "\n"); log.write("\n");
    return log.failed;
}
