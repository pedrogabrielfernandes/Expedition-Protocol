#include "boss.h"
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_font.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bool pixel_solido(ALLEGRO_BITMAP *mapa, int x, int y);
extern bool boss_colide_vertical(ALLEGRO_BITMAP *mapa, float x, float y, float vel_y);
extern bool boss_colide_horizontal(ALLEGRO_BITMAP *mapa, float x, float y);
extern bool boss_no_chao(ALLEGRO_BITMAP *mapa, float x, float y);
extern void perder_vida(VidaStatus *vs);

/* ------------------------------------------------------------------ */
/*  montar_tira                                                         */
/* ------------------------------------------------------------------ */
static ALLEGRO_BITMAP *montar_tira(const char *pasta, const char *nome,
                                   int n_frames)
{
    int tira_w = BOSS_SPRITE_W * n_frames;
    int tira_h = BOSS_SPRITE_H;

    ALLEGRO_BITMAP *tira = al_create_bitmap(tira_w, tira_h);
    if (!tira)
        return NULL;

    ALLEGRO_BITMAP *alvo_anterior = al_get_target_bitmap();
    al_set_target_bitmap(tira);
    al_clear_to_color(al_map_rgba(0, 0, 0, 0));

    for (int i = 0; i < n_frames; i++)
    {
        char caminho[128];
        snprintf(caminho, sizeof(caminho),
                 "assets/sprites/boss/%s/%s%d.png",
                 pasta, nome, i + 1);

        ALLEGRO_BITMAP *frame = al_load_bitmap(caminho);
        if (!frame)
        {
            printf("Boss: nao encontrou %s\n", caminho);
            al_set_target_bitmap(alvo_anterior);
            al_destroy_bitmap(tira);
            return NULL;
        }

        int fw = al_get_bitmap_width(frame);
        int fh = al_get_bitmap_height(frame);
        if (fw != BOSS_SPRITE_W || fh != BOSS_SPRITE_H)
        {
            ALLEGRO_BITMAP *escalado = al_create_bitmap(BOSS_SPRITE_W, BOSS_SPRITE_H);
            ALLEGRO_BITMAP *prev2 = al_get_target_bitmap();
            al_set_target_bitmap(escalado);
            al_clear_to_color(al_map_rgba(0, 0, 0, 0));
            al_draw_scaled_bitmap(frame, 0, 0, fw, fh,
                                  0, 0, BOSS_SPRITE_W, BOSS_SPRITE_H, 0);
            al_set_target_bitmap(prev2);
            al_destroy_bitmap(frame);
            frame = escalado;
        }

        al_draw_bitmap(frame, i * BOSS_SPRITE_W, 0, 0);
        al_destroy_bitmap(frame);
    }

    al_set_target_bitmap(alvo_anterior);
    return tira;
}

/* ================================================================== */
/*  boss_init                                                           */
/* ================================================================== */
void boss_init(Boss *b, float x, float y)
{
    memset(b, 0, sizeof(Boss));

    b->x = x;
    b->y = y;
    b->vel_y = 0.0f;
    b->direcao = 1;
    b->estado = BOSS_IDLE;
    b->fase = 1;
    b->hp = BOSS_HP_MAX;
    b->hp_max = BOSS_HP_MAX;
    b->ativo = 1;
    b->no_chao = 1;
    b->dano_aplicado = 0;

    b->ultimo_ataque = -999.0;
    b->hurt_inicio = -999.0;
    b->ultimo_dano_recebido = -999.0;

    b->morte_animando = 0;
    b->som_morte_tocado = 0;
    b->som_spawn_tocado = 0;
    b->som_fase2_tocado = 0;
    b->som_fase3_tocado = 0;

    /* anti-combo */
    b->combo_hits = 0;
    b->ultimo_hit_combo = -999.0;
    b->recuo_dist_restante = 0.0f;
    b->recuo_terminou_em = -999.0;
    b->contra_ataque_pronto = 0;
    b->recuo_invertido = 0;
    b->recuo_pendente = 0;

    /* chuva de fogo */
    b->chuva_fogo_total = 0;
    b->chuva_fogo_inicio = -999.0;
    b->chuva_fogo_onda_atual = 0;
    b->chuva_fogo_num_ondas = BOSS_CHUVA_FOGO_NUM_ONDAS;
    b->chuva_fogo_onda_agendada = 0;
    b->chuva_fogo_proxima_onda = -999.0;
    b->chuva_fogo_safe_centro = 0.0f;
    b->chuva_fogo_safe_largura = 0.0f;
    b->proxima_chuva_fogo = al_get_time() + 4.0; /* dá um respiro antes do 1º ataque */
    for (int i = 0; i < BOSS_FOGO_MAX; i++)
    {
        b->fogos[i].x = 0.0f;
        b->fogos[i].estado = FOGO_INATIVO;
        b->fogos[i].inicio = -999.0;
        b->fogos[i].dano_aplicado = 0;
    }

    /* investida */
    b->investida_fase = INVESTIDA_CARGA;
    b->investida_carga_inicio = -999.0;
    b->investida_dir = 1.0f;
    b->investida_dist_percorrida = 0.0f;
    b->investida_dano_aplicado = 0;
    b->investida_som_tocado = 0;
    b->proxima_investida = al_get_time() + 6.0; /* respiro maior antes da 1ª investida */

    /* impacto no chão */
    b->impacto_fase = IMPACTO_TELEGRAPH;
    b->impacto_inicio = -999.0;
    b->impacto_chao_y = y;
    b->impacto_dir = 1.0f;
    b->impacto_fogo_total = 0;
    b->impacto_som_tocado = 0;
    for (int i = 0; i < BOSS_IMPACTO_FOGO_MAX; i++)
    {
        b->impacto_fogos[i].x = 0.0f;
        b->impacto_fogos[i].dano_aplicado = 0;
        b->impacto_fogos[i].som_tocado = 0;
    }
    b->proxima_impacto = al_get_time() + 9.0; 

    /* som de spawn de fogo (compartilhado) */
    b->ultimo_som_fogo_spawn = -999.0;
}

/* ================================================================== */
/*  boss_sprites_carregar / destruir                                    */
/* ================================================================== */
int boss_sprites_carregar(BossSprites *spr)
{
    spr->idle = montar_tira("idle", "idle", BOSS_FRAMES_IDLE);
    spr->walk = montar_tira("walk", "walk", BOSS_FRAMES_WALK);
    spr->attack = montar_tira("attack", "attack", BOSS_FRAMES_ATTACK);
    spr->damage = montar_tira("damage", "damage", BOSS_FRAMES_DAMAGE);
    spr->death = montar_tira("death", "death", BOSS_FRAMES_DEATH);

    /* Valores padrão (usados se o load falhar ou como fallback) */
    spr->fogo_frame_w = FOGO_SPRITE_W;
    spr->fogo_frame_h = FOGO_SPRITE_H;

    spr->fogo = al_load_bitmap("assets/itens/fogo.png");
    if (!spr->fogo)
    {
        printf("Boss: nao encontrou assets/itens/fogo.png\n");
    }
    else
    {
        int fw = al_get_bitmap_width(spr->fogo);
        int fh = al_get_bitmap_height(spr->fogo);

        spr->fogo_frame_w = fw / FOGO_FRAMES;
        spr->fogo_frame_h = fh;
    }

    return (spr->idle && spr->walk && spr->attack && spr->damage && spr->death && spr->fogo);
}

void boss_sprites_destruir(BossSprites *spr)
{
    if (spr->idle)
    {
        al_destroy_bitmap(spr->idle);
        spr->idle = NULL;
    }
    if (spr->walk)
    {
        al_destroy_bitmap(spr->walk);
        spr->walk = NULL;
    }
    if (spr->attack)
    {
        al_destroy_bitmap(spr->attack);
        spr->attack = NULL;
    }
    if (spr->damage)
    {
        al_destroy_bitmap(spr->damage);
        spr->damage = NULL;
    }
    if (spr->death)
    {
        al_destroy_bitmap(spr->death);
        spr->death = NULL;
    }
    if (spr->fogo)
    {
        al_destroy_bitmap(spr->fogo);
        spr->fogo = NULL;
    }
}

/* ================================================================== */
/*  Helpers de hitbox                                                   */
/* ================================================================== */
static int boss_esta_espelhado(const Boss *b)
{
#if BOSS_SPRITE_OLHA_DIREITA
    return (b->direcao == 1);
#else
    return (b->direcao == 0);
#endif
}

static float boss_hbx_offset_x(const Boss *b)
{
    if (boss_esta_espelhado(b))
        return (BOSS_SPRITE_W * BOSS_ESCALA) - BOSS_HBX_OFFSET_X - BOSS_HBX_W;

    return BOSS_HBX_OFFSET_X;
}

static int hitboxes_sobrepoem(const Boss *b, const Jogador *j)
{
    float bx1 = b->x + boss_hbx_offset_x(b),
          bx2 = bx1 + BOSS_HBX_W;
    float by1 = b->y + BOSS_HBX_OFFSET_Y,
          by2 = by1 + BOSS_HBX_H;
    float jx1 = j->mov.x + HITBOX_OFFSET_X,
          jx2 = jx1 + HITBOX_W;
    float jy1 = j->mov.y + HITBOX_OFFSET_Y,
          jy2 = jy1 + HITBOX_H;

    return (bx1 < jx2 && bx2 > jx1 &&
            by1 < jy2 && by2 > jy1);
}

static float dist_bordas(const Boss *b, const Jogador *j)
{
    float bbx1 = b->x + boss_hbx_offset_x(b);
    float bbx2 = bbx1 + BOSS_HBX_W;
    float jbx1 = j->mov.x + HITBOX_OFFSET_X;
    float jbx2 = jbx1 + HITBOX_W;

    if (jbx1 > bbx2)
        return jbx1 - bbx2;
    else if (jbx2 < bbx1)
        return bbx1 - jbx2;
    else
        return 0.0f;
}

static void boss_olhar_jogador(Boss *b, const Jogador *jogador)
{
    float jog_cx = jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f;
    float bos_cx = b->x + (BOSS_SPRITE_W * BOSS_ESCALA) / 2.0f;

    if (jog_cx > bos_cx)
        b->direcao = 0;
    else
        b->direcao = 1;
}

static void tocar_fase2(Boss *b, Sons *sons)
{
    if (!b->som_fase2_tocado && sons)
    {
        tocar(sons->boss_furioso);
        b->som_fase2_tocado = 1;
    }
}

static void tocar_fase3(Boss *b, Sons *sons)
{
    if (!b->som_fase3_tocado && sons)
    {
        tocar(sons->boss_furioso);
        b->som_fase3_tocado = 1;
    }
}

static void boss_tocar_som_fogo_spawn(Boss *b, Sons *sons)
{
    double agora = al_get_time();

    if ((agora - b->ultimo_som_fogo_spawn) < BOSS_FOGO_SOM_SPAWN_MIN_GAP)
        return;

    if (sons)
        tocar(sons->fogo_caindo);

    b->ultimo_som_fogo_spawn = agora;
}

/* ================================================================== */
/*  Chuva de fogo: ondas contínuas e atualização                        */
/* ================================================================== */

/*
 * Calcula quantas ondas a ativação atual da chuva de fogo deve ter,
 * com base no % de HP restante do boss: quanto mais perto da morte,
 * mais ondas caem de uma vez (até 3 a mais que o valor base).
 */
static int boss_chuva_fogo_calcular_num_ondas(const Boss *b)
{
    float pct_hp = (float)b->hp / (float)b->hp_max;
    int num_ondas = BOSS_CHUVA_FOGO_NUM_ONDAS;

    if (pct_hp <= BOSS_CHUVA_FOGO_ONDAS_HP_3)
        num_ondas = BOSS_CHUVA_FOGO_NUM_ONDAS + 3;
    else if (pct_hp <= BOSS_CHUVA_FOGO_ONDAS_HP_2)
        num_ondas = BOSS_CHUVA_FOGO_NUM_ONDAS + 2;
    else if (pct_hp <= BOSS_CHUVA_FOGO_ONDAS_HP_1)
        num_ondas = BOSS_CHUVA_FOGO_NUM_ONDAS + 1;

    return num_ondas;
}

static void boss_chuva_fogo_spawnar_onda(Boss *b, const Jogador *jogador, Sons *sons)
{
    double agora = al_get_time();

    float area_esq = BOSS_FOGO_AREA_MARGEM;
    float area_dir = LARGURA - BOSS_FOGO_AREA_MARGEM;
    float area_w = area_dir - area_esq;

    float safe_w = BOSS_FOGO_SAFE_W;
    if (safe_w > area_w * 0.6f)
        safe_w = area_w * 0.6f; /* trava de segurança p/ telas pequenas */

    /* Sorteia o centro da faixa segura dentro da área jogável */
    float min_c = area_esq + safe_w / 2.0f;
    float max_c = area_dir - safe_w / 2.0f;
    float safe_centro = min_c;
    if (max_c > min_c)
        safe_centro = min_c + (float)(rand() % (int)(max_c - min_c + 1));

    /* Se a faixa sorteada calhar bem onde o jogador já está, empurra
       ela pro lado oposto da área ? assim a onda quase sempre exige
       que o jogador se mova de verdade, em vez de já nascer "de
       graça" em cima dele. */
    float jog_cx = jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f;
    if (fabsf(jog_cx - safe_centro) < safe_w)
    {
        float centro_area = (area_esq + area_dir) / 2.0f;
        safe_centro = (jog_cx < centro_area) ? max_c : min_c;
    }

    b->chuva_fogo_safe_centro = safe_centro;
    b->chuva_fogo_safe_largura = safe_w;

    /* Distância mínima do centro de cada ponto até a faixa segura,
       considerando o próprio raio do fogo, pra garantir que a área
       livre de perigo seja real (não só o centro matemático). */
    float folga_segura = safe_w / 2.0f + BOSS_FOGO_RAIO;

    int indice = 0;
    for (float x = area_esq; x <= area_dir; x += BOSS_FOGO_ESPACAMENTO)
    {
        float jitter = (float)(rand() % 30) - 15.0f;
        float px = x + jitter;

        if (fabsf(px - safe_centro) < folga_segura)
            continue; /* dentro (ou perto demais) da faixa segura: pula */

        int slot = -1;
        for (int i = 0; i < BOSS_FOGO_MAX; i++)
        {
            if (b->fogos[i].estado == FOGO_INATIVO)
            {
                slot = i;
                break;
            }
        }
        if (slot < 0)
            break; 

        b->fogos[slot].x = px;
        b->fogos[slot].estado = FOGO_AVISO;
        b->fogos[slot].nascimento = agora;
        /* leve escalonamento entre pontos pra não acender todos no
           exato mesmo frame (efeito visual), sem comprometer a
           janela de reação (BOSS_FOGO_AVISO_TEMPO domina) */
        b->fogos[slot].inicio = agora + BOSS_FOGO_AVISO_TEMPO + indice * 0.03;
        b->fogos[slot].dano_aplicado = 0;

        indice++;
    }

    /* Grito do boss anunciando a nova horda de fogo */
    if (sons)
        tocar(sons->boss_furioso);
}

static void boss_chuva_fogo_iniciar(Boss *b, const Jogador *jogador, Sons *sons)
{
    double agora = al_get_time();

    for (int i = 0; i < BOSS_FOGO_MAX; i++)
    {
        b->fogos[i].estado = FOGO_INATIVO;
        b->fogos[i].dano_aplicado = 0;
    }

    b->chuva_fogo_inicio = agora;
    b->chuva_fogo_onda_atual = 1;
    b->chuva_fogo_num_ondas = boss_chuva_fogo_calcular_num_ondas(b);
    b->chuva_fogo_onda_agendada = 0;

    boss_chuva_fogo_spawnar_onda(b, jogador, sons);

    int ativos = 0;
    for (int i = 0; i < BOSS_FOGO_MAX; i++)
        if (b->fogos[i].estado != FOGO_INATIVO)
            ativos++;
    b->chuva_fogo_total = ativos; /* só pra debug/print */
}

static void boss_chuva_fogo_atualizar(Boss *b, Jogador *jogador,
                                      VidaStatus *vidas, Sons *sons)
{
    double agora = al_get_time();

    for (int i = 0; i < BOSS_FOGO_MAX; i++)
    {
        ChuvaFogoPonto *f = &b->fogos[i];

        if (f->estado == FOGO_INATIVO)
            continue;

        if (f->estado == FOGO_AVISO && agora >= f->inicio)
        {
            f->estado = FOGO_ATIVO;
            f->inicio = agora;

            /*
             * Som do ponto de fogo "nascendo", tocado no exato
             * instante em que ele acende e passa a causar dano (fim
             * do aviso). Roteado pelo helper compartilhado, que
             * garante que nunca toque sobreposto a outro som de fogo
             * (nem da chuva, nem do impacto no chão).
             */
            boss_tocar_som_fogo_spawn(b, sons);

            continue;
        }

        if (f->estado == FOGO_ATIVO)
        {
            int dentro_da_faixa_segura =
                (b->chuva_fogo_safe_largura > 0.0f) &&
                (fabsf((jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f) -
                       b->chuva_fogo_safe_centro) <=
                 (b->chuva_fogo_safe_largura / 2.0f));

            if (!dentro_da_faixa_segura)
            {
                float jog_cx = jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f;
                float dx = jog_cx - f->x;

                if (jogador->estado != SAM_DEAD &&
                    fabsf(dx) <= BOSS_FOGO_RAIO &&
                    (agora - jogador->ultimo_dano) >= BOSS_DELAY_DANO_JOGADOR)
                {
                    jogador->ultimo_dano = agora;
                    if (vidas)
                        perder_vida(vidas);
                    if (jogador->estado != SAM_HURT && jogador->estado != SAM_DEAD)
                    {
                        jogador->estado = SAM_HURT;
                        jogador->hurt_inicio = agora;
                    }
                    if (sons)
                    {
                        tocar(sons->fogo_dano);
                        tocar(sons->boss_dano_sofrido);
                    }
                }
            }

            if (agora - f->inicio >= BOSS_FOGO_ATIVO_TEMPO)
                f->estado = FOGO_INATIVO;
        }
    }
}

/* ================================================================== */
/*  Investida (charge attack, fase 3): disparo e atualização            */
/* ================================================================== */
static void boss_investida_iniciar(Boss *b, const Jogador *jogador)
{
    double agora = al_get_time();

    boss_olhar_jogador(b, jogador);

    float jog_cx = jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f;
    float bos_cx = b->x + (BOSS_SPRITE_W * BOSS_ESCALA) / 2.0f;

    /* Trava a direção do dash logo no início da carga, para o boss
       não "corrigir" a mira se o jogador se mover durante o telegraph */
    b->investida_dir = (jog_cx > bos_cx) ? 1.0f : -1.0f;

    b->investida_fase = INVESTIDA_CARGA;
    b->investida_carga_inicio = agora;
    b->investida_dist_percorrida = 0.0f;
    b->investida_dano_aplicado = 0;
    b->investida_som_tocado = 0;
}

static void boss_investida_atualizar(Boss *b, Jogador *jogador, Sons *sons,
                                     ALLEGRO_BITMAP *mapa_colisao,
                                     VidaStatus *vidas)
{
    double agora = al_get_time();

    if (b->investida_fase == INVESTIDA_CARGA)
    {
        /* parado, "carregando" ? animação tratada em boss_desenhar */
        b->frame += BOSS_ANIM_IDLE_VEL;
        if (b->frame >= BOSS_FRAMES_IDLE)
            b->frame = 0.0f;

        if ((agora - b->investida_carga_inicio) >= BOSS_INVESTIDA_CARGA_TEMPO)
        {
            b->investida_fase = INVESTIDA_DASH;
            b->frame = 0.0f;
            if (sons && !b->investida_som_tocado)
            {
                tocar(sons->boss_ataque);
                b->investida_som_tocado = 1;
            }
        }
        return;
    }

    /* ---- INVESTIDA_DASH ---- */
    b->frame += BOSS_ANIM_WALK_VEL * 1.6f;
    if (b->frame >= BOSS_FRAMES_WALK)
        b->frame = 0.0f;

    float passo = BOSS_INVESTIDA_VEL;
    float nx = b->x + b->investida_dir * passo;

    int bateu_parede = boss_colide_horizontal(mapa_colisao, nx, b->y);
    if (!bateu_parede)
    {
        b->x = nx;
        b->investida_dist_percorrida += passo;
    }

    /* Dano: checa overlap de hitbox a cada frame do dash, uma única vez */
    if (!b->investida_dano_aplicado && jogador->estado != SAM_DEAD &&
        hitboxes_sobrepoem(b, jogador))
    {
        double agora2 = al_get_time();
        if ((agora2 - jogador->ultimo_dano) >= BOSS_DELAY_DANO_JOGADOR)
        {
            jogador->ultimo_dano = agora2;
            if (vidas)
                perder_vida(vidas);

            float kb = (b->investida_dir > 0) ? 18.0f : -18.0f;
            jogador->mov.x += kb;

            if (jogador->estado != SAM_HURT && jogador->estado != SAM_DEAD)
            {
                jogador->estado = SAM_HURT;
                jogador->hurt_inicio = agora2;
            }
            if (sons)
                tocar(sons->boss_dano_sofrido);
        }
        b->investida_dano_aplicado = 1;
    }

    /* Termina a investida ao bater em parede ou ultrapassar a
       distância máxima */
    if (bateu_parede || b->investida_dist_percorrida >= BOSS_INVESTIDA_DIST_MAX)
    {
        b->estado = BOSS_WALK;
        b->frame = 0.0f;
        b->proxima_investida = agora + BOSS_INVESTIDA_COOLDOWN;
    }
}

/* ================================================================== */
/*  Impacto no chão (fases 2/3): carga, explosão e desvanecimento       */
/* ================================================================== */
static void boss_impacto_iniciar(Boss *b, const Jogador *jogador)
{
    double agora = al_get_time();

    b->impacto_fase = IMPACTO_TELEGRAPH;
    b->impacto_inicio = agora;
    b->impacto_som_tocado = 0;
    /* Usa o "pé" atual do boss como referência de chão para a
       explosão, já que o gatilho só dispara quando ele está
       parado/andando (presumivelmente apoiado no chão). */
    b->impacto_chao_y = b->y + BOSS_SPRITE_H * BOSS_ESCALA;

    /* A onda nasce no centro do boss e varre em direção ao jogador,
       continuando até o fim do cenário (borda da tela) ? não para
       exatamente onde o jogador está. */
    float bos_cx = b->x + (BOSS_SPRITE_W * BOSS_ESCALA) / 2.0f;
    float jog_cx = jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f;
    b->impacto_dir = (jog_cx >= bos_cx) ? 1.0f : -1.0f;

    int n = 0;
    float x = bos_cx;
    while (n < BOSS_IMPACTO_FOGO_MAX &&
           x >= -BOSS_IMPACTO_FOGO_ESPACAMENTO &&
           x <= LARGURA + BOSS_IMPACTO_FOGO_ESPACAMENTO)
    {
        b->impacto_fogos[n].x = x;
        b->impacto_fogos[n].dano_aplicado = 0;
        b->impacto_fogos[n].som_tocado = 0;
        n++;
        x += b->impacto_dir * BOSS_IMPACTO_FOGO_ESPACAMENTO;
    }
    b->impacto_fogo_total = n;
}

static void boss_impacto_atualizar(Boss *b, Jogador *jogador, Sons *sons,
                                   VidaStatus *vidas)
{
    double agora = al_get_time();

    switch (b->impacto_fase)
    {
    case IMPACTO_TELEGRAPH:
    {
        b->frame += BOSS_ANIM_ATAQUE_VEL;

        if (b->frame >= (float)BOSS_IMPACTO_FRAME_GOLPE)
        {
            b->frame = (float)BOSS_IMPACTO_FRAME_GOLPE;

            b->impacto_fase = IMPACTO_EXPLOSAO;
            b->impacto_inicio = agora; /* t=0 da onda de fogo, sincronizado com attack12.png */

            if (sons && !b->impacto_som_tocado)
            {
                tocar(sons->boss_ataque);
                tocar(sons->boss_batida);
                b->impacto_som_tocado = 1;
            }
        }
        break;
    }

    case IMPACTO_EXPLOSAO:
    {
        int tudo_terminado = 1;

        for (int i = 0; i < b->impacto_fogo_total; i++)
        {
            ImpactoFogoPonto *fp = &b->impacto_fogos[i];
            double aparece_em = b->impacto_inicio + i * BOSS_IMPACTO_FOGO_INTERVALO;

            if (agora < aparece_em)
            {
                tudo_terminado = 0;
                continue; /* ainda não chegou a vez deste ponto */
            }

            /*
             * Som de spawn deste ponto individual de fogo, tocado uma
             * única vez assim que ele aparece ? mesmo helper
             * compartilhado usado pela chuva de fogo do céu, então
             * nunca toca sobreposto a outro som de fogo (de qualquer
             * um dos dois sistemas).
             */
            if (!fp->som_tocado)
            {
                boss_tocar_som_fogo_spawn(b, sons);
                fp->som_tocado = 1;
            }

            double termina_em = aparece_em + BOSS_IMPACTO_FOGO_DURACAO +
                                BOSS_IMPACTO_FOGO_FADE;
            if (agora < termina_em)
                tudo_terminado = 0;

            if (!fp->dano_aplicado)
            {
                float jog_cx = jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f;
                float pe_y = jogador->mov.y + HITBOX_OFFSET_Y + HITBOX_H;
                int escapou_pulando =
                    (pe_y < (b->impacto_chao_y - BOSS_IMPACTO_ALTURA_SEGURA));
                float dx = jog_cx - fp->x;

                if (!escapou_pulando && fabsf(dx) <= BOSS_IMPACTO_FOGO_RAIO &&
                    jogador->estado != SAM_DEAD &&
                    (agora - jogador->ultimo_dano) >= BOSS_DELAY_DANO_JOGADOR)
                {
                    jogador->ultimo_dano = agora;
                    if (vidas)
                        perder_vida(vidas);
                    if (jogador->estado != SAM_HURT && jogador->estado != SAM_DEAD)
                    {
                        jogador->estado = SAM_HURT;
                        jogador->hurt_inicio = agora;
                    }
                    if (sons)
                        tocar(sons->boss_dano_sofrido);
                }
                fp->dano_aplicado = 1;
            }
        }

        if (tudo_terminado)
        {
            b->estado = BOSS_WALK;
            b->frame = 0.0f;
            b->proxima_impacto = agora + BOSS_IMPACTO_COOLDOWN;
        }
        break;
    }
    }
}

/* ================================================================== */
/*  boss_atualizar                                                      */
/* ================================================================== */
void boss_atualizar(Boss *b, Jogador *jogador, Sons *sons,
                    ALLEGRO_BITMAP *mapa_colisao, VidaStatus *vidas)
{
    if (!b->ativo)
        return;

    double agora = al_get_time();

    /* Zera combo se o jogador ficou tempo demais sem bater */
    if (b->combo_hits > 0 &&
        (agora - b->ultimo_hit_combo) > BOSS_COMBO_RESET_JANELA)
    {
        b->combo_hits = 0;
    }

    /* Transição de fase */
    {
        float pct_hp = (float)b->hp / (float)b->hp_max;
        if (pct_hp <= BOSS_FASE3_HP_PCT && b->fase < 3)
        {
            b->fase = 3;
            tocar_fase3(b, sons);
            /* Dá uma pequena folga antes da primeira investida da fase 3 */
            b->proxima_investida = agora + 2.5;
        }
        else if (pct_hp <= BOSS_FASE2_HP_PCT && b->fase < 2)
        {
            b->fase = 2;
            tocar_fase2(b, sons);
        }
    }

    float vel_atual;
    if (b->fase == 3)
        vel_atual = BOSS_VEL_FASE3;
    else if (b->fase == 2)
        vel_atual = BOSS_VEL_FASE2;
    else
        vel_atual = BOSS_VELOCIDADE;

    /* Gatilho da chuva de fogo: só fases 2/3, e só a partir de
       IDLE/WALK (não interrompe ataque corpo a corpo, recuo, etc.) */
    if (b->fase >= 2 &&
        agora >= b->proxima_chuva_fogo &&
        (b->estado == BOSS_IDLE || b->estado == BOSS_WALK))
    {
        b->estado = BOSS_CHUVA_FOGO;
        b->frame = 0.0f;
        boss_chuva_fogo_iniciar(b, jogador, sons);
    }

    /* Gatilho do impacto no chão: fases 2/3, alternando com os outros
       ataques especiais (cooldown próprio, só dispara de IDLE/WALK) */
    if (b->fase >= 2 &&
        agora >= b->proxima_impacto &&
        (b->estado == BOSS_IDLE || b->estado == BOSS_WALK))
    {
        b->estado = BOSS_IMPACTO;
        b->frame = 0.0f;
        boss_impacto_iniciar(b, jogador);
    }

    /* Gatilho da investida: só fase 3, alternando com a chuva de fogo
       (cooldowns independentes, mas ambos só disparam de IDLE/WALK,
       então nunca competem pelo mesmo instante) */
    if (b->fase == 3 &&
        agora >= b->proxima_investida &&
        (b->estado == BOSS_IDLE || b->estado == BOSS_WALK))
    {
        b->estado = BOSS_INVESTIDA;
        b->frame = 0.0f;
        boss_investida_iniciar(b, jogador);
    }

    /* ---- Máquina de estados ---- */
    switch (b->estado)
    {
    /* ---- IDLE ---- */
    case BOSS_IDLE:
    {
        boss_olhar_jogador(b, jogador);

        b->frame += BOSS_ANIM_IDLE_VEL;
        if (b->frame >= BOSS_FRAMES_IDLE)
        {
            b->frame = 0.0f;

            float dist = dist_bordas(b, jogador);

            /* Contra-ataque imediato após recuo */
            if (b->contra_ataque_pronto &&
                (agora - b->recuo_terminou_em) >= BOSS_CONTRA_DELAY)
            {
                b->contra_ataque_pronto = 0;
                b->estado = BOSS_ATTACK;
                b->frame = 0.0f;
                b->dano_aplicado = 0;
                b->ultimo_ataque = agora;
                if (sons)
                    tocar(sons->boss_ataque);
                break;
            }

            if (dist <= BOSS_ALCANCE_ATAQUE &&
                (agora - b->ultimo_ataque) >= BOSS_DELAY_ATAQUE)
            {
                b->estado = BOSS_ATTACK;
                b->frame = 0.0f;
                b->dano_aplicado = 0;
                b->ultimo_ataque = agora;
                if (sons)
                    tocar(sons->boss_ataque);
            }
            else
            {
                b->estado = BOSS_WALK;
            }
        }
        break;
    }

    /* ---- WALK ---- */
    case BOSS_WALK:
    {
        b->frame += BOSS_ANIM_WALK_VEL;
        if (b->frame >= BOSS_FRAMES_WALK)
            b->frame = 0.0f;

        boss_olhar_jogador(b, jogador);

        float dist = dist_bordas(b, jogador);

        /* Contra-ataque após recuo: avança de forma controlada */
        if (b->contra_ataque_pronto &&
            (agora - b->recuo_terminou_em) >= BOSS_CONTRA_DELAY)
        {
            if (dist <= BOSS_ALCANCE_ATAQUE)
            {
                b->contra_ataque_pronto = 0;
                b->estado = BOSS_ATTACK;
                b->frame = 0.0f;
                b->dano_aplicado = 0;
                b->ultimo_ataque = agora;
                if (sons)
                    tocar(sons->boss_ataque);
                break;
            }

            /* Corre mais rápido para alcançar, mas sem ultrapassar
               o alcance de ataque (evita "colar" no jogador) */
            float vel_contra = vel_atual * BOSS_CONTRA_VEL_MULT;
            float folga = dist - BOSS_ALCANCE_ATAQUE;
            if (vel_contra > folga)
                vel_contra = folga;
            if (vel_contra < 0.0f)
                vel_contra = 0.0f;

            float jog_cx = jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f;
            float bos_cx = b->x + (BOSS_SPRITE_W * BOSS_ESCALA) / 2.0f;
            float nx = (jog_cx > bos_cx) ? b->x + vel_contra : b->x - vel_contra;
            if (!boss_colide_horizontal(mapa_colisao, nx, b->y))
                b->x = nx;
            break;
        }

        /* Cooldown zerado e no alcance -> atacar */
        if (dist <= BOSS_ALCANCE_ATAQUE &&
            (agora - b->ultimo_ataque) >= BOSS_DELAY_ATAQUE)
        {
            b->estado = BOSS_ATTACK;
            b->frame = 0.0f;
            b->dano_aplicado = 0;
            b->ultimo_ataque = agora;
            if (sons)
                tocar(sons->boss_ataque);
            break;
        }

        float jog_cx = jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f;
        float bos_cx = b->x + (BOSS_SPRITE_W * BOSS_ESCALA) / 2.0f;

        float dist_ideal = (BOSS_DIST_MINIMA + BOSS_ALCANCE_ATAQUE) / 2.0f;

        if (dist < BOSS_DIST_MINIMA)
        {
            float nx;
            if (jog_cx > bos_cx)
                nx = b->x - vel_atual;
            else
                nx = b->x + vel_atual;

            if (!boss_colide_horizontal(mapa_colisao, nx, b->y))
                b->x = nx;
        }
        else if (dist > BOSS_ALCANCE_ATAQUE)
        {
            if (jog_cx > bos_cx)
            {
                float nx = b->x + vel_atual;
                if (!boss_colide_horizontal(mapa_colisao, nx, b->y))
                    b->x = nx;
            }
            else
            {
                float nx = b->x - vel_atual;
                if (!boss_colide_horizontal(mapa_colisao, nx, b->y))
                    b->x = nx;
            }
        }
        else if (dist > dist_ideal)
        {
            float nx;
            if (jog_cx > bos_cx)
                nx = b->x + vel_atual * 0.5f;
            else
                nx = b->x - vel_atual * 0.5f;

            if (!boss_colide_horizontal(mapa_colisao, nx, b->y))
                b->x = nx;
        }
        break;
    }

    /* ---- ATTACK ---- */
    case BOSS_ATTACK:
    {
        boss_olhar_jogador(b, jogador);

        b->frame += BOSS_ANIM_ATAQUE_VEL;

        if (!b->dano_aplicado && (int)b->frame >= 8)
        {
            if (sons)
            {
                if (hitboxes_sobrepoem(b, jogador))
                    tocar(sons->boss_espada);
                else
                    tocar(sons->boss_ataque_errou);
            }
            boss_verificar_dano_jogador(b, jogador, vidas, sons);
            b->dano_aplicado = 1;
        }

        if (b->frame >= BOSS_FRAMES_ATTACK)
        {
            b->frame = 0.0f;

            if (b->recuo_pendente)
            {
                b->recuo_pendente = 0;
                b->estado = BOSS_RECUO;
                b->recuo_dist_restante = BOSS_RECUO_DIST;
                b->contra_ataque_pronto = 0;
                b->recuo_invertido = 0;
            }
            else
            {
                b->estado = BOSS_WALK;
            }
        }
        break;
    }

    /* ---- DAMAGE ---- */
    case BOSS_DAMAGE:
        b->frame += BOSS_ANIM_DANO_VEL;
        if (b->frame >= BOSS_FRAMES_DAMAGE)
        {
            b->frame = 0.0f;
            if (b->hp > 0)
                b->estado = BOSS_WALK;
            else
                b->estado = BOSS_DEATH;

            if (b->estado == BOSS_DEATH)
                b->morte_animando = 1;
        }
        break;

    /* ---- RECUO (anti-combo dash) ---- */
    case BOSS_RECUO:
    {
        /*
         * O boss dá um dash para longe do jogador.
         * Usa a animação de walk (com rastro extra no boss_desenhar
         * para deixar o dash perceptível visualmente).
         */
        b->frame += BOSS_ANIM_WALK_VEL;
        if (b->frame >= BOSS_FRAMES_WALK)
            b->frame = 0.0f;

        if (b->recuo_dist_restante > 0.0f)
        {
            float passo = BOSS_RECUO_VEL;
            if (passo > b->recuo_dist_restante)
                passo = b->recuo_dist_restante;

            float jog_cx = jogador->mov.x + HITBOX_OFFSET_X + HITBOX_W / 2.0f;
            float bos_cx = b->x + (BOSS_SPRITE_W * BOSS_ESCALA) / 2.0f;

            float nx;
            if (!b->recuo_invertido)
            {
                /* Recuo normal: foge para o lado contrário ao jogador */
                if (jog_cx > bos_cx)
                    nx = b->x - passo; /* jogador à direita - boss recua à esquerda */
                else
                    nx = b->x + passo; /* jogador à esquerda - boss recua à direita */
            }
            else
            {
                if (jog_cx > bos_cx)
                    nx = b->x + passo; /* avança em direção ao jogador */
                else
                    nx = b->x - passo;
            }

            /* Se bater numa parede, trata de acordo com a fase atual
               do dash em vez de simplesmente travar o boss parado
               num canto do mapa. */
            if (!boss_colide_horizontal(mapa_colisao, nx, b->y))
            {
                b->x = nx;
                b->recuo_dist_restante -= passo;
            }
            else if (!b->recuo_invertido)
            {
                /* Encurralado: inverte o dash para a frente, na
                   direção do jogador, usando a distância que ainda
                   restava recuar, assim o boss continua o
                   movimento de forma fluida em vez de travar. */
                b->recuo_invertido = 1;
            }
            else
            {
                /* Já estava indo para frente e bateu em outra parede
                   (ex: corredor estreito): aí sim não há mais para
                   onde ir, encerra o dash aqui. */
                b->recuo_dist_restante = 0.0f;
            }
        }
        else
        {
            /* Recuo (ou avanço invertido) concluído: prepara
               contra-ataque e volta a andar */
            b->recuo_terminou_em = agora;
            b->contra_ataque_pronto = 1;
            b->recuo_invertido = 0;
            b->estado = BOSS_WALK;
            b->frame = 0.0f;
        }
        break;
    }

    /* ---- CHUVA DE FOGO (ataque de área telegrafado) ---- */
    case BOSS_CHUVA_FOGO:
    {
        boss_olhar_jogador(b, jogador);

        /* boss fica "conjurando" parado, usando a animação de idle */
        b->frame += BOSS_ANIM_IDLE_VEL;
        if (b->frame >= BOSS_FRAMES_IDLE)
            b->frame = 0.0f;

        boss_chuva_fogo_atualizar(b, jogador, vidas, sons);

        /* A onda atual termina quando nenhum ponto dela ainda está
           em aviso ou ativo (tudo já apagou) */
        int onda_terminou = 1;
        for (int i = 0; i < BOSS_FOGO_MAX; i++)
        {
            if (b->fogos[i].estado != FOGO_INATIVO)
            {
                onda_terminou = 0;
                break;
            }
        }

        if (onda_terminou)
        {
            if (b->chuva_fogo_onda_atual < b->chuva_fogo_num_ondas)
            {
                if (!b->chuva_fogo_onda_agendada)
                {
                    b->chuva_fogo_proxima_onda = agora + BOSS_CHUVA_FOGO_ONDA_GAP;
                    b->chuva_fogo_onda_agendada = 1;
                }
                else if (agora >= b->chuva_fogo_proxima_onda)
                {
                    b->chuva_fogo_onda_atual++;
                    boss_chuva_fogo_spawnar_onda(b, jogador, sons);
                    b->chuva_fogo_onda_agendada = 0;

                    int ativos = 0;
                    for (int i = 0; i < BOSS_FOGO_MAX; i++)
                        if (b->fogos[i].estado != FOGO_INATIVO)
                            ativos++;
                    b->chuva_fogo_total = ativos; /* só pra debug/print */
                }
            }
            else
            {
                /* Todas as ondas concluídas: encerra o ataque */
                b->chuva_fogo_total = 0;
                b->chuva_fogo_safe_largura = 0.0f;
                b->proxima_chuva_fogo = agora + BOSS_CHUVA_FOGO_COOLDOWN;
                b->estado = BOSS_WALK;
                b->frame = 0.0f;
            }
        }
        break;
    }

    /* ---- INVESTIDA (charge attack, fase 3) ---- */
    case BOSS_INVESTIDA:
        boss_investida_atualizar(b, jogador, sons, mapa_colisao, vidas);
        break;

    /* ---- IMPACTO (golpe no chão com explosão de fogo, fases 2/3) ---- */
    case BOSS_IMPACTO:
        boss_impacto_atualizar(b, jogador, sons, vidas);
        break;

    /* ---- DEATH ---- */
    case BOSS_DEATH:
        b->frame += BOSS_ANIM_DEATH_VEL;
        if (!b->som_morte_tocado && sons)
        {
            tocar(sons->boss_morte);
            b->som_morte_tocado = 1;
        }
        if (b->frame >= BOSS_FRAMES_DEATH)
        {
            b->frame = (float)(BOSS_FRAMES_DEATH - 1);
            b->morte_animando = 0;
            b->estado = BOSS_MORTO;
        }
        break;

    case BOSS_MORTO:
        break;

    default:
        b->estado = BOSS_IDLE;
        break;
    }

    /* ---- Física vertical ---- */
    if (b->estado != BOSS_MORTO)
    {
        b->vel_y += GRAVIDADE;
        if (b->vel_y > MAX_QUEDA)
            b->vel_y = MAX_QUEDA;

        b->y += b->vel_y;

        if (boss_no_chao(mapa_colisao, b->x, b->y))
        {
            int passos = 0;
            while (boss_no_chao(mapa_colisao, b->x, b->y) &&
                   passos < BOSS_AJUSTE_CHAO_MAX)
            {
                b->y -= 1.0f;
                passos++;
            }
            b->y += 1.0f;
            b->vel_y = 0.0f;
        }

        b->no_chao = boss_no_chao(mapa_colisao, b->x, b->y);
    }
}

/* ================================================================== */
/*  boss_receber_dano                                                   */
/* ================================================================== */
int boss_receber_dano(Boss *b, int dano, Sons *sons)
{
    if (!b->ativo ||
        b->estado == BOSS_DEATH || b->estado == BOSS_MORTO)
        return 0;

    double agora = al_get_time();

    if ((agora - b->ultimo_dano_recebido) < 0.8)
        return 0;

    b->ultimo_dano_recebido = agora;
    b->hp -= dano;
    if (b->hp < 0)
        b->hp = 0;

    if (sons)
    {
        tocar(sons->boss_dano);
        tocar(sons->acerto_zumbi);
    }

    if (b->hp <= 0)
    {
        b->estado = BOSS_DEATH;
        b->frame = 0.0f;
        b->morte_animando = 1;
        return 1;
    }

    if (b->estado == BOSS_CHUVA_FOGO || b->estado == BOSS_INVESTIDA ||
        b->estado == BOSS_IMPACTO)
        return 0;

    if (b->estado == BOSS_ATTACK)
    {
        if ((agora - b->ultimo_hit_combo) >= BOSS_COMBO_INTERVALO_MIN)
        {
            b->combo_hits++;
            b->ultimo_hit_combo = agora;
        }

        if (b->combo_hits >= BOSS_COMBO_LIMITE)
        {
            b->combo_hits = 0;
            b->ultimo_hit_combo = -999.0;
            b->recuo_pendente = 1;
        }

        return 0;
    }

    /* ---- Lógica anti-combo (boss parado/andando) ---- */
    if ((agora - b->ultimo_hit_combo) >= BOSS_COMBO_INTERVALO_MIN)
    {
        b->combo_hits++;
        b->ultimo_hit_combo = agora;
    }

    if (b->combo_hits >= BOSS_COMBO_LIMITE &&
        b->estado != BOSS_RECUO)
    {
        /* Acumulou hits suficientes: inicia recuo */
        b->combo_hits = 0;
        b->ultimo_hit_combo = -999.0;
        b->estado = BOSS_RECUO;
        b->frame = 0.0f;
        b->recuo_dist_restante = BOSS_RECUO_DIST;
        b->contra_ataque_pronto = 0;
        b->recuo_invertido = 0;
        return 0;
    }

    b->estado = BOSS_DAMAGE;
    b->frame = 0.0f;
    b->hurt_inicio = agora;

    return 0;
}

/* ================================================================== */
/*  boss_verificar_dano_jogador                                         */
/* ================================================================== */
void boss_verificar_dano_jogador(Boss *b, Jogador *jogador,
                                 VidaStatus *vidas, Sons *sons)
{
    if (!b->ativo || b->estado != BOSS_ATTACK)
        return;
    if (jogador->estado == SAM_DEAD)
        return;

    double agora = al_get_time();

    float dist = dist_bordas(b, jogador);
    if (!hitboxes_sobrepoem(b, jogador) && dist > BOSS_ALCANCE_ATAQUE)
        return;

    if ((agora - jogador->ultimo_dano) < BOSS_DELAY_DANO_JOGADOR)
        return;

    jogador->ultimo_dano = agora;

    if (vidas)
        perder_vida(vidas);

    float kb;
    if (b->direcao == 0)
        kb = 12.0f;
    else
        kb = -12.0f;

    jogador->mov.x += kb;

    if (jogador->estado != SAM_HURT && jogador->estado != SAM_DEAD)
    {
        jogador->estado = SAM_HURT;
        jogador->hurt_inicio = agora;
    }

    if (sons)
        tocar(sons->boss_dano_sofrido);
}

/* ================================================================== */
/*  boss_desenhar                                                       */
/* ================================================================== */
void boss_desenhar(const Boss *b, const BossSprites *spr)
{
    if (!b->ativo || b->estado == BOSS_MORTO)
        return;

    ALLEGRO_BITMAP *sheet = NULL;
    int n_frames = 1;

    switch (b->estado)
    {
    case BOSS_IDLE:
        sheet = spr->idle;
        n_frames = BOSS_FRAMES_IDLE;
        break;
    case BOSS_CHUVA_FOGO: /* boss "conjurando", reaproveita idle */
        sheet = spr->idle;
        n_frames = BOSS_FRAMES_IDLE;
        break;
    case BOSS_WALK:
    case BOSS_RECUO: /* usa animação de walk para o recuo */
        sheet = spr->walk;
        n_frames = BOSS_FRAMES_WALK;
        break;
    case BOSS_INVESTIDA:
        /* carga usa idle (parado), dash usa walk (em movimento) */
        if (b->investida_fase == INVESTIDA_CARGA)
        {
            sheet = spr->idle;
            n_frames = BOSS_FRAMES_IDLE;
        }
        else
        {
            sheet = spr->walk;
            n_frames = BOSS_FRAMES_WALK;
        }
        break;
    case BOSS_IMPACTO:
        sheet = spr->attack;
        n_frames = BOSS_FRAMES_ATTACK;
        break;
    case BOSS_ATTACK:
        sheet = spr->attack;
        n_frames = BOSS_FRAMES_ATTACK;
        break;
    case BOSS_DAMAGE:
        sheet = spr->damage;
        n_frames = BOSS_FRAMES_DAMAGE;
        break;
    case BOSS_DEATH:
        sheet = spr->death;
        n_frames = BOSS_FRAMES_DEATH;
        break;
    default:
        return;
    }

    if (!sheet)
        return;

    int frame_idx = (int)b->frame;
    if (frame_idx < 0)
        frame_idx = 0;
    if (frame_idx >= n_frames)
        frame_idx = n_frames - 1;

    float sx = (float)(frame_idx * BOSS_SPRITE_W);

#if BOSS_SPRITE_OLHA_DIREITA
    int flags = (b->direcao == 1) ? ALLEGRO_FLIP_HORIZONTAL : 0;
#else
    int flags = (b->direcao == 0) ? ALLEGRO_FLIP_HORIZONTAL : 0;
#endif

    /* Rastro do dash: silhuetas semi-transparentes atrás do boss
       enquanto ele recua, para deixar o movimento óbvio e não parecer
       um "deslize" estranho/sem efeito. */
    if (b->estado == BOSS_RECUO)
    {
        for (int i = 1; i <= 3; i++)
        {
            float offset = (b->direcao == 0 ? 1.0f : -1.0f) * (float)i * 14.0f;
            int alpha = 70 - i * 18;
            if (alpha < 0)
                alpha = 0;

            al_draw_tinted_scaled_bitmap(sheet,
                                         al_map_rgba(255, 140, 0, alpha),
                                         sx, 0.0f,
                                         BOSS_SPRITE_W, BOSS_SPRITE_H,
                                         b->x + offset, b->y,
                                         BOSS_SPRITE_W * BOSS_ESCALA,
                                         BOSS_SPRITE_H * BOSS_ESCALA,
                                         flags);
        }
    }

    /* Rastro do dash de investida: mais comprido e mais vermelho que o
       do recuo, pra ficar claro que é um golpe perigoso, não uma fuga */
    if (b->estado == BOSS_INVESTIDA && b->investida_fase == INVESTIDA_DASH)
    {
        for (int i = 1; i <= 4; i++)
        {
            float offset = -b->investida_dir * (float)i * 20.0f;
            int alpha = 110 - i * 22;
            if (alpha < 0)
                alpha = 0;

            al_draw_tinted_scaled_bitmap(sheet,
                                         al_map_rgba(255, 30, 30, alpha),
                                         sx, 0.0f,
                                         BOSS_SPRITE_W, BOSS_SPRITE_H,
                                         b->x + offset, b->y,
                                         BOSS_SPRITE_W * BOSS_ESCALA,
                                         BOSS_SPRITE_H * BOSS_ESCALA,
                                         flags);
        }
    }

    al_draw_scaled_bitmap(sheet,
                          sx, 0.0f,
                          BOSS_SPRITE_W, BOSS_SPRITE_H,
                          b->x, b->y,
                          BOSS_SPRITE_W * BOSS_ESCALA,
                          BOSS_SPRITE_H * BOSS_ESCALA,
                          flags);

    /* Flash sutil enquanto conjura a chuva de fogo, para indicar
       que o boss está "carregando" o ataque */
    if (b->estado == BOSS_CHUVA_FOGO)
    {
        float pulso = 0.5f + 0.5f * sinf((float)al_get_time() * 8.0f);
        int alpha = (int)(60.0f * pulso);
        al_draw_tinted_scaled_bitmap(sheet,
                                     al_map_rgba(255, 90, 0, alpha),
                                     sx, 0.0f,
                                     BOSS_SPRITE_W, BOSS_SPRITE_H,
                                     b->x, b->y,
                                     BOSS_SPRITE_W * BOSS_ESCALA,
                                     BOSS_SPRITE_H * BOSS_ESCALA,
                                     flags);
    }

    /* Flash vermelho pulsante e mais rápido durante a carga da
       investida - telegraph claro de "perigo iminente" */
    if (b->estado == BOSS_INVESTIDA && b->investida_fase == INVESTIDA_CARGA)
    {
        float pulso = 0.5f + 0.5f * sinf((float)al_get_time() * 18.0f);
        int alpha = (int)(110.0f * pulso);
        al_draw_tinted_scaled_bitmap(sheet,
                                     al_map_rgba(255, 0, 0, alpha),
                                     sx, 0.0f,
                                     BOSS_SPRITE_W, BOSS_SPRITE_H,
                                     b->x, b->y,
                                     BOSS_SPRITE_W * BOSS_ESCALA,
                                     BOSS_SPRITE_H * BOSS_ESCALA,
                                     flags);
    }

    /* Flash vermelho/laranja pulsante durante o telegraph e a
       explosão do golpe no chão ? mesma linguagem visual da
       investida, pra deixar claro que é um golpe perigoso */
    if (b->estado == BOSS_IMPACTO &&
        (b->impacto_fase == IMPACTO_TELEGRAPH || b->impacto_fase == IMPACTO_EXPLOSAO))
    {
        float vel_pulso = (b->impacto_fase == IMPACTO_TELEGRAPH) ? 18.0f : 10.0f;
        float pulso = 0.5f + 0.5f * sinf((float)al_get_time() * vel_pulso);
        int alpha = (int)(120.0f * pulso);
        al_draw_tinted_scaled_bitmap(sheet,
                                     al_map_rgba(255, 60, 0, alpha),
                                     sx, 0.0f,
                                     BOSS_SPRITE_W, BOSS_SPRITE_H,
                                     b->x, b->y,
                                     BOSS_SPRITE_W * BOSS_ESCALA,
                                     BOSS_SPRITE_H * BOSS_ESCALA,
                                     flags);
    }

#ifdef DEBUG_HITBOX
    {
        float hx1 = b->x + boss_hbx_offset_x(b);
        al_draw_rectangle(hx1,
                          b->y + BOSS_HBX_OFFSET_Y,
                          hx1 + BOSS_HBX_W,
                          b->y + BOSS_HBX_OFFSET_Y + BOSS_HBX_H,
                          al_map_rgb(255, 0, 0), 2);
    }
#endif

    boss_desenhar_chuva_fogo(b, spr);
    boss_desenhar_impacto(b, spr);
}

void boss_desenhar_chuva_fogo(const Boss *b, const BossSprites *spr)
{
    if (!b->ativo)
        return;

    float chao_y = b->y + BOSS_SPRITE_H * BOSS_ESCALA - 20.0f;
    float chao_y_marcacao = chao_y + 48.0f;
    if (b->estado == BOSS_CHUVA_FOGO && b->chuva_fogo_safe_largura > 0.0f)
    {
        float pulso = 0.5f + 0.5f * sinf((float)al_get_time() * 10.0f);
        int alpha_fora = (int)(30.0f + 120.0f * pulso);
        int alpha_dentro = (int)(60.0f + 180.0f * pulso);

        float meia_largura = b->chuva_fogo_safe_largura / 2.0f;
        float esq = b->chuva_fogo_safe_centro - meia_largura;
        float dir = b->chuva_fogo_safe_centro + meia_largura;

        /* Faixa externa, mais larga e mais sutil (glow).
           FIX: reduzida de 11px para 5px de meia-altura ? a barra
           estava grossa/larga demais na tela; agora fica bem mais
           fina, sem perder a leitura da faixa segura. */
        al_draw_filled_rectangle(esq, chao_y_marcacao - 5.0f,
                                 dir, chao_y_marcacao + 5.0f,
                                 al_map_rgba(110, 255, 160, alpha_fora));

        /* Linha interna, mais estreita e mais brilhante (núcleo).
           FIX: reduzida de 4px para 2px de meia-altura, acompanhando
           a redução da faixa externa. */
        al_draw_filled_rectangle(esq + meia_largura * 0.2f, chao_y_marcacao - 2.0f,
                                 dir - meia_largura * 0.2f, chao_y_marcacao + 2.0f,
                                 al_map_rgba(190, 255, 210, alpha_dentro));
    }

    for (int i = 0; i < BOSS_FOGO_MAX; i++)
    {
        const ChuvaFogoPonto *f = &b->fogos[i];
        if (f->estado == FOGO_INATIVO)
            continue;

        if (!spr->fogo)
            continue;

        int fw = spr->fogo_frame_w > 0 ? spr->fogo_frame_w : FOGO_SPRITE_W;
        int fh = spr->fogo_frame_h > 0 ? spr->fogo_frame_h : FOGO_SPRITE_H;
        int frame = ((int)(al_get_time() * 12.0)) % FOGO_FRAMES;

        if (f->estado == FOGO_AVISO)
        {
            /*
             * O fogo só passa a cair visualmente faltando
             * BOSS_FOGO_QUEDA_TEMPO para o impacto (f->inicio),
             * caindo nessa janela na mesma velocidade "normal" de
             * antes. Antes do início dessa janela, o fogo ainda não
             * aparece ? só a marcação no chão (já piscando) avisa o
             * jogador, dando a ele os 3s inteiros de
             * BOSS_FOGO_AVISO_TEMPO pra reagir, sem o fogo "flutuar"
             * em câmera lenta o tempo todo.
             */
            double queda_inicio = f->inicio - BOSS_FOGO_QUEDA_TEMPO;
            double agora2 = al_get_time();

            if (agora2 < queda_inicio)
                continue; /* ainda na janela de aviso: fogo ainda não começou a cair */

            double decorrido = agora2 - queda_inicio;
            float progresso = (float)(decorrido / BOSS_FOGO_QUEDA_TEMPO);
            if (progresso < 0.0f)
                progresso = 0.0f;
            if (progresso > 1.0f)
                progresso = 1.0f;

            float y_topo = -(float)fh * FOGO_ESCALA;
            float y = y_topo + progresso * (chao_y - y_topo);

            /* Cresce de pequeno (longe, no céu) até o tamanho normal
               (perto do chão), reforçando a sensação de queda */
            float escala_queda = FOGO_ESCALA * (0.45f + 0.55f * progresso);

            al_draw_tinted_scaled_bitmap(
                spr->fogo,
                al_map_rgba(255, 160, 60, 230),
                frame * fw, 0,
                fw, fh,
                f->x - (fw * escala_queda) / 2.0f,
                y - (fh * escala_queda),
                fw * escala_queda,
                fh * escala_queda,
                0);
        }
        else if (f->estado == FOGO_ATIVO)
        {
            al_draw_scaled_bitmap(
                spr->fogo,

                frame * fw,
                0,

                fw,
                fh,

                f->x - (fw * FOGO_ESCALA) / 2.0f,
                chao_y - (fh * FOGO_ESCALA),

                fw * FOGO_ESCALA,
                fh * FOGO_ESCALA,

                0);
        }
    }
}

/* ================================================================== */
/*  boss_desenhar_impacto                                               */
/*  Onda de fogo (mesmos sprites da chuva do céu) varrendo o chão        */
/*  durante o golpe BOSS_IMPACTO. Chamada automaticamente de dentro      */
/*  de boss_desenhar().                                                  */
/* ================================================================== */
void boss_desenhar_impacto(const Boss *b, const BossSprites *spr)
{
    if (!b->ativo || b->estado != BOSS_IMPACTO)
        return;

    if (b->impacto_fase != IMPACTO_EXPLOSAO)
        return; /* ainda no telegraph: nenhum fogo na tela ainda */

    if (!spr || !spr->fogo)
        return;

    double agora = al_get_time();
    float chao_y = b->impacto_chao_y;

    int fw = spr->fogo_frame_w > 0 ? spr->fogo_frame_w : FOGO_SPRITE_W;
    int fh = spr->fogo_frame_h > 0 ? spr->fogo_frame_h : FOGO_SPRITE_H;
    int frame = ((int)(agora * 12.0)) % FOGO_FRAMES;

    for (int i = 0; i < b->impacto_fogo_total; i++)
    {
        const ImpactoFogoPonto *fp = &b->impacto_fogos[i];
        double aparece_em = b->impacto_inicio + i * BOSS_IMPACTO_FOGO_INTERVALO;

        if (agora < aparece_em)
            continue; /* ainda não chegou a vez deste ponto aparecer */

        double decorrido = agora - aparece_em;
        float alpha_mult;

        if (decorrido < BOSS_IMPACTO_FOGO_DURACAO)
        {
            alpha_mult = 1.0f; /* totalmente aceso */
        }
        else
        {
            float t = (float)((decorrido - BOSS_IMPACTO_FOGO_DURACAO) /
                              BOSS_IMPACTO_FOGO_FADE);
            if (t >= 1.0f)
                continue;          /* já sumiu de vez */
            alpha_mult = 1.0f - t; /* sumindo gradativamente pela retaguarda */
        }

        int alpha = (int)(255.0f * alpha_mult);
        if (alpha <= 0)
            continue;

        /* Tint branco (neutro) só pra controlar a opacidade no fade;
           as cores originais do sprite do fogo ficam intactas.
           FIX: usa BOSS_IMPACTO_FOGO_ESCALA (menor que FOGO_ESCALA,
           usada na chuva do céu) para a chama do impacto ficar mais
           baixa, permitindo o jogador pular por cima de verdade. */
        al_draw_tinted_scaled_bitmap(
            spr->fogo,
            al_map_rgba(255, 255, 255, alpha),
            frame * fw, 0,
            fw, fh,
            fp->x - (fw * BOSS_IMPACTO_FOGO_ESCALA) / 2.0f,
            chao_y - (fh * BOSS_IMPACTO_FOGO_ESCALA),
            fw * BOSS_IMPACTO_FOGO_ESCALA,
            fh * BOSS_IMPACTO_FOGO_ESCALA,
            0);
    }
}

/* ================================================================== */
/*  boss_desenhar_hud                                                   */
/* ================================================================== */
void boss_desenhar_hud(const Boss *b, ALLEGRO_FONT *fonte_hud)
{
    if (!b->ativo || b->estado == BOSS_MORTO)
        return;

    float barra_w = 500.0f;
    float barra_h = 22.0f;
    float barra_x = LARGURA / 2.0f - barra_w / 2.0f;
    float barra_y = 80.0f;
    float preench = barra_w * ((float)b->hp / (float)b->hp_max);

    al_draw_filled_rectangle(barra_x - 2, barra_y - 2,
                             barra_x + barra_w + 2, barra_y + barra_h + 2,
                             al_map_rgba(0, 0, 0, 200));

    ALLEGRO_COLOR cor_hp;
    if (b->fase == 3)
        cor_hp = al_map_rgb(220, 50, 50);
    else if (b->fase == 2)
        cor_hp = al_map_rgb(220, 130, 20);
    else
        cor_hp = al_map_rgb(80, 200, 80);

    al_draw_filled_rectangle(barra_x, barra_y,
                             barra_x + preench, barra_y + barra_h,
                             cor_hp);

    al_draw_rectangle(barra_x, barra_y,
                      barra_x + barra_w, barra_y + barra_h,
                      al_map_rgb(200, 200, 200), 2);

    if (fonte_hud)
        al_draw_text(fonte_hud, al_map_rgb(255, 220, 50),
                     LARGURA / 2.0f, barra_y + barra_h + 4,
                     ALLEGRO_ALIGN_CENTER, "DEVORADOR DE MUNDOS");
}

/* ================================================================== */
/*  boss_derrotado                                                      */
/* ================================================================== */
int boss_derrotado(const Boss *b)
{
    return (b->estado == BOSS_MORTO && !b->morte_animando);
}