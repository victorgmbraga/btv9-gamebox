// Controles, teclados e o controle remoto, lidos direto do evdev.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

enum Acao { NADA, CIMA, BAIXO, ESQUERDA, DIREITA, BOTAO_A, BOTAO_B, BOTAO_X, BOTAO_Y, BOTAO_LB, BOTAO_RB, START, SELECT, QUANTAS_ACOES };

class Entrada
{
public:
	// o que foi mexido no aparelho: tecla/botão (sentido 1) ou eixo (sentido -1 ou 1)
	struct Peca
	{
		bool eixo;
		int codigo, sentido;
		bool operator<(const Peca& o) const { return eixo != o.eixo ? eixo < o.eixo : codigo != o.codigo ? codigo < o.codigo : sentido < o.sentido; }
		bool operator==(const Peca& o) const { return eixo == o.eixo && codigo == o.codigo && sentido == o.sentido; }
		std::string nome() const; // "BOTÃO 4", "EIXO 1+"
	};
	typedef std::map<Peca, Acao> Mapa;

	struct Aparelho
	{
		int fd = -1;
		std::string caminho, nome, id; // id = "045e:0b12"
		bool controle = false;
		Mapa mapa;
		struct Eixo { int min, max; bool gatilho; int estado; };
		std::map<int, Eixo> eixos;
		std::set<Peca> apertadas;
	};

	Entrada();
	~Entrada();

	// descritores para o poll()
	std::vector<int> descritores() const;
	void processa(int fd); // lê o que chegou em fd e chama os avisos

	std::function<void(Acao, bool apertou)> acao;
	// enquanto definido, recebe tudo sem tradução no lugar de acao (configuração do controle)
	std::function<void(Aparelho&, const Peca&, bool apertou)> bruto;

	int controles() const;
	int numero(const Aparelho& a) const; // 1, 2... na ordem em que foram ligados
	Aparelho* acha(const std::string& caminho); // nullptr = desligado
	static Mapa padrao(const Aparelho& a);
	void usaMapa(Aparelho& a, const Mapa& m); // passa a valer e fica salvo para este modelo

private:
	friend struct Teste;
	void procura();
	void abre(const std::string& caminho);
	void fecha(const std::string& caminho);
	void evento(Aparelho& a, const Peca& p, bool apertou);
	void avisa(Acao a, bool apertou) { if(acao && a != NADA) acao(a, apertou); }
	bool salvo(const std::string& id, Mapa& m);

	std::vector<std::unique_ptr<Aparelho>> mAparelhos;
	int mVigia = -1; // inotify em /dev/input
};
