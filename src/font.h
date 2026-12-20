#pragma once
#include <xtl.h>
#include <d3d9.h>

void DrawText360(IDirect3DDevice9* device, int x, int y, int scale, D3DCOLOR color, const char* text);
bool ContainsArabicUTF8(const char* text);
int MeasureText360Width(int scale, const char* text);
