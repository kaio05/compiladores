# Este Makefile fica em analisador_sintatico/
#
#   analisador_lexico/     lexer.l, Token.*, AnalisadorLexico.*
#   analisador_sintatico/  Makefile, parser.y, ast.h, symtable.*, relatorio.cpp
#   analisador_semantico/  AnalisadorSemantico.h   (header-only)

# Compiladores
CPP   = g++
FLEX  = flex++
BISON = bison

# Diretorios
LEXDIR = ../analisador_lexico/
SITDIR = ../analisador_sintatico/
SEMDIR = ../analisador_semantico/

# Flags
#   -I. e -I$(SEMDIR): permitem '#include "ast.h"' e
#   '#include "AnalisadorSemantico.h"' a partir do parser.y e do relatorio.cpp
CXXFLAGS = -std=gnu++20 -g -I. -I$(SEMDIR)
LDFLAGS  = -fsanitize=address

# Arquivos
SEM_HDR  = $(SEMDIR)AnalisadorSemantico.h
LEX_OBJS = $(LEXDIR)Token.o $(LEXDIR)AnalisadorLexico.o

.PHONY: all clean

all: parser

# O analisador semantico e header-only: nao gera .o, mas entra como dependencia
# para que qualquer alteracao nele force a recompilacao do parser.
parser: $(LEXDIR)lex.yy.cc $(LEX_OBJS) parser.tab.c symtable.o relatorio.cpp ast.h $(SEM_HDR)
	$(CPP) $(CXXFLAGS) $(LDFLAGS) $(LEXDIR)lex.yy.cc $(LEX_OBJS) parser.tab.c symtable.o relatorio.cpp -o parser

symtable.o: symtable.cpp symtable.h ast.h
	$(CPP) $(CXXFLAGS) -c symtable.cpp -o symtable.o

$(LEXDIR)AnalisadorLexico.o: parser.tab.c $(LEXDIR)lex.yy.cc $(LEXDIR)Token.o $(LEXDIR)AnalisadorLexico.cpp $(LEXDIR)AnalisadorLexico.h ast.h
	$(CPP) $(CXXFLAGS) -c $(LEXDIR)AnalisadorLexico.cpp -o $(LEXDIR)AnalisadorLexico.o

$(LEXDIR)Token.o: parser.tab.c $(LEXDIR)Token.cpp $(LEXDIR)Token.h ast.h
	$(CPP) $(CXXFLAGS) -c $(LEXDIR)Token.cpp -o $(LEXDIR)Token.o

$(LEXDIR)lex.yy.cc: $(LEXDIR)lexer.l ast.h
	$(FLEX) -o $(LEXDIR)lex.yy.cc $(LEXDIR)lexer.l

parser.tab.c: parser.y
	$(BISON) -d parser.y

clean:
	rm -f parser parser.exe $(LEXDIR)lex.yy.cc parser.tab.c parser.tab.h symtable.o $(LEXDIR)Token.o $(LEXDIR)AnalisadorLexico.o