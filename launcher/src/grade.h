// Grade de jogos: as abas no alto (LB/RB, ou subir até elas) e as telas dos jogos embaixo.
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

	void abreAba(int i);
	void trocaAba(int d);
	bool move(int dx, int dy);
	void rola();
	void lembra();
	const Nome& nome(int i);
	const std::vector<Atalho>& jogos() const;

	std::vector<Texto> mAbas;
	int mAba = 0, mCursor = 0;
	bool mNasAbas = false;
	std::vector<Nome> mNomes;
	int mLinha = 0;       // primeira linha à vista
	float mRolagem = 0;   // anima até mLinha
	Repete mRepete;
};
