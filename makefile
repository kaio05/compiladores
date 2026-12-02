
# Compiladores
CPP   = g++
FLEX  = flex++
BISON = bison

# Diretorios
LEXDIR = ./analisador_lexico/
SITDIR = ./analisador_sintatico/
SEMDIR = ./analisador_semantico/

# Flags
CXXFLAGS = -std=c++20 -g -Wall -Wextra -I. -I$(LEXDIR) -I$(SITDIR) -I$(SEMDIR)
LDFLAGS  = -fsanitize=address

# Arquivos
LEX_OBJS = $(LEXDIR)Token.o $(LEXDIR)AnalisadorLexico.o
SIT_OBJS = $(SITDIR)relatorio.o $(SITDIR)symtable.o

.PHONY: all clean

all: compiler

# Executavel
compiler: $(LEXDIR)lex.yy.cc $(SITDIR)parser.tab.c $(LEX_OBJS) $(SIT_OBJS)
	$(CPP) $(CXXFLAGS) $(LDFLAGS) $(LEXDIR)lex.yy.cc $(LEX_OBJS) $(SITDIR)parser.tab.c $(SIT_OBJS) -o $@

# Bison
$(SITDIR)parser.tab.c: $(SITDIR)parser.y
	cd $(SITDIR) && $(BISON) -d parser.y

# Header do Bison
$(SITDIR)parser.tab.h: $(SITDIR)parser.tab.c

# Flex
$(LEXDIR)lex.yy.cc: $(LEXDIR)lexer.l $(SITDIR)parser.tab.h
	$(FLEX) -o $@ $<

# Token
$(LEXDIR)Token.o: $(LEXDIR)Token.cpp $(LEXDIR)Token.h $(SITDIR)parser.tab.h
	$(CPP) $(CXXFLAGS) -c $< -o $@

# Analisador lexico
$(LEXDIR)AnalisadorLexico.o: $(LEXDIR)AnalisadorLexico.cpp $(LEXDIR)AnalisadorLexico.h $(LEXDIR)lex.yy.cc $(SITDIR)parser.tab.h
	$(CPP) $(CXXFLAGS) -c $< -o $@

# Relatorio
$(SITDIR)relatorio.o: $(SITDIR)relatorio.cpp $(SITDIR)relatorio.h
	$(CPP) $(CXXFLAGS) -c $< -o $@

# Tabela de simbolos
$(SITDIR)symtable.o: $(SITDIR)symtable.cpp $(SITDIR)symtable.h $(SITDIR)ast.h
	$(CPP) $(CXXFLAGS) -c $< -o $@

# Limpeza
clean:
	rm -f compiler compiler.exe
	rm -f $(LEXDIR)lex.yy.cc
	rm -f $(SITDIR)parser.tab.c $(SITDIR)parser.tab.h
	rm -f $(LEX_OBJS) $(SIT_OBJS)
