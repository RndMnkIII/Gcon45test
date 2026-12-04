#ifndef SND_H
#define SND_H

/* El orden coincide con EFFECTS en tools/mksfx.py */
enum { SFX_SHOT, SFX_HIT, SFX_EMPTY, SFX_RELOAD, SFX_START, SFX_OVER, SFX_BAD, SFX_LEVEL, SFX_COUNT };

int  snd_init(void);          /* 1 = efectos cargados en la SPU */
void snd_play(int sfx);

#endif
