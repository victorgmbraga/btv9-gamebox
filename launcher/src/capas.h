// Imagens dos atalhos. Uma linha de execução lê e reduz o arquivo; o desenho nunca espera por ela.
// O ajuste usa média por área: os pixels do jogo ficam uniformes mesmo quando a escala não é inteira.
#pragma once
#include <condition_variable>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <GLES2/gl2.h>

class Capas
{
public:
	enum Modo
	{
		ORIGINAL, // sem ajuste (ampliada pela GPU em escala inteira)
		COBRIR,   // preenche w x h, cortando a sobra (telas 4:3 são ajustadas à proporção da TV antiga, sem corte)
		CABER     // inteira dentro de w x h, com transparência em volta
	};

	struct Capa
	{
		enum Estado { FILA, PRONTA, FALHOU } estado = FILA;
		std::string caminho;
		Modo modo;
		int pedidoW, pedidoH;
		int w = 0, h = 0;
		GLuint tex = 0;
		unsigned int uso = 0; // último quadro em que foi pedida
		int64_t desde = 0;    // instante em que ficou pronta (para surgir aos poucos)
		std::vector<unsigned char> px;
	};

	Capas();
	~Capas();
	int aviso() const { return mAviso; } // descritor que fica legível quando uma imagem termina de ser lida

	// devolve sempre um objeto; use tex só quando estado == PRONTA
	std::shared_ptr<Capa> pede(const std::string& caminho, Modo modo, int w = 0, int h = 0);

	// uma vez por quadro: envia à GPU o que ficou pronto e descarta o que não é usado há tempo;
	// devolve true se ainda há imagem lida à espera de envio
	bool quadro();
	bool ocupada(); // ainda há imagem por ler ou por enviar
	void esquece(); // descarta tudo (os arquivos podem ter mudado)

private:
	void trabalha();
	static bool carrega(Capa& c);

	std::map<std::string, std::shared_ptr<Capa>> mCapas; // só a linha principal mexe
	std::list<std::shared_ptr<Capa>> mFila, mLidas;       // protegidas por mTrava
	int mLendo = 0;
	std::mutex mTrava;
	std::condition_variable mCond;
	std::thread mLinha;
	bool mFim = false;
	int mAviso;
	unsigned int mQuadro = 0;
};
