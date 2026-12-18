/* flaudio -- choose the sound output by hand (speakers, headphones, ...)
 * SPDX-License-Identifier: Apache-2.0
 *
 * Why: on some laptops (HP 255 G10 / ALC236, an Acer with a Realtek HDA) the 3.5 mm jack never tells
 * PipeWire that a plug went in, so WirePlumber never switches to the headphones. Switching by hand works.
 *
 *   flaudio list         one output per line, tab separated:
 *                        ID  dev  route  cdev  profile  available  active  type  description  card
 *                        ID is "dev:route" (PipeWire device id, route index); available is yes, no or
 *                        unknown; active is 1 or 0; type is the port type (speaker, headphones, hdmi, ...)
 *   flaudio set ID       make that output the one in use (also when it is "no" or "unknown"), and save it
 *
 * list reads `pw-dump` (JSON, parsed here). An output that is a route of another profile of the same card
 * (Speaker and Headphones are two UCM profiles on the ALC236) is listed too; set then switches the profile
 * first and the route second, and makes its sink the default one. HDMI / DisplayPort outputs that report
 * "no" are left out (those ports do report hot plugs, so "no" means nothing is connected); analogue ports
 * are always listed because their "no" is exactly what cannot be trusted.
 * set runs `pw-cli set-param DEV Profile|Route {...save: true}` and `wpctl set-default NODE`.
 * Test hooks: FLAUDIO_PWDUMP, FLAUDIO_PWCLI, FLAUDIO_WPCTL name other programs, FLAUDIO_WAIT_MS shortens the waits.
 */
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>

/* ---- a small JSON tree ---------------------------------------------------------------------- */

enum { J_NULL, J_BOOL, J_NUM, J_STR, J_ARR, J_OBJ };
struct jv {
	int t;
	double num;
	char *s;		/* string value */
	char *key;		/* the key when a member of an object */
	struct jv **kid;
	int n, cap;
};

static void jfree(struct jv *v)
{
	if (!v)
		return;
	for (int i = 0; i < v->n; i++)
		jfree(v->kid[i]);
	free(v->kid);
	free(v->s);
	free(v->key);
	free(v);
}

struct jp { const char *p, *end; int bad; };

static void jws(struct jp *j)
{
	while (j->p < j->end && isspace((unsigned char)*j->p))
		j->p++;
}

static char *jstr(struct jp *j)
{
	/* at the opening quote */
	j->p++;
	size_t cap = 32, n = 0;
	char *o = malloc(cap);
	while (j->p < j->end && *j->p != '"') {
		unsigned c = (unsigned char)*j->p++;
		if (c == '\\' && j->p < j->end) {
			c = (unsigned char)*j->p++;
			switch (c) {
			case 'n': c = '\n'; break;
			case 't': c = '\t'; break;
			case 'r': c = '\r'; break;
			case 'b': c = '\b'; break;
			case 'f': c = '\f'; break;
			case 'u': {
				unsigned u = 0;
				for (int i = 0; i < 4 && j->p < j->end; i++, j->p++)
					u = u * 16 + (unsigned)(isdigit((unsigned char)*j->p) ? *j->p - '0' : (tolower((unsigned char)*j->p) - 'a' + 10) & 15);
				if (n + 5 >= cap)
					o = realloc(o, cap *= 2);
				if (u < 0x80)
					o[n++] = (char)u;
				else if (u < 0x800) {
					o[n++] = (char)(0xC0 | u >> 6);
					o[n++] = (char)(0x80 | (u & 63));
				} else {
					o[n++] = (char)(0xE0 | u >> 12);
					o[n++] = (char)(0x80 | ((u >> 6) & 63));
					o[n++] = (char)(0x80 | (u & 63));
				}
				continue;
			}
			default: break;
			}
		}
		if (n + 2 >= cap)
			o = realloc(o, cap *= 2);
		o[n++] = (char)c;
	}
	if (j->p >= j->end)
		j->bad = 1;
	else
		j->p++;
	o[n] = 0;
	return o;
}

static void jadd(struct jv *p, struct jv *k)
{
	if (p->n == p->cap) {
		p->cap = p->cap ? p->cap * 2 : 4;
		p->kid = realloc(p->kid, (size_t)p->cap * sizeof *p->kid);
	}
	p->kid[p->n++] = k;
}

static struct jv *jval(struct jp *j, int depth)
{
	jws(j);
	if (j->p >= j->end || depth > 64) {
		j->bad = 1;
		return NULL;
	}
	struct jv *v = calloc(1, sizeof *v);
	char c = *j->p;
	if (c == '"') {
		v->t = J_STR;
		v->s = jstr(j);
	} else if (c == '{' || c == '[') {
		char close = c == '{' ? '}' : ']';
		v->t = c == '{' ? J_OBJ : J_ARR;
		j->p++;
		for (;;) {
			jws(j);
			if (j->p >= j->end) {
				j->bad = 1;
				break;
			}
			if (*j->p == close) {
				j->p++;
				break;
			}
			if (*j->p == ',') {
				j->p++;
				continue;
			}
			char *key = NULL;
			if (c == '{') {
				if (*j->p != '"') {
					j->bad = 1;
					break;
				}
				key = jstr(j);
				jws(j);
				if (j->p >= j->end || *j->p != ':') {
					free(key);
					j->bad = 1;
					break;
				}
				j->p++;
			}
			struct jv *k = jval(j, depth + 1);
			if (!k) {
				free(key);
				break;
			}
			k->key = key;
			jadd(v, k);
		}
	} else if (!strncmp(j->p, "true", 4) || !strncmp(j->p, "false", 5)) {
		v->t = J_BOOL;
		v->num = *j->p == 't';
		j->p += v->num ? 4 : 5;
	} else if (!strncmp(j->p, "null", 4)) {
		j->p += 4;
	} else {
		char *e;
		v->num = strtod(j->p, &e);
		if (e == j->p) {
			j->bad = 1;
			free(v);
			return NULL;
		}
		v->t = J_NUM;
		j->p = e;
	}
	if (j->bad) {
		jfree(v);
		return NULL;
	}
	return v;
}

static struct jv *jparse(const char *text, size_t len)
{
	struct jp j = {text, text + len, 0};
	struct jv *v = jval(&j, 0);
	return j.bad ? NULL : v;
}

static struct jv *jget(const struct jv *o, const char *key)
{
	if (!o || o->t != J_OBJ)
		return NULL;
	for (int i = 0; i < o->n; i++)
		if (o->kid[i]->key && !strcmp(o->kid[i]->key, key))
			return o->kid[i];
	return NULL;
}

static const char *jstrof(const struct jv *o, const char *key)
{
	struct jv *v = jget(o, key);
	return v && v->t == J_STR ? v->s : NULL;
}

static int jint(const struct jv *o, const char *key, int def)
{
	struct jv *v = jget(o, key);
	return v && v->t == J_NUM ? (int)v->num : def;
}

/* a pw-dump "info" array: [count, key, value, key, value ...] */
static const char *info_get(const struct jv *route, const char *key)
{
	struct jv *a = jget(route, "info");
	if (!a || a->t != J_ARR)
		return NULL;
	for (int i = 1; i + 1 < a->n; i += 2)
		if (a->kid[i]->t == J_STR && !strcmp(a->kid[i]->s, key) && a->kid[i + 1]->t == J_STR)
			return a->kid[i + 1]->s;
	return NULL;
}

static int in_int_array(const struct jv *a, int x)
{
	if (!a || a->t != J_ARR)
		return 0;
	for (int i = 0; i < a->n; i++)
		if (a->kid[i]->t == J_NUM && (int)a->kid[i]->num == x)
			return 1;
	return 0;
}

/* ---- running programs ----------------------------------------------------------------------- */

static const char *prog(const char *env, const char *dflt)
{
	const char *e = getenv(env);
	return e && *e ? e : dflt;
}

static int wait_ms(void)
{
	const char *e = getenv("FLAUDIO_WAIT_MS");
	return e && *e ? atoi(e) : 3000;
}

/* run argv, return its output (malloc'd, NUL ended) or NULL; *status gets the exit status */
static char *run(const char *const *argv, int capture, int *status)
{
	int fd[2] = {-1, -1};
	if (capture && pipe(fd) < 0)
		return NULL;
	pid_t pid = fork();
	if (pid < 0)
		return NULL;
	if (pid == 0) {
		if (capture) {
			dup2(fd[1], 1);
			close(fd[0]);
			close(fd[1]);
		} else {
			int nul = open("/dev/null", O_RDWR);
			if (nul >= 0) {
				dup2(nul, 0);
				dup2(nul, 1);
			}
		}
		execvp(argv[0], (char *const *)argv);
		_exit(127);
	}
	char *out = NULL;
	size_t n = 0, cap = 0;
	if (capture) {
		close(fd[1]);
		for (;;) {
			if (n + 4096 + 1 > cap)
				out = realloc(out, cap = cap ? cap * 2 : 65536);
			ssize_t r = read(fd[0], out + n, cap - n - 1);
			if (r < 0 && errno == EINTR)
				continue;
			if (r <= 0)
				break;
			n += (size_t)r;
		}
		close(fd[0]);
		if (out)
			out[n] = 0;
	}
	int st = 0;
	while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
		;
	if (status)
		*status = WIFEXITED(st) ? WEXITSTATUS(st) : 128;
	if (capture && (!WIFEXITED(st) || WEXITSTATUS(st) != 0)) {
		free(out);
		return NULL;
	}
	return out;
}

static struct jv *dump(void)
{
	const char *const a[] = {prog("FLAUDIO_PWDUMP", "pw-dump"), NULL};
	int st;
	char *t = run(a, 1, &st);
	if (!t)
		return NULL;
	struct jv *v = jparse(t, strlen(t));
	free(t);
	return v && v->t == J_ARR ? v : (jfree(v), NULL);
}

static void msleep(int ms)
{
	struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
	nanosleep(&ts, NULL);
}

/* ---- the graph ------------------------------------------------------------------------------ */

static const char *obj_type(const struct jv *o)
{
	return jstrof(o, "type");
}

static struct jv *props_of(const struct jv *o)
{
	return jget(jget(o, "info"), "props");
}

/* the default sink: its node (NULL if none or unknown) */
static struct jv *default_sink(const struct jv *all)
{
	const char *name = NULL;
	for (int i = 0; i < all->n; i++) {
		struct jv *o = all->kid[i], *md = jget(o, "metadata");
		const char *t = obj_type(o);
		if (!t || !strstr(t, "Metadata") || !md || md->t != J_ARR)
			continue;
		for (int k = 0; k < md->n; k++)
			if (!strcmp(jstrof(md->kid[k], "key") ? jstrof(md->kid[k], "key") : "", "default.audio.sink")) {
				struct jv *val = jget(md->kid[k], "value");
				const char *nm = jstrof(val, "name");
				if (nm)
					name = nm;
			}
	}
	if (!name)
		return NULL;
	for (int i = 0; i < all->n; i++) {
		const char *t = obj_type(all->kid[i]);
		const char *nn = jstrof(props_of(all->kid[i]), "node.name");
		if (t && strstr(t, "Node") && nn && !strcmp(nn, name))
			return all->kid[i];
	}
	return NULL;
}

static int is_device(const struct jv *o)
{
	const char *t = obj_type(o);
	return t && strstr(t, "Interface:Device") && jstrof(props_of(o), "media.class") &&
	       !strcmp(jstrof(props_of(o), "media.class"), "Audio/Device");
}

static struct jv *params_of(const struct jv *dev, const char *name)
{
	return jget(jget(jget(dev, "info"), "params"), name);
}

static int cur_profile(const struct jv *dev)
{
	struct jv *p = params_of(dev, "Profile");
	return p && p->t == J_ARR && p->n ? jint(p->kid[0], "index", -1) : -1;
}

static int route_profile(const struct jv *dev, const struct jv *er)
{
	struct jv *pr = jget(er, "profiles");
	int cur = cur_profile(dev);
	if (cur >= 0 && in_int_array(pr, cur))
		return cur;
	return pr && pr->t == J_ARR && pr->n && pr->kid[0]->t == J_NUM ? (int)pr->kid[0]->num : -1;
}

static int route_cdev(const struct jv *er)
{
	struct jv *d = jget(er, "devices");
	return d && d->t == J_ARR && d->n && d->kid[0]->t == J_NUM ? (int)d->kid[0]->num : 0;
}

static int cmd_list(void)
{
	struct jv *all = dump();
	if (!all) {
		fprintf(stderr, "flaudio: cannot read the PipeWire graph (is PipeWire running?)\n");
		return 1;
	}
	struct jv *sink = default_sink(all);
	int sdev = sink ? jint(props_of(sink), "device.id", -1) : -1;
	int scdev = sink ? jint(props_of(sink), "card.profile.device", -1) : -1;
	for (int i = 0; i < all->n; i++) {
		struct jv *dev = all->kid[i];
		if (!is_device(dev))
			continue;
		int id = jint(dev, "id", -1);
		const char *card = jstrof(props_of(dev), "device.description");
		struct jv *er = params_of(dev, "EnumRoute"), *cr = params_of(dev, "Route");
		if (!er || er->t != J_ARR)
			continue;
		for (int k = 0; k < er->n; k++) {
			struct jv *r = er->kid[k];
			const char *dir = jstrof(r, "direction");
			if (!dir || strcmp(dir, "Output"))
				continue;
			const char *av = jstrof(r, "available");
			if (!av)
				av = "unknown";
			const char *type = info_get(r, "port.type");
			if (!type)
				type = "unknown";
			if (!strcmp(av, "no") && (!strcmp(type, "hdmi") || !strcmp(type, "displayport")))
				continue;
			int ri = jint(r, "index", -1), cdev = route_cdev(r), active = 0;
			if (cr && cr->t == J_ARR && (sdev < 0 || sdev == id))
				for (int m = 0; m < cr->n; m++)
					if (!strcmp(jstrof(cr->kid[m], "direction") ? jstrof(cr->kid[m], "direction") : "", "Output") &&
					    jint(cr->kid[m], "index", -2) == ri && (scdev < 0 || jint(cr->kid[m], "device", -2) == scdev))
						active = 1;
			const char *desc = jstrof(r, "description");
			printf("%d:%d\t%d\t%d\t%d\t%d\t%s\t%d\t%s\t%s\t%s\n", id, ri, id, ri, cdev, route_profile(dev, r), av, active, type,
			       desc ? desc : "Output", card ? card : "");
		}
	}
	jfree(all);
	return 0;
}

/* ---- set ------------------------------------------------------------------------------------ */

static struct jv *find_device(struct jv *all, int id)
{
	for (int i = 0; i < all->n; i++)
		if (is_device(all->kid[i]) && jint(all->kid[i], "id", -1) == id)
			return all->kid[i];
	return NULL;
}

static struct jv *find_route(const struct jv *dev, int ri)
{
	struct jv *er = params_of(dev, "EnumRoute");
	for (int k = 0; er && er->t == J_ARR && k < er->n; k++)
		if (!strcmp(jstrof(er->kid[k], "direction") ? jstrof(er->kid[k], "direction") : "", "Output") &&
		    jint(er->kid[k], "index", -2) == ri)
			return er->kid[k];
	return NULL;
}

static int pwcli(int dev, const char *what, const char *json)
{
	char d[16];
	snprintf(d, sizeof d, "%d", dev);
	const char *const a[] = {prog("FLAUDIO_PWCLI", "pw-cli"), "set-param", d, what, json, NULL};
	int st = 1;
	run(a, 0, &st);
	return st;
}

static int cmd_set(const char *id)
{
	int dev, ri;
	char junk;
	if (sscanf(id, "%d:%d%c", &dev, &ri, &junk) != 2 || dev < 0 || ri < 0) {
		fprintf(stderr, "flaudio: bad output id '%s' (see flaudio list)\n", id);
		return 2;
	}
	struct jv *all = dump();
	if (!all) {
		fprintf(stderr, "flaudio: cannot read the PipeWire graph (is PipeWire running?)\n");
		return 1;
	}
	struct jv *d = find_device(all, dev), *r = d ? find_route(d, ri) : NULL;
	if (!r) {
		fprintf(stderr, "flaudio: no such output '%s'\n", id);
		jfree(all);
		return 2;
	}
	int prof = route_profile(d, r), cdev = route_cdev(r), now = cur_profile(d), rc = 0;
	char js[96];
	if (prof >= 0 && prof != now) {
		snprintf(js, sizeof js, "{ index: %d, save: true }", prof);
		if (pwcli(dev, "Profile", js))
			rc = 1;
		/* the new profile shows up a moment later */
		for (int t = 0; t < wait_ms(); t += 100) {
			msleep(100);
			struct jv *a2 = dump();
			struct jv *d2 = a2 ? find_device(a2, dev) : NULL;
			int ok = d2 && cur_profile(d2) == prof;
			jfree(a2);
			if (ok)
				break;
		}
	}
	snprintf(js, sizeof js, "{ index: %d, device: %d, save: true }", ri, cdev);
	if (pwcli(dev, "Route", js))
		rc = 1;
	jfree(all);

	/* the sink of that output becomes the default one (it exists once the route is in use) */
	for (int t = 0;; t += 100) {
		struct jv *a2 = dump();
		int node = -1;
		for (int i = 0; a2 && i < a2->n; i++) {
			const char *ty = obj_type(a2->kid[i]), *cl = jstrof(props_of(a2->kid[i]), "media.class");
			if (ty && strstr(ty, "Node") && cl && !strcmp(cl, "Audio/Sink") &&
			    jint(props_of(a2->kid[i]), "device.id", -1) == dev && jint(props_of(a2->kid[i]), "card.profile.device", -1) == cdev)
				node = jint(a2->kid[i], "id", -1);
		}
		jfree(a2);
		if (node >= 0) {
			char n[16];
			snprintf(n, sizeof n, "%d", node);
			const char *const a[] = {prog("FLAUDIO_WPCTL", "wpctl"), "set-default", n, NULL};
			int st = 1;
			run(a, 0, &st);
			if (st)
				rc = 1;
			break;
		}
		if (t >= wait_ms()) {
			fprintf(stderr, "flaudio: the output was selected but its sink did not appear\n");
			rc = 1;
			break;
		}
		msleep(100);
	}
	return rc;
}

int main(int argc, char **argv)
{
	signal(SIGPIPE, SIG_IGN);
	alarm(30); /* never hang a panel that waits for us */
	if (argc == 2 && !strcmp(argv[1], "list"))
		return cmd_list();
	if (argc == 3 && !strcmp(argv[1], "set"))
		return cmd_set(argv[2]);
	fprintf(stderr, "usage: flaudio list | flaudio set DEV:ROUTE\n"
	                "Lists the sound outputs (speakers, headphones, ...) or switches to one, even when the jack\n"
	                "detection says nothing is plugged in.\n");
	return 1;
}
