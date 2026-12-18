/* thumb.c -- a small picture of a window for the taskbar hover popup
 *
 * fl_screencopy capture_window on a connection of its own (like Snappel's cap.c), so it is a plain blocking
 * call; the compositor copies the window even when it is covered. The picture is scaled down at once (an
 * area average, no filter library) and the full-size copy is dropped, so a thumbnail costs 160x100x4 bytes.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>

#include "flpanel.h"
#include "fl-screencopy-client-protocol.h"

static struct wl_display *dpy;
static struct wl_shm *shm;
static struct fl_screencopy_manager *mgr;
static int tried;

static void on_global(void *d, struct wl_registry *r, uint32_t name, const char *iface, uint32_t v)
{
	if (!strcmp(iface, "wl_shm"))
		shm = wl_registry_bind(r, name, &wl_shm_interface, 1);
	else if (!strcmp(iface, "fl_screencopy_manager"))
		mgr = wl_registry_bind(r, name, &fl_screencopy_manager_interface, 1);
}
static void on_remove(void *d, struct wl_registry *r, uint32_t name) {}
static const struct wl_registry_listener reg_l = { on_global, on_remove };

static int thumb_open(void)
{
	if (tried)
		return mgr && shm ? 0 : -1;
	tried = 1;
	dpy = wl_display_connect(NULL);
	if (!dpy)
		return -1;
	struct wl_registry *reg = wl_display_get_registry(dpy);
	wl_registry_add_listener(reg, &reg_l, NULL);
	wl_display_roundtrip(dpy);
	return mgr && shm ? 0 : -1;
}

struct cap {
	int state;
	uint32_t fmt, w, h, stride;
	int fd;
	uint32_t *map;
	size_t size;
	struct wl_buffer *buf;
};

static void fr_buffer(void *d, struct fl_screencopy_frame *f, uint32_t fmt, uint32_t w, uint32_t h, uint32_t stride)
{
	struct cap *c = d;
	c->fmt = fmt;
	c->w = w;
	c->h = h;
	c->stride = stride;
	c->size = (size_t)stride * h;
	c->fd = memfd_create("flpanel-thumb", MFD_CLOEXEC);
	if (c->fd < 0 || ftruncate(c->fd, (off_t)c->size) < 0) {
		c->state = -1;
		return;
	}
	c->map = mmap(NULL, c->size, PROT_READ, MAP_SHARED, c->fd, 0);
	if (c->map == MAP_FAILED) {
		c->map = NULL;
		c->state = -1;
		return;
	}
	struct wl_shm_pool *pool = wl_shm_create_pool(shm, c->fd, (int32_t)c->size);
	struct wl_buffer *b = wl_shm_pool_create_buffer(pool, 0, (int32_t)w, (int32_t)h, (int32_t)stride, fmt);
	wl_shm_pool_destroy(pool);
	c->buf = b;
	fl_screencopy_frame_copy(f, b);
}
static void fr_ready(void *d, struct fl_screencopy_frame *f) { ((struct cap *)d)->state = 1; }
static void fr_failed(void *d, struct fl_screencopy_frame *f) { ((struct cap *)d)->state = -1; }
static const struct fl_screencopy_frame_listener fr_l = { fr_buffer, fr_ready, fr_failed };

/* Scale src (w x h, premultiplied or opaque ARGB, stride in pixels) into out (tw x th) by averaging; the
 * transparent parts come out in `back`. Exposed for the test. */
void thumb_scale(const uint32_t *src, int w, int h, int stride, int premul, uint32_t back, uint32_t *out, int tw, int th)
{
	for (int ty = 0; ty < th; ty++) {
		int y0 = ty * h / th, y1 = (ty + 1) * h / th;
		if (y1 <= y0)
			y1 = y0 + 1;
		for (int tx = 0; tx < tw; tx++) {
			int x0 = tx * w / tw, x1 = (tx + 1) * w / tw;
			if (x1 <= x0)
				x1 = x0 + 1;
			uint32_t sr = 0, sg = 0, sb = 0, n = 0;
			for (int y = y0; y < y1 && y < h; y++)
				for (int x = x0; x < x1 && x < w; x++) {
					uint32_t p = src[(size_t)y * stride + x];
					uint32_t a = p >> 24;
					uint32_t r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
					if (premul && a != 255) {
						uint32_t ia = 255 - a;
						r += (((back >> 16) & 255) * ia + 127) / 255;
						g += (((back >> 8) & 255) * ia + 127) / 255;
						b += ((back & 255) * ia + 127) / 255;
						if (r > 255) r = 255;
						if (g > 255) g = 255;
						if (b > 255) b = 255;
					}
					sr += r; sg += g; sb += b; n++;
				}
			if (!n)
				n = 1;
			out[(size_t)ty * tw + tx] = 0xff000000u | ((sr / n) << 16) | ((sg / n) << 8) | (sb / n);
		}
	}
}

/* A thumbnail of window id that fits in maxw x maxh (aspect kept). 0 and a malloc'ed *px (*w x *h), or -1. */
int thumb_capture(uint32_t id, int maxw, int maxh, uint32_t **px, int *w, int *h)
{
	if (thumb_open() < 0)
		return -1;
	struct cap c = { .fd = -1 };
	struct fl_screencopy_frame *f = fl_screencopy_manager_capture_window(mgr, id);
	fl_screencopy_frame_add_listener(f, &fr_l, &c);
	while (c.state == 0 && wl_display_dispatch(dpy) >= 0)
		;
	int rc = -1;
	if (c.state == 1 && c.map && c.w > 0 && c.h > 0) {
		int tw = maxw, th = (int)((uint64_t)c.h * (uint64_t)maxw / c.w);
		if (th > maxh) {
			th = maxh;
			tw = (int)((uint64_t)c.w * (uint64_t)maxh / c.h);
		}
		if (tw < 1) tw = 1;
		if (th < 1) th = 1;
		uint32_t *out = malloc((size_t)tw * th * 4);
		if (out) {
			thumb_scale(c.map, (int)c.w, (int)c.h, (int)(c.stride / 4), c.fmt == 0, 0x1d2125u, out, tw, th);
			*px = out;
			*w = tw;
			*h = th;
			rc = 0;
		}
	}
	if (c.buf)
		wl_buffer_destroy(c.buf);
	if (c.map)
		munmap(c.map, c.size);
	if (c.fd >= 0)
		close(c.fd);
	fl_screencopy_frame_destroy(f);
	wl_display_flush(dpy);
	return rc;
}
