#include "grade.h"

#include "base.h"
#include "desenho.h"
#include "launcher.h"
#include <cmath>

using namespace Desenho;

static const int COL = 4;
static const float MARGEM = 96, CW = 408, CH = 306, PASSO_X = 440, PASSO_Y = 400, TOPO = 196, CORTE = 168;
static const float VAO_ABA = 52;
static const int ESPERA = 530, RITMO = 130, RITMO_RAPIDO = 70, T_ROLA = 140, T_SURGE = 120;
static const uint32_t COR_NOME = 0xC9C7C1FF;

Grade::Grade()
{
	const Dados& d = Launcher::dados;
	Fonte& f = Fonte::desenho(36, Fonte::MEDIO);
	int aba = 0;
	for(size_t i = 0; i < d.abas.size(); i++)
	{
		mAbas.push_back(f.escreve(d.abas[i].nome));
		if(d.abas[i].nome == Launcher::dados.memoria["aba"])
			aba = (int)i;
	}
	abreAba(aba);
}

const std::vector<Atalho>& Grade::jogos() const { return Launcher::dados.abas[mAba].atalhos; }

void Grade::abreAba(int i)
{
	mAba = i;
	mCursor = 0;
	mNomes.assign(jogos().size(), Nome());
	mRepete.para();
	auto& memoria = Launcher::dados.memoria;
	const std::string& onde = memoria["cursor " + Launcher::dados.abas[mAba].nome];
	for(size_t k = 0; k < jogos().size(); k++)
		if(jogos()[k].comando == onde)
			mCursor = (int)k;
	mLinha = 0;
	rola();
	mRolagem = (float)mLinha;
	lembra();
}

void Grade::lembra()
{
	auto& memoria = Launcher::dados.memoria;
	const Aba& a = Launcher::dados.abas[mAba];
	memoria["aba"] = a.nome;
	memoria["cursor " + a.nome] = a.atalhos[mCursor].comando;
}

void Grade::trocaAba(int d)
{
	const int n = (int)mAbas.size();
	if(n > 1)
		abreAba((mAba + d + n) % n);
}

// a tela mostra duas linhas inteiras; o cursor fica sempre numa delas
void Grade::rola()
{
	const int linha = mCursor / COL, ultima = std::max(0, ((int)jogos().size() - 1) / COL - 1);
	if(linha < mLinha)
		mLinha = linha;
	else if(linha > mLinha + 1)
		mLinha = linha - 1;
	mLinha = std::max(0, std::min(mLinha, ultima));
}

bool Grade::move(int dx, int dy)
{
	const int n = (int)jogos().size();
	int novo = mCursor;
	if(dx && mCursor % COL + dx >= 0 && mCursor % COL + dx < COL)
		novo += dx;
	else if(dy < 0 && mCursor < COL)
	{
		if(mRepete.vezes == 0) // segurar para cima para no alto; só um toque novo entra nas abas
			mNasAbas = true;
		return false;
	}
	else if(dy < 0)
		novo -= COL;
	else if(dy > 0 && mCursor / COL < (n - 1) / COL)
		novo = std::min(n - 1, mCursor + COL);
	if(novo == mCursor || novo >= n)
		return false;
	mCursor = novo;
	rola();
	lembra();
	return true;
}

void Grade::acao(Acao a, bool apertou)
{
	const int dx = a == ESQUERDA ? -1 : a == DIREITA ? 1 : 0, dy = a == CIMA ? -1 : a == BAIXO ? 1 : 0;
	if(dx || dy)
	{
		if(!apertou)
		{
			if(mRepete.dx == dx && mRepete.dy == dy)
				mRepete.para();
		}
		else if(!mNasAbas)
		{
			mRepete.comeca(dx, dy, ESPERA);
			move(dx, dy);
			if(mNasAbas)
				mRepete.para();
		}
		else if(dx)
			trocaAba(dx);
		else if(dy > 0)
			mNasAbas = false;
		return;
	}
	if(!apertou)
		return;
	mRepete.para();
	if(a == BOTAO_LB || a == BOTAO_RB)
		trocaAba(a == BOTAO_LB ? -1 : 1);
	else if(a == BOTAO_B)
		Launcher::mostraInicio();
	else if(a == BOTAO_A && mNasAbas)
		mNasAbas = false;
	else if(a == BOTAO_A)
		Launcher::lanca(jogos()[mCursor]);
}

int Grade::passa(int dt)
{
	if(mRepete.passa(dt, mRepete.dy && mRepete.vezes > 8 ? RITMO_RAPIDO : RITMO))
		move(mRepete.dx, mRepete.dy);
	const float falta = mLinha - mRolagem;
	const float passo = (float)std::min(dt, 34) / T_ROLA * std::max(1.0f, fabsf(falta));
	mRolagem = fabsf(falta) <= passo ? (float)mLinha : mRolagem + (falta > 0 ? passo : -passo);
	return mRolagem != mLinha ? 0 : mRepete.falta();
}

const Grade::Nome& Grade::nome(int i)
{
	Nome& n = mNomes[i];
	if(!n.normal.fonte)
	{
		const std::string& t = jogos()[i].nome;
		Fonte& f = Fonte::desenho(30, Fonte::MEDIO);
		Fonte& s = Fonte::desenho(30, Fonte::SEMI);
		n.normal = f.escreve(f.cabe(t, u(CW)));
		n.foco = s.escreve(s.cabe(t, u(CW)));
		n.dentro = f.escreve(f.quebra(t, u(CW - 60)), u(CW - 60), Fonte::CENTRO);
	}
	return n;
}

void Grade::desenha()
{
	Capas& capas = *Launcher::capas;
	const float W = largura(), H = altura();
	retangulo(0, 0, W, H, 0x0B0C0EFF, COPIA);

	// abas: a faixa desliza para manter a atual à vista
	float total = -u(VAO_ABA), atualX = 0;
	for(int i = 0; i < (int)mAbas.size(); i++)
	{
		if(i == mAba)
			atualX = total + u(VAO_ABA);
		total += mAbas[i].w + u(VAO_ABA);
	}
	const float util = W - 2 * u(MARGEM), atualW = mAbas[mAba].w;
	const float desloca = total <= util ? 0 : limita(atualX + atualW / 2 - util / 2, 0, total - util);
	float x = u(MARGEM) - desloca;
	for(int i = 0; i < (int)mAbas.size(); i++)
	{
		if(x + mAbas[i].w > 0 && x < W)
			mAbas[i].desenha(x, u(64), i == mAba ? 0xFFFFFFFF : 0x96958FFF);
		x += mAbas[i].w + u(VAO_ABA);
	}
	const float ax = u(MARGEM) - desloca + atualX;
	if(mNasAbas)
		contorno(ax - u(18), u(66), atualW + u(36), u(56), u(28), u(4), 0xFFFFFFFF);
	else
		cartao(0, ax, u(122), atualW, u(5), u(2.5f), 0xFFFFFFFF);

	const int n = (int)jogos().size();
	const float cw = roundf(u(CW)), ch = roundf(u(CH));
	const int primeira = std::max(0, (int)floorf(mRolagem)), ultima = (int)ceilf(mRolagem) + 2;
	auto capa = [&](int i) { return capas.pede(jogos()[i].imagem, Capas::COBRIR, (int)cw, (int)ch); };

	recorta(0, (int)u(CORTE), (int)W, (int)(H - u(CORTE)));
	for(int i = primeira * COL; i < std::min(n, (ultima + 1) * COL); i++)
	{
		const float cx = roundf(u(MARGEM + (i % COL) * PASSO_X)), cy = roundf(u(TOPO + (i / COL - mRolagem) * PASSO_Y));
		if(cy > H || cy + u(PASSO_Y) < u(CORTE))
			continue;
		const Nome& nm = nome(i);
		const auto c = capa(i);
		const bool foco = i == mCursor && !mNasAbas;
		const float a = c->estado == Capas::Capa::PRONTA ? std::min(1.0f, (float)(agoraMs() - c->desde) / T_SURGE) : 0;
		if(a < 1 && c->estado == Capas::Capa::PRONTA)
			Launcher::redesenha(); // ainda surgindo
		if(a < 1)
			cartao(0, cx, cy, cw, ch, u(20), 0x1B1D21FF);
		if(c->estado == Capas::Capa::PRONTA)
			cartao(c->tex, cx, cy, cw, ch, u(20), comAlfa(0xFFFFFFFF, a));
		else if(c->estado == Capas::Capa::FALHOU)
			nm.dentro.desenha(cx + u(30), cy + (ch - nm.dentro.h) / 2, COR_NOME);
		if(foco)
			contorno(cx - u(5), cy - u(5), cw + u(10), ch + u(10), u(25), u(6), 0xFFFFFFFF);
		(foco ? nm.foco : nm.normal).desenha(cx, cy + ch + u(12), foco ? 0xFFFFFFFF : COR_NOME);
	}
	semRecorte();

	// linhas vizinhas lidas antes de aparecer
	for(int l : { mLinha + 3, mLinha - 1 })
		for(int i = l * COL; l >= 0 && i < std::min(n, (l + 1) * COL); i++)
			capa(i);
}
