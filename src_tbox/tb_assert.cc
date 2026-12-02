#include <toolbox.hh>

void tb_assert_fail__(const char *expr, const char *file, int line) {
    tb_printf("Assertion failed: %s at %s:%d", expr, file, line);
    while (1) {
    }
}