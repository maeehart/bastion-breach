#ifndef BASTION_AUDIO_H
#define BASTION_AUDIO_H

#include "game.h"

int  td_audio_init(void);
void td_audio_shutdown(void);
void td_audio_set_ambient(int on);
void td_audio_play(int snd_id);

#endif /* BASTION_AUDIO_H */
