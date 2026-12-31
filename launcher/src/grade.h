// Grade com as telas de todos os jogos, em ordem alfabética.
#pragma once
#include "camada.h"
#include "dados.h"
#include "fonte.h"
#include <string>
#include <vector>

class Grade : public Camada
{
public:
	Grade();
	void acao(Acao a, bool apertou) override;
	int passa(int dt) override;
	void desenha() override;
	void solta() override { mRepete.para(); }

private:
	struct Nome { Texto normal, foco, dentro; }; // dentro: no lugar da imagem que falta

	bool move(int dx, int dy);
	void rola();
	void lembra();
	const Nome& nome(int i);
	const std::vector<Atalho>& jogos() const;

	Texto mTitulo;
	int mCursor = 0;
	std::vector<Nome> mNomes;
	int mLinha = 0;       // primeira linha à vista
	float mRolagem = 0;   // anima até mLinha
	Repete mRepete;
};
