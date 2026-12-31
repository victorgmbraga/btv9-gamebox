#include "inicio.h"

#include "base.h"
#include "desenho.h"
#include "launcher.h"
#include <cmath>

using namespace Desenho;

static const size_t MAX_ITENS = 12; // com "Mais", que é sempre o último
static const size_t MAX_APPS = 6;
static const int A_VISTA = 8;       // 8 x 195 + 7 x 24 = a largura útil
static const float TW = 195, TH = 124, VAO = 24, MARGEM = 96;
static const int T_FUNDO = 200, T_ANEL = 120, ESPERA = 540, RITMO = 140;
static const uint32_t BRANCO = 0xF4F3F0FF;

Inicio::Inicio() : mTroca(T_FUNDO)
{
	const Dados& d = Launcher::dados;
	for(const Atalho& a : d.apps)
		if(mItens.size() < MAX_APPS)
			poe(Item::APP, a);
	for(const Atalho& a : d.recentes())
		if(mItens.size() < MAX_ITENS - 1)
			poe(Item::JOGO, a);
	if(!d.jogos.empty())
		poe(Item::JOGOS, { "Mais", "", "" });
	if(mItens.empty())
		poe(Item::JOGOS, { "Nenhum atalho", "", "" });

	// o foco fica no mesmo item, mesmo que ele tenha mudado de lugar (jogo que acabou de fechar)
	const auto it = Launcher::dados.memoria.find("inicio");
	for(size_t i = 0; it != Launcher::dados.memoria.end() && i < mItens.size(); i++)
		if(mItens[i].chave == it->second)
			mCursor = (int)i;
	mAnel = (float)mCursor;
	rola();
	mRolagem = (float)mPrimeiro;
	mFundo = mItens[mCursor];
}

void Inicio::poe(Item::Tipo tipo, const Atalho& a)
{
	Item i;
	i.tipo = tipo;
	i.atalho = a;
	i.chave = tipo == Item::JOGOS ? "jogos" : a.comando;
	if(tipo == Item::JOGOS)
		i.cor = 0xA8432FFF;
	else if(tipo == Item::APP)
		i.cor = a.imagem.empty() || !existe(a.imagem) ? 0x1D4E5FFF : 0x17181BFF;
	Fonte& t = Fonte::desenho(84, Fonte::SEMI);
	Fonte& r = Fonte::desenho(34, Fonte::SEMI);
	i.titulo = t.escreve(t.cabe(a.nome, u(1500)));
	i.rotulo = r.escreve(r.cabe(a.nome, u(TW - 24)));
	mItens.push_back(i);
}

void Inicio::move(int d)
{
	mCursor = std::max(0, std::min((int)mItens.size() - 1, mCursor + d));
	rola();
	Launcher::dados.memoria["inicio"] = mItens[mCursor].chave;
}

// a fileira só desliza o bastante para o item em foco aparecer inteiro
void Inicio::rola()
{
	mPrimeiro = std::max(mCursor - A_VISTA + 1, std::min(mPrimeiro, mCursor));
}

void Inicio::acao(Acao a, bool apertou)
{
	if(a == ESQUERDA || a == DIREITA)
	{
		const int d = a == ESQUERDA ? -1 : 1;
		if(apertou)
		{
			mRepete.comeca(d, 0, ESPERA);
			move(d);
		}
		else if(mRepete.dx == d)
			mRepete.para();
	}
	else if(a == BOTAO_A && apertou)
	{
		mRepete.para();
		const Item& i = mItens[mCursor];
		Launcher::dados.memoria["inicio"] = i.chave;
		if(i.tipo == Item::JOGOS)
			Launcher::mostraGrade();
		else
			Launcher::lanca(i.atalho);
	}
}

bool Inicio::pronto(const Item& i) const
{
	return i.tipo != Item::JOGO || Launcher::capas->pede(i.atalho.imagem, Capas::ORIGINAL)->estado != Capas::Capa::FILA;
}

int Inicio::passa(int dt)
{
	if(mRepete.passa(dt, RITMO))
		move(mRepete.dx);

	const int quadro = std::min(dt, 34);
	mTroca = std::min(T_FUNDO, mTroca + quadro);
	const auto aproxima = [&](float& onde, int destino)
	{
		const float falta = destino - onde, passo = (float)quadro / T_ANEL * std::max(1.0f, fabsf(falta));
		onde = fabsf(falta) <= passo ? (float)destino : onde + (falta > 0 ? passo : -passo);
	};
	aproxima(mAnel, mCursor);
	aproxima(mRolagem, mPrimeiro);

	// só troca quando a imagem nova já foi lida: nunca aparece um fundo vazio
	const Item& foco = mItens[mCursor];
	if(mFundo.chave != foco.chave && mTroca >= T_FUNDO && pronto(foco))
	{
		mFundoAntes = mFundo;
		mFundo = foco;
		mTroca = 0;
	}
	return mTroca < T_FUNDO || mAnel != mCursor || mRolagem != mPrimeiro ? 0 : mRepete.falta();
}

// O escurecimento vai na cor dos vértices, no mesmo desenho da imagem: uma camada de tela cheia só.
void Inicio::fundo(const Item& item, float alfa) const
{
	const float W = largura(), H = altura();
	Capas& capas = *Launcher::capas;
	GLuint tex = 0;
	uint32_t cor = item.cor;
	float u0 = 0, u1 = 1, v0 = 0, v1 = 1;
	if(item.tipo == Item::JOGO)
	{
		const auto c = capas.pede(item.atalho.imagem, Capas::ORIGINAL);
		if(c->estado == Capas::Capa::PRONTA)
		{
			// escala inteira que cobre a tela; sobra cortada dos dois lados e, na vertical, mais em cima
			const float k = std::max(1.0f, std::max(ceilf(W / c->w), ceilf(H / c->h)));
			const float vw = W / k / c->w, vh = H / k / c->h;
			u0 = floorf((1 - vw) / 2 * c->w) / c->w;
			u1 = u0 + vw;
			v0 = floorf((1 - vh) * 0.62f * c->h) / c->h;
			v1 = v0 + vh;
			tex = c->tex;
			cor = 0xFFFFFFFF;
		}
	}

	static const float FAIXAS[5][2] = { { 0, 0.30f }, { 0.20f, 1 }, { 0.34f, 1 }, { 0.66f, 0.18f }, { 1, 0.07f } }; // altura, brilho
	Vertice v[10];
	for(int i = 0; i < 5; i++)
	{
		const float y = FAIXAS[i][0], b = FAIXAS[i][1], t = v0 + (v1 - v0) * y;
		const uint32_t c = converte((uint32_t)((cor >> 24) * b) << 24 | (uint32_t)((cor >> 16 & 0xFF) * b) << 16 |
			(uint32_t)((cor >> 8 & 0xFF) * b) << 8 | (uint32_t)(255 * alfa));
		v[i * 2]     = { 0, H * y, u0, t, c };
		v[i * 2 + 1] = { W, H * y, u1, t, c };
	}
	faixa(v, 10, tex, alfa >= 1 ? COPIA : NORMAL);

	if(item.tipo == Item::APP)
	{
		const auto c = capas.pede(item.atalho.imagem, Capas::CABER, (int)u(690), (int)u(330));
		if(c->estado == Capas::Capa::PRONTA)
			cartao(c->tex, roundf((W - c->w) / 2), roundf(H * 0.37f - c->h / 2.0f), c->w, c->h, 0, comAlfa(0xFFFFFFFF, alfa));
	}
}

void Inicio::desenha()
{
	Capas& capas = *Launcher::capas;
	const float W = largura();
	const Item& foco = mItens[mCursor];
	const float t = (float)mTroca / T_FUNDO;
	fundo(t < 1 ? mFundoAntes : mFundo, 1);
	if(t < 1)
		fundo(mFundo, t);

	// vizinhos já lidos deixam a troca imediata
	for(int i : { mCursor - 1, mCursor + 1 })
		if(i >= 0 && i < (int)mItens.size() && mItens[i].tipo == Item::JOGO)
			capas.pede(mItens[i].atalho.imagem, Capas::ORIGINAL);

	// título do item em foco (não espera o fundo)
	const float yTitulo = u(1080 - 284 - 41 - 84);
	foco.titulo.desenha(u(MARGEM), yTitulo - u(22), BRANCO);
	const Texto hora = Fonte::desenho(38, Fonte::MEDIO).escreve(Launcher::hora);
	hora.desenha(W - u(MARGEM) - hora.w, u(52), BRANCO);

	const float y = u(1080 - 72 - TH), w = roundf(u(TW)), h = roundf(u(TH));
	for(size_t i = 0; i < mItens.size(); i++)
	{
		const Item& it = mItens[i];
		const bool app = it.tipo == Item::APP;
		const float x = roundf(u(MARGEM + (i - mRolagem) * (TW + VAO)));
		const float a = 0.72f + 0.28f * std::max(0.0f, 1 - fabsf(mAnel - i));
		const auto c = app ? capas.pede(it.atalho.imagem, Capas::CABER, (int)u(125), (int)u(70)) : capas.pede(it.atalho.imagem, Capas::COBRIR, (int)w, (int)h);
		if(x + w <= 0 || x >= W) // fora da tela: só deixa a imagem lida
			continue;
		const bool ok = c->estado == Capas::Capa::PRONTA;
		if(app || !ok)
			cartao(0, x, y, w, h, u(16), comAlfa(it.cor, a));
		if(ok && app)
			cartao(c->tex, roundf(x + (w - c->w) / 2), roundf(y + (h - c->h) / 2), c->w, c->h, 0, comAlfa(0xFFFFFFFF, a));
		else if(ok)
			cartao(c->tex, x, y, w, h, u(16), comAlfa(0xFFFFFFFF, a));
		else if(c->estado == Capas::Capa::FALHOU) // sem imagem: o nome no lugar dela
			it.rotulo.desenha(x + (w - it.rotulo.w) / 2, y + (h - it.rotulo.h) / 2, comAlfa(BRANCO, a));
	}
	contorno(u(MARGEM + (mAnel - mRolagem) * (TW + VAO)) - u(4), y - u(4), w + u(8), h + u(8), u(20), u(5), 0xFFFFFFFF);
}
