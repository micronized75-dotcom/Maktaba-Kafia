#include "ui.h"
#include "bg_hd.h"
#include "font.h"
#include "maktaba_db.h"
#include <stdio.h>
#include <string.h>

static IDirect3D9* g_pD3D = NULL;
static IDirect3DDevice9* g_pd3dDevice = NULL;
static int g_activeTab = TAB_SEARCH, g_themeId = 0;

static std::string g_searchQuery = "", g_didYouMean = "";
static int g_searchFilterCat = CAT_ALL, g_searchCursor = 0;
static std::vector<SearchHit> g_searchResults;

static int g_surah = 2, g_ayah = 255, g_selectedTafsir = 0;

static std::vector<SearchHit> g_listItems;
static std::vector<ScholarEntry> g_scholarsList;
static int g_listCursor = 0, g_scholarCursor = 0, g_scienceLevel = 0;
static bool g_readingFull = false;
static SearchHit g_currentBookHit;

static std::vector<std::string> g_notes;
static int g_noteCursor = 0;

static bool g_kbdOpen = false, g_kbdFrench = false;
static int g_kbdTarget = 0, g_kbdRow = 0, g_kbdCol = 0;
static std::string g_kbdBuffer = "", g_toastMsg = "";
static DWORD g_toastUntil = 0;

static const char* g_arRows[3][12] = {
    {"\xD8\xB6","\xD8\xB5","\xD8\xAB","\xD9\x82","\xD9\x81","\xD8\xBA","\xD8\xB9","\xD9\x87","\xD8\xAE","\xD8\xAD","\xD8\xAC","\xD8\xAF"},
    {"\xD8\xB4","\xD8\xB3","\xD9\x8A","\xD8\xA8","\xD9\x84","\xD8\xA7","\xD8\xAA","\xD9\x86","\xD9\x85","\xD9\x83","\xD8\xB7","\xD8\xB0"},
    {"\xD8\xA6","\xD8\xA1","\xD8\xA4","\xD8\xB1","\xD9\x84\xD8\xA7","\xD9\x89","\xD8\xA9","\xD9\x88","\xD8\xB2","\xD8\xB8","\xD8\xA3","\xD8\xA5"}
};
static const char* g_frRows[3][12] = {
    {"A","Z","E","R","T","Y","U","I","O","P","-","'"},
    {"Q","S","D","F","G","H","J","K","L","M","0","1"},
    {"W","X","C","V","B","N","2","3","4","5","6","7"}
};

static void ShowToast(const char* msg) { g_toastMsg = msg; g_toastUntil = GetTickCount() + 3500; }
static void FillRect(int x1, int y1, int x2, int y2, D3DCOLOR col) { if (x2 > x1 && y2 > y1) { D3DRECT r = { x1, y1, x2, y2 }; g_pd3dDevice->Clear(1, &r, D3DCLEAR_TARGET, col, 1.0f, 0); } }
static void DrawBoxBorder(int x1, int y1, int x2, int y2, int t, D3DCOLOR col) { FillRect(x1, y1, x2, y1 + t, col); FillRect(x1, y2 - t, x2, y2, col); FillRect(x1, y1, x1 + t, y2, col); FillRect(x2 - t, y1, x2, y2, col); }

static void DrawSmartText(int x, int y, int maxW, int scale, D3DCOLOR col, const std::string& text) {
    if (ContainsArabicUTF8(text.c_str())) {
        int w = MeasureText360Width(scale, text.c_str());
        int rx = x + maxW - w; if (rx < x) rx = x;
        DrawText360(g_pd3dDevice, rx, y, scale, col, text.c_str());
    } else DrawText360(g_pd3dDevice, x, y, scale, col, text.c_str());
}

static void DrawWrappedSmartText(int x, int y, int maxW, int scale, D3DCOLOR col, const std::string& text, int maxLines) {
    int lh = 11 * scale, cw = (ContainsArabicUTF8(text.c_str()) ? 8 : 6) * scale, cpl = maxW / cw;
    if (cpl < 10) cpl = 10;
    size_t pos = 0; int lc = 0;
    while (pos < text.size() && lc < maxLines) {
        size_t len = (size_t)cpl;
        if (pos + len < text.size()) { size_t sp = text.rfind(' ', pos + len); if (sp != std::string::npos && sp > pos) len = sp - pos; }
        else len = text.size() - pos;
        DrawSmartText(x, y + lc * lh, maxW, scale, col, text.substr(pos, len));
        pos += len; while (pos < text.size() && text[pos] == ' ') pos++;
        lc++;
    }
}

static std::string g_cachedBmpName = "";
static int g_cachedBmpW = 0, g_cachedBmpH = 0;
static unsigned int* g_cachedBmpPixels = NULL;

static void DrawWikiBmp(int dstX, int dstY, const std::string& imgName) {
    if (imgName.empty()) return;
    if (g_cachedBmpName != imgName) {
        if (g_cachedBmpPixels) { free(g_cachedBmpPixels); g_cachedBmpPixels = NULL; }
        g_cachedBmpName = imgName; g_cachedBmpW = 0; g_cachedBmpH = 0;
        char path[256]; sprintf_s(path, "game:\\Wiki\\Images\\%s", imgName.c_str());
        FILE* f = NULL;
        if (fopen_s(&f, path, "rb") == 0 && f) {
            unsigned char hdr[54];
            if (fread(hdr, 1, 54, f) == 54 && hdr[0] == 'B' && hdr[1] == 'M') {
                int w = *(int*)&hdr[18], h = *(int*)&hdr[22], bpp = *(short*)&hdr[28];
                if (w > 0 && w <= 480 && h > 0 && h <= 360 && bpp == 24) {
                    int rowPad = (w * 3 + 3) & ~3;
                    unsigned char* raw = (unsigned char*)malloc(rowPad * h);
                    g_cachedBmpPixels = (unsigned int*)malloc(w * h * sizeof(unsigned int));
                    if (raw && g_cachedBmpPixels) {
                        fseek(f, *(int*)&hdr[10], SEEK_SET);
                        fread(raw, 1, rowPad * h, f);
                        for (int y = 0; y < h; ++y) {
                            unsigned char* src = raw + (h - 1 - y) * rowPad;
                            for (int x = 0; x < w; ++x)
                                g_cachedBmpPixels[y * w + x] = D3DCOLOR_XRGB(src[x*3+2], src[x*3+1], src[x*3]);
                        }
                        g_cachedBmpW = w; g_cachedBmpH = h;
                    }
                    if (raw) free(raw);
                }
            }
            fclose(f);
        }
    }
    if (!g_cachedBmpPixels || g_cachedBmpW <= 0 || g_cachedBmpH <= 0) return;
    FillRect(dstX - 4, dstY - 4, dstX + g_cachedBmpW + 4, dstY + g_cachedBmpH + 4, D3DCOLOR_XRGB(212, 175, 55));
    for (int y = 0; y < g_cachedBmpH; ++y) {
        int x = 0;
        while (x < g_cachedBmpW) {
            unsigned int col = g_cachedBmpPixels[y * g_cachedBmpW + x];
            int run = 1;
            while (x + run < g_cachedBmpW && g_cachedBmpPixels[y * g_cachedBmpW + x + run] == col) run++;
            D3DRECT r = { dstX + x, dstY + y, dstX + x + run, dstY + y + 1 };
            g_pd3dDevice->Clear(1, &r, D3DCLEAR_TARGET, col, 1.0f, 0);
            x += run;
        }
    }
}

static void RefreshTabContent() {
    g_readingFull = false; g_scienceLevel = 0;
    if (g_activeTab == TAB_SEARCH) { g_searchResults = SearchMaktaba(g_searchQuery, g_searchFilterCat, g_didYouMean); g_searchCursor = 0; }
    else if (g_activeTab == TAB_AQIDA)  { g_listItems = GetBooksByCategory(CAT_AQIDA); g_listCursor = 0; }
    else if (g_activeTab == TAB_HADITH) { g_listItems = GetBooksByCategory(CAT_HADITH); g_listCursor = 0; }
    else if (g_activeTab == TAB_FIQH)   { g_listItems = GetBooksByCategory(CAT_FIQH); g_listCursor = 0; }
    else if (g_activeTab == TAB_SIRA)   { g_listItems = GetBooksByCategory(CAT_SIRA); g_listCursor = 0; }
    else if (g_activeTab == TAB_SCIENCES) { g_scholarsList = GetScienceScholars(); g_scholarCursor = 0; }
    else if (g_activeTab == TAB_WIKI)   { g_listItems = GetWikiEntries(); g_listCursor = 0; }
    else if (g_activeTab == TAB_NOTES)  { g_notes = LoadUserNotes(); g_noteCursor = 0; }
}

bool InitUI() {
    g_pD3D = Direct3DCreate9(D3D_SDK_VERSION); if (!g_pD3D) return false;
    D3DPRESENT_PARAMETERS d3dpp; ZeroMemory(&d3dpp, sizeof(d3dpp));
    d3dpp.BackBufferWidth = 1280; d3dpp.BackBufferHeight = 720; d3dpp.BackBufferFormat = D3DFMT_A8R8G8B8;
    d3dpp.BackBufferCount = 1; d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    if (FAILED(g_pD3D->CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3dpp, &g_pd3dDevice))) return false;
    InitBgHD(g_pd3dDevice); InitMaktabaDB(); RefreshTabContent(); return true;
}

bool IsVirtualKeyboardOpen() { return g_kbdOpen; }

void ApplyExternalKeyboardText(const char* utf8Text) {
    if (!utf8Text) return;
    if (g_kbdTarget == 0) { g_searchQuery = utf8Text; g_activeTab = TAB_SEARCH; RefreshTabContent(); }
    else { AppendUserNote(utf8Text); g_notes = LoadUserNotes(); ShowToast("\xD8\xAA\xD9\x85 \xD8\xA7\xD9\x84\xD8\xAD\xD9\x81\xD8\xB8"); }
    g_kbdOpen = false;
}

void HandleUIInput(WORD buttons, WORD pressed, int* outRequestXboxKbd) {
    if (outRequestXboxKbd) *outRequestXboxKbd = 0;
    if (g_kbdOpen) {
        if (pressed & XINPUT_GAMEPAD_B) { g_kbdOpen = false; return; }
        if (pressed & XINPUT_GAMEPAD_DPAD_UP)    g_kbdRow = (g_kbdRow + 2) % 3;
        if (pressed & XINPUT_GAMEPAD_DPAD_DOWN)  g_kbdRow = (g_kbdRow + 1) % 3;
        if (pressed & XINPUT_GAMEPAD_DPAD_LEFT)  g_kbdCol = (g_kbdCol + 11) % 12;
        if (pressed & XINPUT_GAMEPAD_DPAD_RIGHT) g_kbdCol = (g_kbdCol + 1) % 12;
        if (pressed & XINPUT_GAMEPAD_Y) g_kbdFrench = !g_kbdFrench;
        if (pressed & XINPUT_GAMEPAD_X) {
            while (!g_kbdBuffer.empty() && ((unsigned char)g_kbdBuffer.back() & 0xC0) == 0x80) g_kbdBuffer.pop_back();
            if (!g_kbdBuffer.empty()) g_kbdBuffer.pop_back();
        }
        if (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) g_kbdBuffer += " ";
        if (pressed & XINPUT_GAMEPAD_A) g_kbdBuffer += g_kbdFrench ? g_frRows[g_kbdRow][g_kbdCol] : g_arRows[g_kbdRow][g_kbdCol];
        if (pressed & XINPUT_GAMEPAD_START) ApplyExternalKeyboardText(g_kbdBuffer.c_str());
        return;
    }

    if (pressed & XINPUT_GAMEPAD_LEFT_SHOULDER)  { g_activeTab = (g_activeTab + TAB_COUNT - 1) % TAB_COUNT; RefreshTabContent(); return; }
    if (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) { g_activeTab = (g_activeTab + 1) % TAB_COUNT; RefreshTabContent(); return; }
    if (pressed & XINPUT_GAMEPAD_Y) { g_kbdTarget = (g_activeTab == TAB_NOTES) ? 1 : 0; g_kbdBuffer = (g_kbdTarget == 0) ? g_searchQuery : ""; g_kbdOpen = true; return; }
    if (g_activeTab == TAB_SEARCH && (pressed & XINPUT_GAMEPAD_X) && !g_didYouMean.empty()) { g_searchQuery = g_didYouMean; RefreshTabContent(); return; }

    if (pressed & XINPUT_GAMEPAD_BACK) {
        if (g_activeTab == TAB_TAFSIR) { std::vector<TafsirSource> ts = GetAvailableTafsirs(); AppendUserNote(GetAyahRefLabel(g_surah, g_ayah) + " - " + ts[g_selectedTafsir].arabicName); ShowToast("\xD8\xAA\xD9\x85 \xD8\xA7\xD9\x84\xD8\xAD\xD9\x81\xD8\xB8 \xD9\x81\xD9\x8A \xD8\xA7\xD9\x84\xD9\x85\xD9\x81\xD9\x83\xD8\xB1\xD8\xA9"); }
        else if (g_readingFull) { AppendUserNote(g_currentBookHit.bookTitle + " - " + g_currentBookHit.reference); ShowToast("\xD8\xAA\xD9\x85 \xD8\xA7\xD9\x84\xD8\xAD\xD9\x81\xD8\xB8 \xD9\x81\xD9\x8A \xD8\xA7\xD9\x84\xD9\x85\xD9\x81\xD9\x83\xD8\xB1\xD8\xA9"); }
        else { g_activeTab = TAB_NOTES; RefreshTabContent(); }
        return;
    }

    if (g_activeTab == TAB_TAFSIR) {
        std::vector<TafsirSource> ts = GetAvailableTafsirs();
        if (pressed & XINPUT_GAMEPAD_DPAD_LEFT)  g_selectedTafsir = (g_selectedTafsir + (int)ts.size() - 1) % (int)ts.size();
        if (pressed & XINPUT_GAMEPAD_DPAD_RIGHT) g_selectedTafsir = (g_selectedTafsir + 1) % (int)ts.size();
        if (pressed & XINPUT_GAMEPAD_DPAD_DOWN)  NextAyah(g_surah, g_ayah);
        if (pressed & XINPUT_GAMEPAD_DPAD_UP)    PrevAyah(g_surah, g_ayah);
        return;
    }

    if (g_activeTab == TAB_SEARCH) {
        if (pressed & XINPUT_GAMEPAD_DPAD_RIGHT) { g_searchFilterCat = (g_searchFilterCat + 1) % 8; RefreshTabContent(); }
        if (pressed & XINPUT_GAMEPAD_DPAD_LEFT)  { g_searchFilterCat = (g_searchFilterCat + 7) % 8; RefreshTabContent(); }
        if (!g_searchResults.empty()) {
            if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_searchCursor = (g_searchCursor + 1) % (int)g_searchResults.size();
            if (pressed & XINPUT_GAMEPAD_DPAD_UP)   g_searchCursor = (g_searchCursor + (int)g_searchResults.size() - 1) % (int)g_searchResults.size();
            if (pressed & XINPUT_GAMEPAD_A) { g_currentBookHit = g_searchResults[g_searchCursor]; g_currentBookHit.fullText = ResolveHitFullText(g_currentBookHit); g_readingFull = true; }
            if ((pressed & XINPUT_GAMEPAD_B) && g_readingFull) g_readingFull = false;
        }
        return;
    }

    if (g_activeTab == TAB_SCIENCES) {
        if (g_scienceLevel == 0 && !g_scholarsList.empty()) {
            if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_scholarCursor = (g_scholarCursor + 1) % (int)g_scholarsList.size();
            if (pressed & XINPUT_GAMEPAD_DPAD_UP)   g_scholarCursor = (g_scholarCursor + (int)g_scholarsList.size() - 1) % (int)g_scholarsList.size();
            if (pressed & XINPUT_GAMEPAD_A) { g_listItems = g_scholarsList[g_scholarCursor].books; g_listCursor = 0; g_scienceLevel = 1; }
        } else if (g_scienceLevel == 1 && !g_listItems.empty()) {
            if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_listCursor = (g_listCursor + 1) % (int)g_listItems.size();
            if (pressed & XINPUT_GAMEPAD_DPAD_UP)   g_listCursor = (g_listCursor + (int)g_listItems.size() - 1) % (int)g_listItems.size();
            if (pressed & XINPUT_GAMEPAD_A) { g_currentBookHit = g_listItems[g_listCursor]; if (g_currentBookHit.fullText.empty()) g_currentBookHit.fullText = ResolveHitFullText(g_currentBookHit); g_scienceLevel = 2; g_readingFull = true; }
            if (pressed & XINPUT_GAMEPAD_B) g_scienceLevel = 0;
        } else if (g_scienceLevel == 2 && (pressed & XINPUT_GAMEPAD_B)) { g_scienceLevel = 1; g_readingFull = false; }
        return;
    }

    if ((g_activeTab >= TAB_AQIDA && g_activeTab <= TAB_SIRA) || g_activeTab == TAB_WIKI) {
        if (!g_listItems.empty()) {
            if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_listCursor = (g_listCursor + 1) % (int)g_listItems.size();
            if (pressed & XINPUT_GAMEPAD_DPAD_UP)   g_listCursor = (g_listCursor + (int)g_listItems.size() - 1) % (int)g_listItems.size();
            if (pressed & XINPUT_GAMEPAD_A) { if (!g_readingFull) { g_currentBookHit = g_listItems[g_listCursor]; if (g_currentBookHit.fullText.empty()) g_currentBookHit.fullText = ResolveHitFullText(g_currentBookHit); g_readingFull = true; } else g_readingFull = false; }
            if ((pressed & XINPUT_GAMEPAD_B) && g_readingFull) g_readingFull = false;
        }
        return;
    }

    if (g_activeTab == TAB_NOTES) {
        if (pressed & XINPUT_GAMEPAD_A) { g_kbdTarget = 1; g_kbdBuffer = ""; g_kbdOpen = true; }
        if (pressed & XINPUT_GAMEPAD_X) { ClearUserNotes(); g_notes.clear(); ShowToast("\xD8\xAA\xD9\x85 \xD9\x85\xD8\xB3\xD8\xAD \xD8\xA7\xD9\x84\xD9\x85\xD9\x81\xD9\x83\xD8\xB1\xD8\xA9"); }
        if (!g_notes.empty()) {
            if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) g_noteCursor = (g_noteCursor + 1) % (int)g_notes.size();
            if (pressed & XINPUT_GAMEPAD_DPAD_UP)   g_noteCursor = (g_noteCursor + (int)g_notes.size() - 1) % (int)g_notes.size();
        }
    }
}

void RenderUI() {
    if (!g_pd3dDevice) return;
    g_pd3dDevice->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(11, 24, 20), 1.0f, 0);
    g_pd3dDevice->BeginScene(); RenderBgHD(g_pd3dDevice, g_themeId);
    D3DCOLOR cDark = D3DCOLOR_XRGB(9,52,43), cPanel = D3DCOLOR_XRGB(14,78,64), cSel = D3DCOLOR_XRGB(24,128,104);
    D3DCOLOR cGold = D3DCOLOR_XRGB(212,175,55), cGoldB = D3DCOLOR_XRGB(248,212,72), cWhite = D3DCOLOR_XRGB(245,245,240), cCream = D3DCOLOR_XRGB(246,232,208);

    FillRect(24, 14, 1256, 96, cDark); DrawBoxBorder(24, 14, 1256, 96, 2, cGold);
    DrawText360(g_pd3dDevice, 530, 20, 2, cGoldB, "\xD8\xA7\xD9\x84\xD9\x85\xD9\x83\xD8\xAA\xD8\xA8\xD8\xA9 \xD8\xA7\xD9\x84\xD9\x83\xD8\xA7\xD9\x81\xD9\x8A\xD8\xA9");
    DrawText360(g_pd3dDevice, 36, 24, 2, cGold, "[LB]"); DrawText360(g_pd3dDevice, 1192, 24, 2, cGold, "[RB]");

    const char* tabAr[TAB_COUNT] = {
        "\xD8\xA7\xD9\x84\xD8\xA8\xD8\xAD\xD8\xAB", "\xD8\xA7\xD9\x84\xD8\xAA\xD9\x81\xD8\xB3\xD9\x8A\xD8\xB1", "\xD8\xA7\xD9\x84\xD8\xB9\xD9\x82\xD9\x8A\xD8\xAF\xD8\xA9",
        "\xD8\xA7\xD9\x84\xD8\xAD\xD8\xAF\xD9\x8A\xD8\xAB", "\xD8\xA7\xD9\x84\xD9\x81\xD9\x82\xD9\x87", "\xD8\xA7\xD9\x84\xD8\xB3\xD9\x8A\xD8\xB1\xD8\xA9",
        "\xD8\xB9\xD9\x84\xD9\x88\xD9\x85 \xD8\xA3\xD8\xAE\xD8\xB1\xD9\x89", "\xD8\xA7\xD9\x84\xD9\x85\xD9\x88\xD8\xB3\xD9\x88\xD8\xB9\xD8\xA9", "\xD8\xA7\xD9\x84\xD9\x85\xD9\x81\xD9\x83\xD8\xB1\xD8\xA9"
    };
    int tabW = 134;
    for (int i = 0; i < TAB_COUNT; ++i) {
        int tx = 1244 - (i + 1) * tabW; bool active = (g_activeTab == i);
        if (active) { FillRect(tx, 52, tx + tabW - 4, 88, cSel); DrawBoxBorder(tx, 52, tx + tabW - 4, 88, 2, cGoldB); }
        int tw = MeasureText360Width(2, tabAr[i]);
        DrawText360(g_pd3dDevice, tx + (tabW - tw) / 2, 62, 2, active ? cGoldB : cWhite, tabAr[i]);
    }
    if (g_activeTab == TAB_SEARCH) {
        FillRect(40, 108, 1240, 162, cPanel); DrawBoxBorder(40, 108, 1240, 162, 2, cGoldB);
        DrawSmartText(56, 126, 1168, 2, cGoldB, g_searchQuery.empty() ? "\xD8\xA7\xD8\xB6\xD8\xBA\xD8\xB7 [Y] \xD9\x84\xD9\x83\xD8\xAA\xD8\xA7\xD8\xA8\xD8\xA9 \xD9\x83\xD9\x84\xD9\x85\xD8\xA7\xD8\xAA \xD8\xA7\xD9\x84\xD8\xA8\xD8\xAD\xD8\xAB" : g_searchQuery);
        if (!g_didYouMean.empty()) DrawSmartText(56, 126, 560, 2, cGoldB, "\xD9\x87\xD9\x84 \xD8\xAA\xD9\x82\xD8\xB5\xD8\xAF [X] : " + g_didYouMean);
        const char* fAr[8] = { "\xD8\xA7\xD9\x84\xD9\x83\xD9\x84", "\xD8\xA7\xD9\x84\xD8\xAA\xD9\x81\xD8\xB3\xD9\x8A\xD8\xB1", "\xD8\xA7\xD9\x84\xD8\xB9\xD9\x82\xD9\x8A\xD8\xAF\xD8\xA9", "\xD8\xA7\xD9\x84\xD8\xAD\xD8\xAF\xD9\x8A\xD8\xAB", "\xD8\xA7\xD9\x84\xD9\x81\xD9\x82\xD9\x87", "\xD8\xA7\xD9\x84\xD8\xB3\xD9\x8A\xD8\xB1\xD8\xA9", "\xD8\xB9\xD9\x84\xD9\x88\xD9\x85 \xD8\xA3\xD8\xAE\xD8\xB1\xD9\x89", "\xD8\xA7\xD9\x84\xD9\x85\xD9\x88\xD8\xB3\xD9\x88\xD8\xB9\xD8\xA9" };
        for (int f = 0; f < 8; ++f) {
            int fx = 1240 - (f + 1) * 150; bool fSel = (g_searchFilterCat == f);
            FillRect(fx + 4, 170, fx + 148, 202, fSel ? cSel : cDark); DrawBoxBorder(fx + 4, 170, fx + 148, 202, 1, fSel ? cGoldB : cGold);
            DrawText360(g_pd3dDevice, fx + 4 + (144 - MeasureText360Width(2, fAr[f])) / 2, 179, 2, fSel ? cGoldB : cWhite, fAr[f]);
        }
        FillRect(40, 212, 540, 650, cPanel); DrawBoxBorder(40, 212, 540, 650, 2, cGold);
        if (!g_searchResults.empty()) {
            const SearchHit& cur = g_searchResults[g_searchCursor];
            DrawSmartText(56, 226, 468, 2, cGoldB, cur.bookTitle); DrawSmartText(56, 254, 468, 2, cCream, cur.reference);
            DrawWrappedSmartText(56, 294, 468, 2, cWhite, cur.fullText, 13);
        }
        FillRect(556, 212, 1240, 650, cDark); DrawBoxBorder(556, 212, 1240, 650, 2, cGold);
        int sStart = (g_searchCursor >= 6) ? (g_searchCursor - 5) : 0;
        for (int row = 0; row < 6 && (sStart + row) < (int)g_searchResults.size(); ++row) {
            size_t i = (size_t)(sStart + row);
            int ry = 228 + row * 68; bool isSel = ((int)i == g_searchCursor);
            FillRect(570, ry, 1226, ry + 58, isSel ? cSel : cPanel); if (isSel) DrawBoxBorder(570, ry, 1226, ry + 58, 2, cGoldB);
            DrawSmartText(584, ry + 8, 628, 2, isSel ? cGoldB : cWhite, g_searchResults[i].bookTitle);
            DrawSmartText(584, ry + 32, 628, 2, cCream, g_searchResults[i].reference);
        }
    } else if (g_activeTab == TAB_TAFSIR) {
        std::vector<TafsirSource> ts = GetAvailableTafsirs();
        FillRect(40, 106, 1240, 154, cDark); DrawBoxBorder(40, 106, 1240, 154, 2, cGoldB);
        for (size_t i = 0; i < ts.size(); ++i) {
            int bx = 1224 - ((int)i + 1) * 285; bool sel = ((int)i == g_selectedTafsir);
            FillRect(bx, 112, bx + 275, 148, sel ? cSel : cPanel); DrawBoxBorder(bx, 112, bx + 275, 148, 2, sel ? cGoldB : cGold);
            DrawText360(g_pd3dDevice, bx + (275 - MeasureText360Width(2, ts[i].arabicName.c_str())) / 2, 122, 2, sel ? cGoldB : cWhite, ts[i].arabicName.c_str());
        }
        FillRect(40, 166, 1240, 275, cPanel); DrawBoxBorder(40, 166, 1240, 275, 2, cGold);
        DrawSmartText(60, 178, 1150, 2, cGoldB, GetAyahRefLabel(g_surah, g_ayah));
        std::string aAr = GetAyahArabicText(g_surah, g_ayah);
        DrawText360(g_pd3dDevice, 1210 - MeasureText360Width(3, aAr.c_str()), 214, 3, cWhite, aAr.c_str());
        FillRect(40, 288, 1240, 650, cDark); DrawBoxBorder(40, 288, 1240, 650, 2, cGoldB);
        DrawWrappedSmartText(64, 312, 1140, 2, cCream, GetTafsirForAyah(g_selectedTafsir, g_surah, g_ayah), 13);
    }
    else if (g_activeTab == TAB_SCIENCES) {
        FillRect(40, 108, 1240, 650, cDark); DrawBoxBorder(40, 108, 1240, 650, 2, cGold);
        if (g_scienceLevel == 0) {
            DrawSmartText(60, 122, 1150, 2, cGoldB, "\xD8\xA7\xD9\x84\xD8\xB9\xD9\x84\xD9\x85\xD8\xA7\xD8\xA1 \xD9\x88\xD8\xA7\xD9\x84\xD9\x85\xD8\xA4\xD9\x84\xD9\x81\xD9\x88\xD9\x86");
            for (size_t i = 0; i < g_scholarsList.size() && i < 8; ++i) {
                int iy = 160 + (int)i * 58; bool sel = ((int)i == g_scholarCursor);
                FillRect(56, iy, 1224, iy + 50, sel ? cSel : cPanel); if (sel) DrawBoxBorder(56, iy, 1224, iy + 50, 2, cGoldB);
                DrawSmartText(72, iy + 8, 1136, 2, sel ? cGoldB : cWhite, g_scholarsList[i].scholarName);
                DrawSmartText(72, iy + 28, 1136, 2, cCream, g_scholarsList[i].specialty);
            }
        } else if (g_scienceLevel == 1) {
            DrawSmartText(60, 122, 1150, 2, cGoldB, g_scholarsList[g_scholarCursor].scholarName);
            int lStart = (g_listCursor >= 8) ? (g_listCursor - 7) : 0;
            for (int row = 0; row < 8 && (lStart + row) < (int)g_listItems.size(); ++row) {
                size_t i = (size_t)(lStart + row);
                int iy = 160 + row * 58; bool sel = ((int)i == g_listCursor);
                FillRect(56, iy, 1224, iy + 50, sel ? cSel : cPanel); if (sel) DrawBoxBorder(56, iy, 1224, iy + 50, 2, cGoldB);
                DrawSmartText(72, iy + 8, 1136, 2, sel ? cGoldB : cWhite, g_listItems[i].bookTitle);
                DrawSmartText(72, iy + 28, 1136, 2, cCream, g_listItems[i].reference);
            }
        } else {
            FillRect(56, 130, 1224, 632, cPanel); DrawBoxBorder(56, 130, 1224, 632, 2, cGoldB);
            DrawSmartText(76, 148, 1120, 2, cGoldB, g_currentBookHit.bookTitle); DrawSmartText(76, 178, 1120, 2, cGold, g_currentBookHit.reference);
            DrawWrappedSmartText(76, 224, 1120, 2, cWhite, g_currentBookHit.fullText, 15);
        }
    } else if ((g_activeTab >= TAB_AQIDA && g_activeTab <= TAB_SIRA) || g_activeTab == TAB_WIKI) {
        FillRect(40, 108, 1240, 650, cDark); DrawBoxBorder(40, 108, 1240, 650, 2, cGold);
        DrawSmartText(60, 122, 1150, 2, cGoldB, tabAr[g_activeTab]);
        if (!g_readingFull) {
            int lStart = (g_listCursor >= 8) ? (g_listCursor - 7) : 0;
            for (int row = 0; row < 8 && (lStart + row) < (int)g_listItems.size(); ++row) {
                size_t i = (size_t)(lStart + row);
                int iy = 160 + row * 58; bool sel = ((int)i == g_listCursor);
                FillRect(56, iy, 1224, iy + 50, sel ? cSel : cPanel); if (sel) DrawBoxBorder(56, iy, 1224, iy + 50, 2, cGoldB);
                DrawSmartText(72, iy + 8, 1136, 2, sel ? cGoldB : cWhite, g_listItems[i].bookTitle);
                DrawSmartText(72, iy + 28, 1136, 2, cCream, g_listItems[i].reference);
            }
        } else {
            FillRect(56, 160, 1224, 632, cPanel); DrawBoxBorder(56, 160, 1224, 632, 2, cGoldB);
            bool hasImg = !g_currentBookHit.imageFile.empty();
            int textX = hasImg ? 420 : 76, textW = hasImg ? 780 : 1120;
            if (hasImg) DrawWikiBmp(78, 246, g_currentBookHit.imageFile);
            DrawSmartText(76, 176, 1120, 2, cGoldB, g_currentBookHit.bookTitle); DrawSmartText(76, 204, 1120, 2, cGold, g_currentBookHit.reference);
            DrawWrappedSmartText(textX, 246, textW, 2, cWhite, g_currentBookHit.fullText, 15);
        }
    } else if (g_activeTab == TAB_NOTES) {
        FillRect(40, 108, 1240, 650, cDark); DrawBoxBorder(40, 108, 1240, 650, 2, cGoldB);
        DrawSmartText(60, 124, 1150, 2, cGoldB, "\xD8\xA7\xD9\x84\xD9\x85\xD9\x81\xD9\x83\xD8\xB1\xD8\xA9 - [A] \xD8\xA5\xD8\xB6\xD8\xA7\xD9\x81\xD8\xA9   [X] \xD9\x85\xD8\xB3\xD8\xAD \xD8\xA7\xD9\x84\xD9\x83\xD9\x84");
        for (size_t i = 0; i < g_notes.size() && i < 9; ++i) {
            int ny = 176 + (int)i * 48; bool sel = ((int)i == g_noteCursor);
            FillRect(56, ny, 1224, ny + 40, sel ? cSel : cPanel);
            DrawSmartText(72, ny + 10, 1136, 2, sel ? cGoldB : cWhite, g_notes[i]);
        }
    }
    FillRect(24, 662, 1256, 704, cDark); DrawBoxBorder(24, 662, 1256, 704, 2, cGold);
    DrawSmartText(42, 675, 1196, 2, cGoldB, "[LB/RB] \xD8\xA7\xD9\x84\xD8\xA3\xD9\x82\xD8\xB3\xD8\xA7\xD9\x85   [Y] \xD9\x84\xD9\x88\xD8\xAD\xD8\xA9 \xD8\xA7\xD9\x84\xD8\xA8\xD8\xAD\xD8\xAB   [A] \xD9\x81\xD8\xAA\xD8\xAD   [B] \xD8\xB1\xD8\xAC\xD9\x88\xD8\xB9   [BACK] \xD8\xA7\xD9\x84\xD9\x85\xD9\x81\xD9\x83\xD8\xB1\xD8\xA9");

    if (!g_toastMsg.empty() && GetTickCount() < g_toastUntil) {
        FillRect(340, 610, 940, 650, cSel); DrawBoxBorder(340, 610, 940, 650, 2, cGoldB);
        DrawSmartText(360, 622, 560, 2, cWhite, g_toastMsg);
    }

    if (g_kbdOpen) {
        FillRect(140, 165, 1140, 575, cDark); DrawBoxBorder(140, 165, 1140, 575, 3, cGoldB);
        DrawSmartText(170, 182, 940, 2, cGoldB, g_kbdFrench ? "FRANCAIS ([Y] \xD8\xB9\xD8\xB1\xD8\xA8\xD9\x8A)" : "\xD9\x84\xD9\x88\xD8\xAD\xD8\xA9 \xD8\xA7\xD9\x84\xD9\x85\xD9\x81\xD8\xA7\xD8\xAA\xD9\x8A\xD8\xAD ([Y] FR)");
        FillRect(170, 222, 1110, 270, cPanel); DrawBoxBorder(170, 222, 1110, 270, 2, cGoldB);
        DrawSmartText(186, 236, 908, 2, cWhite, g_kbdBuffer);
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 12; ++c) {
                int kx = 170 + c * 79, ky = 288 + r * 72; bool sel = (r == g_kbdRow && c == g_kbdCol);
                FillRect(kx, ky, kx + 71, ky + 62, sel ? cSel : cPanel);
                DrawBoxBorder(kx, ky, kx + 71, ky + 62, 2, sel ? cGoldB : cGold);
                const char* kt = g_kbdFrench ? g_frRows[r][c] : g_arRows[r][c];
                int kw = MeasureText360Width(2, kt);
                DrawText360(g_pd3dDevice, kx + (71 - kw) / 2, ky + 20, 2, sel ? cGoldB : cWhite, kt);
            }
        }
        DrawSmartText(170, 524, 940, 2, cCream, "[A] \xD8\xA5\xD8\xAF\xD8\xAE\xD8\xA7\xD9\x84   [RB] \xD9\x85\xD8\xB3\xD8\xA7\xD9\x81\xD8\xA9   [X] \xD8\xAD\xD8\xB0\xD9\x81   [START] \xD8\xAA\xD8\xA3\xD9\x83\xD9\x8A\xD8\xAF   [B] \xD8\xA5\xD9\x84\xD8\xBA\xD8\xA7\xD8\xA1");
    }
    g_pd3dDevice->EndScene(); g_pd3dDevice->Present(NULL, NULL, NULL, NULL);
}
void CloseUI() { CloseBgHD(); if (g_pd3dDevice) g_pd3dDevice->Release(); if (g_pD3D) g_pD3D->Release(); }
