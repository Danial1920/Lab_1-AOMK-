/*
 * <кодировка символов>
 *   Cyrillic (UTF-8 with signature) - Codepage 65001
 * </кодировка символов>
 *
 * <сводка>
 *   EcoVFB1
 * </сводка>
 *
 * <описание>
 *   Данный исходный файл является точкой входа
 * </описание>
 *
 * <автор>
 *   Copyright (c) 2018 Vladimir Bashev. All rights reserved.
 * </автор>
 *
 */


#include "IdEcoInterfaceBus1.h"
#include "IEcoInterfaceBus1MemExt.h"
#include "IdEcoMemoryManager1.h"
#include "IdEcoMemoryManager1Lab.h"
#include "IdEcoIPCCMailbox1.h"
#include "IdEcoVFB1.h"
#include "IEcoVBIOS1Video.h"
#include "WorstFitTest.h"

/* PL011 UART0 registers on BCM2837. */
#define UART_DATA (*(volatile uint32_t*)0x3f201000)
#define UART_FLAGS (*(volatile uint32_t*)0x3f201018)
#define UART_TX_FULL (1u << 5)
static void writeByte(uint8_t value) {
    while (UART_FLAGS & UART_TX_FULL) { }
    UART_DATA = value;
}

static void writeText(const char* line) {
    while (*line) {
        if (*line == '\n') writeByte('\r');
        writeByte((uint8_t)*line++);
    }
}

static uint8_t systemHeap[0x80000] __attribute__((aligned(16)));
static IEcoVBIOS1Video* video;

/* The VBIOS text font uses Windows-1251 glyph indices. */
static char_t nextGlyph(const uint8_t** position) {
    uint8_t first = *(*position)++;
    if (first < 0x80) return (char_t)first;
    if ((first == 0xD0 || first == 0xD1) && (**position & 0xC0) == 0x80) {
        uint8_t second = *(*position)++;
        uint16_t code = ((first & 0x1F) << 6) | (second & 0x3F);
        if (code >= 0x410 && code <= 0x44F) return (char_t)(0xC0 + code - 0x410);
        /* This firmware font lacks the two Yo glyphs; render Cyrillic E/e. */
        if (code == 0x401) return (char_t)0xC5;
        if (code == 0x451) return (char_t)0xE5;
    }
    return '?';
}

static void writeScreen(TestStyle style, const char* text) {
    static const uint8_t colors[] = {
        [TEST_TITLE] = CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_CYAN,
        [TEST_SECTION] = CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW,
        [TEST_DETAIL] = CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_GRAY,
        [TEST_PASS] = CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_GREEN,
        [TEST_FAIL] = CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_RED
    };
    static char_t line[78];
    static uint8_t row = 1, length;
    const uint8_t* cursor = (const uint8_t*)text;
    if (!video) return;
    while (*cursor) {
        char_t glyph = nextGlyph(&cursor);
        if (glyph == '\n') {
            if (row == 30) {
                video->pVTbl->ScrollActivePageUp(video, 1, 0, 0, 0, 79, 29);
                --row;
            }
            if (length)
                video->pVTbl->WriteString(video, 0, 0, 1, row, colors[style], line, length);
            ++row;
            length = 0;
        }
        else if (length < sizeof(line)) line[length++] = glyph;
    }
}

static int runClient(void) {
    IEcoInterfaceBus1* bus = 0;
    IEcoInterfaceBus1MemExt* ext = 0;
    IEcoMemoryManager1* system = 0;
    IEcoMemoryManager1* lab = 0;
    IEcoMemoryAllocator1* mem = 0;
    IEcoVFB1* framebuffer = 0;
    /* The BCM283x implementation can leave the supplied mode untouched. */
    ECO_VFB_1_SCREEN_MODE mode = {.Width = 640, .Height = 480};
    IEcoComponentFactory* factory = GetIEcoComponentFactoryPtr_00000000000000000000000042757331;
    const char* stage = "interface bus";
    int result = -1;
    if (factory->pVTbl->Alloc(factory,0,0,&IID_IEcoInterfaceBus1,(void**)&bus) || !bus) goto done;
    stage = "component registration";
    if (bus->pVTbl->RegisterComponent(bus,&CID_EcoMemoryManager1,
        (IEcoUnknown*)GetIEcoComponentFactoryPtr_0000000000000000000000004D656D31)) goto done;
    if (bus->pVTbl->RegisterComponent(bus,&CID_EcoMemoryManager1Lab,
        (IEcoUnknown*)GetIEcoComponentFactoryPtr_81589BFED0B84B1194524BEE623E1838)) goto done;
    if (bus->pVTbl->RegisterComponent(bus,&CID_EcoIPCCMailbox1,
        (IEcoUnknown*)GetIEcoComponentFactoryPtr_F10BC39A4F2143CF8A1E104650A2C302)) goto done;
    stage = "system memory";
    if (bus->pVTbl->QueryInterface(bus,&IID_IEcoInterfaceBus1MemExt,(void**)&ext) || !ext) goto done;
    ext->pVTbl->set_Manager(ext,&CID_EcoMemoryManager1);
    ext->pVTbl->set_ExpandPool(ext,1);
    if (bus->pVTbl->QueryComponent(bus,&CID_EcoMemoryManager1,0,&IID_IEcoMemoryManager1,
                                   (void**)&system) || !system) goto done;
    if (system->pVTbl->Init(system,systemHeap,sizeof(systemHeap))) goto done;
    stage = "framebuffer registration";
    if (bus->pVTbl->RegisterComponent(bus, &CID_EcoVFB1,
        (IEcoUnknown*)GetIEcoComponentFactoryPtr_939B1DCDB6404F7D9C072291AF252188)) goto done;
    stage = "framebuffer interface";
    if (bus->pVTbl->QueryComponent(bus, &CID_EcoVFB1, 0, &IID_IEcoVFB1,
                                   (void**)&framebuffer) || !framebuffer) goto done;
    stage = "framebuffer mode";
    if (framebuffer->pVTbl->get_Mode(framebuffer, &mode)) goto done;
    stage = "framebuffer creation";
    if (framebuffer->pVTbl->Create(framebuffer, 0, 0, mode.Width, mode.Height)) goto done;
    stage = "video interface";
    if (framebuffer->pVTbl->QueryInterface(framebuffer, &IID_IEcoVBIOS1Video,
                                          (void**)&video) || !video) goto done;
    writeScreen(TEST_TITLE, "Эко ОС / Raspberry Pi 3B / Задание 13\n");
    writeScreen(TEST_TITLE, "Тесты менеджера памяти Eco.MemoryManager1Lab: Worst Fit\n");
    stage = "Worst Fit manager";
    if (bus->pVTbl->QueryComponent(bus,&CID_EcoMemoryManager1Lab,0,&IID_IEcoMemoryManager1,
                                   (void**)&lab) || !lab) goto done;
    stage = "allocator interface";
    if (lab->pVTbl->QueryInterface(lab,&IID_IEcoMemoryAllocator1,(void**)&mem) || !mem) goto done;
    result = runWorstFitTests(lab, mem, writeText, writeScreen);
done:
    if (result < 0) {
        writeText("SETUP FAILED: "); writeText(stage); writeText("\n");
        writeScreen(TEST_FAIL, "[СБОЙ] Подготовка к тестам: ");
        writeScreen(TEST_FAIL, stage); writeScreen(TEST_FAIL, "\n");
    }
    if (mem) mem->pVTbl->Release(mem);
    if (lab) lab->pVTbl->Release(lab);
    if (video) { video->pVTbl->Release(video); video = 0; }
    if (framebuffer) framebuffer->pVTbl->Release(framebuffer);
    if (system) system->pVTbl->Release(system);
    if (ext) ext->pVTbl->Release(ext);
    if (bus) bus->pVTbl->Release(bus);
    return result;
}

int16_t EcoMain(IEcoUnknown* unused) {
    (void)unused;
    writeText("EcoOS / Raspberry Pi 3B / Worst Fit #13\n");
    writeText(runClient() == 0 ? "UNITTEST COMPLETE\n" : "UNITTEST FAILED\n");
    for (;;) __asm__ volatile ("wfe");
}
