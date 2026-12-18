/* sound.h -- the Sound page of flsettings: where the sound goes (flaudio) and the volume (wpctl)
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef SOUND_H
#define SOUND_H
#include <flui.h>

struct sound;

struct sound *snd_new(fl_app *app, fl_font *head, fl_font *small, int demo);
void snd_free(struct sound *s);
void snd_set_win(struct sound *s, fl_win *win);
/* The page became visible (the outputs and the volume are read again). */
void snd_show(struct sound *s, int visible);
/* Draws into c (offset by the caller's scrolling); returns the height it needs. */
int snd_draw(struct sound *s, fl_ui *ui, fl_rect c);

#endif
