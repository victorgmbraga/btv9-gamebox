// Texto: cada fonte (arquivo + tamanho) tem uma textura com as letras já desenhadas.
#pragma once
#include "desenho.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

class Fonte;

struct Texto
{
	Fonte* fonte = nullptr;
	std::vector<Desenho::Vertice> v;
	float w = 0, h = 0;
	// x e y são arredondados: a letra cai em pixel inteiro. menos = letras do fim que ficam de fora
	void desenha(float x, float y, uint32_t cor, int menos = 0) const;
};

class Fonte
{
public:
	enum Peso { MEDIO, SEMI };
	enum Alinha { ESQUERDA, CENTRO, DIREITA };

	static Fonte& pega(int tamanho, Peso peso);        // tamanho em pixels da tela
	static Fonte& desenho(float px, Peso peso);        // tamanho nas medidas do desenho (1920x1080)
	static void esquece();                             // solta todas as fontes

	float altura() const { return mMaior * 1.5f; }     // de uma linha
	float alturaLetra();                               // do "S"
	float mede(const std::string& s);
	std::string cabe(const std::string& s, float w);   // corta com reticências
	std::string quebra(const std::string& s, float w); // quebra em linhas nos espaços
	// w > 0: largura em que o texto é alinhado
	Texto escreve(const std::string& s, float w = 0, Alinha a = ESQUERDA);

	~Fonte();

private:
	struct Letra { float u, v, tu, tv; int w, h; float avanco, bx, by; };
	Fonte(int tamanho, Peso peso);
	const Letra& letra(unsigned int c);

	int mTamanho;
	Peso mPeso;
	int mMaior = 0; // altura da maior letra
	int mTexW, mTexH, mX = 0, mY = 0, mLinha = 0;
	GLuint mTex = 0;
	std::map<unsigned int, Letra> mLetras;
	friend struct Texto;
};
