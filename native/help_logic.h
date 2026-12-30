/* help_logic.h: the F6 help, short pages (panel.inc draws them; tests/test_panels2.c). Keys between braces are the ones of rev2_coop.ini. */
#ifndef HELP_LOGIC_H
#define HELP_LOGIC_H

#include <stdio.h>
#include <string.h>

#include "panel_logic.h"

#define HP_PAGES 3
static const char *const hp_titles[HP_PAGES] = {"O que o mod faz", "Teclado", "Controle"};
static const char *const hp_text[HP_PAGES][PN_VISIBLE] = {
    {"Co-op online (Steam ou direto): \"Co-Op\" no menu da campanha",
     "Tela dividida no mesmo PC, também com teclado + 1 controle",
     "Moira usa armas de fogo (liga e desliga na sala ou na pausa)",
     "Munição e itens: divisão e quantidades ajustáveis no ini",
     "Parceiro caído pode ser reanimado (regra escolhida na sala)",
     "Destravar um personagem preso sem recarregar a fase",
     "Painéis: itens, habilidades, depuração e esta ajuda",
     "Ajustes: rev2_coop.ini na pasta de configurações do jogo"},
    {"1 a 4 ou rolagem: armas da Moira na roda do jogo",
     "{help}: esta ajuda",
     "{shot}: print da tela sem os painéis do mod",
     "{stuck} (segure 1 s): destravar; 3 s: ir até o parceiro",
     "F9: Moira troca lanterna / arma; Z: volta à lanterna",
     "{items}: painel de itens, armas e imortalidade",
     "{skills}: painel de habilidades (BP)",
     "{debug}: depuração e log especial (a Steam usa F12 para print)",
     "G: chamar o parceiro que está longe",
     "Tecla de resgate, F ou E (segure): reanimar o parceiro caído",
     "Nos painéis: setas, Enter confirma, Esc ou Backspace volta"},
    {"LB + RB + R3 (segure): destravar o personagem",
     "R3 + direcional para cima: lanterna / arma da Moira",
     "L3 + direcional para baixo: painel de itens",
     "L3 + R3: chamar o parceiro que está longe",
     "Y ou A (segure): reanimar o parceiro caído",
     "Nos painéis: direcional ou analógico, A confirma, B volta",
     "Ajuda, print, habilidades e depuração abrem pelo teclado"},
};

/* names: PN_K_COUNT key names, then the unstuck key's */
static inline int hp_line(int page, int row, const char *const names[PN_K_COUNT + 1], char *out, size_t size)
{
    static const char *const tag[PN_K_COUNT + 1] = {"{items}", "{help}", "{shot}", "{skills}", "{debug}", "{stuck}"};
    if (page < 0 || page >= HP_PAGES || row < 0 || row >= PN_VISIBLE || !hp_text[page][row] || !size) return 0;
    const char *p = hp_text[page][row];
    size_t n = 0;
    while (*p && n + 1 < size) {
        int k = 0;
        while (k <= PN_K_COUNT && strncmp(p, tag[k], strlen(tag[k]))) k++;
        if (k <= PN_K_COUNT) {
            int w = snprintf(out + n, size - n, "%s", names[k]);
            n += w < 0 ? 0 : (size_t)w < size - n ? (size_t)w : size - n - 1;
            p += strlen(tag[k]);
        } else
            out[n++] = *p++;
    }
    out[n] = 0;
    return 1;
}

#endif
