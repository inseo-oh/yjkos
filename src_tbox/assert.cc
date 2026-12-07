#include <toolbox/assert.hh>
#include <toolbox/base.hh>

void tb::assert::fail(const char *expr, const char *file, int line) {
    tb_printf("Assertion failed: %s at %s:%d", expr, file, line);
    while (1) {
    }
}