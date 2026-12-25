// BTV9: ganchos chamados pelo reVC (as chamadas entram pelo revc-ganchos.patch; o código fica em btv9revc.cpp e btv9bench.cpp).
#pragma once
#include <rpworld.h>

struct SDL_Window;
namespace rw { namespace gl3 { struct AttribDesc; } }

// memória, desempenho e vídeo (btv9revc.cpp)
void Btv9StreamingLimit(size_t *memory, int32 *vehicles);	// quanto da cidade fica carregado
bool Btv9DropletsBackBuffer(void);	// copia a tela para as gotas; false = não há gotas para desenhar
void Btv9RenderIm2dUV2(int glPrim, const void *vertices, const RwImVertexIndex *indices, int numIndices, int xformUniform,
                       const rw::gl3::AttribDesc *attribs, int numAttribs);
void Btv9KmsCameraRect(RwRect *r);
void Btv9KmsScreenSize(SDL_Window *window);
bool Btv9FrameDue(void);	// limitador de quadros; espera sem ocupar a CPU

// benchmark (btv9bench.cpp)
bool Btv9BenchFreezeScripts(void);
bool Btv9BenchSkipMenu(void);
void Btv9BenchProcess(void);
