// O launcher no aparelho: tela pelo KMS e controles pelo evdev. Quem abre os atalhos é o launcher.sh.
#include "base.h"
#include "desenho.h"
#include "launcher.h"
#include <csignal>
#include <fcntl.h>
#include <linux/kd.h>
#include <sys/ioctl.h>
#include <unistd.h>

// O que se digita (inclusive no controle remoto, que é um teclado) não pode ir parar no console por baixo.
class Console
{
public:
	Console() : mFd(open("/dev/tty", O_RDWR | O_CLOEXEC))
	{
		if(mFd < 0 || ioctl(mFd, KDGKBMODE, &mAntes) || ioctl(mFd, KDSKBMODE, K_OFF))
			mAntes = -1;
	}
	~Console()
	{
		if(mAntes >= 0)
			ioctl(mFd, KDSKBMODE, mAntes == K_OFF ? K_UNICODE : mAntes);
		if(mFd >= 0)
			close(mFd);
	}

private:
	int mFd, mAntes = -1;
};

int main()
{
	signal(SIGPIPE, SIG_IGN);
	Launcher::seguraSinais();
	Console console;
	auto tela = Tela::kms(1920, 1080);
	if(!tela)
		return 1;
	Desenho::inicia(tela->largura(), tela->altura());
	Launcher::inicia();
	Launcher::roda(*tela);
	Launcher::termina();
	return Launcher::saida;
}
