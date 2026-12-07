#ifndef ARVORE_BMAIS_H
#define ARVORE_BMAIS_H

#include <stdio.h>
#include "funcionarios.h"

/* Árvore B+ de prefixo simples armazenada em arquivo (memória externa).
 *
 * - ORDEM_BMAIS (d): cada nó tem no máximo 2d chaves e, exceto a raiz, no mínimo d.
 * - Nós internos (conjunto índice) guardam apenas separadores e ponteiros para filhos.
 *   Como a chave é um inteiro (cod do funcionário), o "prefixo simples" é a própria chave:
 *   o separador promovido numa divisão de folha é a menor chave da nova folha da direita.
 * - Todas as chaves (com o rrn do registro na base de dados) ficam nas folhas,
 *   e as folhas são encadeadas (prox) para permitir acesso sequencial ordenado.
 * - Ponteiros para nós são índices de nó no arquivo (posição = cabeçalho + indice * sizeof(TNoBM)). */
#define ORDEM_BMAIS 2
#define MAX_CHAVES_BMAIS (2 * ORDEM_BMAIS)
#define NULO_BMAIS -1L

typedef struct noBM {
    int  folha;                              /* 1 = folha, 0 = nó interno */
    int  n;                                  /* quantidade de chaves em uso */
    int  chaves[MAX_CHAVES_BMAIS];
    long filhos[MAX_CHAVES_BMAIS + 1];       /* usado só em nó interno */
    int  rrn[MAX_CHAVES_BMAIS];              /* usado só em folha: rrn do registro na base */
    long prox;                               /* usado só em folha: próxima folha */
} TNoBM;

typedef struct cabBM {
    long raiz;      /* índice do nó raiz (NULO_BMAIS se a árvore é vazia) */
    long n_nos;     /* quantidade de nós já alocados no arquivo */
} TCabBM;

/* Zera o arquivo da árvore e grava o cabeçalho de uma árvore vazia. */
void inicializa_arvore_bmais(FILE *arq);

/* Insere (chave, rrn). Retorna 1 se inseriu e 0 se a chave já existia. */
int inserir_arvore_bmais(FILE *arq, int chave, int rrn);

/* Busca a chave. Retorna o rrn do registro ou -1 se não existe.
   Se acessos != NULL, recebe quantos nós foram lidos do arquivo. */
int buscar_arvore_bmais(FILE *arq, int chave, int *acessos);

/* Busca por intervalo [ini, fim] percorrendo as folhas encadeadas.
   Imprime os funcionários lidos da base. Retorna quantos foram encontrados. */
int busca_intervalo_arvore_bmais(FILE *arq, FILE *base, int ini, int fim);

/* Imprime a árvore (nó a nó, com indentação por nível). */
void imprime_arvore_bmais(FILE *arq);

/* Imprime todas as chaves em ordem, percorrendo somente a sequência de folhas. */
void imprime_folhas_arvore_bmais(FILE *arq);

/* Constrói a árvore a partir da base de funcionários (chave = cod, rrn = posição do registro)
   e imprime a árvore e a sequência de chaves. */
void criar_arvore_bmais(FILE *arq_base, FILE *arq_arvore, int nFunc);

/* Menu interativo para testar a árvore: inserir (grava na base e na árvore, incrementando *nFunc),
   buscar por código, buscar por intervalo e imprimir. */
void menu_teste_arvore_bmais(FILE *arq_arvore, FILE *arq_base, int *nFunc);

#endif
