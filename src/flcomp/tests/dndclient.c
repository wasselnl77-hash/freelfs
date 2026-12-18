/* dndclient -- a Wayland test client for drag and drop (wl_data_device) against flcomp.
 *
 *   dndclient [-g WxH] [-n] [-r] [-m MASK] [-p PREF]
 *
 * One window. The first button press starts a drag with this client's own data source (text/uri-list and
 * text/plain, DATA below) and a 40x20 icon; the same window is the drop target: it accepts text/uri-list,
 * says it can copy and move (-m MASK, wl bits, default 3) and prefers PREF (default 2, move), -n refuses
 * (accept with no mime), -r receives the data on drop and prints it. Everything it hears is printed:
 * "dnd-start serial N", "src target MIME|none", "src action N", "src drop_performed", "src finished",
 * "src cancelled", "offer src_actions N", "offer action N", "enter X Y mimes ...", "motion X Y", "leave", "drop",
 * "data TEXT". The test drives the pointer through FLCOMP_TEST_FIFO.
 * SPDX-License-Identifier: Apache-2.0 */
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>

#include "xdg-shell-client-protocol.h"

#define DATA "file:///tmp/dnd-test.txt\r\n"

struct wl_display *g_dpy;
static struct wl_compositor *comp;
static struct wl_shm *shm;
static struct xdg_wm_base *wm;
static struct wl_seat *seat;
static struct wl_data_device_manager *ddm;
static struct wl_data_device *ddev;
static struct wl_surface *surf;
static struct xdg_toplevel *top;
static struct xdg_surface *xs;
static int gw = 300, gh = 200, mapped, refuse, receive, mask = 3, pref = 2, dragging;
static struct wl_data_offer *cur_offer;
static uint32_t enter_serial, last_button;
static int read_fd = -1;

static struct wl_buffer *make_buf(int w, int h, uint32_t argb)
{
	size_t size = (size_t)w * h * 4;
	int fd = memfd_create("dnd", 0);
	if (fd < 0 || ftruncate(fd, (off_t)size))
		exit(2);
	uint32_t *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	for (int i = 0; i < w * h; i++)
		p[i] = argb;
	struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, (int32_t)size);
	struct wl_buffer *b = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4, WL_SHM_FORMAT_ARGB8888);
	wl_shm_pool_destroy(pool);
	close(fd);
	munmap(p, size);
	return b;
}

static void draw(void)
{
	wl_surface_attach(surf, make_buf(gw, gh, 0xff3f9b63u), 0, 0);
	wl_surface_damage_buffer(surf, 0, 0, gw, gh);
	wl_surface_commit(surf);
	if (!mapped) {
		mapped = 1;
		printf("mapped %dx%d\n", gw, gh);
		fflush(stdout);
	}
}

static void xs_configure(void *d, struct xdg_surface *x, uint32_t serial)
{
	xdg_surface_ack_configure(x, serial);
	draw();
}
static const struct xdg_surface_listener xs_l = { xs_configure };
static void tl_configure(void *d, struct xdg_toplevel *t, int32_t w, int32_t h, struct wl_array *st)
{
	if (w > 0 && h > 0) {
		gw = w;
		gh = h;
	}
}
static void tl_close(void *d, struct xdg_toplevel *t) { exit(0); }
static void tl_bounds(void *d, struct xdg_toplevel *t, int32_t w, int32_t h) { }
static void tl_caps(void *d, struct xdg_toplevel *t, struct wl_array *c) { }
static const struct xdg_toplevel_listener tl_l = { tl_configure, tl_close, tl_bounds, tl_caps };
static void wm_ping(void *d, struct xdg_wm_base *b, uint32_t s) { xdg_wm_base_pong(b, s); }
static const struct xdg_wm_base_listener wm_l = { wm_ping };

/* the source */
static void src_target(void *d, struct wl_data_source *s, const char *m) { printf("src target %s\n", m ? m : "none"); fflush(stdout); }
static void src_send(void *d, struct wl_data_source *s, const char *m, int32_t fd)
{
	ssize_t n = write(fd, DATA, strlen(DATA));
	(void)n;
	close(fd);
}
static void src_cancelled(void *d, struct wl_data_source *s) { printf("src cancelled\n"); fflush(stdout); dragging = 0; }
static void src_perf(void *d, struct wl_data_source *s) { printf("src drop_performed\n"); fflush(stdout); }
static void src_fin(void *d, struct wl_data_source *s) { printf("src finished\n"); fflush(stdout); dragging = 0; }
static void src_action(void *d, struct wl_data_source *s, uint32_t a) { printf("src action %u\n", a); fflush(stdout); }
static const struct wl_data_source_listener src_l = { src_target, src_send, src_cancelled, src_perf, src_fin, src_action };

/* the target */
static void off_offer(void *d, struct wl_data_offer *o, const char *m) { printf("offer mime %s\n", m); fflush(stdout); }
static void off_src(void *d, struct wl_data_offer *o, uint32_t a) { printf("offer src_actions %u\n", a); fflush(stdout); }
static void off_act(void *d, struct wl_data_offer *o, uint32_t a) { printf("offer action %u\n", a); fflush(stdout); }
static const struct wl_data_offer_listener off_l = { off_offer, off_src, off_act };

static void dd_offer(void *d, struct wl_data_device *dd, struct wl_data_offer *o)
{
	wl_data_offer_add_listener(o, &off_l, NULL);
}

static void judge(void)
{
	if (!cur_offer)
		return;
	wl_data_offer_accept(cur_offer, enter_serial, refuse ? NULL : "text/uri-list");
	wl_data_offer_set_actions(cur_offer, refuse ? 0 : (uint32_t)mask, refuse ? 0 : (uint32_t)pref);
}

static void dd_enter(void *d, struct wl_data_device *dd, uint32_t serial, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y,
		     struct wl_data_offer *o)
{
	printf("enter %d %d\n", wl_fixed_to_int(x), wl_fixed_to_int(y));
	fflush(stdout);
	cur_offer = o;
	enter_serial = serial;
	judge();
}
static void dd_leave(void *d, struct wl_data_device *dd)
{
	printf("leave\n");
	fflush(stdout);
	if (cur_offer)
		wl_data_offer_destroy(cur_offer);
	cur_offer = NULL;
}
static void dd_motion(void *d, struct wl_data_device *dd, uint32_t t, wl_fixed_t x, wl_fixed_t y)
{
	printf("motion %d %d\n", wl_fixed_to_int(x), wl_fixed_to_int(y));
	fflush(stdout);
	judge();
}
static void dd_drop(void *d, struct wl_data_device *dd)
{
	printf("drop\n");
	fflush(stdout);
	if (!cur_offer)
		return;
	if (receive) {
		int p[2];
		if (pipe(p) == 0) {
			wl_data_offer_receive(cur_offer, "text/uri-list", p[1]);
			close(p[1]);
			read_fd = p[0];	/* read in the main loop: the source is this very process */
		}
	}
	wl_data_offer_finish(cur_offer);
	wl_data_offer_destroy(cur_offer);
	cur_offer = NULL;
}
static void dd_sel(void *d, struct wl_data_device *dd, struct wl_data_offer *o) { }
static const struct wl_data_device_listener dd_l = { dd_offer, dd_enter, dd_leave, dd_motion, dd_drop, dd_sel };

static void ptr_enter(void *d, struct wl_pointer *p, uint32_t s, struct wl_surface *su, wl_fixed_t x, wl_fixed_t y) { printf("pointer enter\n"); fflush(stdout); }
static void ptr_leave(void *d, struct wl_pointer *p, uint32_t s, struct wl_surface *su) { printf("pointer leave\n"); fflush(stdout); }
static void ptr_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t x, wl_fixed_t y) { }
static void ptr_button(void *d, struct wl_pointer *p, uint32_t serial, uint32_t t, uint32_t b, uint32_t state)
{
	printf("pointer button %u state %u\n", b, state);
	fflush(stdout);
	if (state != WL_POINTER_BUTTON_STATE_PRESSED || dragging)
		return;
	last_button = serial;
	struct wl_data_source *s = wl_data_device_manager_create_data_source(ddm);
	wl_data_source_add_listener(s, &src_l, NULL);
	wl_data_source_offer(s, "text/uri-list");
	wl_data_source_offer(s, "text/plain");
	wl_data_source_set_actions(s, 3);
	struct wl_surface *icon = wl_compositor_create_surface(comp);
	wl_surface_attach(icon, make_buf(40, 20, 0xffe5484du), 0, 0);
	wl_surface_commit(icon);
	wl_data_device_start_drag(ddev, s, surf, icon, serial);
	dragging = 1;
	printf("dnd-start serial %u\n", serial);
	fflush(stdout);
}
static void ptr_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t a, wl_fixed_t v) { }
static void ptr_frame(void *d, struct wl_pointer *p) { }
static void ptr_src(void *d, struct wl_pointer *p, uint32_t s) { }
static void ptr_stop(void *d, struct wl_pointer *p, uint32_t t, uint32_t a) { }
static void ptr_disc(void *d, struct wl_pointer *p, uint32_t a, int32_t v) { }
static const struct wl_pointer_listener ptr_l = { ptr_enter, ptr_leave, ptr_motion, ptr_button, ptr_axis, ptr_frame, ptr_src, ptr_stop, ptr_disc };

static void seat_caps(void *d, struct wl_seat *s, uint32_t caps)
{
	if (caps & WL_SEAT_CAPABILITY_POINTER)
		wl_pointer_add_listener(wl_seat_get_pointer(s), &ptr_l, NULL);
}
static void seat_name(void *d, struct wl_seat *s, const char *n) { }
static const struct wl_seat_listener seat_l = { seat_caps, seat_name };

static void reg_global(void *d, struct wl_registry *r, uint32_t name, const char *iface, uint32_t v)
{
	if (!strcmp(iface, "wl_compositor"))
		comp = wl_registry_bind(r, name, &wl_compositor_interface, 4);
	else if (!strcmp(iface, "wl_shm"))
		shm = wl_registry_bind(r, name, &wl_shm_interface, 1);
	else if (!strcmp(iface, "xdg_wm_base"))
		wm = wl_registry_bind(r, name, &xdg_wm_base_interface, 1);
	else if (!strcmp(iface, "wl_seat"))
		seat = wl_registry_bind(r, name, &wl_seat_interface, 5);
	else if (!strcmp(iface, "wl_data_device_manager"))
		ddm = wl_registry_bind(r, name, &wl_data_device_manager_interface, 3);
}
static void reg_remove(void *d, struct wl_registry *r, uint32_t n) { }
static const struct wl_registry_listener reg_l = { reg_global, reg_remove };

int main(int argc, char **argv)
{
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-n"))
			refuse = 1;
		else if (!strcmp(argv[i], "-r"))
			receive = 1;
		else if (!strcmp(argv[i], "-m") && i + 1 < argc)
			mask = atoi(argv[++i]);
		else if (!strcmp(argv[i], "-p") && i + 1 < argc)
			pref = atoi(argv[++i]);
	}
	g_dpy = wl_display_connect(NULL);
	if (!g_dpy) {
		fprintf(stderr, "no display\n");
		return 1;
	}
	struct wl_registry *reg = wl_display_get_registry(g_dpy);
	wl_registry_add_listener(reg, &reg_l, NULL);
	wl_display_roundtrip(g_dpy);
	if (!comp || !shm || !wm || !seat || !ddm) {
		fprintf(stderr, "missing globals\n");
		return 1;
	}
	wl_seat_add_listener(seat, &seat_l, NULL);
	ddev = wl_data_device_manager_get_data_device(ddm, seat);
	wl_data_device_add_listener(ddev, &dd_l, NULL);
	xdg_wm_base_add_listener(wm, &wm_l, NULL);
	surf = wl_compositor_create_surface(comp);
	xs = xdg_wm_base_get_xdg_surface(wm, surf);
	xdg_surface_add_listener(xs, &xs_l, NULL);
	top = xdg_surface_get_toplevel(xs);
	xdg_toplevel_add_listener(top, &tl_l, NULL);
	xdg_toplevel_set_title(top, "dndclient");
	xdg_toplevel_set_maximized(top);
	wl_surface_commit(surf);
	for (;;) {
		wl_display_dispatch_pending(g_dpy);
		wl_display_flush(g_dpy);
		if (wl_display_prepare_read(g_dpy) != 0)
			continue;
		struct pollfd pf[2] = { { wl_display_get_fd(g_dpy), POLLIN, 0 }, { read_fd, POLLIN, 0 } };
		if (poll(pf, read_fd >= 0 ? 2 : 1, -1) < 0 || !(pf[0].revents & POLLIN))
			wl_display_cancel_read(g_dpy);
		else if (wl_display_read_events(g_dpy) < 0)
			break;
		wl_display_dispatch_pending(g_dpy);
		if (read_fd >= 0 && (pf[1].revents & (POLLIN | POLLHUP))) {
			char buf[256] = "";
			ssize_t n = read(read_fd, buf, sizeof buf - 1);
			if (n > 0) {
				buf[n] = 0;
				for (char *c = buf; *c; c++)
					if (*c == '\r' || *c == '\n')
						*c = ' ';
				printf("data %s\n", buf);
				fflush(stdout);
			}
			close(read_fd);
			read_fd = -1;
		}
	}
	return 0;
}
