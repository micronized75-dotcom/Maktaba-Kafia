#include "bg_hd.h"
#include "vs_quad.h"
#include "ps_quad.h"
#include <stdio.h>
#include <stdlib.h>

static IDirect3DVertexShader9* g_vs = NULL;
static IDirect3DPixelShader9*  g_ps = NULL;
static IDirect3DVertexDeclaration9* g_vd = NULL;
static IDirect3DTexture9* g_tex[3] = { NULL, NULL, NULL };

struct QuadV { float x, y, z, w, u, v; };
static const QuadV QUAD[4] = {
    {-1.0f,  1.0f, 0.0f, 1.0f, 0.0f, 0.0f},
    { 1.0f,  1.0f, 0.0f, 1.0f, 1.0f, 0.0f},
    {-1.0f, -1.0f, 0.0f, 1.0f, 0.0f, 1.0f},
    { 1.0f, -1.0f, 0.0f, 1.0f, 1.0f, 1.0f}
};

static void LoadThemeBmp(IDirect3DDevice9* dev, int id) {
    char path[64]; sprintf_s(path, "game:\\bg%d.bmp", id);
    FILE* f = NULL; if (fopen_s(&f, path, "rb") != 0 || !f) return;
    const int W = 1280, H = 720;
    unsigned char* buf = (unsigned char*)malloc(W * H * 3);
    if (buf) {
        fseek(f, 54, SEEK_SET);
        fread(buf, 1, W * H * 3, f);
        if (SUCCEEDED(dev->CreateTexture(W, H, 1, 0, D3DFMT_LIN_A8R8G8B8, 0, &g_tex[id], NULL))) {
            D3DLOCKED_RECT lr;
            if (SUCCEEDED(g_tex[id]->LockRect(0, &lr, NULL, 0))) {
                for (int y = 0; y < H; ++y) {
                    unsigned int* row = (unsigned int*)((unsigned char*)lr.pBits + y * lr.Pitch);
                    unsigned char* src = buf + (H - 1 - y) * W * 3;
                    for (int x = 0; x < W; ++x) {
                        unsigned int b = (src[x*3] * 72) / 100, g = (src[x*3+1] * 72) / 100, r = (src[x*3+2] * 72) / 100;
                        row[x] = 0xFF000000U | (r << 16) | (g << 8) | b;
                    }
                }
                g_tex[id]->UnlockRect(0);
            }
        }
        free(buf);
    }
    fclose(f);
}

bool InitBgHD(IDirect3DDevice9* dev) {
    D3DVERTEXELEMENT9 decl[] = {
        {0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        D3DDECL_END()
    };
    dev->CreateVertexDeclaration(decl, &g_vd);
    dev->CreateVertexShader((const DWORD*)g_vsQuad, &g_vs);
    dev->CreatePixelShader((const DWORD*)g_psQuad, &g_ps);
    for (int i = 0; i < 3; ++i) LoadThemeBmp(dev, i);
    return true;
}

void RenderBgHD(IDirect3DDevice9* dev, int themeId) {
    int id = (themeId >= 0 && themeId <= 2) ? themeId : 0;
    if (!g_tex[id] || !g_vs || !g_ps || !g_vd) return;
    dev->SetVertexDeclaration(g_vd); dev->SetVertexShader(g_vs); dev->SetPixelShader(g_ps);
    dev->SetTexture(0, g_tex[id]);
    dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, QUAD, sizeof(QuadV));
    dev->SetTexture(0, NULL);
}

void CloseBgHD() {
    for (int i = 0; i < 3; ++i) if (g_tex[i]) { g_tex[i]->Release(); g_tex[i] = NULL; }
    if (g_vs) { g_vs->Release(); g_vs = NULL; }
    if (g_ps) { g_ps->Release(); g_ps = NULL; }
    if (g_vd) { g_vd->Release(); g_vd = NULL; }
}
