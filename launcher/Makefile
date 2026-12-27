# Compila o launcher. No repositório, quem usa isto é o build/build-launcher.sh (contêiner arm64).
#   make          btv9-launcher, para o aparelho
#   make teste    teste-launcher: desenha em memória, sem TV nem controle (ver src/teste.cpp)
CXX ?= g++
SAIDA ?= saida
CXXFLAGS ?= -O2 -g1
PACOTES = freetype2 glesv2 egl gbm libdrm
AVISOS = -Wall -Wextra -Wno-missing-field-initializers
FLAGS = -std=c++17 $(AVISOS) -Iterceiros $(shell pkg-config --cflags $(PACOTES)) $(CXXFLAGS)
LIBS = $(LDFLAGS) $(shell pkg-config --libs $(PACOTES)) -pthread

COMUM = base recursos terceiros desenho fonte capas processo entrada dados launcher inicio grade caixas menus controle
APP = $(COMUM:%=$(SAIDA)/%.o) $(SAIDA)/principal.o $(SAIDA)/tela_kms.o
TESTE = $(COMUM:%=$(SAIDA)/%.o) $(SAIDA)/teste.o $(SAIDA)/tela_memoria.o

btv9-launcher: $(SAIDA)/btv9-launcher
teste: $(SAIDA)/teste-launcher
$(SAIDA)/btv9-launcher: $(APP)
	$(CXX) $(FLAGS) -o $@ $^ $(LIBS)
$(SAIDA)/teste-launcher: $(TESTE)
	$(CXX) $(FLAGS) -o $@ $^ $(LIBS)

$(SAIDA)/%.o: src/%.cpp $(wildcard src/*.h) Makefile | $(SAIDA)
	$(CXX) $(FLAGS) -c -o $@ $<
$(SAIDA)/recursos.o: $(wildcard recursos/* recursos/controle/*)
$(SAIDA):
	mkdir -p $@
clean:
	rm -rf $(SAIDA)
.PHONY: btv9-launcher teste clean
