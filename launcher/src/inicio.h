// Tela inicial. O item em foco ocupa a tela inteira; a fileira de baixo tem os aplicativos,
// "Jogos" (abre a grade) e os últimos jogos abertos.
#pragma once
#include "camada.h"
#include "fonte.h"
#include <string>
#include <vector>
#include "dados.h"

class Inicio : public Camada
{
public:
	Inicio();
	void acao(Acao a, bool apertou) override;
	int passa(int dt) override;
	void desenha() override;
	void solta() override { mRepete.para(); }

private:
	struct Item
	{
		enum Tipo { APP, JOGOS, JOGO } tipo = JOGOS;
		Atalho atalho;
		std::string chave;
		uint32_t cor = 0x1B1D21FF;
		Texto rotulo, titulo, sub;
	};

	void poe(Item::Tipo tipo, const Atalho& a);
	void move(int d);
	bool pronto(const Item& i) const; // a imagem de fundo já foi lida (ou não existe)
	void fundo(const Item& i, float alfa) const;

	std::vector<Item> mItens;
	int mCursor = 0;
	Item mFundo, mFundoAntes; // o que está na tela e o que está saindo
	int mTroca;               // ms desde a troca do fundo
	float mAnel = 0;          // posição do contorno do foco, em itens
	Repete mRepete;
};
