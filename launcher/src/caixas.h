// Caixas que abrem por cima da tela: menu, mensagem, espera e teclado, mais as peças de que são feitas.
#pragma once
#include "camada.h"
#include "desenho.h"
#include "fonte.h"
#include "processo.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

// letras dos menus: o tamanho acompanha a altura da tela
Fonte& letraP();
Fonte& letraM();
Fonte& letraG();

static const uint32_t COR_TEXTO = 0xBCBEBCFF, COR_TITULO = 0xF7FBF7FF, COR_APAGADO = 0x999999FF, COR_FRACO = 0x656565FF;

void moldura(float x, float y, float w, float h); // fundo de todas as caixas
void soltaFiguras();                              // antes de fechar o OpenGL

typedef std::function<void()> Funcao;

// Linhas com cursor.
class Lista
{
public:
	struct Linha
	{
		std::string texto, detalhe;          // detalhe: à direita
		Funcao escolhe;                      // botão A
		uint32_t corDetalhe = COR_TEXTO;
		bool seta = false;
		std::shared_ptr<Desenho::Imagem> icone; // antes do texto
		// controle deslizante no lugar do detalhe
		int* valor = nullptr;
		int maximo = 0;
		std::string sufixo;
	};
	std::vector<Linha> linhas;
	int cursor = 0;

	static float alturaLinha();
	static int queCabem(float h) { return (int)(h / alturaLinha()); }
	void posiciona(float x, float y, float w, float h);
	bool move(int d); // false = já estava na ponta
	void acao(Acao a, bool apertou);
	int passa(int dt);
	void desenha(bool foco) const;
	void solta() { mRepete.para(); }

private:
	void deslizante(const Linha& l, float x, float y) const;
	void ajusta(int d);
	float mX = 0, mY = 0, mW = 0, mH = 0;
	Repete mRepete;
};

// Botões lado a lado, centralizados.
class Botoes
{
public:
	int cursor = 0;
	void poe(const std::string& nome, Funcao f);
	bool vazio() const { return mBotoes.empty(); }
	size_t quantos() const { return mBotoes.size(); }
	Funcao funcao(size_t i) const { return mBotoes[i].aperta; }
	float largura() const;
	static float altura(); // com a folga em volta
	void move(int d) { cursor = std::max(0, std::min((int)mBotoes.size() - 1, cursor + d)); }
	void desenha(float x, float y, float w, bool foco) const;

private:
	struct Botao { Texto texto; float w; Funcao aperta; };
	std::vector<Botao> mBotoes;
};

class Menu : public Camada
{
public:
	explicit Menu(const std::string& titulo);
	Lista::Linha& linha(const std::string& texto, Funcao escolhe = nullptr, const std::string& detalhe = "");
	void botao(const std::string& nome, Funcao f) { mBotoes.poe(nome, f); }
	void rodape(const std::string& texto);
	bool vazio() const { return mLista.linhas.empty(); }
	Funcao volta; // botão B; sem ela, só fecha
	Funcao aoFechar;

	~Menu() { if(aoFechar) aoFechar(); }
	void acao(Acao a, bool apertou) override;
	int passa(int dt) override { return mLista.passa(dt); }
	void desenha() override;
	void solta() override { mLista.solta(); }

private:
	Texto mTitulo, mRodape;
	Lista mLista;
	Botoes mBotoes;
	bool mNosBotoes = false;
};

class Mensagem : public Camada
{
public:
	// botão B: o único botão, ou o último
	Mensagem(const std::string& texto, const std::string& botao1 = "OK", Funcao f1 = nullptr,
		const std::string& botao2 = "", Funcao f2 = nullptr);
	void acao(Acao a, bool apertou) override;
	void desenha() override;

private:
	void aperta(int i);
	Texto mTexto;
	Botoes mBotoes;
	float mW, mH, mAlturaTexto;
};

// Mostra o que está sendo feito enquanto um programa roda; não dá para fechar.
class Espera : public Camada
{
public:
	typedef std::function<void(const std::string& saida, int codigo)> Fim;
	Espera(const std::string& texto, const std::vector<std::string>& comando, Fim fim, const std::string& entrada = "");
	void acao(Acao, bool) override {}
	int passa(int dt) override;
	void desenha() override;
	int descritor() const override { return mProcesso.descritor(); }
	void chegou() override;

private:
	Texto mTexto;
	float mW;
	Processo mProcesso;
	Fim mFim;
	int mTempo = 0;
};

// Direcional move, A digita, B apaga (com o campo vazio, sai), X espaço, Y maiúsculas, START confirma, SELECT sai.
class Teclado : public Camada
{
public:
	Teclado(const std::string& titulo, size_t maximo, std::function<void(const std::string&)> pronto, Funcao desiste);
	void acao(Acao a, bool apertou) override;
	int passa(int dt) override;
	void desenha() override;
	void solta() override { mRepete.para(); }

private:
	enum Tecla { CARACTERE, CAIXA, SIMBOLOS, ESPACO, APAGA, CONFIRMA };
	struct Botao { std::string nome; Tecla tecla; float x, y, w; Texto texto; };

	void montaTeclas();
	void move(int dx, int dy);
	void digita(const std::string& s);
	void aperta(const Botao& b);
	void confirma();
	void desiste();
	void mostraTexto();

	Texto mTitulo, mValor;
	std::vector<std::vector<Botao>> mLinhas;
	int mLinha = 1, mColuna = 0;
	int mPagina = 0; // 0 minúsculas, 1 maiúsculas, 2 símbolos
	std::string mTexto;
	size_t mMaximo;
	std::function<void(const std::string&)> mPronto;
	Funcao mDesiste;
	float mX, mY, mW, mH, mCelW, mCelH, mVao, mMargem, mYCampo, mYTeclas;
	Repete mRepete;
};
