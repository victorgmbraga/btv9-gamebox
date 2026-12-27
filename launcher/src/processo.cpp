#include "processo.h"

#include "base.h"
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

Processo::Processo(const std::vector<std::string>& comando, const std::string& entrada)
{
	std::vector<char*> argv;
	for(auto& a : comando)
		argv.push_back(const_cast<char*>(a.c_str()));
	argv.push_back(nullptr);

	int dentro[2] = { -1, -1 }, fora[2] = { -1, -1 };
	if(pipe2(dentro, O_CLOEXEC) || pipe2(fora, O_CLOEXEC) || (mPid = fork()) < 0)
	{
		registra("%s: %s", argv[0], strerror(errno));
		for(int fd : { dentro[0], dentro[1], fora[0], fora[1] })
			if(fd >= 0)
				close(fd);
		mPid = -1;
		return;
	}
	if(mPid == 0)
	{
		dup2(dentro[0], 0);
		dup2(fora[1], 1);
		signal(SIGPIPE, SIG_DFL); // o launcher ignora ou bloqueia estes; o programa não deve herdar isso
		sigset_t nenhum;
		sigemptyset(&nenhum);
		sigprocmask(SIG_SETMASK, &nenhum, nullptr);
		execvp(argv[0], argv.data());
		_exit(127);
	}
	close(dentro[0]);
	close(fora[1]);
	// cabe de sobra no pipe: não espera pelo programa. Se ele já saiu, write() falha com EPIPE.
	if(!entrada.empty())
	{
		const std::string linha = entrada + "\n";
		if(write(dentro[1], linha.data(), linha.size()) < 0)
			registra("%s: %s", argv[0], strerror(errno));
	}
	close(dentro[1]);
	mFd = fora[0];
	fcntl(mFd, F_SETFL, O_NONBLOCK);
}

Processo::~Processo()
{
	if(mFd >= 0)
		close(mFd);
	if(mPid > 0) // abandonado no meio: não deixa um processo morto para trás
		waitpid(mPid, nullptr, WNOHANG);
}

bool Processo::leu()
{
	char b[4096];
	ssize_t n;
	while(mFd >= 0 && (n = read(mFd, b, sizeof(b))) != 0)
	{
		if(n > 0)
			mSaida.append(b, n);
		else if(errno == EAGAIN)
			return false;
		else if(errno != EINTR)
			break;
	}
	if(mFd >= 0)
		close(mFd);
	mFd = -1;
	int estado = 0;
	if(mPid > 0 && waitpid(mPid, &estado, 0) == mPid)
		mCodigo = WIFEXITED(estado) ? WEXITSTATUS(estado) : 128 + WTERMSIG(estado);
	mPid = -1;
	return true;
}
