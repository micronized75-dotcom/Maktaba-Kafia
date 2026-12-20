#pragma once
#include <xtl.h>
#include <d3d9.h>
#include <string>
#include <vector>

enum MainTab {
    TAB_SEARCH = 0, TAB_TAFSIR = 1, TAB_AQIDA = 2, TAB_HADITH = 3,
    TAB_FIQH = 4, TAB_SIRA = 5, TAB_SCIENCES = 6, TAB_WIKI = 7,
    TAB_NOTES = 8, TAB_COUNT = 9
};

bool InitUI();
void RenderUI();
void CloseUI();
bool IsVirtualKeyboardOpen();
void HandleUIInput(WORD buttons, WORD pressed, int* outRequestXboxKbd);
void ApplyExternalKeyboardText(const char* utf8Text);
