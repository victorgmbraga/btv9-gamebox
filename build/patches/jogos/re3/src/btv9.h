// BTV9: ganchos chamados pelo re3 (as chamadas entram pelo re3-ganchos.patch; o código fica em btv9re3.cpp e btv9bench.cpp).
#pragma once
#include <rpworld.h>

struct SDL_Window;
namespace rw { namespace gl3 { struct AttribDesc; } }

// desempenho e vídeo (btv9re3.cpp)
bool Btv9DropletsBackBuffer(void);	// copia a tela para as gotas; false = não há gotas para desenhar
void Btv9RenderIm2dUV2(int glPrim, const void *vertices, const RwImVertexIndex *indices, int numIndices, int xformUniform,
                       const rw::gl3::AttribDesc *attribs, int numAttribs);
RpAtomic *Btv9SkinnedAtomic(RpClump *clump);
void Btv9KmsCameraRect(RwRect *r);
void Btv9KmsScreenSize(SDL_Window *window);
bool Btv9FrameDue(void);	// limitador de quadros; espera sem ocupar a CPU

// benchmark (btv9bench.cpp)
bool Btv9BenchFreezeScripts(void);
void Btv9BenchProcess(void);
void Btv9BenchAfterRender(void);
bool Btv9BenchSkipMenu(RwBool *defaultRes, int videoMode);
