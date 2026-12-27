#include "capas.h"

#include "base.h"
#include "desenho.h"
#include "stb_image.h"
#include <algorithm>
#include <cmath>
#include <sys/eventfd.h>
#include <unistd.h>

static const size_t MAX_CAPAS = 28;             // grade: 12 à vista e 8 vizinhas; ~0,5 MB cada na grade
static const unsigned int QUADROS_NA_FILA = 20; // pedido abandonado (rolagem rápida) sai da fila

Capas::Capas()
{
	mAviso = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
	mLinha = std::thread(&Capas::trabalha, this);
}

Capas::~Capas()
{
	{
		std::lock_guard<std::mutex> t(mTrava);
		mFim = true;
	}
	mCond.notify_all();
	mLinha.join();
	esquece();
	close(mAviso);
}

std::shared_ptr<Capas::Capa> Capas::pede(const std::string& caminho, Modo modo, int w, int h)
{
	const std::string chave = std::to_string(modo) + ":" + std::to_string(w) + "x" + std::to_string(h) + ":" + caminho;
	std::shared_ptr<Capa>& c = mCapas[chave];
	if(!c)
	{
		c = std::make_shared<Capa>();
		c->caminho = caminho;
		c->modo = modo;
		c->pedidoW = w;
		c->pedidoH = h;
		if(caminho.empty())
			c->estado = Capa::FALHOU;
		else
		{
			{
				std::lock_guard<std::mutex> t(mTrava);
				mFila.push_back(c);
			}
			mCond.notify_one();
		}
	}
	c->uso = mQuadro;
	return c;
}

bool Capas::ocupada()
{
	std::lock_guard<std::mutex> t(mTrava);
	return mLendo || !mFila.empty() || !mLidas.empty();
}

bool Capas::quadro()
{
	mQuadro++;

	std::shared_ptr<Capa> envia[2]; // duas por quadro: o envio de muitas de uma vez faria a rolagem engasgar
	bool faltam;
	{
		std::lock_guard<std::mutex> t(mTrava);
		for(auto& e : envia)
			if(!mLidas.empty())
			{
				e = mLidas.front();
				mLidas.pop_front();
			}
		faltam = !mLidas.empty();
		mFila.remove_if([this](const std::shared_ptr<Capa>& c) { return mQuadro - c->uso > QUADROS_NA_FILA; });
	}
	for(auto& c : envia)
	{
		if(!c || c.use_count() == 1) // descartada por esquece() enquanto era lida
			continue;
		if(c->px.empty())
		{
			c->estado = Capa::FALHOU;
			continue;
		}
		c->tex = Desenho::textura(c->w, c->h, c->px.data());
		std::vector<unsigned char>().swap(c->px);
		c->estado = Capa::PRONTA;
		c->desde = agoraMs();
	}
	for(auto& e : envia)
		e.reset();

	for(auto it = mCapas.begin(); it != mCapas.end(); )
	{
		// saiu da fila sem ser lida: esquece, para poder ser pedida de novo
		if(it->second->estado == Capa::FILA && it->second.use_count() == 1)
			it = mCapas.erase(it);
		else
			++it;
	}
	while(mCapas.size() > MAX_CAPAS)
	{
		auto velha = mCapas.end();
		for(auto it = mCapas.begin(); it != mCapas.end(); ++it)
			if(it->second->estado != Capa::FILA && mQuadro - it->second->uso > 1 &&
				(velha == mCapas.end() || it->second->uso < velha->second->uso))
				velha = it;
		if(velha == mCapas.end())
			break;
		if(velha->second->tex)
			glDeleteTextures(1, &velha->second->tex);
		mCapas.erase(velha);
	}
	return faltam;
}

void Capas::esquece()
{
	{
		std::lock_guard<std::mutex> t(mTrava);
		mFila.clear();
		mLidas.clear();
	}
	for(auto& c : mCapas)
		if(c.second->tex)
			glDeleteTextures(1, &c.second->tex);
	mCapas.clear();
}

void Capas::trabalha()
{
	std::unique_lock<std::mutex> t(mTrava);
	while(true)
	{
		mCond.wait(t, [this] { return mFim || !mFila.empty(); });
		if(mFim)
			return;
		std::shared_ptr<Capa> c = mFila.front();
		mFila.pop_front();
		mLendo++;
		t.unlock();
		if(!carrega(*c))
			c->px.clear();
		t.lock();
		mLendo--;
		mLidas.push_back(std::move(c));
		const uint64_t um = 1;
		if(write(mAviso, &um, sizeof(um)) < 0) {} // já há aviso pendente
	}
}

// recorte (sx, sy, sw, sh) da origem -> dw x dh, por média de área, em duas passadas
static std::vector<unsigned char> ajusta(const unsigned char* o, int ow, int oh, float sx, float sy, float sw, float sh, int dw, int dh)
{
	struct Peso { int i; float p; };
	auto pesos = [](float inicio, float tam, int destino, int limite) {
		std::vector<std::vector<Peso>> r(destino);
		const float passo = tam / destino;
		for(int d = 0; d < destino; d++)
		{
			const float a = inicio + d * passo, b = a + passo;
			float soma = 0;
			for(int i = std::max(0, (int)floorf(a)); i < std::min(limite, (int)ceilf(b)); i++)
			{
				const float p = std::min(b, i + 1.0f) - std::max(a, (float)i);
				if(p > 0.0005f) { r[d].push_back({ i, p }); soma += p; }
			}
			if(r[d].empty()) { r[d].push_back({ std::max(0, std::min(limite - 1, (int)a)), 1 }); soma = 1; }
			for(auto& p : r[d]) p.p /= soma;
		}
		return r;
	};
	const auto px = pesos(sx, sw, dw, ow), py = pesos(sy, sh, dh, oh);

	const int l0 = py.front().front().i, l1 = py.back().back().i;
	std::vector<float> meio((size_t)(l1 - l0 + 1) * dw * 4);
	for(int y = l0; y <= l1; y++)
		for(int x = 0; x < dw; x++)
		{
			float* m = &meio[((size_t)(y - l0) * dw + x) * 4];
			for(const auto& p : px[x])
			{
				const unsigned char* s = &o[((size_t)y * ow + p.i) * 4];
				for(int k = 0; k < 4; k++) m[k] += s[k] * p.p;
			}
		}
	std::vector<unsigned char> r((size_t)dw * dh * 4);
	for(int y = 0; y < dh; y++)
		for(int x = 0; x < dw; x++)
		{
			float s[4] = { 0, 0, 0, 0 };
			for(const auto& p : py[y])
			{
				const float* m = &meio[((size_t)(p.i - l0) * dw + x) * 4];
				for(int k = 0; k < 4; k++) s[k] += m[k] * p.p;
			}
			for(int k = 0; k < 4; k++) r[((size_t)y * dw + x) * 4 + k] = (unsigned char)(s[k] + 0.5f);
		}
	return r;
}

bool Capas::carrega(Capa& c)
{
	std::string dados;
	if(!le(c.caminho, dados))
		return false;
	int w = 0, h = 0;
	unsigned char* img = nullptr;
	const stbi_uc* bytes = (const stbi_uc*)dados.data();
	// fotos enormes estourariam a memória do aparelho
	if(stbi_info_from_memory(bytes, (int)dados.size(), &w, &h, nullptr) && w > 0 && h > 0 && (int64_t)w * h <= 4096 * 4096)
		img = stbi_load_from_memory(bytes, (int)dados.size(), &w, &h, nullptr, 4);
	if(!img)
	{
		registra("imagem não abriu: %s", c.caminho.c_str());
		return false;
	}

	float op = (float)w / h, sx = 0, sy = 0, sw = (float)w, sh = (float)h;
	if(c.modo == ORIGINAL && w <= 2048 && h <= 2048)
	{
		c.w = w;
		c.h = h;
		c.px.assign(img, img + (size_t)w * h * 4);
	}
	else
	{
		if(c.modo == COBRIR)
		{
			const float dp = (float)c.pedidoW / c.pedidoH;
			c.w = c.pedidoW;
			c.h = c.pedidoH;
			// SNES, Mega Drive, PlayStation...: a TV antiga mostrava tudo em 4:3, seja qual for a resolução
			if(op > 1.13f && op < 1.46f)
				op = 4.0f / 3.0f;
			if(op > dp) { sw = w * dp / op; sx = (w - sw) / 2; }
			else        { sh = h * op / dp; sy = (h - sh) / 2; }
		}
		else
		{
			const float pw = c.modo == CABER ? c.pedidoW : 2048, ph = c.modo == CABER ? c.pedidoH : 2048;
			const float esc = std::min(pw / w, ph / h);
			c.w = std::max(1, (int)(w * esc + 0.5f));
			c.h = std::max(1, (int)(h * esc + 0.5f));
		}
		c.px = ajusta(img, w, h, sx, sy, sw, sh, c.w, c.h);
	}
	stbi_image_free(img);
	return true;
}
