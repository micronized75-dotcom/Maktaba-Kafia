#pragma once
#include <xtl.h>
#include <string>
#include <vector>

enum BookCategory {
    CAT_ALL = 0, CAT_TAFSIR = 1, CAT_AQIDA = 2, CAT_HADITH = 3,
    CAT_FIQH = 4, CAT_SIRA = 5, CAT_SCIENCES = 6, CAT_WIKI = 7
};

struct SearchHit {
    int category;
    std::string bookTitle, reference, snippet, fullText, imageFile;
    long fileOffset;
    int fileLength;
};

struct ScholarEntry {
    std::string scholarName, specialty;
    std::vector<SearchHit> books;
};

struct TafsirSource { std::string id, arabicName; };

void InitMaktabaDB();
std::string ResolveHitFullText(const SearchHit& hit);
std::vector<SearchHit> SearchMaktaba(const std::string& queryUtf8, int categoryFilter, std::string& outDidYouMean);
std::vector<TafsirSource> GetAvailableTafsirs();
std::string GetAyahArabicText(int surah, int ayah);
std::string GetAyahRefLabel(int surah, int ayah);
std::string GetTafsirForAyah(int tafsirIndex, int surah, int ayah);
void NextAyah(int& surah, int& ayah);
void PrevAyah(int& surah, int& ayah);
std::vector<SearchHit> GetBooksByCategory(int category);
std::vector<ScholarEntry> GetScienceScholars();
std::vector<SearchHit> GetWikiEntries();
std::vector<std::string> LoadUserNotes();
void AppendUserNote(const std::string& noteUtf8);
void ClearUserNotes();
