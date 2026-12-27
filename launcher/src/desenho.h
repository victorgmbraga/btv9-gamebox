// Desenho 2D em OpenGL ES 2. Coordenadas em pixels da tela, com a origem no alto, à esquerda.
#pragma once
#include <cmath>
#include <cstdint>
#include <memory>
#include <GLES2/gl2.h>

namespace Desenho
{
	struct Ponto { float x, y; };
	struct Vertice { float x, y, u, v; uint32_t cor; };
	enum Mistura { NORMAL, COPIA, SOMA };

	struct Imagem
	{
		GLuint tex = 0;
		int w = 0, h = 0;
		Imagem() {}
		Imagem(const Imagem&) = delete;
		Imagem& operator=(const Imagem&) = delete;
		~Imagem();
	};

	void inicia(int w, int h); // com o contexto GL já ativo
	int largura();
	int altura();
	float u(float px); // medidas do desenho (feito em 1920x1080) para a tela

	void quadro(); // começa um quadro: limpa a tela e desfaz o recorte
	void recorta(int x, int y, int w, int h);
	void semRecorte();

	// cores no formato 0xRRGGBBAA
	uint32_t converte(uint32_t cor);
	uint32_t comAlfa(uint32_t cor, float alfa);

	void faixa(const Vertice* v, int n, GLuint tex, Mistura m = NORMAL); // GL_TRIANGLE_STRIP
	void letras(const Vertice* v, int n, GLuint tex);                     // textura só com transparência
	void retangulo(float x, float y, float w, float h, uint32_t cor, Mistura m = NORMAL);

	// retângulo de cantos redondos com borda suavizada; tex = 0 desenha cor lisa
	void cartao(GLuint tex, float x, float y, float w, float h, float raio, uint32_t cor);
	void contorno(float x, float y, float w, float h, float raio, float espessura, uint32_t cor);

	GLuint textura(int w, int h, const unsigned char* rgba); // reduz suavizando, amplia com pixels nítidos
	std::shared_ptr<Imagem> png(const char* recurso);
	std::shared_ptr<Imagem> svg(const char* recurso, int altura);
	void imagem(const Imagem& i, float x, float y, float w, float h, uint32_t cor = 0xFFFFFFFF);
	void moldura(const Imagem& i, float x, float y, float w, float h); // cantos de 16 px fixos, meio esticado
}
