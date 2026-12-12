#ifndef ECO_WORST_FIT_H
#define ECO_WORST_FIT_H
#include "IEcoMemoryManager1.h"

typedef struct {
    uint8_t* begin;
    uint8_t* end;
} WorstFitHeap;

int16_t worstFitInit(WorstFitHeap* heap, void* region, uint32_t size);
void* worstFitAlloc(WorstFitHeap* heap, uint32_t size);
void worstFitFree(WorstFitHeap* heap, void* ptr);
uint32_t worstFitSize(WorstFitHeap* heap, void* ptr);
bool_t worstFitStatus(WorstFitHeap* heap, ECOMEMORYMANAGER1STATUS* status);
bool_t worstFitUsed(WorstFitHeap* heap, ECOMEMORYMANAGER1BLOCK* blocks, uint32_t* count);
#endif
