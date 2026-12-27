// Saída de vídeo: direto no KMS (aparelho) ou numa imagem em memória (testes).
#pragma once
#include <memory>
#include <string>

class Tela
{
public:
	virtual ~Tela() {}
	virtual int largura() const = 0;
	virtual int altura() const = 0;
	virtual void mostra() = 0;                 // apresenta o quadro desenhado
	virtual bool grava(const std::string&) { return false; } // só nos testes: salva o quadro em PPM

	// 1920x1080 a 60 Hz; se a TV não tiver, o modo preferido dela. nullptr = não abriu.
	static std::unique_ptr<Tela> kms(int w, int h);
	static std::unique_ptr<Tela> memoria(int w, int h);
};
