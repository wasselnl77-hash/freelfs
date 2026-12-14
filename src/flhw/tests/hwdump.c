/* prints the report of this computer (or of $FLHW_ROOT) without libflui: tests/hwdump */
#include "../hw.h"
const char *fl_tr(const char *s) { return s; }
int main(void)
{
	static struct hw_info h;
	if (hw_scan(&h) < 0)
		return 1;
	hw_report(&h, stdout);
	hw_free(&h);
	return 0;
}
