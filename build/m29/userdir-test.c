/* fluserdir.h: the order XDG file, ~/Name, ~/name, the default. Every check can fail. */
#include <fluserdir.h>
#include <stdio.h>

static int fails;
#define CHECK(n, c) do { if (c) printf("ok   %s\n", n); else { printf("FAIL %s\n", n); fails++; } } while (0)

int main(void)
{
	char t[] = "/tmp/udtestXXXXXX", b[PATH_MAX], p[PATH_MAX];
	if (!mkdtemp(t))
		return 2;
	setenv("HOME", t, 1);
	unsetenv("XDG_CONFIG_HOME");
	int r = fl_user_dir("PICTURES", "Pictures", p, sizeof p);
	snprintf(b, sizeof b, "%s/Pictures", t);
	CHECK("nothing there: the capitalized default, not existing", r == 0 && !strcmp(p, b));
	CHECK("fl_user_dir_make creates it", fl_user_dir_make("PICTURES", "Pictures", p, sizeof p) == 0 && fl__is_dir(b));
	snprintf(b, sizeof b, "%s/downloads", t);
	mkdir(b, 0755);
	r = fl_user_dir("DOWNLOAD", "Downloads", p, sizeof p);
	CHECK("only a lowercase folder: it is used (an older home keeps working)", r == 1 && !strcmp(p, b));
	snprintf(b, sizeof b, "%s/Downloads", t);
	mkdir(b, 0755);
	r = fl_user_dir("DOWNLOAD", "Downloads", p, sizeof p);
	CHECK("both exist: the capitalized one wins", r == 1 && !strcmp(p, b));
	snprintf(b, sizeof b, "%s/.config", t);
	mkdir(b, 0755);
	snprintf(b, sizeof b, "%s/.config/user-dirs.dirs", t);
	FILE *f = fopen(b, "w");
	fprintf(f, "XDG_MUSIC_DIR=\"$HOME/tunes\"\nXDG_VIDEOS_DIR=\"$HOME\"\n");
	fclose(f);
	snprintf(b, sizeof b, "%s/tunes", t);
	mkdir(b, 0755);
	r = fl_user_dir("MUSIC", "Music", p, sizeof p);
	CHECK("user-dirs.dirs wins over the names", r == 1 && !strcmp(p, b));
	r = fl_user_dir("VIDEOS", "Videos", p, sizeof p);
	snprintf(b, sizeof b, "%s/Videos", t);
	CHECK("an entry that is the home folder itself is ignored", r == 0 && !strcmp(p, b));
	unsetenv("HOME");
	CHECK("no HOME: -1", fl_user_dir("MUSIC", "Music", p, sizeof p) == -1);
	char cmd[300];
	snprintf(cmd, sizeof cmd, "rm -rf %s", t);
	(void)!system(cmd);
	printf("%s\n", fails ? "FAILED" : "all passed");
	return fails != 0;
}
