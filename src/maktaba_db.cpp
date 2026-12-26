#include "maktaba_db.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <algorithm>

static std::vector<SearchHit> g_corpus;
static std::vector<ScholarEntry> g_scholars;
static std::vector<TafsirSource> g_tafsirs;
static std::vector<std::string> g_spellDict;

static std::string NormalizeArabic(const std::string& input) {
    std::string out;
    const unsigned char* p = (const unsigned char*)input.c_str();
    while (*p) {
        if (*p < 0x80) { out.push_back((char)tolower(*p)); p++; }
        else if ((*p & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
            unsigned int cp = ((*p & 0x1F) << 6) | (p[1] & 0x3F);
            if (!((cp >= 0x064B && cp <= 0x065F) || cp == 0x0670 || cp == 0x0640)) {
                if (cp == 0x0622 || cp == 0x0623 || cp == 0x0625) { out.push_back((char)0xD8); out.push_back((char)0xA7); }
                else if (cp == 0x0649) { out.push_back((char)0xD9); out.push_back((char)0x8A); }
                else if (cp == 0x0629) { out.push_back((char)0xD9); out.push_back((char)0x87); }
                else { out.push_back((char)p[0]); out.push_back((char)p[1]); }
            }
            p += 2;
        } else { out.push_back((char)*p++); }
    }
    return out;
}

static int EditDistance(const std::string& a, const std::string& b) {
    int n = (int)a.size(), m = (int)b.size();
    if (abs(n - m) > 3 || n == 0 || m == 0) return 99;
    std::vector<int> prev(m + 1), cur(m + 1);
    for (int j = 0; j <= m; ++j) prev[j] = j;
    for (int i = 1; i <= n; ++i) {
        cur[0] = i;
        for (int j = 1; j <= m; ++j) {
            int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            int v1 = prev[j] + 1, v2 = cur[j - 1] + 1, v3 = prev[j - 1] + cost;
            cur[j] = (v1 < v2) ? ((v1 < v3) ? v1 : v3) : ((v2 < v3) ? v2 : v3);
        }
        prev = cur;
    }
    return prev[m];
}

static void IndexWordsForSpellcheck(const std::string& text) {
    if (g_spellDict.size() >= 1500) return;
    std::string word;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == ' ' || text[i] == '|' || text[i] == ':' || text[i] == '.' || text[i] == ',') {
            if (word.size() >= 4 && word.size() <= 24 && std::find(g_spellDict.begin(), g_spellDict.end(), word) == g_spellDict.end())
                g_spellDict.push_back(word);
            word.clear();
        } else word.push_back(text[i]);
    }
}

static std::string SuggestSpelling(const std::string& query) {
    if (query.size() < 3) return "";
    std::string normQ = NormalizeArabic(query), bestMatch = "";
    int bestDist = 3;
    for (size_t i = 0; i < g_spellDict.size(); ++i) {
        int d = EditDistance(normQ, NormalizeArabic(g_spellDict[i]));
        if (d > 0 && d < bestDist) { bestDist = d; bestMatch = g_spellDict[i]; }
    }
    return bestMatch;
}

static void AddBookToScholar(const std::string& scholarName, const std::string& specialty, const SearchHit& book) {
    g_corpus.push_back(book);
    IndexWordsForSpellcheck(scholarName + " " + book.bookTitle + " " + book.fullText);
    for (size_t i = 0; i < g_scholars.size(); ++i) {
        if (g_scholars[i].scholarName == scholarName) { g_scholars[i].books.push_back(book); return; }
    }
    ScholarEntry se = { scholarName, specialty };
    se.books.push_back(book);
    g_scholars.push_back(se);
}

static void LoadUniversalArchive(const char* idxPath) {
    FILE* f = NULL;
    if (fopen_s(&f, idxPath, "rb") != 0 || !f) return;
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strlen(line) < 5 || line[0] == '#') continue;
        std::string s(line);
        size_t p1 = s.find('|');
        size_t p2 = (p1 != std::string::npos) ? s.find('|', p1 + 1) : std::string::npos;
        size_t p3 = (p2 != std::string::npos) ? s.find('|', p2 + 1) : std::string::npos;
        size_t p4 = (p3 != std::string::npos) ? s.find('|', p3 + 1) : std::string::npos;
        size_t p5 = (p4 != std::string::npos) ? s.find('|', p4 + 1) : std::string::npos;
        if (p1 != std::string::npos && p2 != std::string::npos && p3 != std::string::npos && p4 != std::string::npos && p5 != std::string::npos) {
            SearchHit h;
            h.category = atoi(s.substr(0, p1).c_str());
            h.bookTitle = s.substr(p1 + 1, p2 - p1 - 1);
            h.reference = s.substr(p2 + 1, p3 - p2 - 1);
            h.imageFile = s.substr(p3 + 1, p4 - p3 - 1);
            h.fileOffset = atol(s.substr(p4 + 1, p5 - p4 - 1).c_str());
            h.fileLength = atoi(s.substr(p5 + 1).c_str());
            h.fullText = "";
            h.snippet = h.reference;
            g_corpus.push_back(h);
            if (h.category == CAT_SCIENCES) {
                bool foundS = false;
                for (size_t k = 0; k < g_scholars.size(); ++k) {
                    if (g_scholars[k].scholarName == h.bookTitle) { g_scholars[k].books.push_back(h); foundS = true; break; }
                }
                if (!foundS) { ScholarEntry se = { h.bookTitle, h.reference }; se.books.push_back(h); g_scholars.push_back(se); }
            }
            if (g_spellDict.size() < 2000) IndexWordsForSpellcheck(h.bookTitle);
        }
    }
    fclose(f);
}

std::string ResolveHitFullText(const SearchHit& hit) {
    if (!hit.fullText.empty()) return hit.fullText;
    if (hit.fileLength <= 0 || hit.fileLength > 131072) return "";
    FILE* f = NULL;
    if (fopen_s(&f, "game:\\Data\\maktaba_data.bin", "rb") != 0 || !f) return "";
    fseek(f, hit.fileOffset, SEEK_SET);
    std::string out(hit.fileLength, '\0');
    size_t rd = fread(&out[0], 1, hit.fileLength, f);
    fclose(f);
    out.resize(rd);
    return out;
}

static void LoadExternalBooksFile(const char* path, int defaultCat) {
    FILE* f = NULL;
    if (fopen_s(&f, path, "rb") != 0 || !f) return;
    char line[4096];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strlen(line) < 5 || line[0] == '#') continue;
        std::string s(line);
        size_t p1 = s.find('|'), p2 = (p1 != std::string::npos) ? s.find('|', p1 + 1) : std::string::npos, p3 = (p2 != std::string::npos) ? s.find('|', p2 + 1) : std::string::npos;
        if (p1 != std::string::npos && p2 != std::string::npos) {
            SearchHit h; h.fileOffset = 0; h.fileLength = 0; h.category = defaultCat; h.bookTitle = s.substr(0, p1); h.reference = s.substr(p1 + 1, p2 - p1 - 1);
            h.imageFile = (p3 != std::string::npos) ? s.substr(p2 + 1, p3 - p2 - 1) : "";
            h.fullText = (p3 != std::string::npos) ? s.substr(p3 + 1) : s.substr(p2 + 1);
            h.snippet = h.fullText.substr(0, 140);
            g_corpus.push_back(h);
            IndexWordsForSpellcheck(h.bookTitle + " " + h.fullText);
        }
    }
    fclose(f);
}

void InitMaktabaDB() {
    g_corpus.clear(); g_scholars.clear(); g_tafsirs.clear(); g_spellDict.clear();
    TafsirSource t1 = { "ibn_kathir", "\xD8\xA7\xD8\xA8\xD9\x86 \xD9\x83\xD8\xAB\xD9\x8A\xD8\xB1" };
    TafsirSource t2 = { "tabari",     "\xD8\xA7\xD9\x84\xD8\xB7\xD8\xA8\xD8\xB1\xD9\x8A" };
    TafsirSource t3 = { "qurtubi",    "\xD8\xA7\xD9\x84\xD9\x82\xD8\xB1\xD8\xB7\xD8\xA8\xD9\x8A" };
    TafsirSource t4 = { "saadi",      "\xD8\xA7\xD9\x84\xD8\xB3\xD8\xB9\xD8\xAF\xD9\x8A" };
    g_tafsirs.push_back(t1); g_tafsirs.push_back(t2); g_tafsirs.push_back(t3); g_tafsirs.push_back(t4);

    SearchHit h1 = { CAT_TAFSIR, "\xD8\xAA\xD9\x81\xD8\xB3\xD9\x8A\xD8\xB1 \xD8\xA7\xD8\xA8\xD9\x86 \xD9\x83\xD8\xAB\xD9\x8A\xD8\xB1", "\xD8\xA7\xD9\x84\xD9\x81\xD8\xA7\xD8\xAA\xD8\xAD\xD8\xA9 : 1", "", "\xD8\xA7\xD9\x84\xD8\xAD\xD9\x85\xD8\xAF \xD9\x84\xD9\x84\xD9\x87 \xD8\xB1\xD8\xA8 \xD8\xA7\xD9\x84\xD8\xB9\xD8\xA7\xD9\x84\xD9\x85\xD9\x8A\xD9\x86" };
    SearchHit h2 = { CAT_AQIDA,  "\xD8\xA7\xD9\x84\xD8\xB9\xD9\x82\xD9\x8A\xD8\xAF\xD8\xA9 \xD8\xA7\xD9\x84\xD9\x88\xD8\xA7\xD8\xB3\xD8\xB7\xD9\x8A\xD8\xA9", "\xD8\xA8\xD8\xA7\xD8\xA8 \xD8\xA7\xD9\x84\xD8\xA3\xD8\xB3\xD9\x85\xD8\xA7\xD8\xA1", "", "\xD9\x85\xD9\x86 \xD8\xA7\xD9\x84\xD8\xA5\xD9\x8A\xD9\x85\xD8\xA7\xD9\x86 \xD8\xA8\xD8\xA7\xD9\x84\xD9\x84\xD9\x87 \xD8\xA7\xD9\x84\xD8\xA5\xD9\x8A\xD9\x85\xD8\xA7\xD9\x86 \xD8\xA8\xD9\x85\xD8\xA7 \xD9\x88\xD8\xB5\xD9\x81 \xD8\xA8\xD9\x87 \xD9\x86\xD9\x81\xD8\xB3\xD9\x87" };
    SearchHit h3 = { CAT_HADITH, "\xD8\xB5\xD8\xAD\xD9\x8A\xD8\xAD \xD8\xA7\xD9\x84\xD8\xA8\xD8\xAE\xD8\xA7\xD8\xB1\xD9\x8A", "\xD9\x83\xD8\xAA\xD8\xA7\xD8\xA8 \xD8\xA8\xD8\xAF\xD8\xA1 \xD8\xA7\xD9\x84\xD9\x88\xD8\xAD\xD9\x8A", "", "\xD8\xA5\xD9\x86\xD9\x85\xD8\xA7 \xD8\xA7\xD9\x84\xD8\xA3\xD8\xB9\xD9\x85\xD8\xA7\xD9\x84 \xD8\xA8\xD8\xA7\xD9\x84\xD9\x86\xD9\x8A\xD8\xA7\xD8\xAA" };
    SearchHit h4 = { CAT_FIQH,   "\xD8\xA7\xD9\x84\xD9\x85\xD9\x88\xD8\xB7\xD8\xA3 \xD9\x84\xD9\x84\xD8\xA5\xD9\x85\xD8\xA7\xD9\x85 \xD9\x85\xD8\xA7\xD9\x84\xD9\x83", "\xD9\x83\xD8\xAA\xD8\xA7\xD8\xA8 \xD8\xA7\xD9\x84\xD8\xB7\xD9\x87\xD8\xA7\xD8\xB1\xD8\xA9", "", "\xD9\x81\xD8\xB1\xD8\xA7\xD8\xA6\xD8\xB6 \xD8\xA7\xD9\x84\xD9\x88\xD8\xB6\xD9\x88\xD8\xA1 \xD8\xA7\xD9\x84\xD9\x86\xD9\x8A\xD8\xA9" };
    SearchHit h5 = { CAT_SIRA,   "\xD8\xA7\xD9\x84\xD8\xB1\xD8\xAD\xD9\x8A\xD9\x82 \xD8\xA7\xD9\x84\xD9\x85\xD8\xAE\xD8\xAA\xD9\x88\xD9\x85", "\xD8\xBA\xD8\xB2\xD9\x88\xD8\xA9 \xD8\xA8\xD8\xAF\xD8\xB1", "", "\xD9\x88\xD9\x82\xD8\xB9\xD8\xAA \xD8\xBA\xD8\xB2\xD9\x88\xD8\xA9 \xD8\xA8\xD8\xAF\xD8\xB1 \xD9\x81\xD9\x8A \xD8\xB1\xD9\x85\xD8\xB6\xD8\xA7\xD9\x86" };
    SearchHit h6 = { CAT_WIKI,   "Wikipedia FR - Cordoue (Qurtuba)", "Al-Andalus", "cordoue.bmp", "Capitale du califat omeyyade d'Al-Andalus au Xe siecle, celebre pour sa bibliotheque de 400 000 volumes." };
    SearchHit h7 = { CAT_WIKI,   "\xD9\x88\xD9\x8A\xD9\x83\xD9\x8A\xD8\xA8\xD9\x8A\xD8\xAF\xD9\x8A\xD8\xA7 - \xD8\xA7\xD9\x84\xD8\xAE\xD9\x88\xD8\xA7\xD8\xB1\xD8\xB2\xD9\x85\xD9\x8A", "\xD8\xA7\xD9\x84\xD8\xB1\xD9\x8A\xD8\xA7\xD8\xB6\xD9\x8A\xD8\xA7\xD8\xAA", "khawarizmi.bmp", "\xD8\xB9\xD8\xA7\xD9\x84\xD9\x85 \xD9\x85\xD8\xB3\xD9\x84\xD9\x85 \xD9\x85\xD8\xA4\xD8\xB3\xD8\xB3 \xD8\xB9\xD9\x84\xD9\x85 \xD8\xA7\xD9\x84\xD8\xAC\xD8\xA8\xD8\xB1" };
    SearchHit base[] = { h1, h2, h3, h4, h5, h6, h7 };
    for (int i = 0; i < 7; ++i) { base[i].snippet = base[i].fullText; g_corpus.push_back(base[i]); IndexWordsForSpellcheck(base[i].bookTitle + " " + base[i].fullText); }
    SearchHit s1 = { CAT_SCIENCES, "\xD9\x85\xD8\xAA\xD9\x86 \xD8\xA7\xD9\x84\xD8\xA2\xD8\xAC\xD8\xB1\xD9\x88\xD9\x85\xD9\x8A\xD8\xA9", "\xD8\xA8\xD8\xA7\xD8\xA8 \xD8\xA7\xD9\x84\xD8\xA5\xD8\xB9\xD8\xB1\xD8\xA7\xD8\xA8", "", "\xD8\xA7\xD9\x84\xD8\xA5\xD8\xB9\xD8\xB1\xD8\xA7\xD8\xA8 \xD9\x87\xD9\x88 \xD8\xAA\xD8\xBA\xD9\x8A\xD9\x8A\xD8\xB1 \xD8\xA3\xD9\x88\xD8\xA7\xD8\xAE\xD8\xB1 \xD8\xA7\xD9\x84\xD9\x83\xD9\x84\xD9\x85" }; s1.snippet = s1.fullText;
    AddBookToScholar("\xD8\xA7\xD8\xA8\xD9\x86 \xD8\xA2\xD8\xAC\xD8\xB1\xD9\x88\xD9\x85", "\xD8\xA7\xD9\x84\xD9\x86\xD8\xAD\xD9\x88 \xD9\x88\xD8\xA7\xD9\x84\xD8\xB5\xD8\xB1\xD9\x81", s1);
    SearchHit s2 = { CAT_SCIENCES, "\xD9\x84\xD8\xB3\xD8\xA7\xD9\x86 \xD8\xA7\xD9\x84\xD8\xB9\xD8\xB1\xD8\xA8", "\xD9\x85\xD8\xA7\xD8\xAF\xD8\xA9 \xD9\x83 \xD8\xAA \xD8\xA8", "", "\xD9\x83\xD8\xAA\xD8\xA8 \xD8\xA7\xD9\x84\xD8\xB4\xD9\x8A\xD8\xA1 \xD9\x8A\xD9\x83\xD8\xAA\xD8\xA8\xD9\x87" }; s2.snippet = s2.fullText;
    AddBookToScholar("\xD8\xA7\xD8\xA8\xD9\x86 \xD9\x85\xD9\x86\xD8\xB8\xD9\x88\xD8\xB1", "\xD8\xA7\xD9\x84\xD9\x85\xD8\xB9\xD8\xA7\xD8\xAC\xD9\x85", s2);
    SearchHit s3 = { CAT_SCIENCES, "\xD8\xA7\xD9\x84\xD9\x85\xD9\x82\xD8\xAF\xD9\x85\xD8\xA9", "\xD8\xB9\xD9\x84\xD9\x85 \xD8\xA7\xD9\x84\xD8\xAA\xD8\xA7\xD8\xB1\xD9\x8A\xD8\xAE", "", "\xD8\xA5\xD9\x86 \xD9\x81\xD9\x86 \xD8\xA7\xD9\x84\xD8\xAA\xD8\xA7\xD8\xB1\xD9\x8A\xD8\xAE \xD9\x85\xD9\x86 \xD8\xA7\xD9\x84\xD9\x81\xD9\x86\xD9\x88\xD9\x86" }; s3.snippet = s3.fullText;
    AddBookToScholar("\xD8\xA7\xD8\xA8\xD9\x86 \xD8\xAE\xD9\x84\xD8\xAF\xD9\x88\xD9\x86", "\xD8\xA7\xD9\x84\xD8\xAA\xD8\xA7\xD8\xB1\xD9\x8A\xD8\xAE \xD9\x88\xD8\xA7\xD9\x84\xD8\xAC\xD8\xBA\xD8\xB1\xD8\xA7\xD9\x81\xD9\x8A\xD8\xA7", s3);
    LoadExternalBooksFile("game:\\Books\\tafsir.txt", CAT_TAFSIR); LoadExternalBooksFile("game:\\Books\\aqida.txt", CAT_AQIDA);
    LoadExternalBooksFile("game:\\Books\\hadith.txt", CAT_HADITH); LoadExternalBooksFile("game:\\Books\\fiqh.txt", CAT_FIQH);
    LoadExternalBooksFile("game:\\Books\\sira.txt", CAT_SIRA); LoadExternalBooksFile("game:\\Books\\sciences.txt", CAT_SCIENCES);
    LoadExternalBooksFile("game:\\Wiki\\wiki_ar_fr.txt", CAT_WIKI);
    LoadUniversalArchive("game:\\Data\\maktaba_index.idx");
}
std::vector<SearchHit> SearchMaktaba(const std::string& q, int cat, std::string& dym) {
    dym.clear();
    std::vector<SearchHit> r;
    std::string nq = NormalizeArabic(q);

    FILE* dataFile = NULL;
    bool triedOpen = false;

    for (size_t i = 0; i < g_corpus.size(); ++i) {
        const SearchHit& hit = g_corpus[i];

        if (cat != CAT_ALL && hit.category != cat) continue;

        if (nq.empty()) {
            r.push_back(hit);
            continue;
        }

        std::string metadata = hit.bookTitle + " " + hit.reference + " " + hit.fullText;
        bool found = NormalizeArabic(metadata).find(nq) != std::string::npos;

        if (!found && hit.fullText.empty() &&
            hit.fileOffset >= 0 && hit.fileLength > 0 &&
            hit.fileLength <= 131072) {

            if (!triedOpen) {
                triedOpen = true;
                fopen_s(&dataFile, "game:\\Data\\maktaba_data.bin", "rb");
            }

            if (dataFile && fseek(dataFile, hit.fileOffset, SEEK_SET) == 0) {
                std::string body(hit.fileLength, '\0');
                size_t bytesRead = fread(&body[0], 1, body.size(), dataFile);
                body.resize(bytesRead);

                if (!body.empty() &&
                    NormalizeArabic(body).find(nq) != std::string::npos) {
                    found = true;
                }
            }
        }

        if (found) r.push_back(hit);
    }

    if (dataFile) fclose(dataFile);

    if (r.empty() && !q.empty()) dym = SuggestSpelling(q);
    return r;
}
std::vector<TafsirSource> GetAvailableTafsirs() { return g_tafsirs; }
std::vector<ScholarEntry> GetScienceScholars() { return g_scholars; }
std::string GetAyahRefLabel(int s, int a) { return (s == 2 && a == 255) ? "\xD8\xB3\xD9\x88\xD8\xB1\xD8\xA9 \xD8\xA7\xD9\x84\xD8\xA8\xD9\x82\xD8\xB1\xD8\xA9 - 255" : "\xD8\xB3\xD9\x88\xD8\xB1\xD8\xA9 \xD8\xA7\xD9\x84\xD9\x81\xD8\xA7\xD8\xAA\xD8\xAD\xD8\xA9 - 1"; }
std::string GetAyahArabicText(int s, int a) { return (s == 2 && a == 255) ? "\xD8\xA7\xD9\x84\xD9\x84\xD9\x87 \xD9\x84\xD8\xA7 \xD8\xA7\xD9\x84\xD9\x87 \xD8\xA7\xD9\x84\xD8\xA7 \xD9\x87\xD9\x88 \xD8\xA7\xD9\x84\xD8\xAD\xD9\x8A \xD8\xA7\xD9\x84\xD9\x82\xD9\x8A\xD9\x88\xD9\x85" : "\xD8\xA8\xD8\xB3\xD9\x85 \xD8\xA7\xD9\x84\xD9\x84\xD9\x87 \xD8\xA7\xD9\x84\xD8\xB1\xD8\xAD\xD9\x85\xD9\x86 \xD8\xA7\xD9\x84\xD8\xB1\xD8\xAD\xD9\x8A\xD9\x85"; }
std::string GetTafsirForAyah(int idx, int s, int a) {
    if (idx == 0) return "\xD8\xAA\xD9\x81\xD8\xB3\xD9\x8A\xD8\xB1 \xD8\xA7\xD8\xA8\xD9\x86 \xD9\x83\xD8\xAB\xD9\x8A\xD8\xB1 : \xD8\xA2\xD9\x8A\xD8\xA9 \xD8\xA7\xD9\x84\xD9\x83\xD8\xB1\xD8\xB3\xD9\x8A \xD8\xA3\xD8\xB9\xD8\xB8\xD9\x85 \xD8\xA2\xD9\x8A\xD8\xA9 \xD9\x81\xD9\x8A \xD9\x83\xD8\xAA\xD8\xA7\xD8\xA8 \xD8\xA7\xD9\x84\xD9\x84\xD9\x87";
    if (idx == 1) return "\xD8\xAA\xD9\x81\xD8\xB3\xD9\x8A\xD8\xB1 \xD8\xA7\xD9\x84\xD8\xB7\xD8\xA8\xD8\xB1\xD9\x8A : \xD8\xA7\xD9\x84\xD8\xAD\xD9\x8A \xD8\xA7\xD9\x84\xD8\xB0\xD9\x8A \xD9\x84\xD8\xA7 \xD9\x8A\xD9\x85\xD9\x88\xD8\xAA \xD9\x88\xD8\xA7\xD9\x84\xD9\x82\xD9\x8A\xD9\x88\xD9\x85 \xD8\xA7\xD9\x84\xD9\x82\xD8\xA7\xD8\xA6\xD9\x85 \xD8\xB9\xD9\x84\xD9\x89 \xD9\x83\xD9\x84 \xD9\x86\xD9\x81\xD8\xB3";
    if (idx == 2) return "\xD8\xAA\xD9\x81\xD8\xB3\xD9\x8A\xD8\xB1 \xD8\xA7\xD9\x84\xD9\x82\xD8\xB1\xD8\xB7\xD8\xA8\xD9\x8A : \xD8\xB4\xD8\xB1\xD9\x81 \xD8\xA7\xD9\x84\xD9\x84\xD9\x87 \xD9\x87\xD8\xB0\xD9\x87 \xD8\xA7\xD9\x84\xD8\xA2\xD9\x8A\xD8\xA9 \xD8\xA8\xD9\x85\xD8\xA7 \xD8\xAA\xD8\xB6\xD9\x85\xD9\x86\xD8\xAA\xD9\x87 \xD9\x85\xD9\x86 \xD8\xA7\xD9\x84\xD8\xAA\xD9\x88\xD8\xAD\xD9\x8A\xD8\xAF";
    return "\xD8\xAA\xD9\x81\xD8\xB3\xD9\x8A\xD8\xB1 \xD8\xA7\xD9\x84\xD8\xB3\xD8\xB9\xD8\xAF\xD9\x8A : \xD9\x84\xD8\xA7 \xD8\xA5\xD9\x84\xD9\x87 \xD8\xA5\xD9\x84\xD8\xA7 \xD9\x87\xD9\x88 \xD8\xA3\xD9\x8A \xD9\x84\xD8\xA7 \xD9\x85\xD8\xB9\xD8\xA8\xD9\x88\xD8\xAF \xD8\xA8\xD8\xAD\xD9\x82 \xD8\xB3\xD9\x88\xD8\xA7\xD9\x87";
}
void NextAyah(int& s, int& a) { if (s == 1) { s = 2; a = 255; } else { s = 1; a = 1; } }
void PrevAyah(int& s, int& a) { NextAyah(s, a); }
std::vector<SearchHit> GetBooksByCategory(int cat) { std::string d; return SearchMaktaba("", cat, d); }
std::vector<SearchHit> GetWikiEntries() { std::string d; return SearchMaktaba("", CAT_WIKI, d); }
std::vector<std::string> LoadUserNotes() {
    std::vector<std::string> n; FILE* f = NULL; if (fopen_s(&f, "game:\\Notes\\pense_bete.txt", "rb") != 0 || !f) return n;
    char line[512]; while (fgets(line, sizeof(line), f)) { line[strcspn(line, "\r\n")] = 0; if (strlen(line) > 0) n.push_back(line); } fclose(f); return n;
}
void AppendUserNote(const std::string& note) { if (note.empty()) return; CreateDirectoryA("game:\\Notes", NULL); FILE* f = NULL; if (fopen_s(&f, "game:\\Notes\\pense_bete.txt", "ab") == 0 && f) { fprintf(f, "%s\r\n", note.c_str()); fclose(f); } }
void ClearUserNotes() { CreateDirectoryA("game:\\Notes", NULL); FILE* f = NULL; if (fopen_s(&f, "game:\\Notes\\pense_bete.txt", "wb") == 0 && f) fclose(f); }
