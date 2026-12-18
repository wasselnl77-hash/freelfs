/* boxdraw.h -- cell-exact drawing of box drawing, block, braille and powerline characters
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef BOXDRAW_H
#define BOXDRAW_H

#include <stdint.h>

/* paints a w x h rectangle in the foreground colour; alpha 255 = fully, less = mixed with the background */
typedef void (*bx_fill)(void *ud, int x, int y, int w, int h, int alpha);
/* Draws cp into the cell at px,py (cw x ch pixels). 1: done (draw no glyph), 0: not one of ours. */
int boxdraw(uint32_t cp, int px, int py, int cw, int ch, bx_fill fill, void *ud);

#endif
