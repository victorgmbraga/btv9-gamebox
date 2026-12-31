// O que o launcher mostra e o que ele lembra. São arquivos de texto, feitos para editar à mão:
//   ~/.config/btv9-launcher/atalhos.conf    os atalhos (o modelo está em files/launcher, no repositório)
//   ~/.config/btv9-launcher/ajustes.conf    o que se muda em INTERFACE
//   ~/.local/state/btv9-launcher/recentes   últimos jogos abertos
//   /run/btv9-launcher/estado               onde o cursor estava ao abrir um atalho, para voltar ao mesmo lugar
//   /run/btv9-launcher/inicio               criado pelo btv9-hold-exit (Home segurado): voltar à tela inicial
#pragma once
#include <map>
#include <string>
#include <vector>

struct Atalho
{
	std::string nome, comando, imagem;
	bool jogo = false; // false: aplicativo da tela inicial
};

class Dados
{
public:
	static std::string pastaConf();
	static std::string pastaEstado();
	static std::string pastaVolatil();

	void carrega();
	int vigia(); // descritor que fica legível quando algo muda nas pastas de configuração e volátil
	bool mudou(); // lê o descritor acima; true = atalhos.conf mudou e já foi relido
	bool pediuInicio(); // o Home foi segurado; vale uma vez

	std::vector<Atalho> apps;
	std::vector<Atalho> jogos; // de todas as outras seções, em ordem alfabética

	std::vector<Atalho> recentes() const; // do mais novo para o mais antigo, só os que ainda são atalhos
	void abriu(const Atalho& a);

	int escurecer = 1; // minutos sem uso até escurecer a tela; 0 = nunca
	void gravaAjustes();

	std::map<std::string, std::string> memoria; // onde o cursor estava
	void gravaMemoria();

private:
	void leAtalhos();
	std::vector<std::string> mRecentes; // comandos
	int mVigia = -1;
};
