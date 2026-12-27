// Tudo o que aparece na tela é uma camada: a tela inicial, a grade e as caixas abertas por cima.
#pragma once
#include "entrada.h"
#include <algorithm>

enum { PARADA = -1 };

class Camada
{
public:
	virtual ~Camada() {}
	virtual void acao(Acao a, bool apertou) = 0;

	// dt = ms desde o quadro anterior. Devolve em quantos ms precisa de outro quadro (0 = já no próximo),
	// ou PARADA: aí nada é desenhado até alguém mexer no controle.
	virtual int passa(int /*dt*/) { return PARADA; }
	virtual void desenha() = 0;
	virtual void solta() {} // outra camada abriu por cima: esquece o que estava apertado

	// descritor que a camada quer acompanhar (saída de um programa)
	virtual int descritor() const { return -1; }
	virtual void chegou() {}
};

// Direcional segurado: depois da espera, repete no ritmo.
class Repete
{
public:
	int dx = 0, dy = 0, vezes = 0;

	void comeca(int x, int y, int espera) { dx = x; dy = y; vezes = 0; mFalta = espera; }
	void para() { dx = dy = vezes = 0; }
	bool ativo() const { return dx || dy; }
	int falta() const { return ativo() ? std::max(0, mFalta) : PARADA; }

	bool passa(int dt, int ritmo) // true = repete agora
	{
		if(!ativo())
			return false;
		mFalta -= std::min(dt, ritmo); // um quadro demorado não vira vários passos
		if(mFalta > 0)
			return false;
		mFalta = ritmo;
		vezes++;
		return true;
	}

private:
	int mFalta = 0;
};

// o menor dos dois prazos (PARADA = nenhum)
inline int antes(int a, int b) { return a == PARADA ? b : b == PARADA ? a : std::min(a, b); }
