// O núcleo: a tela (início ou grade), as caixas abertas por cima dela e o que vale para todas.
#pragma once
#include "camada.h"
#include "capas.h"
#include "dados.h"
#include "entrada.h"
#include "tela.h"
#include <memory>
#include <string>

namespace Launcher
{
	// códigos de saída entendidos pelo launcher.sh
	enum Saida { CONTINUA = -1, FECHA = 0, ABRE_ATALHO = 10, REINICIA = 75 };

	extern Dados dados;
	extern std::unique_ptr<Capas> capas;
	extern std::unique_ptr<Entrada> entrada;
	extern std::string hora; // "21:07"

	// SIGTERM e SIGINT passam a ser lidos pelo laço de roda(). É a primeira coisa a fazer: entregue a uma thread criada
	// antes disto (a Mesa cria as dela), o sinal mataria o programa sem devolver a tela.
	void seguraSinais();
	void inicia(); // com o OpenGL pronto
	void termina();

	void mostraInicio();
	void mostraGrade();
	void abre(std::unique_ptr<Camada> c); // por cima do que está aberto
	void fecha(Camada* c);                // só é apagada no fim do quadro: ela mesma pode chamar
	void fechaTudo();                     // de volta à tela
	Camada* topo();

	void lanca(const Atalho& a);
	void sai(int codigo);
	extern int saida;

	void acao(Acao a, bool apertou);
	void tocou();             // alguém está usando: adia o escurecimento
	void redesenha();         // pede um quadro
	void arquivosMudaram();   // depois de dados.vigia() avisar
	int64_t prazo();          // instante do próximo quadro; INT64_MAX = só quando alguém mexer
	bool quadro();            // desenha, se chegou a hora; true = há o que mostrar
	void roda(Tela& tela);    // até saida deixar de ser CONTINUA
}
