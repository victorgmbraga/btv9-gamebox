// Programa rodado em segundo plano: a saída é lida aos poucos pelo laço principal, sem travar a tela.
#pragma once
#include <string>
#include <sys/types.h>
#include <vector>

class Processo
{
public:
	// sem shell: cada argumento chega ao programa como está. entrada vai para a entrada padrão dele (senha).
	Processo(const std::vector<std::string>& comando, const std::string& entrada = "");
	~Processo();
	int descritor() const { return mFd; } // -1 depois que terminou
	bool leu();                           // lê o que houver; true = terminou
	const std::string& saida() const { return mSaida; }
	int codigo() const { return mCodigo; } // 0 = deu certo

private:
	pid_t mPid = -1;
	int mFd = -1, mCodigo = -1;
	std::string mSaida;
};
