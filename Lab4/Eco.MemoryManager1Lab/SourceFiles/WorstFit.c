#include "WorstFit.h"

/* A header can follow an odd-sized payload. GCC emits safe accesses for
   this packed type with -mstrict-align. Returned payloads are 16-byte aligned. */
typedef struct __attribute__((packed)) {
    uint32_t span;       /* header to next header, or to the end of the arena */
    uint32_t requested;  /* zero marks a free block */
} Block;

static uint32_t overhead(const uint8_t* start) {
    uint64_t after = (uint64_t)start + sizeof(Block);
    return sizeof(Block) + ((0u - after) & 15u);
}

static uint8_t* payload(Block* block) {
    return (uint8_t*)block + overhead((uint8_t*)block);
}

static Block* nextBlock(const WorstFitHeap* heap, Block* block) {
    uint8_t* next = (uint8_t*)block + block->span;
    return next == heap->end ? 0 : (Block*)next;
}

int16_t worstFitInit(WorstFitHeap* heap, void* region, uint32_t size) {
    Block* first = (Block*)region;
    if (!region || size <= overhead(region) || (uint64_t)region + size < (uint64_t)region) {
        return -1;
    }
    heap->begin = (uint8_t*)region;
    heap->end = heap->begin + size;
    first->span = size;
    first->requested = 0;
    return 0;
}

void* worstFitAlloc(WorstFitHeap* heap, uint32_t size) {
    Block* block;
    Block* best = 0;
    uint32_t largest = 0;
    uint8_t* split;
    if (!size) return 0;
    for (block = (Block*)heap->begin; block; block = nextBlock(heap, block)) {
        uint32_t capacity = block->span - overhead((uint8_t*)block);
        if (!block->requested && capacity >= size && capacity > largest) {
            best = block;
            largest = capacity;
        }
    }
    if (!best) return 0;
    split = payload(best) + size;
    if (largest - size > overhead(split)) {
        Block* tail = (Block*)split;
        tail->span = largest - size;
        tail->requested = 0;
        best->span -= tail->span;
    }
    best->requested = size;
    return payload(best);
}

static Block* findUsed(WorstFitHeap* heap, void* ptr, Block** previous) {
    Block* block;
    Block* prev = 0;
    for (block = (Block*)heap->begin; block; block = nextBlock(heap, block)) {
        if (block->requested && payload(block) == ptr) {
            if (previous) *previous = prev;
            return block;
        }
        prev = block;
    }
    return 0;
}

void worstFitFree(WorstFitHeap* heap, void* ptr) {
    Block* prev = 0;
    Block* block = findUsed(heap, ptr, &prev);
    Block* next;
    if (!block) return;
    next = nextBlock(heap, block);
    block->requested = 0;
    if (next && !next->requested) block->span += next->span;
    if (prev && !prev->requested) prev->span += block->span;
}

uint32_t worstFitSize(WorstFitHeap* heap, void* ptr) {
    Block* block = findUsed(heap, ptr, 0);
    return block ? block->requested : 0;
}

bool_t worstFitStatus(WorstFitHeap* heap, ECOMEMORYMANAGER1STATUS* status) {
    Block* block;
    if (!heap->begin || !status) return 0;
    status->lowAddr = (uint32_t)(uint64_t)heap->begin;
    status->highAddr = (uint32_t)((uint64_t)heap->begin >> 32);
    status->totalSize = (uint32_t)(heap->end - heap->begin);
    status->usedBlocks = 0;
    status->freeSize = 0;
    for (block = (Block*)heap->begin; block; block = nextBlock(heap, block)) {
        if (block->requested) ++status->usedBlocks;
        else status->freeSize += block->span - overhead((uint8_t*)block);
    }
    return 1;
}

bool_t worstFitUsed(WorstFitHeap* heap, ECOMEMORYMANAGER1BLOCK* blocks, uint32_t* count) {
    Block* block;
    uint32_t used = 0;
    if (!heap->begin || !count) return 0;
    for (block = (Block*)heap->begin; block; block = nextBlock(heap, block)) {
        if (!block->requested) continue;
        if (blocks && used < *count) {
            uint64_t addr = (uint64_t)payload(block);
            blocks[used].lowAddr = (uint32_t)addr;
            blocks[used].highAddr = (uint32_t)(addr >> 32);
            blocks[used].size = block->requested;
        }
        ++used;
    }
    {
        bool_t fits = !blocks || *count >= used;
        *count = used;
        return fits;
    }
}
