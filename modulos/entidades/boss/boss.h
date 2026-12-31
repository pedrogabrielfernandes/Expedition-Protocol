#ifndef BOSS_H
#define BOSS_H

#include <allegro5/allegro.h>
#include <allegro5/allegro_font.h>
#include "../../tipos.h"
#include "../../sistemas/sons/sons.h"

/* ================================================================== */
/*  Dimensões e hitbox do boss (valores escalados  sprite 512x512)    */
/* ================================================================== */
#define BOSS_SPRITE_W        128
#define BOSS_SPRITE_H        128
#define BOSS_ESCALA          4.0f

#define BOSS_HBX_W           100.0f
#define BOSS_HBX_H           290.0f
#define BOSS_HBX_OFFSET_X    246.0f
#define BOSS_HBX_OFFSET_Y    220.0f

#define BOSS_SPRITE_OLHA_DIREITA 0

#define BOSS_FRAMES_IDLE      6
#define BOSS_FRAMES_WALK     12
#define BOSS_FRAMES_ATTACK   15
#define BOSS_FRAMES_DAMAGE    5
#define BOSS_FRAMES_DEATH    22

#define BOSS_HP_MAX          60
#define BOSS_VELOCIDADE        1.8f
#define BOSS_DANO_ATAQUE      25
#define BOSS_ALCANCE_ATAQUE  90.0f
#define BOSS_DIST_MINIMA     50.0f
#define BOSS_DELAY_ATAQUE      2.2
#define BOSS_DELAY_DANO_JOGADOR 1.2

#define BOSS_FASE2_HP_PCT    0.60f
#define BOSS_FASE3_HP_PCT    0.30f
#define BOSS_VEL_FASE2       2.2f
#define BOSS_VEL_FASE3       3.0f
#define BOSS_DANO_FASE2      35
#define BOSS_DANO_FASE3      50

#define BOSS_ANIM_IDLE_VEL   0.10f
#define BOSS_ANIM_WALK_VEL   0.18f
#define BOSS_ANIM_ATAQUE_VEL 0.20f
#define BOSS_ANIM_DANO_VEL   0.22f
#define BOSS_ANIM_DEATH_VEL  0.14f

#define BOSS_SPAWN_VEL_INICIAL  8.0f
#define BOSS_SPAWN_OFFSET_Y   700.0f

#define FOGO_FRAMES    8
#define FOGO_SPRITE_W 32
#define FOGO_SPRITE_H 48
#define FOGO_ESCALA   3.0f

/* ================================================================== */
/*  Anti-combo: recuo e contra-ataque                                  */
/* ================================================================== */

/* Quantos hits consecutivos o boss aguenta antes de recuar */
#define BOSS_COMBO_LIMITE        3
#define BOSS_RECUO_VEL          10.0f

/* Distância total do recuo (px). Aumentada de 120 para 220, onde o boss
   agora cria bem mais espaço antes de contra-atacar, forçando o
   jogador a perseguir em vez de simplesmente continuar o combo. */
#define BOSS_RECUO_DIST        220.0f

/* Após o recuo, o boss espera esse tempo (s) e então contra-ataca */
#define BOSS_CONTRA_DELAY        0.4
#define BOSS_CONTRA_VEL_MULT     1.6f

/* Delay mínimo entre danos recebidos para contar no combo
   (evita que o mesmo ataque seja contado múltiplas vezes) */
#define BOSS_COMBO_INTERVALO_MIN 0.15

/* Janela de tempo (s) para resetar o contador de combo
   Se o jogador parar de bater por mais que isso, o contador zera */
#define BOSS_COMBO_RESET_JANELA  1.2

/* Trava de segurança para o ajuste de "no_chao": número máximo de
   pixels que o reposicionamento vertical pode subir de uma vez.
   Evita que o boss seja "ejetado" para cima do mapa quando empurrado
   contra uma parede/canto e a detecção de colisão fica ambígua. */
#define BOSS_AJUSTE_CHAO_MAX     64
#define BOSS_FOGO_SOM_SPAWN_MIN_GAP 0.12

/* ================================================================== */
/*  Chuva de fogo (ataque de área, ativo nas fases 2 e 3)              */
/* ================================================================== */

/* Quantidade máxima de pontos de fogo que podem estar na tela ao
   mesmo tempo. Agora cada onda espalha fogo por boa parte do mapa
   (deixando uma faixa segura livre), então o teto precisa ser bem
   maior que antes para caber uma "fileira" inteira de pontos. */
#define BOSS_FOGO_MAX            24

/*
 * Tempo (s) que o círculo de aviso fica no chão antes de o fogo
 * realmente acender e causar dano. É a janela de reação do jogador.
 * Aumentado de 0.9 para 3.0: o jogador agora tem bem mais tempo para
 * ver a marcação no chão (que agora também pisca, ver
 * boss_desenhar_chuva_fogo) e correr até a faixa segura antes da
 * chuva realmente cair.
 */
#define BOSS_FOGO_AVISO_TEMPO    3.2
#define BOSS_FOGO_ATIVO_TEMPO    2.2
#define BOSS_FOGO_QUEDA_TEMPO    0.9
#define BOSS_FOGO_RAIO           20.0f

/* Tempo mínimo (s) entre uma chuva de fogo e a próxima */
#define BOSS_CHUVA_FOGO_COOLDOWN 6.0
#define BOSS_CHUVA_FOGO_NUM_ONDAS   3

/* Limiares de % de HP em que o número de ondas por ativação aumenta.
   Quanto menor o HP do boss, mais ondas caem de uma vez. */
#define BOSS_CHUVA_FOGO_ONDAS_HP_1  0.40f /* <= 40% hp -> +1 onda */
#define BOSS_CHUVA_FOGO_ONDAS_HP_2  0.20f /* <= 20% hp -> +2 ondas */
#define BOSS_CHUVA_FOGO_ONDAS_HP_3  0.10f /* <= 10% hp -> +3 ondas */

/*
 * Tempo (s) de respiro entre o fim de uma onda (todo o fogo dela já
 * apagou) e o telegraph (círculos de aviso) da próxima onda começar
 * a aparecer. Dá ao jogador uma folga extra antes mesmo do aviso da
 * próxima faixa segura surgir.
 */
#define BOSS_CHUVA_FOGO_ONDA_GAP    1.3

/* Margem (px) a partir das bordas da tela onde nenhum ponto de fogo
   nasce, pra área de perigo não colar exatamente na borda da tela */
#define BOSS_FOGO_AREA_MARGEM       60.0f

/* Largura (px) da faixa segura de cada onda ? espaço suficiente para
   o jogador ficar parado sem ser atingido pelos pontos de fogo mais
   próximos (a checagem de spawn já reserva uma folga extra do raio
   de cada ponto pra fora dessa faixa, então o espaço real livre de
   perigo costuma ficar um pouco maior que isso). Além disso, agora
   boss_chuva_fogo_atualizar() também faz uma checagem explícita: se
   o jogador estiver dentro dessa faixa, ele simplesmente NUNCA
   recebe dano do fogo, não importa a distância até o ponto mais
   próximo ? eliminando qualquer chance do raio do fogo "vazar" pra
   dentro da área marcada como segura. */
#define BOSS_FOGO_SAFE_W           170.0f

/* Espaçamento (px) entre cada ponto de fogo dentro de uma onda,
   medido ao longo da área de perigo. Quanto menor, mais denso fica
   o "muro" de fogo fora da faixa segura. */
#define BOSS_FOGO_ESPACAMENTO       65.0f

/* ================================================================== */
/*  Investida (charge attack, novo ? apenas fase 3)                    */
/* ================================================================== */

/* Velocidade do dash de investida (px/frame) ? bem mais rápido que
   qualquer outro movimento do boss, para criar uma ameaça real */
#define BOSS_INVESTIDA_VEL        16.0f

/* Dano causado se a investida acertar o jogador */
#define BOSS_INVESTIDA_DANO       40

/* Distância máxima que a investida percorre antes de cancelar
   (evita que o boss atravesse o mapa inteiro se errar) */
#define BOSS_INVESTIDA_DIST_MAX  600.0f

/* Tempo (s) "carregando" antes do dash realmente sair ? janela de
   reação do jogador, sinalizada visualmente em boss_desenhar */
#define BOSS_INVESTIDA_CARGA_TEMPO 0.55

/* Tempo mínimo (s) entre uma investida e a próxima */
#define BOSS_INVESTIDA_COOLDOWN  7.0
#define BOSS_IMPACTO_FRAME_GOLPE     11
#define BOSS_IMPACTO_TELEGRAPH_TEMPO 1.0
#define BOSS_IMPACTO_FOGO_MAX         24
#define BOSS_IMPACTO_FOGO_ESPACAMENTO 55.0f
#define BOSS_IMPACTO_FOGO_INTERVALO   0.15
#define BOSS_IMPACTO_FOGO_DURACAO     0.45
#define BOSS_IMPACTO_FOGO_FADE        0.35
#define BOSS_IMPACTO_FOGO_RAIO        38.0f
#define BOSS_IMPACTO_FOGO_ESCALA      2.6f
#define BOSS_IMPACTO_ALTURA_SEGURA    40.0f

/* Tempo mínimo (s) entre um impacto no chão e o próximo */
#define BOSS_IMPACTO_COOLDOWN        9.0

/* ================================================================== */
/*  Estados                                                             */
/* ================================================================== */
typedef enum {
    BOSS_SPAWN = 0,
    BOSS_IDLE,
    BOSS_WALK,
    BOSS_ATTACK,
    BOSS_DAMAGE,
    BOSS_RECUO,        /* dash de recuo anti-combo */
    BOSS_CHUVA_FOGO,   /* ataque de área telegrafado */
    BOSS_INVESTIDA,    /* dash de investida (fase 3) */
    BOSS_IMPACTO,      /* golpe no chão com explosão de fogo (fases 2/3) */
    BOSS_DEATH,
    BOSS_MORTO
} BossEstado;

/* ================================================================== */
/*  Chuva de fogo: estado de cada ponto                                 */
/* ================================================================== */
typedef enum {
    FOGO_AVISO = 0,   /* círculo de aviso no chão, ainda não machuca */
    FOGO_ATIVO,        /* fogo aceso, causa dano */
    FOGO_INATIVO       /* já queimou e apagou */
} FogoEstado;

typedef struct {
    float      x;
    FogoEstado estado;
    double     nascimento;       /* timestamp em que o ponto nasceu (início da queda) */
    double     inicio;           /* timestamp em que muda de estado (aviso->ativo / fim) */
    int        dano_aplicado;
} ChuvaFogoPonto;

/* ================================================================== */
/*  Investida: sub-fases internas                                       */
/* ================================================================== */
typedef enum {
    INVESTIDA_CARGA = 0,  /* parado, "carregando" o dash (telegraph) */
    INVESTIDA_DASH         /* dash em si, em alta velocidade */
} InvestidaFase;

/* ================================================================== */
/*  Impacto: sub-fases internas                                         */
/* ================================================================== */
typedef enum {
    IMPACTO_TELEGRAPH = 0, /* parado, piscando em vermelho antes do golpe */
    IMPACTO_EXPLOSAO        /* onda de fogo varrendo o chão (cada ponto
                               tem seu próprio aparecimento/duração/fade) */
} ImpactoFase;

/* Um ponto de fogo da onda do impacto no chão. Reaproveita os mesmos
   sprites do fogo que cai do céu (ver BossSprites::fogo), só que
   desenhado direto no chão, sem a animação de queda. */
typedef struct {
    float x;
    int   dano_aplicado;
    int   som_tocado;   /* 1 = já tocou o som de spawn deste ponto */
} ImpactoFogoPonto;

/* ================================================================== */
/*  Sprites                                                             */
/* ================================================================== */
typedef struct {
    ALLEGRO_BITMAP *idle;
    ALLEGRO_BITMAP *walk;
    ALLEGRO_BITMAP *attack;
    ALLEGRO_BITMAP *damage;
    ALLEGRO_BITMAP *death;

    ALLEGRO_BITMAP *fogo;
    int fogo_frame_w;
    int fogo_frame_h;
} BossSprites;

/* ================================================================== */
/*  Entidade                                                            */
/* ================================================================== */
typedef struct {
    float x, y;
    float vel_y;
    int   direcao;
    int   no_chao;

    BossEstado estado;
    int   fase;

    float frame;
    int   hp;
    int   hp_max;

    int   ativo;
    int   dano_aplicado;

    double ultimo_ataque;
    double hurt_inicio;

    int   morte_animando;
    int   som_morte_tocado;
    int   som_spawn_tocado;
    int   som_fase2_tocado;
    int   som_fase3_tocado;

    double ultimo_dano_recebido;

    float spawn_y_alvo;
    float spawn_vel;

    /* --- anti-combo --- */
    int    combo_hits;            /* hits consecutivos recebidos */
    double ultimo_hit_combo;      /* timestamp do último hit contado */
    float  recuo_dist_restante;   /* distância que ainda falta recuar */
    double recuo_terminou_em;     /* quando o recuo acabou (para contra-ataque) */
    int    contra_ataque_pronto;  /* flag: deve contra-atacar logo */
    int    recuo_invertido;       
    int    recuo_pendente;       

    /* --- chuva de fogo --- */
    ChuvaFogoPonto fogos[BOSS_FOGO_MAX];
    int    chuva_fogo_total;        /* quantos pontos estão ativos agora (debug/info) */
    double chuva_fogo_inicio;       /* quando a chuva atual começou */
    double proxima_chuva_fogo;      /* timestamp liberado para a próxima chuva */

    int    chuva_fogo_onda_atual;     /* qual onda (1..chuva_fogo_num_ondas) está ativa */
    int    chuva_fogo_num_ondas;      /* quantas ondas tem a ativação atual (cresce com dano) */
    int    chuva_fogo_onda_agendada;  /* 1 = já agendamos o horário da próxima onda */
    double chuva_fogo_proxima_onda;   /* timestamp em que a próxima onda deve nascer */
    float  chuva_fogo_safe_centro;    /* centro x da faixa segura da onda atual */
    float  chuva_fogo_safe_largura;   /* largura da faixa segura da onda atual (0 = nenhuma) */

    /* --- investida (fase 3) --- */
    InvestidaFase investida_fase;
    double  investida_carga_inicio;
    float   investida_dir;        /* -1 ou +1, travado no início da carga */
    float   investida_dist_percorrida;
    int     investida_dano_aplicado;
    int     investida_som_tocado;
    double  proxima_investida;    /* timestamp liberado para a próxima investida */

    /* --- impacto no chão (fases 2/3) --- */
    ImpactoFase impacto_fase;
    double  impacto_inicio;       /* timestamp em que a sub-fase atual começou
                                      (na fase EXPLOSAO, é o t=0 da onda) */
    float   impacto_chao_y;       /* altura do chão no momento do golpe */
    float   impacto_dir;          /* -1 ou +1: direção da onda (em direção ao jogador) */
    ImpactoFogoPonto impacto_fogos[BOSS_IMPACTO_FOGO_MAX];
    int     impacto_fogo_total;   /* quantos pontos a onda atual tem */
    int     impacto_som_tocado;   /* som do GOLPE (batida.wav), uma vez por impacto */
    double  proxima_impacto;      /* timestamp liberado para o próximo impacto */

    /* --- som de spawn de fogo (compartilhado entre chuva e impacto) --- */
    double  ultimo_som_fogo_spawn;
} Boss;

/* ================================================================== */
/*  API                                                                 */
/* ================================================================== */
void boss_init             (Boss *b, float x, float y);
int  boss_sprites_carregar (BossSprites *spr);
void boss_sprites_destruir (BossSprites *spr);

void boss_atualizar        (Boss *b, Jogador *jogador, Sons *sons,
                            ALLEGRO_BITMAP *mapa_colisao, VidaStatus *vidas);

int  boss_receber_dano     (Boss *b, int dano, Sons *sons);

void boss_verificar_dano_jogador(Boss *b, Jogador *jogador,
                                 VidaStatus *vidas, Sons *sons);

void boss_desenhar         (const Boss *b, const BossSprites *spr);
void boss_desenhar_chuva_fogo(const Boss *b, const BossSprites *spr);
void boss_desenhar_impacto (const Boss *b, const BossSprites *spr);
void boss_desenhar_hud     (const Boss *b, ALLEGRO_FONT *fonte_hud);
int  boss_derrotado        (const Boss *b);

#endif /* BOSS_H */