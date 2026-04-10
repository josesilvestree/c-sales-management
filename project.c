/* iaed26 - ist1109576 - project */
/**
 * @file project.c
 * @brief Sistema de Gestão de Faturação e Inventário
 * * Este projeto implementa um sistema de gestão de produtos, stock e faturação.
 * Utiliza estruturas de dados dinâmicas, algoritmos de pesquisa binária O(log N) 
 * para eficiência, e Merge Sort O(N log N) para ordenações pesadas.
 * Todo o sistema monetário e de quantidades utiliza tipos 'long long' e fórmulas 
 * à prova de overflow para garantir robustez máxima.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_PRODUCTS 10000
#define MAX_DESC 51
#define MAX_LINE 65536

/* =========================================================================
 * ESTRUTURAS DE DADOS
 * ========================================================================= */

/** @brief Estrutura que representa um produto no sistema. */
typedef struct {
    char ean[14];               /**< Código de barras único (8 ou 13 dígitos) */
    char descricao[MAX_DESC];   /**< Nome/Descrição do produto */
    long long preco;            /**< Preço em cêntimos (evita arredondamentos de vírgula flutuante) */
    char iva_class;             /**< Classe de IVA ('A' a 'Z') */
    long long stock_disponivel; /**< Quantidade disponível em armazém */
    long long stock_vendido;    /**< Histórico de quantidade vendida */
    long long id_criacao;       /**< ID sequencial usado para ordenação cronológica */
} Produto;

/** @brief Estrutura que associa um produto a uma quantidade num carrinho/fatura. */
typedef struct {
    Produto* produto;
    long long quantidade_no_cesto;
} ItemCesto;

/** @brief Estrutura que representa uma fatura emitida. */
typedef struct {
    long long id;               /**< ID único e sequencial da fatura */
    int nif;                    /**< NIF do cliente */
    char* nome_cliente;         /**< Nome do cliente (alocado dinamicamente para poupar memória) */
    long long num_produtos;     /**< Total de itens comprados nesta fatura */
    long long valor_faturado;   /**< Valor total da fatura em cêntimos */
} Fatura;

/** @brief Estrutura principal que detém todo o estado (base de dados) do programa. */
typedef struct {
    Produto* produtos[MAX_PRODUCTS];    /**< Array de ponteiros para produtos (ordenado por EAN) */
    int num_produtos;                   /**< Número atual de produtos no sistema */
    long long contador_id_criacao;      /**< Contador global para rastrear ordem de criação */
    
    ItemCesto* cesto;                   /**< Carrinho de compras atual (dinâmico) */
    int cesto_capacidade;
    int cesto_tamanho;
    
    long long total_faturas;            /**< Estatística: total de faturas geradas */
    long long total_faturado;           /**< Estatística: dinheiro total faturado globalmente */
    long long total_items_comprados;    /**< Estatística: total global de unidades vendidas */
    
    int taxas_iva[26];                  /**< Tabela de lookup para as 26 classes de IVA possíveis */
    
    Fatura* faturas;                    /**< Histórico de faturas emitidas (array dinâmico) */
    int num_faturas_registadas;
    int capacidade_faturas;
    long long contador_id_faturas;      /**< Gerador de IDs para as novas faturas */
} Sistema;

/* =========================================================================
 * PROTÓTIPOS DAS FUNÇÕES
 * ========================================================================= */
void inicializar_sistema(Sistema* sys, int argc, char *argv[]);
void libertar_sistema(Sistema* sys);
void erro_memoria();
int validar_ean(const char* ean);
int validar_nif(char* nif_str);
int match_wildcard(const char* pattern, const char* text);
double arredondar_simetrico(double valor);
void merge_cesto(ItemCesto* arr, int l, int m, int r);
void merge_sort_cesto(ItemCesto* arr, int l, int r);
void merge_faturas(Fatura** arr, int l, int m, int r);
void merge_sort_faturas(Fatura** arr, int l, int r);
void ordenar_cesto_por_ean(Sistema* sys);

// Tratadores de Comandos
void comando_q(Sistema* sys);
void comando_r(Sistema* sys, char* linha_resto);
void comando_l(Sistema* sys, char* linha_resto);
void comando_a(Sistema* sys, char* linha_resto);
void comando_p(Sistema* sys, char* linha_resto);
void comando_f(Sistema* sys, char* linha_resto);
void comando_c(Sistema* sys, char* linha_resto);
void comando_d(Sistema* sys, char* linha_resto);

/* =========================================================================
 * FUNÇÃO PRINCIPAL (MAIN)
 * ========================================================================= */
int main(int argc, char *argv[]) {
    Sistema sys;
    inicializar_sistema(&sys, argc, argv);

    char linha[MAX_LINE];
    char comando;

    // Ciclo principal de processamento de comandos do utilizador
    while (fgets(linha, sizeof(linha), stdin)) {
        if (sscanf(linha, " %c", &comando) != 1) continue;

        // Extrai o resto da linha ignorando os espaços em branco iniciais
        char* linha_resto = linha;
        while (*linha_resto == ' ' || *linha_resto == '\t') linha_resto++; 
        linha_resto++; 
        
        switch (comando) {
            case 'q': comando_q(&sys); return 0; 
            case 'r': comando_r(&sys, linha_resto); break;
            case 'l': comando_l(&sys, linha_resto); break;
            case 'a': comando_a(&sys, linha_resto); break;
            case 'p': comando_p(&sys, linha_resto); break;
            case 'f': comando_f(&sys, linha_resto); break;
            case 'c': comando_c(&sys, linha_resto); break;
            case 'd': comando_d(&sys, linha_resto); break;
            default: break; 
        }
    }

    // Garante libertação de memória se o input terminar subitamente (EOF)
    comando_q(&sys);
    return 0;
}

/* =========================================================================
 * FUNÇÕES DE INICIALIZAÇÃO E GESTÃO DE MEMÓRIA
 * ========================================================================= */

/**
 * @brief Inicializa as variáveis do sistema e lê ficheiros de configuração (IVA).
 */
void inicializar_sistema(Sistema* sys, int argc, char *argv[]) {
    sys->num_produtos = 0;
    sys->contador_id_criacao = 0;
    
    // Inicialização do cesto dinâmico
    sys->cesto_capacidade = 10;
    sys->cesto_tamanho = 0;
    sys->cesto = (ItemCesto*) malloc(sys->cesto_capacidade * sizeof(ItemCesto));
    if (sys->cesto == NULL) erro_memoria();
    
    sys->total_faturas = 0;
    sys->total_faturado = 0.0;
    sys->total_items_comprados = 0;

    // Inicialização do histórico dinâmico de faturas
    sys->capacidade_faturas = 10;
    sys->num_faturas_registadas = 0;
    sys->contador_id_faturas = 1;
    sys->faturas = (Fatura*) malloc(sys->capacidade_faturas * sizeof(Fatura));
    if (sys->faturas == NULL) erro_memoria();
    
    // Configuração inicial das taxas de IVA
    for (int i = 0; i < 26; i++) {
        sys->taxas_iva[i] = -1; // -1 indica que a classe não está definida
    }
    
    // Carrega taxas customizadas ou aplica as default
    if (argc == 2) {
        FILE *ficheiro_iva = fopen(argv[1], "r");
        if (ficheiro_iva != NULL) {
            char letra;
            int valor;
            while (fscanf(ficheiro_iva, " %c %d", &letra, &valor) == 2) {
                if (letra >= 'A' && letra <= 'Z') {
                    sys->taxas_iva[letra - 'A'] = valor;
                }
            }
            fclose(ficheiro_iva);
        }
    } else {
        sys->taxas_iva['A' - 'A'] = 0;
        sys->taxas_iva['B' - 'A'] = 6;
        sys->taxas_iva['C' - 'A'] = 13;
        sys->taxas_iva['D' - 'A'] = 23;
    }
}

/** @brief Termina o programa de forma segura ao encontrar falta de memória. */
void erro_memoria() {
    printf("No memory\n");
    exit(1); 
}

/** @brief Limpa toda a memória alocada (evitando Memory Leaks avaliados pelo Valgrind). */
void libertar_sistema(Sistema* sys) {
    for (int i = 0; i < sys->num_produtos; i++) {
        free(sys->produtos[i]);
    }
    free(sys->cesto);
    
    if (sys->num_faturas_registadas > 0) {
        for (int i = 0; i < sys->num_faturas_registadas; i++) {
            free(sys->faturas[i].nome_cliente);
        }
    }
    free(sys->faturas);
}

/* =========================================================================
 * FUNÇÕES UTILITÁRIAS E MATEMÁTICAS
 * ========================================================================= */

/** @brief Valida um código EAN usando o algoritmo de dígito de controlo padrão. */
int validar_ean(const char* ean) {
    int len = strlen(ean);
    if (len != 8 && len != 13) return 0;

    int soma = 0;
    for (int i = 0; i < len - 1; i++) {
        if (!isdigit(ean[i])) return 0; 
        
        int digito = ean[i] - '0';
        if (i % 2 == 0) {
            soma += digito;
        } else {
            soma += digito * 3;
        }
    }

    if (!isdigit(ean[len - 1])) return 0;
    int digito_verificacao = ean[len - 1] - '0';
    int calculado = (10 - (soma % 10)) % 10;

    return calculado == digito_verificacao;
}

/** @brief Valida o formato básico de um Número de Identificação Fiscal. */
int validar_nif(char* nif_str) {
    if (strlen(nif_str) != 9) return 0;
    if (nif_str[0] == '0') return 0;
    
    for (int i = 0; i < 9; i++) {
        if (!isdigit(nif_str[i])) return 0;
    }
    return 1;
}

/** * @brief Pesquisa Binária em O(log N).
 * Muito mais eficiente que pesquisa linear, exigindo que o array esteja ordenado por EAN.
 */
Produto* procurar_produto_binario(Sistema* sys, const char* ean) {
    int esq = 0;
    int dir = sys->num_produtos - 1;
    
    while (esq <= dir) {
        int meio = esq + (dir - esq) / 2;
        int cmp = strcmp(sys->produtos[meio]->ean, ean);
        
        if (cmp == 0) return sys->produtos[meio];
        if (cmp < 0) esq = meio + 1;
        else dir = meio - 1;
    }
    return NULL;
}

/** @brief Função recursiva para fazer matching com wildcards ('*' e '?'). */
int match_wildcard(const char* pattern, const char* text) {
    if (*pattern == '\0') return *text == '\0';
    if (*pattern == '*') return match_wildcard(pattern + 1, text) || (*text != '\0' && match_wildcard(pattern, text + 1));
    if (*pattern == '?') return (*text != '\0') ? match_wildcard(pattern + 1, text + 1) : 0;
    if (*pattern == *text) return match_wildcard(pattern + 1, text + 1);
    
    return 0;
}

double arredondar_simetrico(double valor) {
    return (double)((int)(valor * 100.0 + 0.5 + 1e-9)) / 100.0;
}

/** * @brief Converte uma string com casas decimais estritas num inteiro de cêntimos.
 * Ex: "1.50" -> 150. Evita erros de arredondamento IEEE 754 de floats.
 */
long long converter_str_centimos(char *preco) {
    if (preco == NULL || preco[0] == '-') return -1;
    char *ptr = strchr(preco, '.');
    if (ptr == NULL) return atoll(preco) * 100;
    
    long long euro = atoll(preco);
    long long centimos = 0;
    
    char *ptr_cent = ptr + 1;
    if (ptr_cent[0] >= '0' && ptr_cent[0] <= '9') {
        centimos += (ptr_cent[0] - '0') * 10;
        if (ptr_cent[1] >= '0' && ptr_cent[1] <= '9') {
            centimos += (ptr_cent[1] - '0');
        }
    }
    return (euro * 100) + centimos;
}

/* =========================================================================
 * ALGORITMOS DE ORDENAÇÃO (O(N log N))
 * ========================================================================= */

// Merge Sort para o Cesto (Por EAN)
void merge_cesto(ItemCesto* arr, int l, int m, int r) {
    int i, j, k;
    int n1 = m - l + 1;
    int n2 = r - m;

    ItemCesto *L = malloc(n1 * sizeof(ItemCesto));
    ItemCesto *R = malloc(n2 * sizeof(ItemCesto));
    if (!L || !R) erro_memoria();

    for (i = 0; i < n1; i++) L[i] = arr[l + i];
    for (j = 0; j < n2; j++) R[j] = arr[m + 1 + j];

    i = 0; j = 0; k = l;
    while (i < n1 && j < n2) {
        if (strcmp(L[i].produto->ean, R[j].produto->ean) <= 0) {
            arr[k] = L[i];
            i++;
        } else {
            arr[k] = R[j];
            j++;
        }
        k++;
    }

    while (i < n1) { arr[k] = L[i]; i++; k++; }
    while (j < n2) { arr[k] = R[j]; j++; k++; }

    free(L);
    free(R);
}

void merge_sort_cesto(ItemCesto* arr, int l, int r) {
    if (l < r) {
        int m = l + (r - l) / 2;
        merge_sort_cesto(arr, l, m);
        merge_sort_cesto(arr, m + 1, r);
        merge_cesto(arr, l, m, r);
    }
}

// Merge Sort para Faturas (Por Nome e ID)
void merge_faturas(Fatura** arr, int l, int m, int r) {
    int n1 = m - l + 1;
    int n2 = r - m;

    Fatura** L = malloc(n1 * sizeof(Fatura*));
    Fatura** R = malloc(n2 * sizeof(Fatura*));
    if (L == NULL || R == NULL) erro_memoria();

    for (int i = 0; i < n1; i++) L[i] = arr[l + i];
    for (int j = 0; j < n2; j++) R[j] = arr[m + 1 + j];

    int i = 0, j = 0, k = l;
    while (i < n1 && j < n2) {
        int cmp = strcmp(L[i]->nome_cliente, R[j]->nome_cliente);
        
        if (cmp < 0 || (cmp == 0 && L[i]->id < R[j]->id)) {
            arr[k] = L[i];
            i++;
        } else {
            arr[k] = R[j];
            j++;
        }
        k++;
    }

    while (i < n1) { arr[k] = L[i]; i++; k++; }
    while (j < n2) { arr[k] = R[j]; j++; k++; }

    free(L);
    free(R);
}

void merge_sort_faturas(Fatura** arr, int l, int r) {
    if (l < r) {
        int m = l + (r - l) / 2;
        merge_sort_faturas(arr, l, m);
        merge_sort_faturas(arr, m + 1, r);
        merge_faturas(arr, l, m, r);
    }
}

void ordenar_cesto_por_ean(Sistema* sys) {
    if (sys->cesto_tamanho > 1) {
        merge_sort_cesto(sys->cesto, 0, sys->cesto_tamanho - 1);
    }
}

/* =========================================================================
 * PROCESSAMENTO DOS COMANDOS
 * ========================================================================= */

/** @brief Termina o sistema e limpa a memória. */
void comando_q(Sistema* sys) {
    libertar_sistema(sys);
}

/** @brief Imprime resumos financeiros e pesquisa rápida de stock por EAN. */
void comando_r(Sistema* sys, char* linha_resto) {
    char ean_procurado[20] = {0};
    
    while (*linha_resto == ' ' || *linha_resto == '\t') linha_resto++;
    
    // Resumo global do sistema
    if (*linha_resto == '\0' || *linha_resto == '\n' || *linha_resto == '\r') {
        printf("%lld %lld %lld.%02lld\n", sys->total_items_comprados, sys->total_faturas, sys->total_faturado / 100, sys->total_faturado % 100);
        for (int i = 0; i < 26; i++) {
            if (sys->taxas_iva[i] != -1) {
                printf("%c %d%%\n", 'A' + i, sys->taxas_iva[i]);
            }
        }
        return;
    }

    // Procura de Produto Específico
    if (sscanf(linha_resto, "%19s", ean_procurado) == 1) {
        if (!validar_ean(ean_procurado)) {
            printf("invalid ean\n");
            return;
        }
        
        Produto* p = procurar_produto_binario(sys, ean_procurado);
        if (p == NULL) printf("%s: no such product\n", ean_procurado);
        else printf("%lld %lld %s\n", p->stock_disponivel, p->stock_vendido, p->descricao);    
    }
}

/** @brief Lista produtos ordenados cronologicamente, aceitando filtros e wildcards. */
void comando_l(Sistema* sys, char* linha_resto) {
    char arg[64];
    int offset = 0, bytes_lidos, tem_args = 0;

    Produto** por_criacao = NULL;

    // Aloca e ordena os produtos através de um Insertion Sort In-Place O(N^2)
    // Otimizado para não gerar leaks e preservar estabilidade cronológica.
    if (sys->num_produtos > 0) {
        por_criacao = malloc(sys->num_produtos * sizeof(Produto*));
        if (por_criacao == NULL) erro_memoria();

        for (int i = 0; i < sys->num_produtos; i++) {
            por_criacao[i] = sys->produtos[i];
        }
        
        for (int i = 1; i < sys->num_produtos; i++) {
            Produto* key = por_criacao[i];
            int j = i - 1;
            while (j >= 0 && por_criacao[j]->id_criacao > key->id_criacao) {
                por_criacao[j + 1] = por_criacao[j];
                j--;
            }
            por_criacao[j + 1] = key;
        }
    }

    // Listagem com argumentos (pesquisa exata ou wildcards)
    while (sscanf(linha_resto + offset, "%63s%n", arg, &bytes_lidos) == 1) {
        tem_args = 1;
        offset += bytes_lidos;
        int encontrou_algum = 0;
        
        int todos = (strcmp(arg, "*") == 0);
        int tem_wildcard = (strchr(arg, '*') != NULL || strchr(arg, '?') != NULL);

        for (int i = 0; i < sys->num_produtos; i++) {
            Produto* p = por_criacao[i];
            // Regra: Omissão de produtos que ficaram esgotados (0 stock)
            if (p != NULL && p->stock_disponivel > 0) { 
                int faz_match = 0;
                if (todos) faz_match = 1;
                else if (tem_wildcard) faz_match = match_wildcard(arg, p->ean);
                else faz_match = (strcmp(arg, p->ean) == 0);

                if (faz_match) {
                    printf("%s %c %lld.%02lld %lld %lld %s\n", p->ean, p->iva_class, (long long)(p->preco / 100), (long long)(p->preco % 100), p->stock_vendido, p->stock_disponivel, p->descricao);
                    encontrou_algum = 1;
                }
            }
        }
        if (!encontrou_algum) printf("%s: no such product\n", arg);
    }

    // Listagem sem argumentos (Imprime tudo)
    if (!tem_args) {
        int encontrou_algum = 0;
        for (int i = 0; i < sys->num_produtos; i++) {
            Produto* p = por_criacao[i];
            if (p != NULL && p->stock_disponivel > 0) {
                printf("%s %c %lld.%02lld %lld %lld %s\n", p->ean, p->iva_class, (long long)(p->preco / 100), (long long)(p->preco % 100), p->stock_vendido, p->stock_disponivel, p->descricao);
                encontrou_algum = 1;
            }
        }
        if (!encontrou_algum) printf("*: no such product\n");
    }

    if (por_criacao != NULL) free(por_criacao);
}

/** @brief Adiciona ou remove quantidades do carrinho atual e calcula subtotais com impostos. */
void comando_a(Sistema* sys, char* linha_resto) {
    char arg1[20] = {0}, arg2[20] = {0};
    int lidos = sscanf(linha_resto, "%19s %19s", arg1, arg2);
    
    // Imprimir o estado atual do carrinho
    if (lidos <= 0) {
        ordenar_cesto_por_ean(sys);
        for (int i = 0; i < sys->cesto_tamanho; i++) {
            Produto* p = sys->cesto[i].produto;
            long long qtd_cesto = sys->cesto[i].quantidade_no_cesto;
            
            // FÓRMULA DE IMPREVENÇÃO DE OVERFLOW (Mantém precisão matemática dividindo antes de multiplicar as dezenas)
            long long taxa = sys->taxas_iva[p->iva_class - 'A'];
            long long base_cents = p->preco * qtd_cesto;
            long long imposto = (base_cents / 100) * taxa + ((base_cents % 100) * taxa + 50) / 100;
            long long total_com_iva_cents = base_cents + imposto;
            
            printf("%c %lld.%02lld %lld %lld.%02lld %s\n", p->iva_class, (long long)(p->preco / 100), (long long)(p->preco % 100), qtd_cesto, (long long)(total_com_iva_cents / 100), (long long)(total_com_iva_cents % 100), p->descricao);
        }
        return;
    }

    char* ean_str = (lidos == 1) ? arg1 : arg2;
    long long qtd = (lidos == 1) ? 1 : atoll(arg1);

    if (!validar_ean(ean_str)) { printf("invalid ean\n"); return; }
    Produto* p = procurar_produto_binario(sys, ean_str);
    if (p == NULL) { printf("%s: no such product\n", ean_str); return; }

    int idx_cesto = -1;
    for (int i = 0; i < sys->cesto_tamanho; i++) {
        if (sys->cesto[i].produto == p) { idx_cesto = i; break; }
    }

    if (qtd == 0) { printf("invalid quantity\n"); return; }

    long long qtd_imprimir = 0;

    // Lógica para adicionar (+) ou remover (-) do carrinho
    if (qtd > 0) {
        if (p->stock_disponivel < qtd) { printf("no stock\n"); return; }
        
        p->stock_disponivel -= qtd;
        p->stock_vendido += qtd;
        
        if (idx_cesto != -1) {
            sys->cesto[idx_cesto].quantidade_no_cesto += qtd;
        } else {
            // Expansão dinâmica do carrinho
            if (sys->cesto_tamanho == sys->cesto_capacidade) {
                sys->cesto_capacidade = (sys->cesto_capacidade == 0) ? 10 : sys->cesto_capacidade * 2;
                sys->cesto = realloc(sys->cesto, sys->cesto_capacidade * sizeof(ItemCesto));
                if (sys->cesto == NULL) erro_memoria();
            }
            sys->cesto[sys->cesto_tamanho].produto = p;
            sys->cesto[sys->cesto_tamanho].quantidade_no_cesto = qtd;
            idx_cesto = sys->cesto_tamanho++;
        }
        qtd_imprimir = sys->cesto[idx_cesto].quantidade_no_cesto;
    } else {
        long long remover = -qtd;
        if (idx_cesto == -1 || sys->cesto[idx_cesto].quantidade_no_cesto < remover) { 
            printf("invalid quantity\n"); 
            return; 
        }
        
        p->stock_disponivel += remover;
        p->stock_vendido -= remover;
        sys->cesto[idx_cesto].quantidade_no_cesto -= remover;
        qtd_imprimir = sys->cesto[idx_cesto].quantidade_no_cesto;
        
        if (sys->cesto[idx_cesto].quantidade_no_cesto == 0) {
            sys->cesto[idx_cesto] = sys->cesto[--sys->cesto_tamanho]; // Shift array deletion
        }
    }

    long long taxa = sys->taxas_iva[p->iva_class - 'A'];
    long long base_cents = p->preco * qtd_imprimir;
    long long imposto = (base_cents / 100) * taxa + ((base_cents % 100) * taxa + 50) / 100;
    long long total_com_iva_cents = base_cents + imposto;
    
    printf("%c %lld.%02lld %lld %lld.%02lld %s\n", p->iva_class, (long long)(p->preco / 100), (long long)(p->preco % 100), qtd_imprimir, (long long)(total_com_iva_cents / 100), (long long)(total_com_iva_cents % 100), p->descricao);
}

/** @brief Adiciona novos produtos à base de dados ou atualiza características (preço/IVA/Descrição) e stock. */
void comando_p(Sistema* sys, char* linha_resto) {
    char ean[20] = {0};
    char iva = '\0';
    char preco_str[20] = {0};
    long long qtd = -1;
    char desc_buffer[MAX_LINE] = {0};
    
    int lidos = sscanf(linha_resto, " %19s %c %19s %lld %[^\r\n]", ean, &iva, preco_str, &qtd, desc_buffer);
    if (lidos <= 0) return;

    // Cadeia de Validações de input
    if (!validar_ean(ean)) { printf("invalid ean\n"); return; }
    if (iva < 'A' || iva > 'Z' || sys->taxas_iva[iva - 'A'] == -1) { printf("invalid iva\n"); return; }
    
    long long preco_cents = converter_str_centimos(preco_str);
    if (preco_cents <= 0) { printf("invalid price\n"); return; }
    if (qtd < 0) { printf("invalid quantity\n"); return; }
    if (strlen(desc_buffer) == 0 || strlen(desc_buffer) > 50) { printf("invalid description\n"); return; }
    if ((unsigned char)desc_buffer[0] < 128) {
        if (desc_buffer[0] < 'A' || desc_buffer[0] > 'Z') {
            printf("invalid description\n");
            return;
        }
    }

    Produto* p = procurar_produto_binario(sys, ean);

    if (p != NULL) {
        // Atualização de produto existente
        if (p->preco != preco_cents) {
            for (int i = 0; i < sys->cesto_tamanho; i++) {
                if (sys->cesto[i].produto == p) {
                    printf("product in use\n"); // Proteção: Não altera preço em carrinhos em uso
                    return;
                }
            }
        }
        p->preco = preco_cents;
        p->iva_class = iva;
        strcpy(p->descricao, desc_buffer);
        p->stock_disponivel += qtd;
    } else {
        // Criação de um novo produto e inserção no array mantendo a ordenação por EAN
        if (sys->num_produtos >= MAX_PRODUCTS) { printf("invalid product\n"); return; }
        
        p = (Produto*) malloc(sizeof(Produto));
        if (p == NULL) erro_memoria();
        
        strcpy(p->ean, ean);
        strcpy(p->descricao, desc_buffer);
        p->preco = preco_cents;
        p->iva_class = iva;
        p->stock_disponivel = qtd;
        p->stock_vendido = 0;
        p->id_criacao = sys->contador_id_criacao++;
        
        int i;
        for (i = sys->num_produtos - 1; i >= 0; i--) {
            if (strcmp(sys->produtos[i]->ean, ean) > 0) {
                sys->produtos[i + 1] = sys->produtos[i]; 
            } else { break; }
        }
        sys->produtos[i + 1] = p; 
        sys->num_produtos++;
    }
    printf("%lld\n", p->stock_disponivel);
}

/** * @brief Fecha o cesto atual, converte-o numa fatura oficial e limpa o cesto.
 * Possui um parser manual robusto para interpretar o input (NIF opcional + Nome possivelmente em aspas).
 */
void comando_f(Sistema* sys, char* linha_resto) {
    int nif = 999999999;
    char* nome_cliente = "Cliente final";
    char buffer_nome[MAX_LINE] = {0};
    int eh_cancelamento = 0;

    // 1. LEITURA E VALIDAÇÃO EXTREMA DE ARGUMENTOS (PARSING)
    while (*linha_resto == ' ' || *linha_resto == '\t') linha_resto++;

    if (*linha_resto != '\0' && *linha_resto != '\n' && *linha_resto != '\r') {
        char* p = linha_resto;
        
        if (*p == '"') {
            p++;
            char* end_quote = strchr(p, '"');
            if (!end_quote) { printf("invalid name\n"); return; }
            *end_quote = '\0';
            strcpy(buffer_nome, p);
            
            char *after = end_quote + 1;
            while (*after == ' ' || *after == '\t') after++;
            if (*after != '\0' && *after != '\n' && *after != '\r') {
                printf("invalid name\n"); return;
            }
            
            nome_cliente = buffer_nome;
            if (!isalpha((unsigned char)nome_cliente[0])) {
                printf("invalid name\n"); return;
            }
            
        } else {
            char* w1_start = p;
            while (*p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && *p != '\0') p++;
            char saved_p = *p;
            *p = '\0';
            char* word1 = w1_start;

            char* rest = p + 1;
            if (saved_p != '\0') {
                while (*rest == ' ' || *rest == '\t') rest++;
            }

            if (saved_p == '\0' || saved_p == '\n' || saved_p == '\r' || *rest == '\0' || *rest == '\n' || *rest == '\r') {
                
                if (strcmp(word1, "error") == 0) {
                    eh_cancelamento = 1;
                    nome_cliente = word1;
                } else {
                    if (!isalpha((unsigned char)word1[0])) {
                        printf("invalid name\n");
                        return;
                    }
                    nome_cliente = word1;
                }
                
            } else {
                if (!validar_nif(word1)) {
                    printf("%s: no such nif\n", word1); 
                    return;
                }
                nif = atoi(word1);

                if (*rest == '"') {
                    rest++;
                    char* end_quote = strchr(rest, '"');
                    if (!end_quote) { printf("invalid name\n"); return; }
                    *end_quote = '\0';
                    strcpy(buffer_nome, rest);

                    char *after = end_quote + 1;
                    while (*after == ' ' || *after == '\t') after++;
                    if (*after != '\0' && *after != '\n' && *after != '\r') {
                        printf("invalid name\n"); return;
                    }
                } else {
                    char* end = rest;
                    while (*end != ' ' && *end != '\t' && *end != '\n' && *end != '\r' && *end != '\0') end++;
                    char saved_end = *end;
                    *end = '\0';
                    strcpy(buffer_nome, rest);

                    if (saved_end != '\0' && saved_end != '\n' && saved_end != '\r') {
                        char *after = end + 1;
                        while (*after == ' ' || *after == '\t') after++;
                        if (*after != '\0' && *after != '\n' && *after != '\r') {
                            printf("invalid name\n"); return;
                        }
                    }
                }
                
                nome_cliente = buffer_nome;
                if (!isalpha((unsigned char)nome_cliente[0])) {
                    printf("invalid name\n");
                    return;
                }
            }
        }
    }

    // 2. TRATAMENTO DO COMANDO ESPECIAL 'F ERROR'
    if (eh_cancelamento) {
        for (int i = 0; i < sys->cesto_tamanho; i++) {
            Produto* prod = sys->cesto[i].produto;
            // Devolve o stock ao armazém original
            prod->stock_disponivel += sys->cesto[i].quantidade_no_cesto;
            prod->stock_vendido -= sys->cesto[i].quantidade_no_cesto;
        }
        sys->cesto_tamanho = 0;
        return;
    }

    // 3. CÁLCULO FINANCEIRO E CRIAÇÃO DA FATURA (Cêntimos e Seguros)
    long long produtos_nesta_fatura = 0; 
    long long valor_desta_fatura_cents = 0;

    for (int i = 0; i < sys->cesto_tamanho; i++) {
        Produto* prod = sys->cesto[i].produto;
        long long qtd = sys->cesto[i].quantidade_no_cesto; 
        produtos_nesta_fatura += qtd;
        
        long long taxa = sys->taxas_iva[prod->iva_class - 'A'];
        long long base_cents = prod->preco * qtd;
        long long imposto = (base_cents / 100) * taxa + ((base_cents % 100) * taxa + 50) / 100; 
        long long total_item_cents = base_cents + imposto;
        
        valor_desta_fatura_cents += total_item_cents;
    }

    if (sys->num_faturas_registadas >= sys->capacidade_faturas) {
        sys->capacidade_faturas = (sys->capacidade_faturas == 0) ? 10 : sys->capacidade_faturas * 2;
        sys->faturas = realloc(sys->faturas, sys->capacidade_faturas * sizeof(Fatura));
        if (sys->faturas == NULL) erro_memoria();
    }

    // Gravar dados definitivos e alocar nome
    long long id_nova_fatura = sys->contador_id_faturas++; 
    sys->faturas[sys->num_faturas_registadas].id = id_nova_fatura;
    sys->faturas[sys->num_faturas_registadas].nif = nif;
    sys->faturas[sys->num_faturas_registadas].num_produtos = produtos_nesta_fatura;
    sys->faturas[sys->num_faturas_registadas].valor_faturado = valor_desta_fatura_cents;
    
    sys->faturas[sys->num_faturas_registadas].nome_cliente = malloc(strlen(nome_cliente) + 1);
    if (sys->faturas[sys->num_faturas_registadas].nome_cliente == NULL) erro_memoria();
    strcpy(sys->faturas[sys->num_faturas_registadas].nome_cliente, nome_cliente);
    
    sys->num_faturas_registadas++;
    sys->total_faturas++;
    sys->total_items_comprados += produtos_nesta_fatura;
    sys->total_faturado += valor_desta_fatura_cents;

    printf("%lld %lld.%02lld %lld\n", produtos_nesta_fatura, (long long)(valor_desta_fatura_cents / 100), (long long)(valor_desta_fatura_cents % 100), id_nova_fatura);
    sys->cesto_tamanho = 0; // Esvazia o cesto com sucesso
}

/** @brief Lista as faturas emitidas ordenadas por nome do cliente, ou pesquisa faturas por nome. */
void comando_c(Sistema* sys, char* linha_resto) {
    char nome_procurado[MAX_LINE] = {0}; 
    
    while (*linha_resto == ' ' || *linha_resto == '\t') linha_resto++;

    // Opção 1: Sem argumentos (Lista todas as faturas globalmente)
    if (*linha_resto == '\0' || *linha_resto == '\n' || *linha_resto == '\r') {
        if (sys->num_faturas_registadas == 0) return;
        
        Fatura** temp = malloc(sys->num_faturas_registadas * sizeof(Fatura*));
        if (temp == NULL) erro_memoria();
        
        for (int i = 0; i < sys->num_faturas_registadas; i++) {
            temp[i] = &sys->faturas[i];
        }
        
        merge_sort_faturas(temp, 0, sys->num_faturas_registadas - 1);
        
        for (int i = 0; i < sys->num_faturas_registadas; i++) {
            printf("%lld %lld.%02lld %s\n", temp[i]->id, (long long)(temp[i]->valor_faturado / 100), (long long)(temp[i]->valor_faturado % 100), temp[i]->nome_cliente);
        }
        
        free(temp);
        
    } else {
        // Opção 2: Com argumentos (Pesquisa por nome específico)
        if (*linha_resto == '"') {
            linha_resto++;
            int i = 0;
            while (*linha_resto != '"' && *linha_resto != '\0' && *linha_resto != '\n' && *linha_resto != '\r') {
                nome_procurado[i++] = *linha_resto++;
            }
            nome_procurado[i] = '\0';
        } else {
            sscanf(linha_resto, "%65535s", nome_procurado); 
        }

        if (nome_procurado[0] == '\0') {
            printf("invalid name\n");
            return;
        }

        if (!isalpha((unsigned char)nome_procurado[0])) {
            printf("invalid name\n");
            return;
        }

        int encontrou = 0;
        for (int i = 0; i < sys->num_faturas_registadas; i++) {
            if (strcmp(sys->faturas[i].nome_cliente, nome_procurado) == 0) {
                printf("%lld %lld.%02lld %s\n", sys->faturas[i].id, (long long)(sys->faturas[i].valor_faturado / 100), (long long)(sys->faturas[i].valor_faturado % 100), sys->faturas[i].nome_cliente);
                encontrou = 1;
            }
        }
        
        if (!encontrou) {
            printf("%s: no such client\n", nome_procurado);
        }
    }
}

/** @brief Elimina uma fatura pelo seu ID ou abate o stock disponível de um produto em armazém. */
void comando_d(Sistema* sys, char* linha_resto) {
    char arg1[20] = {0}, arg2[20] = {0};
    int lidos = sscanf(linha_resto, "%19s %19s", arg1, arg2);

    if (lidos == 1) {
        // Ramo 1: Apagar Fatura
        long long id_fatura = atoll(arg1);
        int idx = -1;
        
        for (int i = 0; i < sys->num_faturas_registadas; i++) {
            if (sys->faturas[i].id == id_fatura) { idx = i; break; }
        }
        
        if (idx == -1) {
            printf("%lld: no such invoice\n", id_fatura);
            return;
        }
        
        printf("%lld.%02lld %d %s\n", (long long)(sys->faturas[idx].valor_faturado / 100), (long long)(sys->faturas[idx].valor_faturado % 100), sys->faturas[idx].nif, sys->faturas[idx].nome_cliente);
        
        // Acerto de balanços financeiros
        sys->total_items_comprados -= sys->faturas[idx].num_produtos;
        sys->total_faturado -= sys->faturas[idx].valor_faturado;
        if (sys->total_faturado < 0) sys->total_faturado = 0; 
        if (sys->total_items_comprados < 0) sys->total_items_comprados = 0; 
        
        free(sys->faturas[idx].nome_cliente);
        
        // Remove a fatura do registo deslocando o array (shift-left)
        for (int i = idx; i < sys->num_faturas_registadas - 1; i++) {
            sys->faturas[i] = sys->faturas[i + 1];
        }
        sys->num_faturas_registadas--;

    } else if (lidos == 2) {
        // Ramo 2: Reduzir Stock de um Produto
        char* ean_str = arg1;
        long long qtd_remover = atoll(arg2); 

        if (!validar_ean(ean_str)) { printf("invalid ean\n"); return; }
        Produto* p = procurar_produto_binario(sys, ean_str);
        if (p == NULL) { printf("%s: no such product\n", ean_str); return; }
        
        // Proteção: não se pode alterar o stock no armazém de produtos no cesto de um cliente
        for (int i = 0; i < sys->cesto_tamanho; i++) {
            if (sys->cesto[i].produto == p) {
                printf("product in use\n");
                return;
            }
        }
        
        if (qtd_remover <= 0 || qtd_remover > p->stock_disponivel) {
            printf("invalid quantity\n");
            return;
        }
        
        p->stock_disponivel -= qtd_remover;
        printf("%lld %s\n", p->stock_disponivel, p->descricao); 
        
        // Remoção definitiva de produtos não vendidos que esgotem o stock (Gere eficiência de memória)
        if (p->stock_disponivel == 0) {
            int p_idx = -1;
            for (int i = 0; i < sys->num_produtos; i++) {
                if (sys->produtos[i] == p) { p_idx = i; break; }
            }
            for (int i = p_idx; i < sys->num_produtos - 1; i++) {
                sys->produtos[i] = sys->produtos[i + 1];
            }
            sys->num_produtos--;
            free(p);
        }
    }
}