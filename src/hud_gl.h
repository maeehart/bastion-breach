#ifndef BASTION_HUD_GL_H
#define BASTION_HUD_GL_H

#include "game.h"
#include "renderer_gles3.h"

typedef struct TdHudGL TdHudGL;

void     td_game_sync_renderer(TdGame *g, MK_Renderer *r);
TdHudGL *td_hud_create(void);
void     td_hud_destroy(TdHudGL *h);
void     td_hud_render(TdHudGL *h, const TdGame *g, int vw, int vh);

/* Returns 1 if screen coordinate (sx, sy) hit an interactive HUD button and populated out_in. */
int      td_hud_hit_test(TdGame *g, int vw, int vh, float sx, float sy, TdPlayerInput *out_in);

#endif /* BASTION_HUD_GL_H */
