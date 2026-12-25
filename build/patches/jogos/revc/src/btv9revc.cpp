// BTV9: ajustes de memória, desempenho e vídeo para a Mali-450, chamados pelo reVC (ver btv9.h).
#define WITHD3D
#include "common.h"
#include <stdlib.h>
#include <SDL.h>
#include "main.h"
#include "skeleton.h"
#include "Frontend.h"
#include "postfx.h"
#include "custompipes.h"
#include "screendroplets.h"
#include "btv9.h"

static int
KmsHeight(void)
{
	static const char *e = getenv("BTV9_KMS_HEIGHT");
	return e ? atoi(e) : 0;
}

// O jogo reserva metade da RAM livre para a cidade, mas cada MB daqui custa uns 6 MB do aparelho (texturas da Mali): com
// 95 MB ele já trava por segundos na troca de ilha, e com mais de 200 MB a RAM acaba. 40 MB bastam e cabem.
void
Btv9StreamingLimit(size_t *memory, int32 *vehicles)
{
	const char *e = getenv("BTV9_STREAM_MB");
	const int mb = e ? atoi(e) : 0;
	*memory = (size_t)(mb > 0 ? mb : 40)*1024*1024;
	if(*vehicles > 22)
		*vehicles = 22;
}

// A cópia da tela inteira só é necessária quando há gotas para usá-la.
bool
Btv9DropletsBackBuffer(void)
{
	if(ScreenDroplets::ms_numDrops == 0)
		return false;
	CPostFX::GetBackBuffer(Scene.camera);
	return true;
}

// Envia vértices e índices direto da memória, sem realocar VBO/IBO a cada quadro chuvoso.
void
Btv9RenderIm2dUV2(int glPrim, const void *vertices, const RwImVertexIndex *indices, int numIndices, int xformUniform,
                  const rw::gl3::AttribDesc *attribs, int numAttribs)
{
	using namespace rw::gl3;
	assert(im2dOverrideShader);
	if(im2dOverrideShader)
		im2dOverrideShader->use();

	bindElementBuffer(0);
	bindArrayBuffer(0);
	uint32 mask = 0;
	for(int i = 0; i < numAttribs; i++)
		mask |= 1u << attribs[i].index;
	setEnabledAttribs(mask);
	for(int i = 0; i < numAttribs; i++){
		const AttribDesc &a = attribs[i];
		glVertexAttribPointer(a.index, a.size, a.type, a.normalized, a.stride, (const uint8*)vertices + a.offset);
	}

	// de pixels para coordenadas de recorte
	const rw::Raster *fb = ((rw::Camera*)rw::engine->currentCamera)->frameBuffer;
	GLfloat xform[4] = { 2.0f/fb->width, -2.0f/fb->height, -1.0f, 1.0f };
	setUniform(xformUniform, xform);

	flushCache();
	glDrawElements(glPrim, numIndices, GL_UNSIGNED_SHORT, indices);
}

// Com BTV9_KMS_HEIGHT, o controlador de vídeo amplia uma imagem menor que o modo da TV.
void
Btv9KmsCameraRect(RwRect *r)
{
	if(KmsHeight() > 0){
		r->w = RsGlobal.maximumWidth;
		r->h = RsGlobal.maximumHeight;
	}
}

void
Btv9KmsScreenSize(SDL_Window *window)
{
	if(KmsHeight() <= 0)
		return;
	int width = 0, height = 0;
	SDL_GL_GetDrawableSize(window, &width, &height);
	if(width > 0 && height > 0){
		RsGlobal.width = RsGlobal.maximumWidth = width;
		RsGlobal.height = RsGlobal.maximumHeight = height;
	}
}

// Passo fracionário (33,33 ms em 30 fps, não 34) e SDL_Delay no lugar da espera ocupada.
bool
Btv9FrameDue(void)
{
	static double nextFrameMs = 0.0;
	if(!FrontEndMenuManager.m_PrefsFrameLimiter)
		return true;
	const double targetMs = 1000.0 / (double)RsGlobal.maxFPS;
	const double nowMs = RsTimer();
	if(nextFrameMs == 0.0 || nowMs - nextFrameMs > targetMs * 2.0)
		nextFrameMs = nowMs;
	if(nowMs + 0.25 >= nextFrameMs){
		nextFrameMs += targetMs;
		return true;
	}
	const double rem = nextFrameMs - nowMs;
	if(rem > 1.5)
		SDL_Delay((Uint32)(rem - 1.0));
	return false;
}
