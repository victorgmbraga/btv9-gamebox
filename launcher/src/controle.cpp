// CONFIGURAR CONTROLE: escolhe o controle segurando um botão dele e pergunta o que cada botão faz.
#include "menus.h"

#include "base.h"
#include "caixas.h"
#include "launcher.h"
#include <cmath>
#include <linux/input-event-codes.h>

using namespace Desenho;

static const int SEGURA = 1000; // ms para escolher o controle ou pular um botão

static const struct { Acao acao; const char* nome; const char* icone; bool opcional; } PASSOS[] = {
	{ CIMA,     "DIRECIONAL CIMA",     "controle/dpad_up.svg",       false },
	{ BAIXO,    "DIRECIONAL BAIXO",    "controle/dpad_down.svg",     false },
	{ ESQUERDA, "DIRECIONAL ESQUERDA", "controle/dpad_left.svg",     false },
	{ DIREITA,  "DIRECIONAL DIREITA",  "controle/dpad_right.svg",    false },
	{ START,    "START",               "controle/button_start.svg",  true },
	{ SELECT,   "SELECIONAR",          "controle/button_select.svg", true },
	{ BOTAO_A,  "BOTÃO A",             "controle/buttons_south.svg", false },
	{ BOTAO_B,  "BOTÃO B",             "controle/buttons_east.svg",  false },
	{ BOTAO_X,  "BOTÃO X",             "controle/buttons_west.svg",  true },
	{ BOTAO_Y,  "BOTÃO Y",             "controle/buttons_north.svg", true },
	{ BOTAO_LB, "OMBRO ESQUERDO",      "controle/button_l.svg",      true },
	{ BOTAO_RB, "OMBRO DIREITO",       "controle/button_r.svg",      true },
};
static const int QUANTOS = sizeof(PASSOS) / sizeof(PASSOS[0]);

// Enquanto uma destas caixas está aberta, ela recebe os botões sem tradução.
class Bruta : public Camada
{
public:
	Bruta()
	{
		Launcher::entrada->bruto = [this](Entrada::Aparelho& a, const Entrada::Peca& p, bool apertou) {
			Launcher::tocou();
			Launcher::redesenha();
			if(!a.controle) // teclado ou controle remoto: só para desistir
			{
				const auto m = a.mapa.find(p);
				if(apertou && m != a.mapa.end() && m->second == BOTAO_B)
					encerra();
			}
			else
				recebe(a, p, apertou);
		};
	}
	void acao(Acao, bool) override {}

protected:
	virtual void recebe(Entrada::Aparelho& a, const Entrada::Peca& p, bool apertou) = 0;
	void encerra()
	{
		// a função em uso está dentro de "bruto": só pode ser apagada depois que ela terminar
		mFim = true;
		Launcher::redesenha();
	}
	bool acabou()
	{
		if(mFim)
		{
			Launcher::entrada->bruto = nullptr;
			Launcher::fecha(this);
		}
		return mFim;
	}

private:
	bool mFim = false;
};

// ---------------------------------------------------------------- quem é quem

class Configura : public Bruta
{
public:
	explicit Configura(const std::string& caminho) : mCaminho(caminho)
	{
		const Entrada::Aparelho* a = Launcher::entrada->acha(caminho);
		mSubtitulo = a ? "CONTROLE " + std::to_string(Launcher::entrada->numero(*a)) : "";
		for(const auto& p : PASSOS)
		{
			Lista::Linha l;
			l.texto = p.nome;
			l.icone = svg(p.icone, (int)roundf(letraM().alturaLetra() * 1.25f));
			mLista.linhas.push_back(l);
		}
		for(int i = 0; i < QUANTOS; i++)
			mostra(i);
		mBotoes.poe("OK", [this] { salva(); });
	}

	int passa(int dt) override
	{
		if(acabou())
			return 0;
		if(!Launcher::entrada->acha(mCaminho))
		{
			encerra();
			acabou();
			Launcher::abre(std::make_unique<Mensagem>("O CONTROLE FOI DESLIGADO"));
			return 0;
		}
		if(!mSegurando || !PASSOS[mLista.cursor].opcional)
			return PARADA;
		mTempo += dt;
		if(mTempo < SEGURA)
			return SEGURA - mTempo;
		mSegurando = false;
		mMapa[mLista.cursor] = {};
		mTem[mLista.cursor] = false;
		proximo();
		return PARADA;
	}

	void desenha() override
	{
		const float w = largura() * 0.6f, h = altura() * 0.75f, x = (largura() - w) / 2, y = (altura() - h) / 2;
		const float hTitulo = letraG().altura() * 0.75f, hM = letraM().altura(), hP = letraP().altura();
		const float hLista = Lista::alturaLinha() * 5 + 2, hBotoes = Botoes::altura();
		const float vao = (h - hTitulo - hM - hP - hLista - hBotoes) / 2;
		moldura(x, y, w, h);
		float yy = y + vao;
		const Texto t = letraG().escreve("CONFIGURANDO", w, Fonte::CENTRO), s = letraM().escreve(mSubtitulo, w, Fonte::CENTRO);
		t.desenha(x, yy + (hTitulo - t.h) / 2, COR_TITULO);
		yy += hTitulo;
		s.desenha(x, yy, COR_TITULO);
		yy += hM;
		if(!mNosBotoes && PASSOS[mLista.cursor].opcional)
			letraP().escreve("SEGURE QUALQUER BOTÃO PARA PULAR", w, Fonte::CENTRO).desenha(x, yy, COR_APAGADO);
		yy += hP + vao;
		mLista.posiciona(x, yy, w, hLista);
		mLista.desenha(!mNosBotoes);
		mBotoes.desenha(x, yy + hLista, w, mNosBotoes);
	}

protected:
	void recebe(Entrada::Aparelho& a, const Entrada::Peca& p, bool apertou) override
	{
		if(a.caminho != mCaminho)
			return;
		if(!mPerguntando)
		{
			if(apertou)
				navega(p);
			return;
		}
		if(apertou && !mSegurando)
		{
			mSegurando = true;
			mPeca = p;
			mTempo = 0;
		}
		else if(!apertou && mSegurando && p == mPeca)
		{
			mSegurando = false;
			const int i = mLista.cursor;
			for(int k = 0; k < QUANTOS; k++)
				if(k != i && mTem[k] && mMapa[k] == p)
				{
					mLista.linhas[i].detalhe = "JÁ USADO";
					mLista.linhas[i].corDetalhe = COR_FRACO;
					return;
				}
			mMapa[i] = p;
			mTem[i] = true;
			proximo();
		}
	}

private:
	// depois de responder tudo, o próprio controle anda pela lista com os botões novos
	void navega(const Entrada::Peca& p)
	{
		Acao a = NADA;
		for(int i = 0; i < QUANTOS; i++)
			if(mTem[i] && mMapa[i] == p)
				a = PASSOS[i].acao;
		if(mNosBotoes)
		{
			if(a == CIMA)
				mNosBotoes = false;
			else if(a == BOTAO_A)
				salva();
		}
		else if(a == BAIXO && mLista.cursor == QUANTOS - 1)
			mNosBotoes = true;
		else if(a == CIMA || a == BAIXO)
			mLista.move(a == CIMA ? -1 : 1);
		else if(a == BOTAO_A)
		{
			mPerguntando = mSoEste = true;
			mostra(mLista.cursor);
		}
	}

	void proximo()
	{
		const int i = mLista.cursor;
		if(mSoEste || i == QUANTOS - 1)
		{
			mPerguntando = false;
			mNosBotoes = !mSoEste;
		}
		else
			mLista.move(1);
		mSoEste = false;
		mostra(i);
		mostra(mLista.cursor);
	}

	void mostra(int i)
	{
		Lista::Linha& l = mLista.linhas[i];
		const bool agora = mPerguntando && i == mLista.cursor;
		l.detalhe = agora ? "APERTE QUALQUER BOTÃO" : mTem[i] ? mMapa[i].nome() : "-NÃO DEFINIDO-";
		l.corDetalhe = agora ? COR_FRACO : mTem[i] ? COR_TEXTO : COR_APAGADO;
	}

	void salva()
	{
		if(Entrada::Aparelho* a = Launcher::entrada->acha(mCaminho))
		{
			Entrada::Mapa m;
			for(int i = 0; i < QUANTOS; i++)
				if(mTem[i])
					m[mMapa[i]] = PASSOS[i].acao;
			// os analógicos continuam servindo de direcional
			for(auto& p : Entrada::padrao(*a))
				if(p.first.eixo && (p.first.codigo == ABS_X || p.first.codigo == ABS_Y || p.first.codigo == ABS_RX || p.first.codigo == ABS_RY))
					m.insert(p);
			Launcher::entrada->usaMapa(*a, m);
		}
		encerra();
	}

	std::string mCaminho, mSubtitulo;
	Lista mLista;
	Botoes mBotoes;
	Entrada::Peca mMapa[QUANTOS] = {};
	bool mTem[QUANTOS] = {};
	bool mPerguntando = true, mSoEste = false, mNosBotoes = false;
	bool mSegurando = false;
	Entrada::Peca mPeca = {};
	int mTempo = 0;
};

// ---------------------------------------------------------------- qual controle

class Detecta : public Bruta
{
public:
	int passa(int dt) override
	{
		if(acabou())
			return 0;
		if(mCaminho.empty())
			return PARADA;
		if(!Launcher::entrada->acha(mCaminho)) // desligado enquanto segurava
		{
			mCaminho.clear();
			return PARADA;
		}
		mTempo += dt;
		if(mTempo < SEGURA)
			return 0; // o nome vai se apagando
		encerra();
		acabou();
		Launcher::abre(std::make_unique<Configura>(mCaminho));
		return 0;
	}

	void desenha() override
	{
		const float w = largura() * 0.6f, h = altura() * 0.5f, x = (largura() - w) / 2, y = (altura() - h) / 2;
		const float hG = letraG().altura(), hP = letraP().altura(), resto = (h - hG - 2 * hP) / 2;
		const int n = Launcher::entrada->controles();
		moldura(x, y, w, h);
		letraG().escreve("CONFIGURAR CONTROLE", w, Fonte::CENTRO).desenha(x, y, COR_TITULO);
		const std::string quantos = n == 0 ? "NENHUM CONTROLE DETECTADO" : n == 1 ? "1 CONTROLE DETECTADO" : std::to_string(n) + " CONTROLES DETECTADOS";
		letraP().escreve(quantos, w, Fonte::CENTRO).desenha(x, y + hG + (resto - hP) / 2, COR_APAGADO);
		letraP().escreve("SEGURE UM BOTÃO DO CONTROLE PARA CONFIGURÁ-LO.", w, Fonte::CENTRO).desenha(x, y + hG + resto, COR_TEXTO);
		letraP().escreve("APERTE VOLTAR OU B PARA CANCELAR.", w, Fonte::CENTRO).desenha(x, y + hG + resto + hP, COR_TEXTO);
		if(!mCaminho.empty())
		{
			const uint32_t c = (uint32_t)(255 * limita(1 - (float)mTempo / SEGURA, 0, 1));
			const Texto t = letraM().escreve(letraM().cabe(mNome, w), w, Fonte::CENTRO);
			t.desenha(x, y + h - resto + (resto - t.h) / 2, c << 24 | c << 16 | c << 8 | 0xFF);
		}
	}

protected:
	void recebe(Entrada::Aparelho& a, const Entrada::Peca& p, bool apertou) override
	{
		if(apertou && mCaminho.empty())
		{
			mCaminho = a.caminho;
			mNome = maiusculas(a.nome);
			mPeca = p;
			mTempo = 0;
		}
		else if(!apertou && a.caminho == mCaminho && p == mPeca)
		{
			mCaminho.clear();
			const auto m = a.mapa.find(p);
			if(m != a.mapa.end() && m->second == BOTAO_B) // toque rápido no B: voltar
				encerra();
		}
	}

private:
	std::string mCaminho, mNome;
	Entrada::Peca mPeca = {};
	int mTempo = 0;
};

void configuraControle()
{
	Launcher::abre(std::make_unique<Mensagem>("TEM CERTEZA DE QUE QUER CONFIGURAR O CONTROLE?", "SIM",
		[] { Launcher::abre(std::make_unique<Detecta>()); }, "NÃO"));
}
