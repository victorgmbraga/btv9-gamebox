#include "tela.h"

#include "base.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <gbm.h>
#include <poll.h>
#include <unistd.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

int64_t agoraMs()
{
	timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

namespace
{

class TelaKms : public Tela
{
public:
	~TelaKms() override;
	int largura() const override { return mModo.hdisplay; }
	int altura() const override { return mModo.vdisplay; }
	void mostra() override;
	bool abre(int w, int h);

private:
	struct Quadro { gbm_bo* bo = nullptr; uint32_t fb = 0; };
	bool acha(int w, int h);
	bool contexto();
	uint32_t registraFb(gbm_bo* bo);
	void espera(); // a troca de quadro anterior terminar
	static void trocou(int, unsigned int, unsigned int, unsigned int, void* eu) { ((TelaKms*)eu)->mTrocando = false; }

	int mFd = -1;
	uint32_t mConector = 0, mCrtc = 0;
	drmModeModeInfo mModo = {};
	drmModeCrtc* mAntes = nullptr; // o console (720p), devolvido na saída
	gbm_device* mGbm = nullptr;
	gbm_surface* mSup = nullptr;
	EGLDisplay mEgl = EGL_NO_DISPLAY;
	EGLSurface mSupEgl = EGL_NO_SURFACE;
	EGLContext mCtx = EGL_NO_CONTEXT;
	Quadro mAtual, mProximo;
	bool mTrocando = false, mLigada = false;
};

// Quanto o modo serve: o de TV (148,5 MHz, 60 Hz exatos) antes dos parecidos.
int nota(const drmModeModeInfo& m, int w, int h)
{
	if(m.flags & DRM_MODE_FLAG_INTERLACE)
		return -1;
	const int hz = (int)((m.clock * 1000LL + m.htotal * m.vtotal / 2) / (m.htotal * m.vtotal));
	int n = 0;
	if(m.hdisplay == w && m.vdisplay == h)
		n += 1000;
	else if(m.hdisplay > 1920 || m.vdisplay > 1080)
		return -1; // a GPU não dá conta de mais que 1080p
	else if(m.type & DRM_MODE_TYPE_PREFERRED)
		n += 500;
	else
		n += m.vdisplay / 10;
	if(hz == 60)
		n += 100;
	if(m.clock % 1000 == 0 || m.clock % 1000 == 500 || m.clock % 1000 == 250)
		n += 10; // 60,00 e não 59,94
	if((m.flags & DRM_MODE_FLAG_PHSYNC) && (m.flags & DRM_MODE_FLAG_PVSYNC))
		n += 5;
	return n;
}

bool TelaKms::acha(int w, int h)
{
	drmModeRes* res = drmModeGetResources(mFd);
	if(!res)
		return false;
	for(int i = 0; i < res->count_connectors && !mConector; i++)
	{
		drmModeConnector* c = drmModeGetConnector(mFd, res->connectors[i]);
		// TV desligada na tomada aparece como desconectada; usa mesmo assim se houver lista de modos
		if(c && c->count_modes > 0 && c->connection != DRM_MODE_DISCONNECTED)
		{
			int melhor = -1;
			for(int m = 0; m < c->count_modes; m++)
				if(nota(c->modes[m], w, h) > melhor)
				{
					melhor = nota(c->modes[m], w, h);
					mModo = c->modes[m];
				}
			for(int e = 0; melhor >= 0 && e < c->count_encoders && !mCrtc; e++)
			{
				drmModeEncoder* en = drmModeGetEncoder(mFd, c->encoders[e]);
				if(!en)
					continue;
				if(en->crtc_id)
					mCrtc = en->crtc_id;
				for(int k = 0; k < res->count_crtcs && !mCrtc; k++)
					if(en->possible_crtcs & (1u << k))
						mCrtc = res->crtcs[k];
				drmModeFreeEncoder(en);
			}
			if(mCrtc)
				mConector = c->connector_id;
		}
		if(c)
			drmModeFreeConnector(c);
	}
	drmModeFreeResources(res);
	return mConector != 0;
}

bool TelaKms::abre(int w, int h)
{
	// quem acabou de sair (Plymouth, um jogo) pode levar um instante para largar a tela
	const int64_t limite = agoraMs() + 8000;
	bool semTv = false;
	while(semTv || agoraMs() < limite)
	{
		bool ocupada = false;
		for(int n = 0; n < 4; n++)
		{
			mFd = open(("/dev/dri/card" + std::to_string(n)).c_str(), O_RDWR | O_CLOEXEC);
			if(mFd < 0)
				continue;
			if(!acha(w, h))
				; // placa sem saída de vídeo, ou TV desconectada
			else if(!drmIsMaster(mFd) && drmSetMaster(mFd) != 0)
				ocupada = true;
			else
			{
				mAntes = drmModeGetCrtc(mFd, mCrtc);
				return contexto();
			}
			mConector = mCrtc = 0;
			close(mFd);
			mFd = -1;
		}
		if(!ocupada && !semTv)
			registra("nenhuma TV ligada: esperando");
		semTv = !ocupada; // sem TV não há o que fazer além de esperar
		usleep((semTv ? 1000 : 100) * 1000);
		sigset_t sinais; // seguros por Launcher::seguraSinais()
		if(!sigpending(&sinais) && (sigismember(&sinais, SIGTERM) || sigismember(&sinais, SIGINT)))
			return false;
	}
	registra("a tela está em uso por outro programa");
	return false;
}

bool TelaKms::contexto()
{
	mGbm = gbm_create_device(mFd);
	if(!mGbm)
	{
		registra("GBM não abriu");
		return false;
	}
	auto pegaTela = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
	mEgl = pegaTela ? pegaTela(EGL_PLATFORM_GBM_KHR, mGbm, nullptr) : eglGetDisplay((EGLNativeDisplayType)mGbm);
	if(mEgl == EGL_NO_DISPLAY || !eglInitialize(mEgl, nullptr, nullptr) || !eglBindAPI(EGL_OPENGL_ES_API))
	{
		registra("EGL não iniciou (0x%x)", eglGetError());
		return false;
	}

	// sem canal alfa na tela: com ele, o Amlogic mistura o quadro com o que estiver em outro plano
	const EGLint pedido[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 0, EGL_STENCIL_SIZE, 0, EGL_NONE };
	EGLConfig lista[128], conf = nullptr;
	EGLint n = 0, formato = 0;
	eglChooseConfig(mEgl, pedido, lista, 128, &n);
	for(uint32_t f : { GBM_FORMAT_XRGB8888, GBM_FORMAT_ARGB8888 })
		for(int i = 0; i < n && !conf; i++)
			if(eglGetConfigAttrib(mEgl, lista[i], EGL_NATIVE_VISUAL_ID, &formato) && (uint32_t)formato == f)
				conf = lista[i];
	if(!conf)
	{
		registra("EGL sem formato de tela");
		return false;
	}
	eglGetConfigAttrib(mEgl, conf, EGL_NATIVE_VISUAL_ID, &formato);
	mSup = gbm_surface_create(mGbm, largura(), altura(), formato, GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING);
	const EGLint es2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	mCtx = eglCreateContext(mEgl, conf, EGL_NO_CONTEXT, es2);
	if(mSup)
		mSupEgl = eglCreateWindowSurface(mEgl, conf, (EGLNativeWindowType)mSup, nullptr);
	if(!mSup || mCtx == EGL_NO_CONTEXT || mSupEgl == EGL_NO_SURFACE || !eglMakeCurrent(mEgl, mSupEgl, mSupEgl, mCtx))
	{
		registra("EGL sem superfície (0x%x)", eglGetError());
		return false;
	}
	registra("tela %dx%d (%d kHz), %s", largura(), altura(), mModo.clock, (const char*)glGetString(GL_RENDERER));
	return true;
}

uint32_t TelaKms::registraFb(gbm_bo* bo)
{
	// cada buffer é registrado uma vez; o número fica guardado nele
	if(void* g = gbm_bo_get_user_data(bo))
		return (uint32_t)(uintptr_t)g;
	uint32_t fb = 0;
	const uint32_t h[4] = { gbm_bo_get_handle(bo).u32 }, passo[4] = { gbm_bo_get_stride(bo) }, desvio[4] = { 0 };
	if(drmModeAddFB2(mFd, gbm_bo_get_width(bo), gbm_bo_get_height(bo), gbm_bo_get_format(bo), h, passo, desvio, &fb, 0))
	{
		registra("drmModeAddFB2: %s", strerror(errno));
		return 0;
	}
	gbm_bo_set_user_data(bo, (void*)(uintptr_t)fb, [](gbm_bo* b, void* g) {
		drmModeRmFB(gbm_device_get_fd(gbm_bo_get_device(b)), (uint32_t)(uintptr_t)g);
	});
	return fb;
}

void TelaKms::espera()
{
	drmEventContext ev = {};
	ev.version = 2;
	ev.page_flip_handler = trocou;
	const int64_t limite = agoraMs() + 1000;
	while(mTrocando)
	{
		pollfd p = { mFd, POLLIN, 0 };
		if(poll(&p, 1, 100) > 0)
			drmHandleEvent(mFd, &ev);
		else if(agoraMs() > limite)
		{
			registra("a troca de quadro não terminou");
			mTrocando = false;
		}
	}
	// o quadro novo está na tela: o anterior já pode ser reaproveitado
	if(mProximo.bo)
	{
		if(mAtual.bo)
			gbm_surface_release_buffer(mSup, mAtual.bo);
		mAtual = mProximo;
		mProximo = Quadro();
	}
}

void TelaKms::mostra()
{
	eglSwapBuffers(mEgl, mSupEgl);
	Quadro q;
	q.bo = gbm_surface_lock_front_buffer(mSup);
	q.fb = q.bo ? registraFb(q.bo) : 0;
	if(!q.fb)
		return;
	// só espera pela troca anterior: a GPU já trabalha neste quadro enquanto isso
	espera();
	if(!mLigada)
	{
		if(drmModeSetCrtc(mFd, mCrtc, q.fb, 0, 0, &mConector, 1, &mModo))
			registra("drmModeSetCrtc: %s", strerror(errno));
		mLigada = true;
		if(mAtual.bo)
			gbm_surface_release_buffer(mSup, mAtual.bo);
		mAtual = q;
		return;
	}
	if(drmModePageFlip(mFd, mCrtc, q.fb, DRM_MODE_PAGE_FLIP_EVENT, this))
	{
		registra("drmModePageFlip: %s", strerror(errno));
		gbm_surface_release_buffer(mSup, q.bo);
		return;
	}
	mTrocando = true;
	mProximo = q;
}

TelaKms::~TelaKms()
{
	espera();
	if(mEgl != EGL_NO_DISPLAY)
		eglMakeCurrent(mEgl, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	// devolve o modo do console: o SDL dos jogos usa o modo que encontra ligado (720p)
	if(mAntes && mAntes->mode_valid && mLigada)
		drmModeSetCrtc(mFd, mAntes->crtc_id, mAntes->buffer_id, mAntes->x, mAntes->y, &mConector, 1, &mAntes->mode);
	if(mAntes)
		drmModeFreeCrtc(mAntes);
	if(mSupEgl != EGL_NO_SURFACE)
		eglDestroySurface(mEgl, mSupEgl);
	if(mCtx != EGL_NO_CONTEXT)
		eglDestroyContext(mEgl, mCtx);
	if(mAtual.bo)
		gbm_surface_release_buffer(mSup, mAtual.bo);
	if(mSup)
		gbm_surface_destroy(mSup);
	if(mEgl != EGL_NO_DISPLAY)
		eglTerminate(mEgl);
	if(mGbm)
		gbm_device_destroy(mGbm);
	if(mFd >= 0)
		close(mFd); // o último a fechar devolve a tela ao console
}

} // namespace

std::unique_ptr<Tela> Tela::kms(int w, int h)
{
	auto t = std::make_unique<TelaKms>();
	if(!t->abre(w, h))
		return nullptr;
	return t;
}
