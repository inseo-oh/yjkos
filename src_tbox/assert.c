#include <toolbox/assert.h>
#include <toolbox/base.h>

void assert_fail(const char *expr, const char *file, int line) {
    printf("Assertion failed: %s at %s:%d", expr, file, line);
    while (1) {
    }
}
