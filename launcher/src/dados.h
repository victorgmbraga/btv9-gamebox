// O que o launcher mostra e o que ele lembra. São arquivos de texto, feitos para editar à mão:
//   ~/.config/btv9-launcher/atalhos.conf    os atalhos (o modelo está em files/launcher, no repositório)
//   ~/.config/btv9-launcher/ajustes.conf    o que se muda em INTERFACE
//   ~/.local/state/btv9-launcher/recentes   últimos jogos abertos
//   /run/btv9-launcher/estado               onde o cursor estava ao abrir um atalho, para voltar ao mesmo lugar
#pragma once
#include <map>
#include <string>
#include <vector>

struct Atalho
{
	std::string nome, comando, imagem;
	std::string aba; // vazio: aplicativo da tela inicial
};

struct Aba
{
	std::string nome;
	std::vector<Atalho> atalhos;
};

class Dados
{
public:
	static std::string pastaConf();
	static std::string pastaEstado();
	static std::string pastaVolatil();

	void carrega();
	int vigia(); // descritor que fica legível quando algo muda na pasta de configuração
	bool mudou(); // lê o descritor acima; true = atalhos.conf mudou e já foi relido

	std::vector<Atalho> apps;
	std::vector<Aba> abas;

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
