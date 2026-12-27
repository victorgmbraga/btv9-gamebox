#include "tela.h"

#include "base.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <cstdio>
#include <vector>

namespace
{

// Desenha num buffer da GPU (ou do Mesa por software) sem usar a tela: serve para comparar imagens.
class TelaMemoria : public Tela
{
public:
	int largura() const override { return mW; }
	int altura() const override { return mH; }
	void mostra() override { glFinish(); }

	bool abre(int w, int h)
	{
		mW = w;
		mH = h;
		auto pegaTela = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
		EGLDisplay d = pegaTela ? pegaTela(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr) : EGL_NO_DISPLAY;
		if(d == EGL_NO_DISPLAY || !eglInitialize(d, nullptr, nullptr) || !eglBindAPI(EGL_OPENGL_ES_API))
			return false;
		const EGLint pedido[] = { EGL_SURFACE_TYPE, 0, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE };
		const EGLint es2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
		EGLConfig conf;
		EGLint n = 0;
		if(!eglChooseConfig(d, pedido, &conf, 1, &n) || n < 1)
			return false;
		const EGLContext ctx = eglCreateContext(d, conf, EGL_NO_CONTEXT, es2);
		if(ctx == EGL_NO_CONTEXT || !eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx))
			return false;
		GLuint tex, fbo;
		glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		glGenFramebuffers(1, &fbo);
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
		return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	}

	bool grava(const std::string& caminho) override
	{
		std::vector<unsigned char> px((size_t)mW * mH * 4), linha((size_t)mW * 3);
		glReadPixels(0, 0, mW, mH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
		FILE* f = fopen(caminho.c_str(), "wb");
		if(!f)
			return false;
		fprintf(f, "P6\n%d %d\n255\n", mW, mH);
		for(int y = mH - 1; y >= 0; y--) // o GL conta as linhas de baixo para cima
		{
			for(int x = 0; x < mW; x++)
				for(int k = 0; k < 3; k++)
					linha[x * 3 + k] = px[((size_t)y * mW + x) * 4 + k];
			fwrite(linha.data(), 1, linha.size(), f);
		}
		return fclose(f) == 0;
	}

private:
	int mW = 0, mH = 0;
};

} // namespace

std::unique_ptr<Tela> Tela::memoria(int w, int h)
{
	auto t = std::make_unique<TelaMemoria>();
	if(!t->abre(w, h))
	{
		registra("EGL sem tela não abriu (0x%x)", eglGetError());
		return nullptr;
	}
	return t;
}
