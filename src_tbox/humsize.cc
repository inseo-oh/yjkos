#include <toolbox/base.hh>
#include <toolbox/humsize.hh>

void tb::humsize::to_readable_len(long *len_out, char const **unit_out, long in_len) {
    static char const *UNITS[] = {"B", "K", "M", "G"};
    enum { UNITS_COUNT = sizeof(UNITS) / sizeof(*UNITS) };
    long res_len = in_len;
    long idx = 0;
    while (9999 <= res_len && idx < UNITS_COUNT) {
        idx++;
        res_len /= 1024;
    }
    *len_out = res_len;
    *unit_out = UNITS[idx];
}
