#include <toolbox/base.h>
#include <toolbox/hum_size.h>

void hum_size_to_human_readable_size(long *display_value_out, char const **unit_out, long byte_len) {
    static char const *UNITS[] = {"B", "K", "M", "G"};
    enum { UNITS_COUNT = sizeof(UNITS) / sizeof(*UNITS) };
    long display_value = byte_len;
    long idx = 0;
    while (9999 <= display_value && idx < UNITS_COUNT) {
        idx++;
        display_value /= 1024;
    }
    *display_value_out = display_value;
    *unit_out = UNITS[idx];
}
