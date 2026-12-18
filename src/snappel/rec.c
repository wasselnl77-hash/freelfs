/* rec.c -- screen recording for Snappel
 *
 * Frames come from the compositor (fl_screencopy, cap.c) and go raw (BGRA) into the stdin of ffmpeg, which
 * encodes them; ffmpeg stamps them with the wall clock and resamples to a steady frame rate, so a slow frame
 * never makes the video run fast. The file is a fragmented MP4: a crash or a power cut leaves it playable.
 * Audio (optional) is a second process, gst-launch-1.0 writing a WAV; at the end ffmpeg muxes it in.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "rec.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <fluserdir.h>

#include "cap.h"

static struct {
	int active, fd, frames;
	pid_t ff, au;
	int kind, x, y, w, h, fps;
	uint32_t win;
	char final[600], video[640], wav[640];
	uint32_t *buf;
} R = { .fd = -1 };

static struct rec_caps caps;
static int caps_done;

static int on_path(const char *prog, char *out, size_t cap)
{
	const char *path = getenv("PATH");
	while (path && *path) {
		size_t n = strcspn(path, ":");
		snprintf(out, cap, "%.*s/%s", (int)n, path, prog);
		if (access(out, X_OK) == 0)
			return 1;
		path += n + (path[n] ? 1 : 0);
	}
	return 0;
}

static int gst_plugin(const char *file)
{
	char p[300];
	const char *dirs[] = { "/usr/lib/gstreamer-1.0", "/usr/lib64/gstreamer-1.0", "/usr/lib/x86_64-linux-gnu/gstreamer-1.0" };
	for (size_t i = 0; i < sizeof dirs / sizeof *dirs; i++) {
		snprintf(p, sizeof p, "%s/%s", dirs[i], file);
		if (access(p, R_OK) == 0)
			return 1;
	}
	return 0;
}

/* which audio source element, and its properties; kind 1 mic, 2 system. NULL when there is none */
static const char *audio_src(int kind)
{
	if (gst_plugin("libgstpipewire.so"))
		return kind == REC_AUDIO_SYSTEM ? "pipewiresrc stream-properties=props,stream.capture.sink=true" : "pipewiresrc";
	if (gst_plugin("libgstpulseaudio.so"))
		return kind == REC_AUDIO_SYSTEM ? "pulsesrc device=@DEFAULT_MONITOR@" : "pulsesrc";
	if (kind == REC_AUDIO_MIC && gst_plugin("libgstalsa.so"))
		return "alsasrc";
	return NULL;
}

const struct rec_caps *rec_caps(void)
{
	if (caps_done)
		return &caps;
	caps_done = 1;
	char ff[600];
	if (!on_path("ffmpeg", ff, sizeof ff))
		return &caps;
	caps.ffmpeg = 1;
	char list[16384] = " ";
	FILE *f = popen("ffmpeg -hide_banner -encoders 2>/dev/null", "r");
	if (f) {
		size_t n = fread(list + 1, 1, sizeof list - 3, f);
		list[1 + n] = 0;
		pclose(f);
	}
	/* MP4 first (the user asked for it), WebM when only the VP encoders exist */
	static const struct { const char *enc, *ext; } pref[] = {
		{ "libx264", "mp4" }, { "libopenh264", "mp4" }, { "mpeg4", "mp4" }, { "libvpx-vp9", "webm" }, { "libvpx", "webm" },
	};
	for (size_t i = 0; i < sizeof pref / sizeof *pref; i++) {
		char key[40];
		snprintf(key, sizeof key, " %s ", pref[i].enc);
		if (strstr(list, key)) {
			snprintf(caps.enc, sizeof caps.enc, "%s", pref[i].enc);
			snprintf(caps.ext, sizeof caps.ext, "%s", pref[i].ext);
			break;
		}
	}
	char gl[600];
	if (on_path("gst-launch-1.0", gl, sizeof gl)) {
		caps.mic = audio_src(REC_AUDIO_MIC) != NULL;
		caps.system = audio_src(REC_AUDIO_SYSTEM) != NULL;
	}
	return &caps;
}

/* ---- the command lines --------------------------------------------------------------------- */

static int push(char *argv[], int *n, int max, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
static int push(char *argv[], int *n, int max, const char *fmt, ...)
{
	char tmp[700];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(tmp, sizeof tmp, fmt, ap);
	va_end(ap);
	if (*n >= max - 1)
		return -1;
	argv[(*n)++] = strdup(tmp);
	argv[*n] = NULL;
	return 0;
}

int rec_build_argv(const struct rec_caps *c, const struct rec_opts *o, int w, int h, const char *out, char *argv[], int max)
{
	int n = 0, fps = o->fps > 0 && o->fps <= 60 ? o->fps : 30;
	argv[0] = NULL;
	push(argv, &n, max, "ffmpeg");
	push(argv, &n, max, "-hide_banner");
	push(argv, &n, max, "-loglevel");
	push(argv, &n, max, "error");
	push(argv, &n, max, "-y");
	push(argv, &n, max, "-use_wallclock_as_timestamps");
	push(argv, &n, max, "1");
	push(argv, &n, max, "-f");
	push(argv, &n, max, "rawvideo");
	push(argv, &n, max, "-pix_fmt");
	push(argv, &n, max, "bgra");
	push(argv, &n, max, "-video_size");
	push(argv, &n, max, "%dx%d", w, h);
	push(argv, &n, max, "-framerate");
	push(argv, &n, max, "%d", fps);
	push(argv, &n, max, "-i");
	push(argv, &n, max, "-");
	push(argv, &n, max, "-vf");
	push(argv, &n, max, "fps=%d,format=yuv420p", fps);
	if (!strcmp(c->enc, "libx264")) {
		push(argv, &n, max, "-c:v"); push(argv, &n, max, "libx264");
		push(argv, &n, max, "-preset"); push(argv, &n, max, "ultrafast");
		push(argv, &n, max, "-crf"); push(argv, &n, max, "26");
	} else if (!strcmp(c->enc, "libopenh264")) {
		push(argv, &n, max, "-c:v"); push(argv, &n, max, "libopenh264");
		push(argv, &n, max, "-b:v"); push(argv, &n, max, "4M");
	} else if (!strcmp(c->enc, "mpeg4")) {
		push(argv, &n, max, "-c:v"); push(argv, &n, max, "mpeg4");
		push(argv, &n, max, "-q:v"); push(argv, &n, max, "4");
	} else {	/* libvpx, libvpx-vp9 */
		push(argv, &n, max, "-c:v"); push(argv, &n, max, "%s", c->enc);
		push(argv, &n, max, "-deadline"); push(argv, &n, max, "realtime");
		push(argv, &n, max, "-cpu-used"); push(argv, &n, max, "8");
		push(argv, &n, max, "-b:v"); push(argv, &n, max, "3M");
	}
	if (!strcmp(c->ext, "mp4")) {
		push(argv, &n, max, "-movflags");
		push(argv, &n, max, "frag_keyframe+empty_moov+default_base_moof");
	}
	push(argv, &n, max, "%s", out);
	return n;
}

/* ---- file names and the pid file ------------------------------------------------------------- */

static int mkdirs(const char *dir)
{
	char tmp[600];
	snprintf(tmp, sizeof tmp, "%s", dir);
	for (char *p = tmp + 1; *p; p++)
		if (*p == '/') {
			*p = 0;
			if (mkdir(tmp, 0755) < 0 && errno != EEXIST)
				return -1;
			*p = '/';
		}
	return mkdir(tmp, 0755) < 0 && errno != EEXIST ? -1 : 0;
}

static int make_path(char *out, size_t cap, const char *ext)
{
	const char *home = getenv("HOME");
	if (!home || !*home)
		return -1;
	char dir[520];
	if (fl_user_dir("VIDEOS", "Videos", dir, sizeof dir) < 0 || mkdirs(dir) < 0)
		return -1;
	time_t t = time(NULL);
	struct tm tm;
	localtime_r(&t, &tm);
	char stamp[40];
	strftime(stamp, sizeof stamp, "%Y-%m-%d-%H%M%S", &tm);
	for (int n = 1; n < 100; n++) {
		if (n == 1)
			snprintf(out, cap, "%s/snappel-%s.%s", dir, stamp, ext);
		else
			snprintf(out, cap, "%s/snappel-%s-%d.%s", dir, stamp, n, ext);
		if (access(out, F_OK) != 0)
			return 0;
	}
	return -1;
}

const char *rec_pidfile(void)
{
	static char p[300];
	const char *d = getenv("XDG_RUNTIME_DIR");
	if (!d || !*d)
		d = "/tmp";
	snprintf(p, sizeof p, "%s/snappel-rec.pid", d);
	return p;
}

int rec_pid_write(void)
{
	FILE *f = fopen(rec_pidfile(), "w");
	if (!f)
		return -1;
	fprintf(f, "%d\n", (int)getpid());
	return fclose(f);
}

void rec_pid_remove(void)
{
	unlink(rec_pidfile());
}

int rec_pid_running(void)
{
	FILE *f = fopen(rec_pidfile(), "r");
	if (!f)
		return 0;
	int pid = 0;
	if (fscanf(f, "%d", &pid) != 1)
		pid = 0;
	fclose(f);
	if (pid <= 1 || kill(pid, 0) < 0)
		return 0;
	char p[64], cmd[512] = "";	/* a recycled pid is not us: its command line names snappel */
	snprintf(p, sizeof p, "/proc/%d/cmdline", pid);
	f = fopen(p, "r");
	if (f) {
		size_t n = fread(cmd, 1, sizeof cmd - 1, f);
		for (size_t i = 0; i < n; i++)
			if (!cmd[i])
				cmd[i] = ' ';
		fclose(f);
	}
	return strstr(cmd, "snappel") ? pid : 0;
}

/* ---- recording -------------------------------------------------------------------------------- */

static pid_t spawn_pipe(char *const argv[], int *wfd, int quiet)
{
	int p[2];
	if (wfd && pipe(p) < 0)
		return -1;
	pid_t pid = fork();
	if (pid < 0)
		return -1;
	if (pid == 0) {
		sigset_t none;
		sigemptyset(&none);
		sigprocmask(SIG_SETMASK, &none, NULL);
		signal(SIGPIPE, SIG_DFL);
		signal(SIGINT, SIG_DFL);
		signal(SIGTERM, SIG_DFL);
		signal(SIGUSR1, SIG_DFL);
		if (wfd) {
			close(p[1]);
			dup2(p[0], 0);
			close(p[0]);
		} else {
			int nul = open("/dev/null", O_RDONLY);
			if (nul >= 0)
				dup2(nul, 0);
		}
		if (quiet) {
			int nul = open("/dev/null", O_WRONLY);
			if (nul >= 0) {
				dup2(nul, 1);
				if (quiet > 1)
					dup2(nul, 2);
			}
		}
		for (int i = 3; i < 256; i++)
			close(i);
		execvp(argv[0], argv);
		_exit(127);
	}
	if (wfd) {
		close(p[0]);
		*wfd = p[1];
	}
	return pid;
}

static void fail(char *err, size_t cap, const char *msg)
{
	if (err)
		snprintf(err, cap, "%s", msg);
}

int rec_start(const struct rec_opts *o, char *err, size_t errcap)
{
	const struct rec_caps *c = rec_caps();
	if (R.active) {
		fail(err, errcap, "already recording");
		return -1;
	}
	if (!c->ffmpeg || !c->enc[0]) {
		fail(err, errcap, !c->ffmpeg ? "ffmpeg is not installed" : "ffmpeg has no video encoder");
		return -1;
	}
	signal(SIGPIPE, SIG_IGN);
	memset(&R, 0, sizeof R);
	R.fd = -1;
	R.kind = o->kind;
	R.win = o->win;
	R.fps = o->fps > 0 && o->fps <= 60 ? o->fps : 30;
	/* the size is fixed by the first picture; even numbers for yuv420 */
	img_t first = { 0, 0, NULL };
	int rc;
	if (o->kind == REC_WINDOW)
		rc = cap_window(o->win, &first);
	else if (o->kind == REC_REGION)
		rc = cap_region(o->x, o->y, o->w, o->h, &first);
	else
		rc = cap_output(&first);
	if (rc < 0 || !first.px) {
		fail(err, errcap, "the compositor cannot take pictures here");
		return -1;
	}
	R.x = o->kind == REC_REGION ? o->x : 0;
	R.y = o->kind == REC_REGION ? o->y : 0;
	R.w = first.w & ~1;
	R.h = first.h & ~1;
	img_free(&first);
	if (R.w < 16 || R.h < 16) {
		fail(err, errcap, "the area is too small");
		return -1;
	}
	if (o->out)
		snprintf(R.final, sizeof R.final, "%s", o->out);
	else if (make_path(R.final, sizeof R.final, c->ext) < 0) {
		fail(err, errcap, "cannot create ~/Videos");
		return -1;
	}
	int with_audio = 0;
	const char *asrc = o->audio ? audio_src(o->audio) : NULL;
	char gl[600];
	if (asrc && on_path("gst-launch-1.0", gl, sizeof gl))
		with_audio = 1;
	const char *vout = R.final;
	if (with_audio) {
		snprintf(R.video, sizeof R.video, "%s.video.%s", R.final, c->ext);
		snprintf(R.wav, sizeof R.wav, "%s.audio.wav", R.final);
		vout = R.video;
	}
	char *argv[64];
	struct rec_opts oo = *o;
	oo.fps = R.fps;
	rec_build_argv(c, &oo, R.w, R.h, vout, argv, 64);
	R.ff = spawn_pipe(argv, &R.fd, 0);
	for (int i = 0; argv[i]; i++)
		free(argv[i]);
	if (R.ff < 0) {
		fail(err, errcap, "cannot start ffmpeg");
		return -1;
	}
	if (with_audio) {
		char *ga[32];
		int n = 0;
		ga[n++] = strdup("gst-launch-1.0");
		ga[n++] = strdup("-q");
		ga[n++] = strdup("-e");
		char *dup = strdup(asrc);
		for (char *t = strtok(dup, " "); t && n < 24; t = strtok(NULL, " "))
			ga[n++] = strdup(t);
		free(dup);
		const char *rest[] = { "!", "audioconvert", "!", "audioresample", "!", "audio/x-raw,rate=48000,channels=2", "!", "wavenc", "!", "filesink" };
		for (size_t i = 0; i < sizeof rest / sizeof *rest; i++)
			ga[n++] = strdup(rest[i]);
		char loc[700];
		snprintf(loc, sizeof loc, "location=%s", R.wav);
		ga[n++] = strdup(loc);
		ga[n] = NULL;
		R.au = spawn_pipe(ga, NULL, 2);
		for (int i = 0; ga[i]; i++)
			free(ga[i]);
	}
	R.buf = calloc((size_t)R.w * R.h, 4);
	if (!R.buf) {
		close(R.fd);
		kill(R.ff, SIGKILL);
		waitpid(R.ff, NULL, 0);
		fail(err, errcap, "out of memory");
		return -1;
	}
	R.active = 1;
	return 0;
}

static int write_all(int fd, const void *p, size_t n)
{
	const char *b = p;
	while (n) {
		ssize_t k = write(fd, b, n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return -1;
		b += k;
		n -= (size_t)k;
	}
	return 0;
}

int rec_frame(void)
{
	if (!R.active)
		return -1;
	img_t im = { 0, 0, NULL };
	int rc;
	if (R.kind == REC_WINDOW)
		rc = cap_window(R.win, &im);
	else
		rc = cap_region(R.x, R.y, R.w, R.h, &im);	/* full screen: the region from 0, 0 */
	if (rc < 0 || !im.px)
		return -1;
	/* a window may change size: keep the first size, cut or pad with black */
	int cw = im.w < R.w ? im.w : R.w, ch = im.h < R.h ? im.h : R.h;
	if (im.w != R.w || im.h != R.h)
		memset(R.buf, 0, (size_t)R.w * R.h * 4);
	for (int y = 0; y < ch; y++)
		memcpy(R.buf + (size_t)y * R.w, im.px + (size_t)y * im.w, (size_t)cw * 4);
	img_free(&im);
	if (write_all(R.fd, R.buf, (size_t)R.w * R.h * 4) < 0)
		return -1;
	R.frames++;
	return 0;
}

int rec_active(void) { return R.active; }
int rec_frames(void) { return R.frames; }

static int wait_pid(pid_t pid, int secs)
{
	for (int i = 0; i < secs * 20; i++) {
		int st;
		pid_t r = waitpid(pid, &st, WNOHANG);
		if (r == pid)
			return WIFEXITED(st) && WEXITSTATUS(st) == 0 ? 0 : -1;
		if (r < 0)
			return -1;
		usleep(50000);
	}
	kill(pid, SIGKILL);
	waitpid(pid, NULL, 0);
	return -1;
}

int rec_stop(char *out, size_t cap)
{
	if (!R.active)
		return -1;
	R.active = 0;
	free(R.buf);
	R.buf = NULL;
	close(R.fd);
	R.fd = -1;
	int ok = R.frames > 0 && wait_pid(R.ff, 30) == 0;
	if (R.au > 0) {
		kill(R.au, SIGINT);	/* -e: end of stream, the WAV gets its header */
		wait_pid(R.au, 5);
	}
	if (ok && R.wav[0]) {
		struct stat st;
		if (stat(R.wav, &st) == 0 && st.st_size > 1000) {
			const struct rec_caps *c = rec_caps();
			char *argv[16];
			int n = 0;
			argv[n++] = strdup("ffmpeg");
			argv[n++] = strdup("-hide_banner");
			argv[n++] = strdup("-loglevel");
			argv[n++] = strdup("error");
			argv[n++] = strdup("-y");
			argv[n++] = strdup("-i");
			argv[n++] = strdup(R.video);
			argv[n++] = strdup("-i");
			argv[n++] = strdup(R.wav);
			argv[n++] = strdup("-c:v");
			argv[n++] = strdup("copy");
			argv[n++] = strdup("-c:a");
			argv[n++] = strdup(!strcmp(c->ext, "webm") ? "libopus" : "aac");
			argv[n++] = strdup("-shortest");
			argv[n++] = strdup(R.final);
			argv[n] = NULL;
			pid_t p = spawn_pipe(argv, NULL, 0);
			for (int i = 0; argv[i]; i++)
				free(argv[i]);
			if (p > 0 && wait_pid(p, 60) == 0) {
				unlink(R.video);
				unlink(R.wav);
				goto done;
			}
		}
		/* no sound after all: keep the picture */
		rename(R.video, R.final);
		unlink(R.wav);
	} else if (R.video[0]) {
		if (ok)
			rename(R.video, R.final);
		else
			unlink(R.video);
		if (R.wav[0])
			unlink(R.wav);
	}
done:
	if (!ok) {
		unlink(R.final);
		return -1;
	}
	snprintf(out, cap, "%s", R.final);
	return 0;
}
