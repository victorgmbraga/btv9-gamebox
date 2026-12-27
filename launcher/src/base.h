// Funções pequenas usadas por todo o launcher.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

// milissegundos desde um ponto fixo; não muda quando o relógio do sistema é acertado
int64_t agoraMs(); // em tela_kms.cpp; nos testes, o tempo é simulado (teste.cpp)

void registra(const char* formato, ...) __attribute__((format(printf, 1, 2)));

// texto em UTF-8
unsigned int proximoCaractere(const std::string& s, size_t& i); // avança i
void tiraUltimo(std::string& s);                                // apaga um caractere inteiro
std::string maiusculas(const std::string& s);                   // com acentos do português
std::string apara(const std::string& s);                        // sem espaços nas pontas
std::vector<std::string> separa(const std::string& s, char c);

// arquivos
bool existe(const std::string& caminho);
bool ehArquivo(const std::string& caminho);
bool le(const std::string& caminho, std::string& conteudo);
bool grava(const std::string& caminho, const std::string& conteudo); // troca atômica: nunca deixa o arquivo pela metade
void criaPastas(const std::string& caminho);                         // todas as pastas do caminho
std::string pastaDe(const std::string& caminho);
std::string semExtensao(const std::string& caminho); // nome do arquivo, sem pasta nem extensão
std::string ambiente(const char* nome, const std::string& padrao);

inline float limita(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
