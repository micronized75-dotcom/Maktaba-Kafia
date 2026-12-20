#pragma once
#include <xtl.h>
#include <d3d9.h>

bool InitBgHD(IDirect3DDevice9* dev);
void RenderBgHD(IDirect3DDevice9* dev, int themeId);
void CloseBgHD();
