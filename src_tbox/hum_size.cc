#include <toolbox/base.hh>
#include <toolbox/hum_size.hh>

void tb::hum_size::split_bytes_for_display(long *display_value_out, char const **unit_out, long byte_len) {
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
