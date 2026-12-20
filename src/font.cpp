#include "font.h"
#include "font_hd.h"
#include <ctype.h>
#include <vector>
#include <algorithm>

enum ArabicGlyphId {
    AR_NONE = -1, AR_HAMZA = 0, AR_ALEF_MADDA, AR_ALEF_HAMZA_ABOVE, AR_WAW_HAMZA,
    AR_ALEF_HAMZA_BELOW, AR_YEH_HAMZA_ISO, AR_YEH_HAMZA_INI, AR_ALEF_ISO, AR_ALEF_FIN,
    AR_BEH_ISO, AR_BEH_INI, AR_TEH_MARBUTA, AR_TEH_ISO, AR_TEH_INI, AR_THEH_ISO, AR_THEH_INI,
    AR_JEEM_ISO, AR_JEEM_INI, AR_HAH_ISO, AR_HAH_INI, AR_KHAH_ISO, AR_KHAH_INI,
    AR_DAL, AR_THAL, AR_REH, AR_ZAIN, AR_SEEN_ISO, AR_SEEN_INI, AR_SHEEN_ISO, AR_SHEEN_INI,
    AR_SAD_ISO, AR_SAD_INI, AR_DAD_ISO, AR_DAD_INI, AR_TAH, AR_ZAH,
    AR_AIN_ISO, AR_AIN_INI, AR_AIN_MED, AR_GHAIN_ISO, AR_GHAIN_INI, AR_GHAIN_MED,
    AR_FEH_ISO, AR_FEH_INI, AR_QAF_ISO, AR_QAF_INI, AR_KAF_ISO, AR_KAF_INI,
    AR_LAM_ISO, AR_LAM_INI, AR_MEEM_ISO, AR_MEEM_INI, AR_MEEM_FIN, AR_NOON_ISO, AR_NOON_INI,
    AR_HEH_ISO, AR_HEH_INI, AR_HEH_MED, AR_HEH_FIN, AR_WAW, AR_ALEF_MAQSURA,
    AR_YEH_ISO, AR_YEH_INI, AR_LAM_ALEF, AR_GLYPH_COUNT
};

struct RenderToken { bool isArabic; unsigned int cp; int glyphId; bool connectLeft; bool connectRight; };

static bool IsArabicCodepoint(unsigned int cp) { return (cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0x0750 && cp <= 0x077F) || (cp >= 0xFE70 && cp <= 0xFEFF); }
static bool IsArabicDiacritic(unsigned int cp) { return (cp >= 0x064B && cp <= 0x065F) || cp == 0x0670 || cp == 0x0640; }
static bool CanConnectNext(unsigned int cp) {
    if (!IsArabicCodepoint(cp)) return false;
    switch (cp) { case 0x0621: case 0x0622: case 0x0623: case 0x0624: case 0x0625: case 0x0627: case 0x0629: case 0x062F: case 0x0630: case 0x0631: case 0x0632: case 0x0648: case 0x0649: return false; default: return (cp >= 0x0626 && cp <= 0x064A); }
}
static bool CanConnectPrev(unsigned int cp) { return IsArabicCodepoint(cp) && cp != 0x0621 && (cp >= 0x0622 && cp <= 0x064A); }

static int SelectArabicGlyph(unsigned int cp, bool prevConnected, bool nextConnected) {
    bool iniOrMed = nextConnected;
    switch (cp) {
        case 0x0621: return AR_HAMZA; case 0x0622: return AR_ALEF_MADDA; case 0x0623: return AR_ALEF_HAMZA_ABOVE; case 0x0624: return AR_WAW_HAMZA; case 0x0625: return AR_ALEF_HAMZA_BELOW;
        case 0x0626: return iniOrMed ? AR_YEH_HAMZA_INI : AR_YEH_HAMZA_ISO; case 0x0627: return prevConnected ? AR_ALEF_FIN : AR_ALEF_ISO; case 0x0628: return iniOrMed ? AR_BEH_INI : AR_BEH_ISO;
        case 0x0629: return AR_TEH_MARBUTA; case 0x062A: return iniOrMed ? AR_TEH_INI : AR_TEH_ISO; case 0x062B: return iniOrMed ? AR_THEH_INI : AR_THEH_ISO; case 0x062C: return iniOrMed ? AR_JEEM_INI : AR_JEEM_ISO;
        case 0x062D: return iniOrMed ? AR_HAH_INI : AR_HAH_ISO; case 0x062E: return iniOrMed ? AR_KHAH_INI : AR_KHAH_ISO; case 0x062F: return AR_DAL; case 0x0630: return AR_THAL; case 0x0631: return AR_REH; case 0x0632: return AR_ZAIN;
        case 0x0633: return iniOrMed ? AR_SEEN_INI : AR_SEEN_ISO; case 0x0634: return iniOrMed ? AR_SHEEN_INI : AR_SHEEN_ISO; case 0x0635: return iniOrMed ? AR_SAD_INI : AR_SAD_ISO; case 0x0636: return iniOrMed ? AR_DAD_INI : AR_DAD_ISO;
        case 0x0637: return AR_TAH; case 0x0638: return AR_ZAH; case 0x0639: return (prevConnected && nextConnected) ? AR_AIN_MED : (iniOrMed ? AR_AIN_INI : AR_AIN_ISO);
        case 0x063A: return (prevConnected && nextConnected) ? AR_GHAIN_MED : (iniOrMed ? AR_GHAIN_INI : AR_GHAIN_ISO); case 0x0641: return iniOrMed ? AR_FEH_INI : AR_FEH_ISO; case 0x0642: return iniOrMed ? AR_QAF_INI : AR_QAF_ISO;
        case 0x0643: return iniOrMed ? AR_KAF_INI : AR_KAF_ISO; case 0x0644: return iniOrMed ? AR_LAM_INI : AR_LAM_ISO; case 0x0645: return iniOrMed ? AR_MEEM_INI : (prevConnected ? AR_MEEM_FIN : AR_MEEM_ISO);
        case 0x0646: return iniOrMed ? AR_NOON_INI : AR_NOON_ISO; case 0x0647: return (prevConnected && nextConnected) ? AR_HEH_MED : (prevConnected ? AR_HEH_FIN : (iniOrMed ? AR_HEH_INI : AR_HEH_ISO));
        case 0x0648: return AR_WAW; case 0x0649: return AR_ALEF_MAQSURA; case 0x064A: return iniOrMed ? AR_YEH_INI : AR_YEH_ISO; default: return AR_NONE;
    }
}

static std::vector<unsigned int> DecodeUTF8(const char* text) {
    std::vector<unsigned int> cps; if (!text) return cps; const unsigned char* p = (const unsigned char*)text;
    while (*p) {
        if (*p < 0x80) cps.push_back(*p++);
        else if ((*p & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) { cps.push_back(((*p & 0x1F) << 6) | (p[1] & 0x3F)); p += 2; }
        else if ((*p & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) { cps.push_back(((*p & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F)); p += 3; }
        else { cps.push_back('?'); p++; }
    }
    return cps;
}

bool ContainsArabicUTF8(const char* text) { std::vector<unsigned int> cps = DecodeUTF8(text); for (size_t i = 0; i < cps.size(); ++i) if (IsArabicCodepoint(cps[i])) return true; return false; }

static std::vector<RenderToken> BuildShapedTokens(const char* text) {
    std::vector<unsigned int> raw = DecodeUTF8(text), clean;
    for (size_t i = 0; i < raw.size(); ++i) if (!IsArabicDiacritic(raw[i])) clean.push_back(raw[i]);
    for (size_t i = 0; i < clean.size(); ++i) { if (clean[i] >= 0x0660 && clean[i] <= 0x0669) clean[i] = '0' + (clean[i] - 0x0660); else if (clean[i] == 0x061F) clean[i] = '?'; else if (clean[i] == 0x060C) clean[i] = ','; }
    std::vector<RenderToken> tokens; bool hasAr = false;
    for (size_t i = 0; i < clean.size(); ++i) if (IsArabicCodepoint(clean[i])) { hasAr = true; break; }
    for (size_t i = 0; i < clean.size(); ++i) {
        unsigned int cp = clean[i];
        if (cp == 0x0644 && i + 1 < clean.size() && (clean[i+1] == 0x0627 || clean[i+1] == 0x0623 || clean[i+1] == 0x0625 || clean[i+1] == 0x0622)) { RenderToken t = { true, cp, AR_LAM_ALEF, false, (i > 0) && CanConnectNext(clean[i - 1]) }; tokens.push_back(t); i++; continue; }
        if (IsArabicCodepoint(cp)) { bool pC = (i > 0) && CanConnectNext(clean[i - 1]) && CanConnectPrev(cp), nC = (i + 1 < clean.size()) && CanConnectNext(cp) && CanConnectPrev(clean[i + 1]); int gid = SelectArabicGlyph(cp, pC, nC); RenderToken t = { gid != AR_NONE, (gid != AR_NONE) ? cp : '?', gid, nC, pC }; tokens.push_back(t); }
        else { RenderToken t = { false, cp, AR_NONE, false, false }; tokens.push_back(t); }
    }
    if (hasAr && !tokens.empty()) { std::reverse(tokens.begin(), tokens.end()); size_t i = 0; while (i < tokens.size()) { if (!tokens[i].isArabic && tokens[i].cp != ' ') { size_t j = i; while (j < tokens.size() && (!tokens[j].isArabic && tokens[j].cp != ' ')) j++; if (j - i > 1) std::reverse(tokens.begin() + i, tokens.begin() + j); i = j; } else i++; } }
    return tokens;
}

int MeasureText360Width(int scale, const char* text) { std::vector<RenderToken> tk = BuildShapedTokens(text); int w = 0; for (size_t i = 0; i < tk.size(); ++i) w += (tk[i].isArabic ? 10 : 7) * scale; return w; }

void DrawText360(IDirect3DDevice9* device, int x, int y, int scale, D3DCOLOR color, const char* text) {
    if (!device || !text) return;
    std::vector<RenderToken> tk = BuildShapedTokens(text);
    int curX = x;
    unsigned char a0 = (color >> 24) & 0xFF, r0 = (color >> 16) & 0xFF, g0 = (color >> 8) & 0xFF, b0 = color & 0xFF;
    for (size_t i = 0; i < tk.size(); ++i) {
        const unsigned char* bmp = NULL;
        int gw = 20, gh = 20, adv = 10;
        if (tk[i].isArabic && tk[i].glyphId >= 0 && tk[i].glyphId < AR_GLYPH_COUNT) {
            bmp = g_arHD[tk[i].glyphId];
            adv = (i + 1 < tk.size() && tk[i + 1].isArabic && tk[i].connectRight) ? 9 : 11;
        } else {
            char c = (char)toupper((unsigned char)(tk[i].cp & 0xFF));
            if (tk[i].cp > 0x7F || c < 32 || c > 93) c = '?';
            bmp = g_latHD[c - 32];
            adv = 7;
        }
        for (int r = 0; r < gh; ++r) {
            for (int c = 0; c < gw; ++c) {
                unsigned char alpha = bmp[r * gw + c];
                if (alpha > 45) {
                    D3DCOLOR pxCol = D3DCOLOR_ARGB((a0 * alpha) / 255, (r0 * alpha) / 255, (g0 * alpha) / 255, (b0 * alpha) / 255);
                    int px = curX + (c * scale) / 2, py = y + (r * scale) / 2;
                    D3DRECT pixel = { px, py, px + (scale + 1) / 2, py + (scale + 1) / 2 };
                    device->Clear(1, &pixel, D3DCLEAR_TARGET, pxCol, 1.0f, 0);
                }
            }
        }
        curX += adv * scale;
    }
}
