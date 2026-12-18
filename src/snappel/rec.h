/* rec.h -- screen recording: frames from fl_screencopy piped to ffmpeg, optional audio through gst-launch
 * SPDX-License-Identifier: Apache-2.0 */
#ifndef SNAPPEL_REC_H
#define SNAPPEL_REC_H

#include <stddef.h>
#include <stdint.h>

enum { REC_AUDIO_OFF, REC_AUDIO_MIC, REC_AUDIO_SYSTEM };
enum { REC_FULL, REC_REGION, REC_WINDOW };

struct rec_caps {
	int ffmpeg;		/* ffmpeg is on PATH */
	char enc[24];		/* the video encoder ffmpeg will use ("libx264", "mpeg4", "libvpx-vp9", ...) */
	char ext[8];		/* "mp4", or "webm" when there is no MP4 encoder */
	int mic, system;	/* audio sources that exist (needs gst-launch-1.0 and a source element) */
};

struct rec_opts {
	int kind;		/* REC_FULL, REC_REGION, REC_WINDOW */
	int x, y, w, h;		/* region: the rectangle; full: filled in from the first frame */
	uint32_t win;		/* REC_WINDOW: the window id */
	int fps;		/* 1..60, default 30 */
	int audio;		/* REC_AUDIO_* */
	const char *out;	/* the file; NULL: ~/Videos/snappel-DATE.EXT */
};

/* what this system can do (cached) */
const struct rec_caps *rec_caps(void);
/* Start the encoder. 0, or -1 with the reason in err. The frame size is fixed from now on. */
int rec_start(const struct rec_opts *o, char *err, size_t errcap);
/* One frame from the compositor into the encoder. 0, or -1 when the capture or the encoder is gone. */
int rec_frame(void);
/* Finish the file (mux the audio in). Returns 0 and the path in out, or -1. */
int rec_stop(char *out, size_t cap);
int rec_active(void);
int rec_frames(void);		/* frames written so far */
/* the ffmpeg command line for these caps and options (for the tests); returns argv count */
int rec_build_argv(const struct rec_caps *c, const struct rec_opts *o, int w, int h, const char *out,
		   char *argv[], int max);	/* strings are malloc'ed (the process is short-lived) */

/* the pid file ($XDG_RUNTIME_DIR/snappel-rec.pid): written while a recording runs */
const char *rec_pidfile(void);
int rec_pid_write(void);
void rec_pid_remove(void);
/* the pid of a live recording, or 0 */
int rec_pid_running(void);

#endif
