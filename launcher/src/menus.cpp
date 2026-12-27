#include "menus.h"

#include "base.h"
#include "caixas.h"
#include "launcher.h"
#include <cstdlib>
#include <unistd.h>

using Launcher::abre;

// Os scripts do sistema rodam como root; o sudoers libera só estes, sem senha.
static std::vector<std::string> comoRoot(std::vector<std::string> comando)
{
	if(getuid() != 0)
		comando.insert(comando.begin(), { "sudo", "-n" });
	return comando;
}

static void espera(const std::string& texto, const std::vector<std::string>& comando, Espera::Fim fim, const std::string& entrada = "")
{
	abre(std::make_unique<Espera>(texto, comoRoot(comando), fim, entrada));
}

static void avisa(const std::string& texto, Funcao depois = nullptr)
{
	abre(std::make_unique<Mensagem>(texto, "OK", depois));
}

static void pergunta(const std::string& texto, Funcao sim, const std::string& nao = "NÃO", Funcao aoNegar = nullptr)
{
	abre(std::make_unique<Mensagem>(texto, "SIM", sim, nao, aoNegar));
}

static std::vector<std::string> linhas(const std::string& texto)
{
	std::vector<std::string> r;
	for(const std::string& l : separa(texto, '\n'))
		if(!l.empty())
			r.push_back(l);
	return r;
}

// ---------------------------------------------------------------- Wi-Fi

static const char* WIFI = "/opt/btv9/wifi.sh";

static void redes();
static void redesSalvas();

static std::string nomeCurto(const std::string& rede)
{
	size_t n = 0;
	for(size_t i = 0; i < rede.size(); )
	{
		if(n++ == 24 && rede.size() > i + 2)
			return rede.substr(0, i) + "..";
		proximoCaractere(rede, i);
	}
	return rede;
}

static void pedeSenha(const std::string& rede);

static void conecta(const std::string& rede, const std::string& senha, bool protegida)
{
	espera("CONECTANDO A " + nomeCurto(rede), { WIFI, "connect", rede }, [=](const std::string& saida, int) {
		const std::string r = apara(saida.substr(0, saida.find('\n')));
		if(r == "OK")
			avisa("CONECTADO A " + rede, redes);
		else if(r == "SENHA" && protegida)
			pergunta("SENHA INCORRETA PARA " + rede + ".\nTENTAR DE NOVO?", [=] { pedeSenha(rede); }, "NÃO", redes);
		else if(r == "NAOENCONTRADA")
			avisa("A REDE " + rede + " NÃO FOI ENCONTRADA", redes);
		else
			avisa("NÃO FOI POSSÍVEL CONECTAR A " + rede, redes);
	}, senha);
}

static void pedeSenha(const std::string& rede)
{
	abre(std::make_unique<Teclado>(rede, 64, [=](const std::string& senha) {
		// WPA: 8 a 63 caracteres (ou 64 em hexadecimal)
		if(senha.size() < 8)
			avisa("A SENHA PRECISA TER PELO MENOS 8 CARACTERES", [=] { pedeSenha(rede); });
		else
			conecta(rede, senha, true);
	}, redes));
}

static void listaRedes(const std::string& saida)
{
	auto m = std::make_unique<Menu>("WI-FI");
	Menu* menu = m.get();
	for(const std::string& l : linhas(saida)) // ATIVA  SINAL  SEGURANÇA  SALVA  NOME
	{
		const std::vector<std::string> c = separa(l, '\t');
		if(c.size() < 5)
			continue;
		const bool ativa = c[0] == "1", salva = c[3] == "1", aberta = c[2].empty() || c[2] == "--";
		const std::string rede = c[4];
		m->linha(nomeCurto(rede), [=] {
			if(ativa)
			{
				avisa("CONECTADO A " + rede);
				return;
			}
			Launcher::fecha(menu);
			if(salva || aberta)
				conecta(rede, "", !aberta);
			else
				pedeSenha(rede);
		}, ativa ? "CONECTADA" : (salva ? "SALVA  " : aberta ? "ABERTA  " : "") + std::to_string(atoi(c[1].c_str())) + "%");
	}
	if(m->vazio())
		m->linha("NENHUMA REDE ENCONTRADA");
	m->botao("ATUALIZAR", [=] { Launcher::fecha(menu); redes(); });
	m->botao("REDES SALVAS", [=] { Launcher::fecha(menu); redesSalvas(); });
	m->botao("VOLTAR", [=] { Launcher::fecha(menu); });
	abre(std::move(m));
}

static void redes()
{
	espera("PROCURANDO REDES", { WIFI, "scan" }, [](const std::string& saida, int) { listaRedes(saida); });
}

static void redesSalvas()
{
	espera("CARREGANDO", { WIFI, "saved" }, [](const std::string& saida, int) {
		auto m = std::make_unique<Menu>("REDES SALVAS");
		Menu* menu = m.get();
		for(const std::string& l : linhas(saida)) // ATIVA  UUID  NOME
		{
			const std::vector<std::string> c = separa(l, '\t');
			if(c.size() < 3)
				continue;
			const bool ativa = c[0] == "1";
			const std::string id = c[1], rede = c[2];
			m->linha(nomeCurto(rede), [=] {
				pergunta("ESQUECER A REDE " + rede + "?" + (ativa ? "\nO APARELHO VAI SE DESCONECTAR DELA." : ""), [=] {
					Launcher::fecha(menu);
					espera("ESQUECENDO", { WIFI, "forget", id }, [](const std::string&, int) { redesSalvas(); });
				});
			}, ativa ? "CONECTADA" : "");
		}
		if(m->vazio())
			m->linha("NENHUMA REDE SALVA");
		m->volta = [=] { Launcher::fecha(menu); redes(); };
		m->botao("VOLTAR", m->volta);
		abre(std::move(m));
	});
}

// ---------------------------------------------------------------- atualizações

// O script cuida do launcher (releases do GitHub) e dos pacotes do Debian; kernel e u-boot ficam de fora.
static const char* ATUALIZA = "/opt/btv9/es-update.sh";

static void reinicia(const char* oQue) // "restart" (o menu) ou "reboot" (o aparelho)
{
	espera("REINICIANDO", { ATUALIZA, oQue }, [](const std::string&, int codigo) {
		if(codigo)
			avisa("NÃO FOI POSSÍVEL REINICIAR");
	});
}

static void terminaAtualizacao(bool menuNovo, bool aparelho)
{
	if(aparelho)
		pergunta("O SISTEMA PRECISA SER REINICIADO PARA CONCLUIR A ATUALIZAÇÃO.\nREINICIAR O APARELHO AGORA?", [] { reinicia("reboot"); }, "DEPOIS");
	else if(menuNovo)
		pergunta("REINICIAR O MENU AGORA PARA INSTALAR A VERSÃO NOVA?", [] { reinicia("restart"); }, "DEPOIS");
}

static void instalaPacotes(bool menuNovo)
{
	espera("INSTALANDO PACOTES DO SISTEMA", { ATUALIZA, "system" }, [=](const std::string& saida, int) {
		const bool ok = saida.compare(0, 2, "OK") == 0, aparelho = saida.find("REINICIAR") != std::string::npos;
		if(!ok)
			avisa("NÃO FOI POSSÍVEL ATUALIZAR OS PACOTES DO SISTEMA.", [=] { terminaAtualizacao(menuNovo, aparelho); });
		else if(!aparelho && !menuNovo)
			avisa("PACOTES DO SISTEMA ATUALIZADOS.");
		else
			terminaAtualizacao(menuNovo, aparelho);
	});
}

static void procuraAtualizacoes()
{
	espera("PROCURANDO ATUALIZAÇÕES", { ATUALIZA, "menu" }, [](const std::string& saida, int) {
		// "ES PRONTA|ATUAL|ERRO <versão>" e "PACOTES <quantos>|ERRO"
		std::string menu = "ERRO", versao, pacotes = "ERRO";
		for(const std::string& l : linhas(saida))
		{
			const std::vector<std::string> c = separa(l, ' ');
			if(c[0] == "ES" && c.size() > 1)
			{
				menu = c[1];
				versao = c.size() > 2 ? maiusculas(c[2]) : "";
			}
			else if(c[0] == "PACOTES" && c.size() > 1)
				pacotes = c[1];
		}
		const bool menuNovo = menu == "PRONTA";
		const int n = atoi(pacotes.c_str());
		const std::string texto =
			(menuNovo ? "MENU: VERSÃO NOVA " + versao : menu == "ATUAL" ? "MENU: EM DIA (" + versao + ")" : "MENU: NÃO FOI POSSÍVEL VERIFICAR") + "\n" +
			(pacotes == "ERRO" ? "SISTEMA: NÃO FOI POSSÍVEL VERIFICAR" : n == 0 ? "SISTEMA: EM DIA" :
				"SISTEMA: " + std::to_string(n) + (n == 1 ? " PACOTE A ATUALIZAR" : " PACOTES A ATUALIZAR"));
		if(!menuNovo && n == 0)
			avisa(texto + (menu == "ERRO" || pacotes == "ERRO" ? "\nVERIFIQUE A CONEXÃO COM A INTERNET." : ""));
		else
			pergunta(texto + "\nINSTALAR AGORA?", [=] {
				if(n > 0)
					instalaPacotes(menuNovo);
				else
					reinicia("restart");
			}, "DEPOIS");
	});
}

// ---------------------------------------------------------------- interface e saída

static void menuInterface()
{
	auto m = std::make_unique<Menu>("INTERFACE");
	Menu* menu = m.get();
	Dados& d = Launcher::dados;
	Lista::Linha& l = m->linha("ESCURECER A TELA APÓS");
	l.valor = &d.escurecer;
	l.maximo = 30;
	l.sufixo = "m";
	m->aoFechar = [&d, antes = d.escurecer] {
		if(d.escurecer != antes)
			d.gravaAjustes();
	};
	m->botao("VOLTAR", [=] { Launcher::fecha(menu); });
	abre(std::move(m));
}

// O aparelho leva um instante para fechar tudo: a caixa fica na tela até o systemd encerrar o launcher.
static void desliga(const char* texto, const char* opcao)
{
	const std::string comando = "exec 2>&1; " + std::string(getuid() ? "sudo -n " : "") + "/usr/sbin/shutdown " + opcao + " now && exec sleep 60";
	abre(std::make_unique<Espera>(texto, std::vector<std::string>{ "/bin/sh", "-c", comando }, [](const std::string& saida, int codigo) {
		if(codigo)
			registra("shutdown: %s", saida.c_str());
		avisa("NÃO FOI POSSÍVEL DESLIGAR");
	}));
}

static void menuSair()
{
	auto m = std::make_unique<Menu>("SAIR");
	Menu* menu = m.get();
	m->linha("REINICIAR O MENU", [] { pergunta("REINICIAR MESMO?", [] { Launcher::sai(Launcher::REINICIA); }); });
	m->linha("FECHAR O MENU", [] { pergunta("SAIR MESMO?", [] { Launcher::sai(Launcher::FECHA); }); });
	m->linha("REINICIAR O APARELHO", [] { pergunta("REINICIAR MESMO?", [] { desliga("REINICIANDO", "-r"); }); });
	m->linha("DESLIGAR O APARELHO", [] { pergunta("DESLIGAR MESMO?", [] { desliga("DESLIGANDO", "-h"); }); });
	m->botao("VOLTAR", [=] { Launcher::fecha(menu); });
	abre(std::move(m));
}

static std::string versao()
{
	char b[512];
	const ssize_t n = readlink("/proc/self/exe", b, sizeof(b));
	std::string v;
	if(n > 0)
		le(pastaDe(std::string(b, n)) + "/VERSION", v);
	return maiusculas(apara(v.substr(0, v.find('\n'))));
}

void menuPrincipal()
{
	auto m = std::make_unique<Menu>("MENU PRINCIPAL");
	m->linha("INTERFACE", menuInterface).seta = true;
	m->linha("WI-FI", redes).seta = true;
	m->linha("PROCURAR ATUALIZAÇÕES", procuraAtualizacoes).seta = true;
	m->linha("CONFIGURAR CONTROLE", configuraControle).seta = true;
	m->linha("SAIR", menuSair).seta = true;
	m->rodape(apara("LAUNCHER BTV9 " + versao()));
	abre(std::move(m));
}
