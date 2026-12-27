#include "caixas.h"

#include "base.h"
#include "launcher.h"
#include <cmath>

using namespace Desenho;

Fonte& letraP() { return Fonte::pega((int)(0.028f * altura()), Fonte::MEDIO); }
Fonte& letraM() { return Fonte::pega((int)(0.037f * altura()), Fonte::MEDIO); }
Fonte& letraG() { return Fonte::pega((int)(0.056f * altura()), Fonte::MEDIO); }

// imagens das caixas: lidas na primeira vez que uma abre
static std::shared_ptr<Imagem> guarda(std::shared_ptr<Imagem>& i, const char* nome, int alturaSvg = 0)
{
	if(!i)
		i = alturaSvg ? svg(nome, alturaSvg) : png(nome);
	return i;
}
static struct { std::shared_ptr<Imagem> moldura, botao, botaoFoco, seta, bolinha; } figuras;

void soltaFiguras() { figuras = {}; }

void moldura(float x, float y, float w, float h)
{
	Desenho::moldura(*guarda(figuras.moldura, "frame.png"), roundf(x), roundf(y), w, h);
}

// ---------------------------------------------------------------- lista

static float margemLista() { return roundf(altura() * 0.06f) / 2; }

float Lista::alturaLinha() { return letraM().altura() + roundf(altura() * 0.012f); }

void Lista::posiciona(float x, float y, float w, float h)
{
	mX = x;
	mY = y;
	mW = w;
	mH = h;
}

bool Lista::move(int d)
{
	const int antes = cursor;
	cursor = std::max(0, std::min((int)linhas.size() - 1, cursor + d));
	return cursor != antes;
}

void Lista::ajusta(int d)
{
	const Linha& l = linhas[cursor];
	*l.valor = std::max(0, std::min(l.maximo, *l.valor + d));
}

void Lista::acao(Acao a, bool apertou)
{
	if(linhas.empty())
		return;
	const Linha& l = linhas[cursor];
	const int dy = a == CIMA ? -1 : a == BAIXO ? 1 : a == BOTAO_LB ? -6 : a == BOTAO_RB ? 6 : 0;
	const int dx = !l.valor ? 0 : a == ESQUERDA ? -1 : a == DIREITA ? 1 : 0;
	if(!apertou)
	{
		if((dy && mRepete.dy == dy) || (dx && mRepete.dx == dx))
			mRepete.para();
	}
	else if(dy)
	{
		move(dy);
		mRepete.comeca(0, dy, 500);
	}
	else if(dx)
	{
		ajusta(dx);
		mRepete.comeca(dx, 0, 540);
	}
	else if(a == BOTAO_A && l.escolhe)
	{
		mRepete.para();
		const Funcao f = l.escolhe; // cópia: a função pode apagar a lista
		f();
	}
}

int Lista::passa(int dt)
{
	if(mRepete.passa(dt, mRepete.dx ? 40 : 200))
	{
		if(mRepete.dx)
			ajusta(mRepete.dx);
		else
			move(mRepete.dy);
	}
	return mRepete.falta();
}

void Lista::deslizante(const Linha& l, float x, float y) const
{
	const float h = letraM().alturaLetra(), w = largura() * 0.15f;
	x -= w;
	y -= h / 2;
	Fonte& f = Fonte::pega((int)h, Fonte::MEDIO);
	const float larguraValor = f.mede(std::to_string(l.maximo) + l.sufixo); // o maior: a linha não muda de tamanho
	f.escreve(std::to_string(*l.valor) + l.sufixo).desenha(x + w - larguraValor, y + (h - f.altura()) / 2, COR_TEXTO);

	const auto bolinha = guarda(figuras.bolinha, "slider_knob.svg", (int)roundf(h * 0.7f));
	const float d = bolinha->w, linha = w - d - larguraValor - 4;
	retangulo(roundf(x) + d / 2, roundf(y) + h / 2 - 1, linha, 2, COR_TEXTO);
	const float cx = x + (float)*l.valor / l.maximo * linha + d / 2, cy = y + h / 2;
	imagem(*bolinha, cx - d / 2, cy - bolinha->h / 2.0f, d, bolinha->h);
}

void Lista::desenha(bool foco) const
{
	if(linhas.empty())
		return;
	const float alt = alturaLinha(), margem = margemLista(), total = alt * linhas.size();
	float rolagem = 0; // em linhas inteiras, com o cursor perto do meio
	if(total > mH)
	{
		const float alvo = cursor * alt + alt / 2 - mH / 2;
		while(rolagem < alvo)
			rolagem += alt;
		rolagem = roundf(std::min(rolagem, total - mH));
	}

	Fonte& f = letraM();
	recorta((int)mX, (int)mY, (int)roundf(mW), (int)roundf(mH + 1));
	for(size_t i = 0; i < linhas.size(); i++)
	{
		const Linha& l = linhas[i];
		const float y = mY - rolagem + i * alt, meio = y + alt / 2, yTexto = y + (alt - f.altura()) / 2;
		if(y > mY + mH || y + alt < mY)
			continue;
		float x = mX + margem, direita = mX + mW - margem;
		if(l.icone)
		{
			imagem(*l.icone, x, meio - l.icone->h / 2.0f, l.icone->w, l.icone->h, COR_TEXTO);
			x += l.icone->w + 16;
		}
		if(l.valor)
		{
			deslizante(l, direita, meio);
			direita -= largura() * 0.15f;
		}
		else if(l.seta)
		{
			const auto s = guarda(figuras.seta, "arrow.svg", (int)roundf(f.alturaLetra()));
			direita -= s->w;
			imagem(*s, direita, meio - s->h / 2.0f, s->w, s->h);
		}
		else if(!l.detalhe.empty())
		{
			const Texto t = f.escreve("  " + l.detalhe);
			direita -= t.w;
			t.desenha(direita, yTexto, l.corDetalhe);
		}
		f.escreve(f.cabe(l.texto, direita - x)).desenha(x, yTexto, COR_TEXTO);
	}
	if(foco) // somada ao que já está na tela: o texto da linha também clareia
		retangulo(roundf(mX), roundf(mY - rolagem) + cursor * alt, mW, alt, 0x26292EFF, SOMA);
	semRecorte();
}

// ---------------------------------------------------------------- botões

static const float FOLGA_BOTAO = 10; // entre um e outro

static float alturaBotao() { return letraM().altura() + 8; }
float Botoes::altura() { return alturaBotao() + 34; }

void Botoes::poe(const std::string& nome, Funcao f)
{
	Botao b;
	b.texto = letraM().escreve(nome);
	b.w = std::max(b.texto.w, letraM().mede("DELETE")) + 56;
	b.aperta = f;
	mBotoes.push_back(b);
}

float Botoes::largura() const
{
	float w = 0;
	for(const Botao& b : mBotoes)
		w += b.w + FOLGA_BOTAO;
	return w;
}

void Botoes::desenha(float x, float y, float w, bool foco) const
{
	const float h = alturaBotao();
	x += (w - largura()) / 2 + FOLGA_BOTAO / 2;
	y += 16;
	for(size_t i = 0; i < mBotoes.size(); i++)
	{
		const Botao& b = mBotoes[i];
		const bool aqui = foco && (int)i == cursor;
		Desenho::moldura(*(aqui ? guarda(figuras.botaoFoco, "button_filled.png") : guarda(figuras.botao, "button.png")), roundf(x), roundf(y), b.w, h);
		b.texto.desenha(x + (b.w - b.texto.w) / 2, y + (h - b.texto.h) / 2, aqui ? 0xFFFFFFFF : COR_TEXTO);
		x += b.w + FOLGA_BOTAO;
	}
}

// ---------------------------------------------------------------- menu

static float larguraMenu() { return std::min((int)(altura() * 1.25f), (int)(largura() * 0.90f)); }

Menu::Menu(const std::string& titulo) : mTitulo(letraG().escreve(titulo, larguraMenu(), Fonte::CENTRO)) {}

void Menu::rodape(const std::string& texto) { mRodape = letraP().escreve(texto, larguraMenu(), Fonte::CENTRO); }

Lista::Linha& Menu::linha(const std::string& texto, Funcao escolhe, const std::string& detalhe)
{
	Lista::Linha l;
	l.texto = texto;
	l.escolhe = escolhe;
	l.detalhe = detalhe;
	mLista.linhas.push_back(l);
	return mLista.linhas.back();
}

void Menu::acao(Acao a, bool apertou)
{
	if(apertou && a == START)
		Launcher::fechaTudo();
	else if(apertou && a == BOTAO_B)
	{
		if(volta)
			volta();
		else
			Launcher::fecha(this);
	}
	else if(!mNosBotoes)
	{
		// na última linha, mais um toque para baixo vai para os botões
		if(apertou && a == BAIXO && !mBotoes.vazio() && mLista.cursor + 1 >= (int)mLista.linhas.size())
			mNosBotoes = true;
		else
			mLista.acao(a, apertou);
	}
	else if(!apertou)
		return;
	else if(a == CIMA)
		mNosBotoes = false;
	else if(a == ESQUERDA || a == DIREITA)
		mBotoes.move(a == ESQUERDA ? -1 : 1);
	else if(a == BOTAO_A)
	{
		const Funcao f = mBotoes.funcao(mBotoes.cursor);
		f();
	}
}

void Menu::desenha()
{
	const float H = Desenho::altura(), maximo = H * 0.75f;
	const float hTitulo = letraG().alturaLetra() + H * 0.0637f;
	const float hPe = mBotoes.vazio() ? letraM().altura() + 32 : Botoes::altura();
	const int n = (int)mLista.linhas.size();
	float hLista = n * Lista::alturaLinha() + 2;
	if(hTitulo + hLista + hPe > maximo)
		hLista = std::min(n, Lista::queCabem(maximo - hTitulo - hPe)) * Lista::alturaLinha();
	const float w = larguraMenu(), h = hTitulo + hLista + hPe, x = (largura() - w) / 2, y = H * 0.15f;

	moldura(x, y, w, h);
	mTitulo.desenha(x, y + (hTitulo - mTitulo.h) / 2, COR_TITULO);
	mLista.posiciona(x, y + hTitulo, w, hLista);
	mLista.desenha(!mNosBotoes);
	if(!mBotoes.vazio())
		mBotoes.desenha(x, y + hTitulo + hLista, w, mNosBotoes);
	mRodape.desenha(x, y + h - mRodape.h, 0x5E5E5EFF);
}

// ---------------------------------------------------------------- mensagem

Mensagem::Mensagem(const std::string& texto, const std::string& botao1, Funcao f1, const std::string& botao2, Funcao f2)
{
	mBotoes.poe(botao1, f1);
	if(!botao2.empty())
		mBotoes.poe(botao2, f2);
	Fonte& f = letraM();
	const float folga = texto.find('\n') == std::string::npos ? 0 : 28; // mais espaço dos lados quando há várias linhas
	const float maxW = largura() * 0.6f, w = std::max(f.mede(texto) + folga, mBotoes.largura());
	const float dentro = w < maxW ? std::max(w, largura() * 0.3f) : maxW;
	mTexto = f.escreve(f.quebra(texto, dentro), dentro, Fonte::CENTRO);
	mAlturaTexto = std::max(letraG().altura(), mTexto.h * 1.225f);
	mW = dentro + 40;
	mH = mAlturaTexto + Botoes::altura();
}

void Mensagem::aperta(int i)
{
	const Funcao f = mBotoes.funcao(i);
	Launcher::fecha(this);
	if(f)
		f();
}

void Mensagem::acao(Acao a, bool apertou)
{
	if(!apertou)
		return;
	if(a == ESQUERDA || a == DIREITA)
		mBotoes.move(a == ESQUERDA ? -1 : 1);
	else if(a == BOTAO_A)
		aperta(mBotoes.cursor);
	else if(a == BOTAO_B)
		aperta((int)mBotoes.quantos() - 1);
}

void Mensagem::desenha()
{
	const float x = (largura() - mW) / 2, y = (altura() - mH) / 2;
	moldura(x, y, mW, mH);
	mTexto.desenha(x + 20, y + (mAlturaTexto - mTexto.h) / 2, COR_TEXTO);
	mBotoes.desenha(x, y + mAlturaTexto, mW, true);
}

// ---------------------------------------------------------------- espera

Espera::Espera(const std::string& texto, const std::vector<std::string>& comando, Fim fim, const std::string& entrada)
	: mProcesso(comando, entrada), mFim(fim)
{
	mW = std::max(letraM().mede(texto + "...") + 48, largura() * 0.3f);
	mTexto = letraM().escreve(texto + "...", mW, Fonte::CENTRO);
}

int Espera::passa(int dt)
{
	if(mProcesso.descritor() < 0) // nem chegou a rodar
		chegou();
	mTempo += dt;
	return 400 - mTempo % 400;
}

void Espera::chegou()
{
	if(!mProcesso.leu())
		return;
	const Fim fim = mFim;
	const std::string saida = mProcesso.saida();
	const int codigo = mProcesso.codigo();
	Launcher::fecha(this);
	fim(saida, codigo);
}

void Espera::desenha()
{
	const float h = letraM().altura() * 3, x = roundf((largura() - mW) / 2), y = roundf((altura() - h) / 2);
	moldura(x, y, mW, h);
	mTexto.desenha(x, y + (h - mTexto.h) / 2, COR_TEXTO, 3 - mTempo / 400 % 4); // os pontos se mexem: não travou
}

// ---------------------------------------------------------------- teclado

static const char* PAGINAS[3][4] = {
	{ "1234567890", "qwertyuiop", "asdfghjkl@", "zxcvbnm.-_" },
	{ "1234567890", "QWERTYUIOP", "ASDFGHJKL@", "ZXCVBNM.-_" },
	{ "!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.<>/?", "`~" },
};

Teclado::Teclado(const std::string& titulo, size_t maximo, std::function<void(const std::string&)> pronto, Funcao desiste)
	: mMaximo(maximo), mPronto(pronto), mDesiste(desiste)
{
	mCelH = roundf(letraM().altura() * 1.5f) + 2;
	mCelW = roundf(mCelH * 1.4f);
	mVao = roundf(mCelH * 0.1f);
	mMargem = roundf(mCelH * 0.4f);
	mYCampo = letraG().altura() + mVao * 2;
	mYTeclas = mYCampo + mCelH + mMargem;
	mW = 10 * mCelW + 9 * mVao + mMargem * 2;
	mH = mYTeclas + 5 * mCelH + 4 * mVao + mMargem;
	mX = roundf((largura() - mW) / 2);
	mY = roundf((altura() - mH) / 2);
	mTitulo = letraG().escreve(letraG().cabe(titulo, mW), mW, Fonte::CENTRO);
	montaTeclas();
	mostraTexto();
}

void Teclado::montaTeclas()
{
	mLinhas.clear();
	const float grade = 10 * mCelW + 9 * mVao;
	for(int l = 0; l < 4; l++)
	{
		const std::string letras = PAGINAS[mPagina][l];
		const int n = (int)letras.size();
		float x = mMargem + roundf((grade - n * mCelW - (n - 1) * mVao) / 2);
		std::vector<Botao> linha;
		for(char c : letras)
		{
			linha.push_back({ std::string(1, c), CARACTERE, x, mYTeclas + l * (mCelH + mVao), mCelW, {} });
			x += mCelW + mVao;
		}
		mLinhas.push_back(linha);
	}
	const std::pair<const char*, Tecla> acoes[5] = { { mPagina == 1 ? "abc" : "ABC", CAIXA }, { mPagina == 2 ? "abc" : "#+=", SIMBOLOS },
		{ "ESPAÇO", ESPACO }, { "APAGAR", APAGA }, { "OK", CONFIRMA } };
	const float w = roundf((grade - 4 * mVao) / 5);
	std::vector<Botao> linha;
	for(int i = 0; i < 5; i++)
		linha.push_back({ acoes[i].first, acoes[i].second, mMargem + i * (w + mVao), mYTeclas + 4 * (mCelH + mVao), w, {} });
	mLinhas.push_back(linha);
	for(auto& l : mLinhas)
		for(Botao& b : l)
			b.texto = letraM().escreve(b.nome);
	mColuna = std::min(mColuna, (int)mLinhas[mLinha].size() - 1);
}

void Teclado::move(int dx, int dy)
{
	if(dx)
	{
		const int n = (int)mLinhas[mLinha].size();
		mColuna = (mColuna + dx + n) % n;
		return;
	}
	// vai para a tecla mais próxima da linha de cima ou de baixo
	const Botao& b = mLinhas[mLinha][mColuna];
	const float meio = b.x + b.w / 2;
	mLinha = (mLinha + dy + (int)mLinhas.size()) % (int)mLinhas.size();
	const auto& linha = mLinhas[mLinha];
	mColuna = (int)(std::min_element(linha.begin(), linha.end(), [meio](const Botao& p, const Botao& q) {
		return fabsf(p.x + p.w / 2 - meio) < fabsf(q.x + q.w / 2 - meio); }) - linha.begin());
}

void Teclado::mostraTexto()
{
	// mostra o fim do texto quando ele não cabe no campo
	std::string s = mTexto + "_";
	while(letraM().mede(s) > mW - mMargem * 2 - 8)
	{
		size_t i = 0;
		proximoCaractere(s, i);
		s.erase(0, i);
	}
	mValor = letraM().escreve(s);
}

void Teclado::digita(const std::string& s)
{
	if(mTexto.size() + s.size() <= mMaximo)
		mTexto += s;
	mostraTexto();
}

void Teclado::confirma()
{
	const auto f = mPronto;
	const std::string texto = mTexto;
	Launcher::fecha(this);
	f(texto);
}

void Teclado::desiste()
{
	const Funcao f = mDesiste;
	Launcher::fecha(this);
	if(f)
		f();
}

void Teclado::aperta(const Botao& b)
{
	switch(b.tecla)
	{
	case CARACTERE: digita(b.nome); break;
	case ESPACO:    digita(" "); break;
	case APAGA:     tiraUltimo(mTexto); mostraTexto(); break;
	case CONFIRMA:  confirma(); break;
	case CAIXA:     mPagina = mPagina == 1 ? 0 : 1; montaTeclas(); break;
	case SIMBOLOS:  mPagina = mPagina == 2 ? 0 : 2; montaTeclas(); break;
	}
}

void Teclado::acao(Acao a, bool apertou)
{
	const int dx = a == ESQUERDA ? -1 : a == DIREITA ? 1 : 0, dy = a == CIMA ? -1 : a == BAIXO ? 1 : 0;
	if(!apertou)
	{
		if((dx || dy) && mRepete.dx == dx && mRepete.dy == dy)
			mRepete.para();
		return;
	}
	mRepete.para();
	if(dx || dy)
	{
		mRepete.comeca(dx, dy, 440);
		move(dx, dy);
	}
	else if(a == BOTAO_A)
	{
		const Botao b = mLinhas[mLinha][mColuna]; // cópia: montaTeclas() refaz a lista
		aperta(b);
	}
	else if(a == BOTAO_B && !mTexto.empty())
	{
		tiraUltimo(mTexto);
		mostraTexto();
	}
	else if(a == BOTAO_B || a == SELECT)
		desiste();
	else if(a == BOTAO_X)
		digita(" ");
	else if(a == BOTAO_Y)
	{
		mPagina = mPagina == 0 ? 1 : 0;
		montaTeclas();
	}
	else if(a == START)
		confirma();
}

int Teclado::passa(int dt)
{
	if(mRepete.passa(dt, 90))
		move(mRepete.dx, mRepete.dy);
	return mRepete.falta();
}

void Teclado::desenha()
{
	moldura(mX, mY, mW, mH);
	mTitulo.desenha(mX, mY, COR_TITULO);

	const float w = mW - mMargem * 2;
	retangulo(mX + mMargem, mY + mYCampo, w, mCelH, 0x5C5E5CFF);
	retangulo(mX + mMargem + 1, mY + mYCampo + 1, w - 2, mCelH - 2, 0x000000FF);
	const float folga = roundf((mCelH - letraM().altura()) / 2);
	mValor.desenha(mX + mMargem + 4, mY + mYCampo + folga, COR_TITULO);

	for(size_t l = 0; l < mLinhas.size(); l++)
		for(size_t c = 0; c < mLinhas[l].size(); c++)
		{
			const Botao& b = mLinhas[l][c];
			const bool foco = (int)l == mLinha && (int)c == mColuna;
			retangulo(mX + b.x, mY + b.y, b.w, mCelH, foco ? 0x3A3D3AFF : 0x161816FF);
			b.texto.desenha(mX + roundf(b.x + (b.w - b.texto.w) / 2), mY + b.y + folga, foco ? COR_TITULO : COR_TEXTO);
		}
}
