#include <stdlib.h>
#include <string.h>

#include "arvore_bmais.h"

/* ------------------------------------------------------------------
   Acesso ao arquivo
   ------------------------------------------------------------------ */

static long pos_no(long idx) {
    return (long) sizeof(TCabBM) + idx * (long) sizeof(TNoBM);
}

static int le_cab(FILE *f, TCabBM *cab) {
    fseek(f, 0, SEEK_SET);
    return fread(cab, sizeof(TCabBM), 1, f) == 1;
}

static void grava_cab(FILE *f, TCabBM *cab) {
    fseek(f, 0, SEEK_SET);
    fwrite(cab, sizeof(TCabBM), 1, f);
    fflush(f);
}

static int le_no(FILE *f, long idx, TNoBM *no) {
    fseek(f, pos_no(idx), SEEK_SET);
    return fread(no, sizeof(TNoBM), 1, f) == 1;
}

static void grava_no(FILE *f, long idx, TNoBM *no) {
    fseek(f, pos_no(idx), SEEK_SET);
    fwrite(no, sizeof(TNoBM), 1, f);
    fflush(f);
}

/* Reserva o próximo índice de nó livre (o nó deve ser gravado logo em seguida). */
static long aloca_no(FILE *f) {
    TCabBM cab;
    le_cab(f, &cab);
    long idx = cab.n_nos++;
    grava_cab(f, &cab);
    return idx;
}

static void limpa_no(TNoBM *no, int folha) {
    memset(no, 0, sizeof(TNoBM));
    no->folha = folha;
    no->prox = NULO_BMAIS;
    for (int i = 0; i <= MAX_CHAVES_BMAIS; i++)
        no->filhos[i] = NULO_BMAIS;
}

void inicializa_arvore_bmais(FILE *arq) {
    TCabBM cab;
    cab.raiz = NULO_BMAIS;
    cab.n_nos = 0;
    rewind(arq);
    grava_cab(arq, &cab);
}

/* ------------------------------------------------------------------
   Inserção
   ------------------------------------------------------------------ */

#define INS_DUPLICADA 0
#define INS_OK        1
#define INS_DIVIDIU   2

/* Insere no nó idx. Se o nó se dividir, devolve em *chave_prom o separador
   a ser inserido no pai e em *filho_prom o novo nó da direita. */
static int insere_rec(FILE *f, long idx, int chave, int rrn, int *chave_prom, long *filho_prom) {
    TNoBM no;
    le_no(f, idx, &no);

    if (no.folha) {
        int i = 0;
        while (i < no.n && no.chaves[i] < chave) i++;
        if (i < no.n && no.chaves[i] == chave) return INS_DUPLICADA;

        /* vetores temporários com uma posição extra para o caso de overflow */
        int ch[MAX_CHAVES_BMAIS + 1], rr[MAX_CHAVES_BMAIS + 1];
        int tot = no.n + 1;
        for (int j = 0; j < i; j++) { ch[j] = no.chaves[j]; rr[j] = no.rrn[j]; }
        ch[i] = chave; rr[i] = rrn;
        for (int j = i; j < no.n; j++) { ch[j + 1] = no.chaves[j]; rr[j + 1] = no.rrn[j]; }

        if (tot <= MAX_CHAVES_BMAIS) {
            for (int j = 0; j < tot; j++) { no.chaves[j] = ch[j]; no.rrn[j] = rr[j]; }
            no.n = tot;
            grava_no(f, idx, &no);
            return INS_OK;
        }

        /* divisão da folha: esquerda fica com tot/2, direita com o resto */
        int esq = tot / 2;
        TNoBM novo;
        limpa_no(&novo, 1);
        for (int j = 0; j < esq; j++) { no.chaves[j] = ch[j]; no.rrn[j] = rr[j]; }
        no.n = esq;
        novo.n = tot - esq;
        for (int j = 0; j < novo.n; j++) { novo.chaves[j] = ch[esq + j]; novo.rrn[j] = rr[esq + j]; }

        long idn = aloca_no(f);
        novo.prox = no.prox;      /* mantém o encadeamento das folhas */
        no.prox = idn;
        grava_no(f, idx, &no);
        grava_no(f, idn, &novo);

        *chave_prom = novo.chaves[0];   /* cópia da menor chave da direita (a chave continua na folha) */
        *filho_prom = idn;
        return INS_DIVIDIU;
    }

    /* nó interno: desce para o filho cujo intervalo contém a chave */
    int i = 0;
    while (i < no.n && chave >= no.chaves[i]) i++;

    int cp;
    long fp;
    int r = insere_rec(f, no.filhos[i], chave, rrn, &cp, &fp);
    if (r != INS_DIVIDIU) return r;

    /* o filho dividiu: insere o separador cp na posição i e o novo filho fp na posição i+1 */
    int ch[MAX_CHAVES_BMAIS + 1];
    long fi[MAX_CHAVES_BMAIS + 2];
    int tot = no.n + 1;
    for (int j = 0; j < i; j++) ch[j] = no.chaves[j];
    ch[i] = cp;
    for (int j = i; j < no.n; j++) ch[j + 1] = no.chaves[j];
    for (int j = 0; j <= i; j++) fi[j] = no.filhos[j];
    fi[i + 1] = fp;
    for (int j = i + 1; j <= no.n; j++) fi[j + 1] = no.filhos[j];

    if (tot <= MAX_CHAVES_BMAIS) {
        for (int j = 0; j < tot; j++) no.chaves[j] = ch[j];
        for (int j = 0; j <= tot; j++) no.filhos[j] = fi[j];
        no.n = tot;
        grava_no(f, idx, &no);
        return INS_OK;
    }

    /* divisão do nó interno: a chave do meio SOBE (não fica em nenhum dos dois) */
    int meio = tot / 2;
    TNoBM novo;
    limpa_no(&novo, 0);
    for (int j = 0; j < meio; j++) no.chaves[j] = ch[j];
    for (int j = 0; j <= meio; j++) no.filhos[j] = fi[j];
    no.n = meio;
    /* limpa ponteiros que sobraram além de meio (agora pertencem ao novo nó) */
    for (int j = meio + 1; j <= MAX_CHAVES_BMAIS; j++) no.filhos[j] = NULO_BMAIS;

    novo.n = tot - meio - 1;
    for (int j = 0; j < novo.n; j++) novo.chaves[j] = ch[meio + 1 + j];
    for (int j = 0; j <= novo.n; j++) novo.filhos[j] = fi[meio + 1 + j];

    long idn = aloca_no(f);
    grava_no(f, idx, &no);
    grava_no(f, idn, &novo);

    *chave_prom = ch[meio];
    *filho_prom = idn;
    return INS_DIVIDIU;
}

int inserir_arvore_bmais(FILE *arq, int chave, int rrn) {
    TCabBM cab;
    le_cab(arq, &cab);

    if (cab.raiz == NULO_BMAIS) {          /* árvore vazia: a raiz é uma folha */
        TNoBM no;
        limpa_no(&no, 1);
        no.n = 1;
        no.chaves[0] = chave;
        no.rrn[0] = rrn;
        long idx = aloca_no(arq);
        grava_no(arq, idx, &no);
        le_cab(arq, &cab);
        cab.raiz = idx;
        grava_cab(arq, &cab);
        return 1;
    }

    int cp;
    long fp;
    int r = insere_rec(arq, cab.raiz, chave, rrn, &cp, &fp);
    if (r == INS_DUPLICADA) return 0;

    if (r == INS_DIVIDIU) {                /* a raiz dividiu: a árvore cresce em altura */
        TNoBM raiz;
        limpa_no(&raiz, 0);
        raiz.n = 1;
        raiz.chaves[0] = cp;
        raiz.filhos[0] = cab.raiz;
        raiz.filhos[1] = fp;
        long idx = aloca_no(arq);
        grava_no(arq, idx, &raiz);
        le_cab(arq, &cab);
        cab.raiz = idx;
        grava_cab(arq, &cab);
    }
    return 1;
}

/* ------------------------------------------------------------------
   Busca
   ------------------------------------------------------------------ */

/* Desce até a folha que deve conter a chave. Retorna o índice da folha (ou NULO se vazia). */
static long acha_folha(FILE *f, int chave, TNoBM *folha, int *acessos) {
    TCabBM cab;
    le_cab(f, &cab);
    long idx = cab.raiz;
    if (idx == NULO_BMAIS) return NULO_BMAIS;

    while (1) {
        le_no(f, idx, folha);
        if (acessos) (*acessos)++;
        if (folha->folha) return idx;
        int i = 0;
        while (i < folha->n && chave >= folha->chaves[i]) i++;
        idx = folha->filhos[i];
    }
}

int buscar_arvore_bmais(FILE *arq, int chave, int *acessos) {
    if (acessos) *acessos = 0;
    TNoBM folha;
    if (acha_folha(arq, chave, &folha, acessos) == NULO_BMAIS) return -1;
    for (int i = 0; i < folha.n; i++)
        if (folha.chaves[i] == chave) return folha.rrn[i];
    return -1;
}

int busca_intervalo_arvore_bmais(FILE *arq, FILE *base, int ini, int fim) {
    TNoBM folha;
    long idx = acha_folha(arq, ini, &folha, NULL);
    int achados = 0;

    while (idx != NULO_BMAIS) {
        for (int i = 0; i < folha.n; i++) {
            if (folha.chaves[i] > fim) return achados;
            if (folha.chaves[i] >= ini) {
                fseek(base, (long) folha.rrn[i] * tamanho_registro(), SEEK_SET);
                TFunc *func = le_funcionario(base);
                if (func) {
                    imprime_funcionario(func);
                    free(func);
                }
                achados++;
            }
        }
        idx = folha.prox;
        if (idx != NULO_BMAIS) le_no(arq, idx, &folha);
    }
    return achados;
}

/* ------------------------------------------------------------------
   Impressão
   ------------------------------------------------------------------ */

static void imprime_rec(FILE *f, long idx, int nivel) {
    TNoBM no;
    le_no(f, idx, &no);

    for (int i = 0; i < nivel; i++) printf("    ");

    if (no.folha) {
        printf("Folha %ld: ", idx);
        for (int i = 0; i < no.n; i++)
            printf("%d(rrn %d) ", no.chaves[i], no.rrn[i]);
        if (no.prox == NULO_BMAIS) printf("-> NULL\n");
        else printf("-> folha %ld\n", no.prox);
    } else {
        printf("No %ld: [", idx);
        for (int i = 0; i < no.n; i++)
            printf(i ? " | %d" : "%d", no.chaves[i]);
        printf("]\n");
        for (int i = 0; i <= no.n; i++)
            imprime_rec(f, no.filhos[i], nivel + 1);
    }
}

void imprime_arvore_bmais(FILE *arq) {
    TCabBM cab;
    le_cab(arq, &cab);
    if (cab.raiz == NULO_BMAIS) {
        printf("Arvore B+ vazia.\n");
        return;
    }
    printf("\nArvore B+ (ordem %d, raiz = no %ld, %ld nos)\n", ORDEM_BMAIS, cab.raiz, cab.n_nos);
    imprime_rec(arq, cab.raiz, 0);
}

void imprime_folhas_arvore_bmais(FILE *arq) {
    TCabBM cab;
    le_cab(arq, &cab);
    if (cab.raiz == NULO_BMAIS) {
        printf("Arvore B+ vazia.\n");
        return;
    }

    TNoBM no;
    long idx = cab.raiz;
    le_no(arq, idx, &no);
    while (!no.folha) {            /* desce sempre pelo filho mais à esquerda */
        idx = no.filhos[0];
        le_no(arq, idx, &no);
    }

    printf("\nChaves em ordem (percorrendo as folhas encadeadas):\n");
    while (1) {
        for (int i = 0; i < no.n; i++) printf("%d ", no.chaves[i]);
        if (no.prox == NULO_BMAIS) break;
        idx = no.prox;
        le_no(arq, idx, &no);
    }
    printf("\n");
}

/* ------------------------------------------------------------------
   Criação a partir da base de dados
   ------------------------------------------------------------------ */

void criar_arvore_bmais(FILE *arq_base, FILE *arq_arvore, int nFunc) {
    inicializa_arvore_bmais(arq_arvore);

    for (int i = 0; i < nFunc; i++) {
        fseek(arq_base, (long) i * tamanho_registro(), SEEK_SET);
        TFunc *func = le_funcionario(arq_base);
        if (func == NULL) break;
        if (!inserir_arvore_bmais(arq_arvore, func->cod, i))
            printf("Chave %d duplicada, registro ignorado.\n", func->cod);
        free(func);
    }

    imprime_arvore_bmais(arq_arvore);
    imprime_folhas_arvore_bmais(arq_arvore);
}

/* ------------------------------------------------------------------
   Menu de testes (opção 13 do menu principal)
   ------------------------------------------------------------------ */

static void busca_e_imprime(FILE *arq_arvore, FILE *arq_base, int chave) {
    int acessos = 0;
    int rrn = buscar_arvore_bmais(arq_arvore, chave, &acessos);
    if (rrn >= 0) {
        fseek(arq_base, (long) rrn * tamanho_registro(), SEEK_SET);
        TFunc *func = le_funcionario(arq_base);
        printf("Funcionario encontrado (rrn %d, %d nos lidos na arvore):\n", rrn, acessos);
        if (func) {
            imprime_funcionario(func);
            free(func);
        }
    } else {
        printf("Funcionario de codigo %d nao encontrado (%d nos lidos na arvore).\n", chave, acessos);
    }
}

static void insere_funcionario_teste(FILE *arq_arvore, FILE *arq_base, int *nFunc) {
    int cod;
    char nome[TAM_NOME], cpf[15], data[11];
    double salario;

    printf("Informe o codigo do funcionario: ");
    if (scanf("%d", &cod) != 1) { while (getchar() != '\n'); return; }
    if (buscar_arvore_bmais(arq_arvore, cod, NULL) >= 0) {
        printf("Ja existe funcionario com o codigo %d, insercao cancelada.\n", cod);
        return;
    }
    printf("Informe o nome (sem espacos): ");
    scanf("%199s", nome);
    printf("Informe o cpf: ");
    scanf("%14s", cpf);
    printf("Informe a data de nascimento (dd/mm/aaaa): ");
    scanf("%10s", data);
    printf("Informe o salario: ");
    scanf("%lf", &salario);

    /* grava o novo registro no fim da base e indexa na arvore com o rrn dele */
    TFunc *func = funcionario(cod, nome, cpf, data, salario);
    fseek(arq_base, (long) (*nFunc) * tamanho_registro(), SEEK_SET);
    salva_funcionario(func, arq_base);
    free(func);

    inserir_arvore_bmais(arq_arvore, cod, *nFunc);
    (*nFunc)++;
    printf("Funcionario %d inserido na base (rrn %d) e na arvore B+.\n", cod, *nFunc - 1);
    imprime_arvore_bmais(arq_arvore);
}

void menu_teste_arvore_bmais(FILE *arq_arvore, FILE *arq_base, int *nFunc) {
    int op = -1;
    do {
        printf("\n\n********** TESTE DA ARVORE B+ **********\n");
        printf("\nDigite 1 para inserir um novo funcionario (base + arvore).");
        printf("\nDigite 2 para buscar um funcionario pelo codigo.");
        printf("\nDigite 3 para buscar funcionarios por intervalo de codigos.");
        printf("\nDigite 4 para imprimir a estrutura da arvore.");
        printf("\nDigite 5 para imprimir as chaves em ordem (folhas encadeadas).");
        printf("\nDigite 0 para voltar ao menu principal: ");
        if (scanf("%d", &op) != 1) { while (getchar() != '\n'); op = -1; continue; }

        switch (op) {
            case 1:
                insere_funcionario_teste(arq_arvore, arq_base, nFunc);
                break;
            case 2: {
                int chave;
                printf("Informe o codigo: ");
                if (scanf("%d", &chave) == 1) busca_e_imprime(arq_arvore, arq_base, chave);
                break;
            }
            case 3: {
                int ini, fim;
                printf("Informe o codigo inicial e o codigo final: ");
                if (scanf("%d %d", &ini, &fim) == 2) {
                    int n = busca_intervalo_arvore_bmais(arq_arvore, arq_base, ini, fim);
                    printf("%d funcionario(s) no intervalo [%d, %d].\n", n, ini, fim);
                }
                break;
            }
            case 4:
                imprime_arvore_bmais(arq_arvore);
                break;
            case 5:
                imprime_folhas_arvore_bmais(arq_arvore);
                break;
            case 0:
                break;
            default:
                printf("\nOpcao invalida!");
        }
    } while (op != 0);
}
